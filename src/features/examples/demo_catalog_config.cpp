#include "features/examples/demo_catalog_config.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <string_view>

namespace website {
namespace {

bool digitsOnly(std::string_view value) {
    return !value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) {
        return std::isdigit(c) != 0;
    });
}

bool validDnsName(std::string_view name) {
    if (name.empty() || name.size() > 253 || name.front() == '.' || name.back() == '.') {
        return false;
    }
    bool firstInLabel = true;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const auto c = static_cast<unsigned char>(name[i]);
        if (c == '.') {
            if (firstInLabel || name[i - 1] == '-') {
                return false;
            }
            firstInLabel = true;
            continue;
        }
        if (firstInLabel && c == '-') {
            return false;
        }
        if (!std::isalnum(c) && c != '-') {
            return false;
        }
        firstInLabel = false;
    }
    return name.back() != '-';
}

std::optional<std::string> validOrigin(std::string_view input, Environment environment) {
    // Accept origins only; paths, URL credentials, query strings and fragments
    // would make launch URLs surprising and potentially unsafe.
    constexpr std::string_view secure = "https://";
    constexpr std::string_view local = "http://";
    bool https = false;
    std::string_view authority;
    if (input.starts_with(secure)) {
        https = true;
        authority = input.substr(secure.size());
    } else if (environment == Environment::Development && input.starts_with(local)) {
        authority = input.substr(local.size());
    } else {
        return std::nullopt;
    }
    if (authority.ends_with('/')) {
        authority.remove_suffix(1);
    }
    if (authority.empty() || authority.find_first_of("/@?#\\ \t\r\n") != std::string_view::npos) {
        return std::nullopt;
    }
    const auto colon = authority.find(':');
    const auto host = authority.substr(0, colon);
    if (!validDnsName(host)) {
        return std::nullopt;
    }
    if (colon != std::string_view::npos) {
        const auto portText = authority.substr(colon + 1);
        if (portText.size() > 5 || !digitsOnly(portText)) {
            return std::nullopt;
        }
        const auto port = std::stoul(std::string(portText));
        if (port == 0 || port > 65535) {
            return std::nullopt;
        }
    }
    if (https && environment == Environment::Production &&
        (host == "localhost" || host == "127.0.0.1" || host == "0.0.0.0")) {
        return std::nullopt;
    }
    if (!https && host != "localhost" && host != "127.0.0.1") {
        return std::nullopt;
    }
    return std::string(https ? secure : local) + std::string(authority);
}

std::string_view envValue(const char* name) {
    if (const auto* value = std::getenv(name)) {
        return value;
    }
    return {};
}

} // namespace

DemoCatalogConfig DemoCatalogConfig::fromSettings(std::string_view url,
                                                   std::string_view enabled,
                                                   Environment environment
) {
    DemoCatalogConfig config;
    if (enabled != "1") {
        return config;
    }
    config.miniStoreUrl = validOrigin(url, environment);
    return config;
}

DemoCatalogConfig DemoCatalogConfig::fromEnvironment(Environment environment) {
    return fromSettings(envValue("DROGULAR_WEBSITE_MINI_STORE_URL"),
                        envValue("DROGULAR_WEBSITE_MINI_STORE_READY"),
                        environment);
}

} // namespace website
