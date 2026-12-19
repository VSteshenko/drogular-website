#include "application/website_application.hpp"
#include "application/website_options.hpp"
#include "features/home/home_routes.hpp"
#include "features/about/about_routes.hpp"
#include "features/releases/releases_routes.hpp"
#include "features/documentation/documentation_routes.hpp"
#include "features/documentation/documentation_config.hpp"
#include "features/examples/demo_catalog_config.hpp"
#include "features/examples/examples_routes.hpp"

#include <drogular/app.hpp>
#include <drogular/file_translation_provider.hpp>
#include <drogular/translation_provider.hpp>
#include <drogular/static_file_cache_profile.hpp>
#include <drogular/health.hpp>

#include <memory>
#include <cstdlib>
#include <filesystem>

namespace website {

void configureApplication(drogular::App& app, const WebsiteOptions& options) {
    // App::run() currently listens on all interfaces. Explicitly disable
    // Developer Tools even in development, so accidental network exposure
    // cannot expose the inspection and diagnostics endpoints.
    app.disableDeveloperTools();

    if (options.environment == Environment::Production) {
        app.profile(drogular::ApplicationProfile::Production);
        app.templateCache(true);
        app.staticFileCacheProfile(drogular::StaticFileCacheProfile::Production);
    } else {
        app.profile(drogular::ApplicationProfile::Development);
        app.templateCache(false);
        app.staticFileCacheProfile(drogular::StaticFileCacheProfile::Development);
    }

    app.services().addFactory<drogular::TranslationProvider>(
        drogular::ServiceLifetime::Singleton,
        [] {
            return std::make_shared<drogular::FileTranslationProvider>(
                "resources/localization", "en"
            );
        }
    );

    // The launch CTA is disabled until an operator explicitly confirms that
    // an independent, isolated Mini Store runtime is safely deployed.
    const auto demoConfig = DemoCatalogConfig::fromEnvironment(options.environment);
    app.services().addFactory<DemoCatalogConfig>(
        drogular::ServiceLifetime::Singleton,
        [demoConfig] {
            return std::make_shared<DemoCatalogConfig>(demoConfig);
        });

    app.templateRoot("templates");
    // Drogular 0.27: register the asset directory once and use the
    // recursive static route to serve both root-level and nested assets.
    app.staticFiles("/assets", "public", true);
    registerHomeRoutes(app);
    registerAboutRoutes(app);
    registerReleaseRoutes(app);
    registerExamplesRoutes(app);
    registerDocumentationRoutes(app);
}

// The framework health routes register handlers on Drogon's process-global
// singleton. Do it only during executable startup, not in the reusable
// configureApplication() called by multiple GoogleTest cases.
void registerWebsiteHealth(drogular::App& app) {
    // Opt in to the framework's liveness/readiness API. These endpoints are
    // reachable only from inside the container (Nginx blocks /health/).
    // A missing documentation snapshot or site assets makes the service
    // unready rather than silently publishing a broken documentation portal.
    app.enableHealthEndpoints();
    const auto* configuredDocsRoot = std::getenv("DROGULAR_WEBSITE_DOCS_ROOT");
    const std::filesystem::path docsRoot =
        configuredDocsRoot && *configuredDocsRoot
            ? std::filesystem::path(configuredDocsRoot)
            : std::filesystem::path(WEBSITE_DEFAULT_DOCS_ROOT);
    app.health().add("website-content", [docsRoot] {
        namespace fs = std::filesystem;
        if (!fs::is_regular_file("templates/layouts/main.html") ||
            !fs::is_regular_file("resources/localization/en.json") ||
            !fs::is_regular_file("resources/localization/de.json") ||
            !fs::is_regular_file("public/site-0.1.css") ||
            !fs::is_regular_file(docsRoot / WEBSITE_FRAMEWORK_DOCS_VERSION / "README.md")
        ) {
            return drogular::HealthCheckResult{
                drogular::HealthStatus::Unhealthy, "Required website content is unavailable"
            };
        }
        return drogular::HealthCheckResult{
            drogular::HealthStatus::Healthy,
            "Ready"
        };
    });
}

} // namespace website
