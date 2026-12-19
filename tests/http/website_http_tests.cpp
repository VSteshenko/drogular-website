#include "support/website_test_support.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <optional>
#include <string_view>
#include <thread>

namespace {

void verifyHttp(std::string_view mode) {
    const auto port = website::test::availableLoopbackPort();
    website::test::ServerProcess server(port, mode);

    std::optional<website::test::HttpResponse> homepage;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < deadline) {
        ASSERT_TRUE(server.running());
        homepage = website::test::httpGet(port, "/");
        if (homepage.has_value()) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    ASSERT_TRUE(homepage.has_value()) << "HTTP server did not respond: " << mode;
    ASSERT_EQ(homepage->status, 200);
    // Drogular 0.27.1 builtin health routes are opt-in. The reverse proxy
    // must hide them from public clients, while localhost probes can use them.
    for (std::string_view healthPath : {"/health/live", "/health/ready"}) {
        const auto health = website::test::httpGet(port, healthPath);
        ASSERT_TRUE(health.has_value()) << healthPath;
        EXPECT_EQ(health->status, 200) << healthPath;
    }
    // Validate the actual SSR layout, nested Home component, and navigation.
    EXPECT_NE(homepage->body.find("<!doctype html>"), std::string::npos);
    EXPECT_NE(homepage->body.find("<title>Drogular"), std::string::npos);
    EXPECT_NE(homepage->body.find("id=\"main-content\""), std::string::npos);
    EXPECT_NE(homepage->body.find("Build the web."), std::string::npos);
    EXPECT_NE(homepage->body.find("Server-first templates"), std::string::npos);
    EXPECT_NE(homepage->body.find("aria-label=\"Primary navigation\""),
              std::string::npos);
    EXPECT_NE(homepage->body.find("aria-label=\"Mobile navigation\""),
              std::string::npos);
    EXPECT_NE(homepage->body.find("/assets/site-0.1.css"), std::string::npos);
    EXPECT_NE(homepage->body.find("/assets/theme-0.1.js"), std::string::npos);
    EXPECT_NE(homepage->body.find("/assets/icon-64.png"), std::string::npos);
    EXPECT_NE(homepage->body.find("/assets/favicon.ico"), std::string::npos);
    EXPECT_NE(homepage->body.find("/assets/icon-192.png"), std::string::npos);
    EXPECT_NE(homepage->body.find("<footer"), std::string::npos);
    EXPECT_EQ(homepage->body.find("@include"), std::string::npos);
    EXPECT_EQ(homepage->body.find("@content"), std::string::npos);

    // Bilingual routes render on the server with language-specific metadata.
    EXPECT_NE(homepage->body.find("<html lang=\"en\">"), std::string::npos);
    EXPECT_NE(homepage->body.find("href=\"/de\""), std::string::npos);
    EXPECT_NE(homepage->body.find("href=\"/about\""), std::string::npos);
    EXPECT_NE(homepage->body.find("href=\"/examples\""), std::string::npos);
    EXPECT_NE(homepage->body.find("href=\"/releases\""), std::string::npos);
    const auto germanHome = website::test::httpGet(port, "/de");
    ASSERT_TRUE(germanHome.has_value());
    EXPECT_EQ(germanHome->status, 200);
    EXPECT_NE(germanHome->body.find("<html lang=\"de\">"), std::string::npos);
    EXPECT_NE(germanHome->body.find("Bleib bei C++"), std::string::npos);
    EXPECT_NE(germanHome->body.find("Serverseitige Templates"), std::string::npos);
    EXPECT_NE(germanHome->body.find("href=\"/de/about\""), std::string::npos);
    EXPECT_NE(germanHome->body.find("href=\"/de/examples\""), std::string::npos);
    EXPECT_NE(germanHome->body.find("href=\"/de/releases\""), std::string::npos);

    for (std::string_view path : {"/about", "/de/about", "/releases", "/de/releases"}) {
        const auto page = website::test::httpGet(port, path);
        ASSERT_TRUE(page.has_value()) << path;
        EXPECT_EQ(page->status, 200) << path;
        EXPECT_NE(page->body.find("<title>"), std::string::npos);
        EXPECT_NE(page->body.find("<footer"), std::string::npos);
        EXPECT_EQ(page->body.find("@content"), std::string::npos);
    }
    // Gallery is real SSR; a public live-launch link is absent until explicitly
    // approved in the deployment configuration.
    for (std::string_view path : {"/examples", "/de/examples"}) {
        const auto gallery = website::test::httpGet(port, path);
        ASSERT_TRUE(gallery.has_value()) << path;
        ASSERT_EQ(gallery->status, 200) << path;
        EXPECT_NE(gallery->body.find("Mini Store"), std::string::npos);
        EXPECT_NE(gallery->body.find("PortalDemo"), std::string::npos);
        EXPECT_NE(gallery->body.find("JobsDemo"), std::string::npos);
        EXPECT_NE(gallery->body.find("examples/mini_store"), std::string::npos);
        EXPECT_EQ(gallery->body.find("href=\"http://"), std::string::npos);
        EXPECT_EQ(gallery->body.find("@if"), std::string::npos);
    }
    const auto germanGallery = website::test::httpGet(port, "/de/examples");
    ASSERT_TRUE(germanGallery.has_value());
    EXPECT_NE(germanGallery->body.find("<html lang=\"de\">"), std::string::npos);
    EXPECT_NE(germanGallery->body.find("Live-Demo folgt"), std::string::npos);
    const auto germanAbout = website::test::httpGet(port, "/de/about");
    ASSERT_TRUE(germanAbout.has_value());
    EXPECT_NE(germanAbout->body.find("Unsere Grundsätze"), std::string::npos);
    const auto releases = website::test::httpGet(port, "/releases");
    ASSERT_TRUE(releases.has_value());
    EXPECT_NE(releases->body.find("v0.27.1"), std::string::npos);
    EXPECT_NE(releases->body.find("v0.26.1"), std::string::npos); // History remains visible.

    // Both design assets must be served by the real static file route.
    const auto stylesheet = website::test::httpGet(port, "/assets/site-0.1.css");
    ASSERT_TRUE(stylesheet.has_value());
    ASSERT_EQ(stylesheet->status, 200);
    EXPECT_NE(stylesheet->body.find("--accent:"), std::string::npos);
    EXPECT_NE(stylesheet->body.find("prefers-reduced-motion"), std::string::npos);

    const auto themeScript = website::test::httpGet(port, "/assets/theme-0.1.js");
    ASSERT_TRUE(themeScript.has_value());
    ASSERT_EQ(themeScript->status, 200);
    EXPECT_NE(themeScript->body.find("data-theme-toggle"), std::string::npos);
    EXPECT_NE(themeScript->body.find("localStorage"), std::string::npos);

    // Branding resources must resolve through the same static-files route.
    for (std::string_view asset : {"/assets/icon-64.png", "/assets/icon-192.png", "/assets/favicon.ico"}) {
        const auto response = website::test::httpGet(port, asset);
        ASSERT_TRUE(response.has_value()) << asset;
        EXPECT_EQ(response->status, 200) << asset;
        EXPECT_FALSE(response->body.empty()) << asset;
    }

    // Documentation comes from the pinned Drogular Git tag and is rendered
    // via the same shared site layout (including EN/DE and theme metadata).
    const auto docs = website::test::httpGet(port, "/docs/v0.27.1");
    ASSERT_TRUE(docs.has_value());
    EXPECT_EQ(docs->status, 200);
    EXPECT_NE(docs->body.find("docs-article"), std::string::npos);
    EXPECT_NE(docs->body.find("Drogular"), std::string::npos);

    const auto healthGuide = website::test::httpGet(port,
        "/docs/v0.27.1/architecture/health-readiness");
    ASSERT_TRUE(healthGuide.has_value());
    EXPECT_EQ(healthGuide->status, 200);
    EXPECT_NE(healthGuide->body.find("Health and Readiness"), std::string::npos);

    const auto guide = website::test::httpGet(port,
        "/docs/v0.27.1/getting-started/components");
    ASSERT_TRUE(guide.has_value());
    EXPECT_EQ(guide->status, 200);
    EXPECT_NE(guide->body.find("language-cpp"), std::string::npos);
    EXPECT_NE(guide->body.find("/docs/v0.27.1"), std::string::npos);

    const auto germanDocs = website::test::httpGet(port,
        "/de/docs/v0.27.1/getting-started/components");
    ASSERT_TRUE(germanDocs.has_value());
    EXPECT_EQ(germanDocs->status, 200);
    EXPECT_NE(germanDocs->body.find("lang=\"de\""), std::string::npos);
    EXPECT_NE(germanDocs->body.find("/de/docs/v0.27.1"), std::string::npos);

    const auto search = website::test::httpGet(port,
        "/docs/v0.27.1/search?q=components");
    ASSERT_TRUE(search.has_value());
    EXPECT_EQ(search->status, 200);
    EXPECT_NE(search->body.find("docs-result"), std::string::npos);
    EXPECT_NE(search->body.find("Components"), std::string::npos);

    const auto notFoundDoc = website::test::httpGet(port,
        "/docs/v0.27.1/getting-started/does-not-exist");
    ASSERT_TRUE(notFoundDoc.has_value());
    EXPECT_EQ(notFoundDoc->status, 404);

    const auto unsupportedVersion = website::test::httpGet(port,
        "/docs/v0.0.0/getting-started/components");
    ASSERT_TRUE(unsupportedVersion.has_value());
    EXPECT_EQ(unsupportedVersion->status, 404);

    const auto docsCss = website::test::httpGet(port, "/assets/docs-0.1.css");
    ASSERT_TRUE(docsCss.has_value());
    EXPECT_EQ(docsCss->status, 200);
    EXPECT_NE(docsCss->body.find(".docs-article"), std::string::npos);
    const auto docsJs = website::test::httpGet(port, "/assets/docs-0.1.js");
    ASSERT_TRUE(docsJs.has_value());
    EXPECT_EQ(docsJs->status, 200);
    EXPECT_NE(docsJs->body.find("textContent"), std::string::npos);

    const auto missing = website::test::httpGet(port, "/missing-website-page");
    ASSERT_TRUE(missing.has_value());
    EXPECT_EQ(missing->status, 404);
}

TEST(WebsiteHttpTests, DevelopmentServesHomepageAndMissingRoute) {
    verifyHttp("development");
}

TEST(WebsiteHttpTests, ProductionServesHomepageAndMissingRoute) {
    verifyHttp("production");
}

TEST(WebsiteCliTests, HelpPrintsUsage) {
    const auto result = website::test::runCli({"--help"});
    EXPECT_EQ(result.exitCode, 0) << result.output;
    EXPECT_NE(result.output.find("Usage: drogular_website"), std::string::npos);
}

TEST(WebsiteCliTests, VersionPrintsProjectVersion) {
    const auto result = website::test::runCli({"--version"});
    EXPECT_EQ(result.exitCode, 0) << result.output;
    EXPECT_NE(result.output.find("Drogular Website " WEBSITE_TEST_VERSION),
              std::string::npos);
}

TEST(WebsiteCliTests, InvalidPortExitsWithError) {
    const auto result = website::test::runCli({"--port", "0"});
    EXPECT_NE(result.exitCode, 0);
    EXPECT_NE(result.output.find("Invalid port"), std::string::npos);
}

} // namespace
