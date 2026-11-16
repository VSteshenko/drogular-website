#pragma once

#include "application/website_options.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace website {

// A launch link is NOT evidence that a demo is sandboxed. The deployment
// operator must verify the separate Mini Store runtime before enabling it.
struct DemoCatalogConfig {
    std::optional<std::string> miniStoreUrl;

    static DemoCatalogConfig fromSettings(std::string_view url,
                                          std::string_view enabled,
                                          Environment environment);
    static DemoCatalogConfig fromEnvironment(Environment environment);
};

} // namespace website
