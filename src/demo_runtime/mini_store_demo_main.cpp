#include "demo_runtime/mini_store_demo_routes.hpp"
#include "mini_store_demo_build_config.hpp"

#include "pages/staff_home_page.hpp"
#include "pages/storefront_home_page.hpp"
#include "features/catalog/pages/catalog_page.hpp"
#include "features/catalog/pages/product_details_page.hpp"
#include "features/localization/actions/language_action.hpp"
#include "features/cart/actions/add_to_cart_action.hpp"
#include "features/cart/actions/update_cart_action.hpp"
#include "features/cart/actions/checkout_action.hpp"
#include "features/cart/pages/cart_page.hpp"
#include "features/cart/pages/checkout_page.hpp"
#include "features/cart/pages/order_confirmation_page.hpp"
#include "features/staff/pages/products_page.hpp"
#include "features/staff/pages/product_form_page.hpp"
#include "features/staff/pages/categories_page.hpp"
#include "features/staff/pages/category_form_page.hpp"
#include "features/staff/pages/orders_page.hpp"
#include "features/staff/pages/order_details_page.hpp"
#include "features/staff/actions/save_product_action.hpp"
#include "features/staff/actions/save_category_action.hpp"
#include "features/staff/actions/advance_order_action.hpp"
#include "support/mini_store_expression_functions.hpp"
#include "ui/mini_store_page_fragment_action.hpp"

#include <drogular/file_translation_provider.hpp>
#include <drogular/static_file_cache_profile.hpp>
#include <drogular/translation_provider.hpp>
#include <drogular/health.hpp>

#include <drogon/drogon.h>

#include <charconv>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

namespace dr = website::demo_runtime;

int main() {
    try {
        const auto* env = std::getenv("MINISTORE_DEMO_ENV");
        const bool production = env && std::string(env) == "production";
        if (env && std::string(env) != "production" && std::string(env) != "development") {
            throw std::runtime_error("MINISTORE_DEMO_ENV must be production or development");
        }
        unsigned short port = 8083;
        if (const auto* raw = std::getenv("MINISTORE_DEMO_PORT")) {
            unsigned value = 0;
            auto end = raw + std::char_traits<char>::length(raw);
            const auto parsed = std::from_chars(raw, end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end || value == 0 || value > 65535) {
                throw std::runtime_error("Invalid MINISTORE_DEMO_PORT");
            }
            port = static_cast<unsigned short>(value);
        }
        auto readBounded = [](const char* key, int fallback, int low, int high) {
            const auto* raw = std::getenv(key);
            if (!raw) {
                return fallback;
            }
            int value = 0;
            const auto* end = raw + std::char_traits<char>::length(raw);
            const auto parsed = std::from_chars(raw, end, value);
            if (parsed.ec != std::errc{} || parsed.ptr != end || value < low || value > high) {
                throw std::runtime_error(std::string("Invalid ") + key);
            }
            return value;
        };
        const int maxSessions = readBounded("MINISTORE_DEMO_MAX_SESSIONS", 32, 1, 32);
        const int ttlSeconds = readBounded("MINISTORE_DEMO_SESSION_TTL_SECONDS", 1800, 60, 1800);
        const auto* origin = std::getenv("MINISTORE_DEMO_PUBLIC_ORIGIN");
        const std::string publicOrigin = origin ? origin : "";
        if (!dr::validPublicOrigin(publicOrigin, production)) {
            throw std::runtime_error("MINISTORE_DEMO_PUBLIC_ORIGIN must be the exact public origin; HTTPS required in production");
        }

        // The build-tree paths are for local development. Container images
        // package the generated overlay separately, under a fixed content root.
        namespace fs = std::filesystem;
        const auto* contentRootEnv = std::getenv("MINISTORE_DEMO_CONTENT_ROOT");
        if (production && (!contentRootEnv || !*contentRootEnv)) {
            throw std::runtime_error("MINISTORE_DEMO_CONTENT_ROOT is required in production");
        }
        if (contentRootEnv && *contentRootEnv &&
            !fs::path(contentRootEnv).is_absolute()) {
            throw std::runtime_error("MINISTORE_DEMO_CONTENT_ROOT must be absolute");
        }
        const auto templates = contentRootEnv && *contentRootEnv
            ? fs::path(contentRootEnv) / "templates"
            : fs::path(MINI_STORE_DEMO_TEMPLATE_ROOT);
        const auto publicRoot = contentRootEnv && *contentRootEnv
            ? fs::path(contentRootEnv) / "public"
            : fs::path(MINI_STORE_DEMO_PUBLIC_ROOT);
        const auto translations = contentRootEnv && *contentRootEnv
            ? fs::path(contentRootEnv) / "resources/localization"
            : fs::path(MINI_STORE_DEMO_TRANSLATION_ROOT);
        const auto contentAvailable = [templates, publicRoot, translations] {
            return fs::is_regular_file(templates / "demo_welcome.html") &&
                fs::is_regular_file(templates / "layouts/storefront.html") &&
                fs::is_regular_file(templates / "layouts/staff.html") &&
                fs::is_regular_file(publicRoot / "demo-controls.css") &&
                fs::is_regular_file(translations / "en.json") &&
                fs::is_regular_file(translations / "de.json");
        };
        if (!contentAvailable()) {
            throw std::runtime_error("Mini Store Demo content files are unavailable");
        }

        // Match the read-only, non-root production container. Drogon creates
        // temporary upload subdirectories at startup even without file uploads.
        if (production) {
            drogon::app().setUploadPath("/tmp/drogular-mini-store-uploads");
        }

        drogular::App app;
        app.disableDeveloperTools();
        app.enableHealthEndpoints();
        app.health().add("mini-store-content", [contentAvailable] {
            if (!contentAvailable()) {
                return drogular::HealthCheckResult{
                    drogular::HealthStatus::Unhealthy, "Demo resources unavailable"};
            }
            return drogular::HealthCheckResult{drogular::HealthStatus::Healthy, "Ready"};
        });
        app.ui().interactions()
            .templateRoot(templates)
            .staticFiles("/assets", publicRoot, true)
            .templateCache(production)
            .staticFileCacheProfile(production ? drogular::StaticFileCacheProfile::Production
                                               : drogular::StaticFileCacheProfile::Development)
            .profile(production ? drogular::ApplicationProfile::Production
                                : drogular::ApplicationProfile::Development);
        // No service worker: cached pages must never survive a demo reset.
        app.expressionFunction("t", miniStoreTranslationExpressionFunction());
        app.services().addFactory<drogular::TranslationProvider>(
            drogular::ServiceLifetime::Singleton, [translations] {
                return std::make_shared<drogular::FileTranslationProvider>(translations, "en");
            });
        app.services().registerService<dr::MiniStoreDemoSessions>(
            std::make_shared<dr::MiniStoreDemoSessions>(dr::MiniStoreDemoSessions::Limits{
                static_cast<std::size_t>(maxSessions), std::chrono::seconds{ttlSeconds}
            }));
        app.services().registerService<dr::DemoSecurityConfig>(
            std::make_shared<dr::DemoSecurityConfig>(dr::DemoSecurityConfig{publicOrigin, production, ttlSeconds}));

        app.page<dr::DemoWelcomePage>("/demo");
        app.action<dr::DemoStartAction>("/demo/start");
        app.action<dr::DemoResetAction>("/demo/reset");
        app.action<dr::DemoEndAction>("/demo/end");

#define DEMO_PAGE(T, P) app.page<dr::DemoProtectedPage<T>>(P)
#define DEMO_GET(P, ...) app.get<dr::DemoProtectedGet<__VA_ARGS__>>(P)
#define DEMO_POST(T, P) app.action<dr::DemoProtectedPost<T>>(P)
        DEMO_PAGE(MiniStoreStorefrontHomePage, "/");
        DEMO_PAGE(MiniStoreStaffHomePage, "/staff");
        DEMO_PAGE(MiniStoreStaffProductsPage, "/staff/products");
        DEMO_PAGE(MiniStoreStaffProductFormPage, "/staff/products/new");
        DEMO_PAGE(MiniStoreStaffProductFormPage, "/staff/products/{id}/edit");
        DEMO_PAGE(MiniStoreStaffCategoriesPage, "/staff/categories");
        DEMO_PAGE(MiniStoreStaffCategoryFormPage, "/staff/categories/new");
        DEMO_PAGE(MiniStoreStaffCategoryFormPage, "/staff/categories/{id}/edit");
        DEMO_PAGE(MiniStoreStaffOrdersPage, "/staff/orders");
        DEMO_PAGE(MiniStoreStaffOrderDetailsPage, "/staff/orders/{id}");
        DEMO_PAGE(MiniStoreCatalogPage, "/catalog");
        DEMO_PAGE(MiniStoreProductDetailsPage, "/products/{id}");
        DEMO_PAGE(MiniStoreCartPage, "/cart");
        DEMO_PAGE(MiniStoreCheckoutPage, "/checkout");
        DEMO_PAGE(MiniStoreOrderConfirmationPage, "/order-confirmation");

        DEMO_GET("/fragments/storefront", MiniStoreStorefrontPageFragmentAction<MiniStoreStorefrontHomePage>);
        DEMO_GET("/fragments/storefront/catalog", MiniStoreStorefrontPageFragmentAction<MiniStoreCatalogPage>);
        DEMO_GET("/fragments/storefront/products/{id}", MiniStoreStorefrontPageFragmentAction<MiniStoreProductDetailsPage>);
        DEMO_GET("/fragments/storefront/cart", MiniStoreStorefrontPageFragmentAction<MiniStoreCartPage>);
        DEMO_GET("/fragments/storefront/checkout", MiniStoreStorefrontPageFragmentAction<MiniStoreCheckoutPage>);
        DEMO_GET("/fragments/storefront/order-confirmation", MiniStoreStorefrontPageFragmentAction<MiniStoreOrderConfirmationPage>);
        DEMO_GET("/fragments/staff", MiniStoreStaffPageFragmentAction<MiniStoreStaffHomePage>);
        DEMO_GET("/fragments/staff/products", MiniStoreStaffPageFragmentAction<MiniStoreStaffProductsPage>);
        DEMO_GET("/fragments/staff/products/new", MiniStoreStaffPageFragmentAction<MiniStoreStaffProductFormPage>);
        DEMO_GET("/fragments/staff/products/{id}/edit", MiniStoreStaffPageFragmentAction<MiniStoreStaffProductFormPage>);
        DEMO_GET("/fragments/staff/categories", MiniStoreStaffPageFragmentAction<MiniStoreStaffCategoriesPage>);
        DEMO_GET("/fragments/staff/categories/new", MiniStoreStaffPageFragmentAction<MiniStoreStaffCategoryFormPage>);
        DEMO_GET("/fragments/staff/categories/{id}/edit", MiniStoreStaffPageFragmentAction<MiniStoreStaffCategoryFormPage>);
        DEMO_GET("/fragments/staff/orders", MiniStoreStaffPageFragmentAction<MiniStoreStaffOrdersPage>);
        DEMO_GET("/fragments/staff/orders/{id}", MiniStoreStaffPageFragmentAction<MiniStoreStaffOrderDetailsPage>);
        DEMO_POST(MiniStoreLanguageAction, "/language");
        DEMO_POST(MiniStoreSaveProductAction, "/staff/products/save");
        DEMO_POST(MiniStoreSaveCategoryAction, "/staff/categories/save");
        DEMO_POST(MiniStoreAdvanceOrderAction, "/staff/orders/advance");
        DEMO_POST(MiniStoreAddToCartAction, "/cart/add");
        DEMO_POST(MiniStoreUpdateCartAction, "/cart/update");
        DEMO_POST(MiniStoreCheckoutAction, "/checkout/place");
#undef DEMO_PAGE
#undef DEMO_GET
#undef DEMO_POST

        app.run(port);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Mini Store Demo: " << error.what() << '\n';
        return 1;
    }
}
