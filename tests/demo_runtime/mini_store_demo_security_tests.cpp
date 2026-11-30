#include "demo_runtime/mini_store_demo_security.hpp"
#include <gtest/gtest.h>

using website::demo_runtime::sameOriginPost;
using website::demo_runtime::validPublicOrigin;

TEST(MiniStoreDemoSecurityTests, StrictlyChecksOriginOnEveryWrite) {
    EXPECT_TRUE(sameOriginPost("https://store.demo.example.org", "https://store.demo.example.org"));
    EXPECT_FALSE(sameOriginPost("", "https://store.demo.example.org"));
    EXPECT_FALSE(sameOriginPost("null", "https://store.demo.example.org"));
    EXPECT_FALSE(sameOriginPost("https://evil.example.org", "https://store.demo.example.org"));
    EXPECT_FALSE(sameOriginPost("https://store.demo.example.org.evil.test", "https://store.demo.example.org"));
    EXPECT_FALSE(sameOriginPost("http://store.demo.example.org", "https://store.demo.example.org"));
}

TEST(MiniStoreDemoSecurityTests, EnforcesHttpsInProduction) {
    EXPECT_TRUE(validPublicOrigin("https://store.demo.example.org", true));
    EXPECT_FALSE(validPublicOrigin("http://store.demo.example.org", true));
    EXPECT_FALSE(validPublicOrigin("https://store.demo.example.org/path", true));
    EXPECT_FALSE(validPublicOrigin("https://store.demo.example.org@evil.test", true));
    EXPECT_FALSE(validPublicOrigin("https://", true));
    EXPECT_TRUE(validPublicOrigin("http://127.0.0.1:8083", false));
    EXPECT_FALSE(validPublicOrigin("http://remote.example.org:8083", false));
}
