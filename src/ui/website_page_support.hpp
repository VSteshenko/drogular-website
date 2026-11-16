#pragma once

#include <drogular/render_context.hpp>

#include <string>
#include <utility>

namespace website {

enum class SitePage {
    Home,
    About,
    Releases,
    Examples,
    Documentation
};

class WebsitePageSupport final {
public:
    // Retained for simple pages and existing consumers.
    static void apply(drogular::RenderContext& context,
                      std::string title,
                      std::string description
    ) {
        context.set("pageTitle", std::move(title));
        context.set("pageDescription", std::move(description));
    }

    // Explicit locale-specific routes avoid cookie-dependent SSR/SEO/caches.
    static void applyLocalized(drogular::RenderContext& context,
                               const std::string& locale,
                               SitePage page);
};

} // namespace website
