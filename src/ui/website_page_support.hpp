#pragma once

#include <drogular/render_context.hpp>

#include <string>
#include <utility>

namespace website {

// Shared metadata for all server-rendered website pages. Page-specific titles
// are explicit; templates escape values by default.
class WebsitePageSupport final {
public:
    static void apply(drogular::RenderContext& context,
                      std::string title,
                      std::string description
    ) {
        context.set("pageTitle", std::move(title));
        context.set("pageDescription", std::move(description));
    }
};

} // namespace website
