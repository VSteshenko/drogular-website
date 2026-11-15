#pragma once

#include "ui/website_page_support.hpp"

#include <drogular/page.hpp>
#include <string>

template <bool German>
class HomePageFor final : public drogular::TemplatePage {
public:
    void onInit(drogular::RenderContext& context) override {
        website::WebsitePageSupport::applyLocalized(
            context, German ? "de" : "en", website::SitePage::Home);
    }

    std::string templatePath() const override {
        return "pages/home.html";
    }

    std::string layoutPath() const override {
        return "layouts/main.html";
    }
};

using HomePage = HomePageFor<false>;
using GermanHomePage = HomePageFor<true>;
