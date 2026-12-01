#include "features/home/home_page.hpp"
#include "features/about/about_page.hpp"
#include "features/releases/releases_page.hpp"
#include "features/examples/examples_page.hpp"
#include "ui/website_page_support.hpp"

#include <drogular/render_context.hpp>
#include <drogular/file_translation_provider.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <string>

namespace {

TEST(WebsitePageTests, HomepageUsesSharedLayout) {
    HomePage page;

    EXPECT_EQ(page.templatePath(), "pages/home.html");
    EXPECT_EQ(page.layoutPath(), "layouts/main.html");
}

TEST(WebsitePageTests, PageMetadataIsAddedToRenderContext) {
    drogular::RenderContext context;
    HomePage page;
    page.onInit(context);
    const auto title = context.get<std::string>("pageTitle");
    const auto description = context.get<std::string>("pageDescription");

    ASSERT_TRUE(title.has_value());
    // No DI provider is attached to this standalone context: keys are the fallback.
    EXPECT_EQ(*title, "home.meta.title");
    ASSERT_TRUE(description.has_value());
    EXPECT_EQ(*description, "home.meta.description");
    EXPECT_EQ(context.require<std::string>("locale"), "en");
    EXPECT_EQ(context.require<std::string>("deUrl"), "/de");
}

TEST(WebsitePageTests, LocalizedPagesShareOneLayout) {
    GermanHomePage home;
    AboutPage about;
    GermanAboutPage aboutDe;
    ReleasesPage releases;
    GermanReleasesPage releasesDe;
    EXPECT_EQ(home.templatePath(), "pages/home.html");
    EXPECT_EQ(home.layoutPath(), "layouts/main.html");
    EXPECT_EQ(about.templatePath(), aboutDe.templatePath());
    EXPECT_EQ(releases.templatePath(), releasesDe.templatePath());

    ExamplesPage examples;
    GermanExamplesPage examplesDe;
    EXPECT_EQ(examples.templatePath(), "pages/examples.html");
    EXPECT_EQ(examples.templatePath(), examplesDe.templatePath());
    EXPECT_EQ(examples.layoutPath(), "layouts/main.html");

    drogular::RenderContext context;
    aboutDe.onInit(context);
    EXPECT_EQ(context.require<std::string>("locale"), "de");
    EXPECT_EQ(context.require<std::string>("enUrl"), "/about");
    EXPECT_EQ(context.require<std::string>("deUrl"), "/de/about");
}

TEST(WebsitePageTests, LocalizationCatalogsAreCompleteAndDifferent) {
    drogular::FileTranslationProvider translations(
        std::filesystem::path(WEBSITE_TEST_SOURCE_ROOT) / "resources/localization", "en");
    auto en = translations.keys("en");
    auto de = translations.keys("de");
    std::sort(en.begin(), en.end());
    std::sort(de.begin(), de.end());
    EXPECT_EQ(en, de);
    EXPECT_EQ(translations.translate("en", "nav.about"), "About");
    EXPECT_EQ(translations.translate("de", "nav.about"), "Über Drogular");
    EXPECT_EQ(translations.translate("de", "home.hero.highlight"), "Bleib bei C++.");
}

TEST(WebsitePageTests, ReleasesIncludes027Translations) {
    drogular::RenderContext context;
    ReleasesPage page;
    page.onInit(context);
    EXPECT_EQ(context.require<std::string>("tr_releases_v027"), "releases.v027");
}

TEST(WebsitePageTests, ExamplesSupportProvidesLocalizedUrls) {
    drogular::RenderContext context;
    GermanExamplesPage page;
    page.onInit(context);
    EXPECT_EQ(context.require<std::string>("locale"), "de");
    EXPECT_EQ(context.require<std::string>("enUrl"), "/examples");
    EXPECT_EQ(context.require<std::string>("deUrl"), "/de/examples");
    EXPECT_TRUE(context.require<bool>("isExamples"));
    EXPECT_FALSE(context.require<bool>("miniStoreLive"));
}

TEST(WebsitePageTests, DocumentationSupportProvidesLocalizedUrls) {
    drogular::RenderContext context;
    website::WebsitePageSupport::applyLocalized(context, "de", website::SitePage::Documentation);

    EXPECT_EQ(context.require<std::string>("docsUrl"), "/de/docs/v0.27.1");
    EXPECT_EQ(context.require<std::string>("enUrl"), "/docs/v0.27.1");
    EXPECT_TRUE(context.require<bool>("isDocumentation"));
}

TEST(WebsitePageTests, SharedMetadataCanBeUsedByOtherPages) {
    drogular::RenderContext context;
    website::WebsitePageSupport::apply(context, "Documentation", "Developer guides");

    EXPECT_EQ(context.require<std::string>("pageTitle"), "Documentation");
    EXPECT_EQ(context.require<std::string>("pageDescription"), "Developer guides");
}

} // namespace
