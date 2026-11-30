#pragma once

#include <string>
#include <string_view>

namespace website::demo_runtime {

struct DemoSecurityConfig {
    std::string publicOrigin;
    bool production = false;
    int sessionMaxAge = 1800;
};

// Explicit Origin is required for every POST, including Start and Reset.
// The value must match the configured public HTTPS origin exactly, not merely
// the Host suffix. This protects sibling subdomains of the project website.
inline bool sameOriginPost(std::string_view requestOrigin,
                           std::string_view expectedOrigin) noexcept
{
    return !expectedOrigin.empty() && requestOrigin == expectedOrigin;
}

inline bool validPublicOrigin(std::string_view origin, bool production) noexcept {
    if (origin.empty() || origin.find_first_of("/?#@\\ \t\r\n", 8) != std::string_view::npos) {
        return false;
    }
    if (production) {
        return origin.starts_with("https://") && origin.size() > 8 &&
               origin.substr(8).find(':') == std::string_view::npos;
    }
    return (origin.starts_with("http://localhost:") ||
            origin.starts_with("http://127.0.0.1:")) &&
           origin.find(':', 7) != std::string_view::npos;
}

} // namespace website::demo_runtime
