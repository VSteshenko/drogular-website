#include "features/home/home_page.hpp"
#include "ui/website_page_support.hpp"

#include <drogular/render_context.hpp>

#include <gtest/gtest.h>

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
    EXPECT_NE(title->find("Drogular"), std::string::npos);
    ASSERT_TRUE(description.has_value());
    EXPECT_NE(description->find("C++"), std::string::npos);
}

TEST(WebsitePageTests, SharedMetadataCanBeUsedByOtherPages) {
    drogular::RenderContext context;
    website::WebsitePageSupport::apply(context, "Documentation", "Developer guides");

    EXPECT_EQ(context.require<std::string>("pageTitle"), "Documentation");
    EXPECT_EQ(context.require<std::string>("pageDescription"), "Developer guides");
}

} // namespace
