#include "features/documentation/documentation_repository.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <chrono>
#include <string>

namespace {
website::DocumentationRepository makeRepository() {
    return website::DocumentationRepository(WEBSITE_TEST_DOCS_ROOT, "v0.27.1");
}

TEST(DocumentationRepositoryTests, LoadsPinnedDocsFromFrameworkSnapshot) {
    const auto repo = makeRepository();
    EXPECT_TRUE(repo.hasVersion("v0.27.1"));
    EXPECT_FALSE(repo.hasVersion("v0.0.0"));

    const auto* root = repo.find("v0.27.1", "");
    ASSERT_NE(root, nullptr);
    EXPECT_FALSE(root->title.empty());
    EXPECT_NE(root->html.find("<h"), std::string::npos);
    EXPECT_GT(repo.articles("v0.27.1").size(), 40U);
    // This article was introduced in 0.27. It guards against a stale 0.26
    // FetchContent checkout silently supplying an older documentation tree.
    const auto* health = repo.find("v0.27.1", "architecture/health-readiness");
    ASSERT_NE(health, nullptr);
    EXPECT_NE(health->html.find("Health and Readiness"), std::string::npos);
}

TEST(DocumentationRepositoryTests, RendersPinnedMarkdownWithAnchorsAndCode) {
    const auto repo = makeRepository();
    const auto* doc = repo.find("v0.27.1", "getting-started/components");
    ASSERT_NE(doc, nullptr);
    EXPECT_NE(doc->html.find("<pre>"), std::string::npos);
    EXPECT_NE(doc->html.find("id=\""), std::string::npos);
    EXPECT_NE(doc->html.find("<h1"), std::string::npos);
    EXPECT_FALSE(doc->htmlDe.empty());
}

TEST(DocumentationRepositoryTests, SearchIsScopedAndRanked) {
    const auto repo = makeRepository();
    const auto result = repo.search("v0.27.1", "components");
    ASSERT_FALSE(result.empty());
    EXPECT_FALSE(result.front()->title.empty());
    EXPECT_TRUE(repo.search("v0.0.0", "components").empty());
    EXPECT_TRUE(repo.search("v0.27.1", "").empty());
    EXPECT_LE(repo.search("v0.27.1", "the", 2).size(), 2U);
}

TEST(DocumentationRepositoryTests, RejectsUnsafeSlugs) {
    const auto repo = makeRepository();
    EXPECT_FALSE(website::DocumentationRepository::validSlug("../README"));
    EXPECT_FALSE(website::DocumentationRepository::validSlug("reference//x"));
    EXPECT_FALSE(website::DocumentationRepository::validSlug("/etc/passwd"));
    EXPECT_FALSE(website::DocumentationRepository::validSlug("foo%2fbar"));
    EXPECT_EQ(repo.find("v0.27.1", "../README"), nullptr);
    EXPECT_EQ(repo.find("v0.27.1", "nonexistent"), nullptr);
    EXPECT_EQ(website::DocumentationRepository::route("v0.27.1", "getting-started/installation", true),
        "/de/docs/v0.27.1/getting-started/installation");
}

TEST(DocumentationRepositoryTests, SanitizesMarkdownAndRewritesLocalizedLinks) {
    const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto root = std::filesystem::temp_directory_path() /
        ("drogular-website-doc-tests-" + std::to_string(id));
    const auto docs = root / "v0.27.1";
    std::filesystem::create_directories(docs / "getting-started");
    try {
        {
            std::ofstream out(docs / "README.md");
            out << "# Documentation\n";
        }
        {
            std::ofstream out(docs / "getting-started" / "first.md");
            out << "# First\n";
        }
        {
            std::ofstream out(docs / "getting-started" / "README.md");
            out << "# Getting Started\n\n"
                << "[Next](first.md)\n\n"
                << "[Danger](javascript:alert)\n\n"
                << "<script>alert(1)</script>\n\n"
                << "```markdown\n[Keep](first.md)\n```\n";
        }
        const website::DocumentationRepository repo(root, "v0.27.1");
        const auto* article = repo.find("v0.27.1", "getting-started");

        ASSERT_NE(article, nullptr);
        EXPECT_NE(article->html.find("/docs/v0.27.1/getting-started/first"),
                  std::string::npos);
        EXPECT_NE(article->htmlDe.find("/de/docs/v0.27.1/getting-started/first"),
                  std::string::npos);
        EXPECT_EQ(article->html.find("<script>"), std::string::npos);
        EXPECT_EQ(article->html.find("javascript:alert"), std::string::npos);
        EXPECT_NE(article->html.find("[Keep](first.md)"), std::string::npos);
    } catch (...) {
        std::filesystem::remove_all(root);
        throw;
    }
    std::filesystem::remove_all(root);
}

} // namespace
