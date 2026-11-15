#pragma once

#include "ui/website_page_support.hpp"

#include <drogular/page.hpp>

#include <string>

// The homepage uses the same shared layout and metadata contract as future pages.
class HomePage final : public drogular::TemplatePage {
public:
    void onInit(drogular::RenderContext& context) override {
        website::WebsitePageSupport::apply(
            context,
            "Drogular — Modern server-first C++ web development",
            "Build server-rendered, interactive web applications with Drogular, "
            "the C++ framework built on Drogon. Explore components and real examples."
        );
    }

    std::string templatePath() const override {
        return "pages/home.html";
    }

    std::string layoutPath() const override {
        return "layouts/main.html";
    }
};
