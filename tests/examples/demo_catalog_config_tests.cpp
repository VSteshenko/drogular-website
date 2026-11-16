#include "features/examples/demo_catalog_config.hpp"

#include <gtest/gtest.h>

namespace {

using website::DemoCatalogConfig;
using website::Environment;

TEST(DemoCatalogConfigTests, DisabledByDefault) {
    EXPECT_FALSE(DemoCatalogConfig::fromSettings("", "", Environment::Production).miniStoreUrl);
    EXPECT_FALSE(DemoCatalogConfig::fromSettings("https://demo.example.org", "0", Environment::Production).miniStoreUrl);
    EXPECT_FALSE(DemoCatalogConfig::fromSettings("https://demo.example.org", "true", Environment::Production).miniStoreUrl);
}

TEST(DemoCatalogConfigTests, AcceptsExplicitApprovedHttpsOrigin) {
    const auto config = DemoCatalogConfig::fromSettings("https://store.example.org/", "1", Environment::Production);
    ASSERT_TRUE(config.miniStoreUrl.has_value());
    EXPECT_EQ(*config.miniStoreUrl, "https://store.example.org");
}

TEST(DemoCatalogConfigTests, RejectsUnsafeOrMalformedUrls) {
    for (auto url : {
        "javascript:alert(1)", "//example.org", "http://store.example.org",
        "https://user@store.example.org", "https://store.example.org/path",
        "https://store.example.org/?token=1", "https://store.example.org#fragment",
        "https://-store.example.org", "https://store.example.org:0",
        "https://store.example.org:65536", "https://store.example.org:123456", "https://localhost:8443",
        "https://store.example.org\r\nInjected: x", "https://store.example.org\\attack"
    }) {
        EXPECT_FALSE(DemoCatalogConfig::fromSettings(url, "1", Environment::Production).miniStoreUrl) << url;
    }
}

TEST(DemoCatalogConfigTests, LocalDevelopmentAllowsOnlyLoopbackHttp) {
    auto local = DemoCatalogConfig::fromSettings("http://127.0.0.1:8083", "1", Environment::Development);
    ASSERT_TRUE(local.miniStoreUrl);
    EXPECT_EQ(*local.miniStoreUrl, "http://127.0.0.1:8083");
    EXPECT_FALSE(DemoCatalogConfig::fromSettings("http://192.168.1.2:8083", "1", Environment::Development).miniStoreUrl);
    EXPECT_FALSE(DemoCatalogConfig::fromSettings("http://localhost:8083", "1", Environment::Production).miniStoreUrl);
}

} // namespace
