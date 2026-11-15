#pragma once

#include "ui/website_page_support.hpp"

#include <drogular/page.hpp>
#include <string>

template <bool German>
class AboutPageFor final : public drogular::TemplatePage {
public:
    void onInit(drogular::RenderContext& context) override {
        website::WebsitePageSupport::applyLocalized(
            context, German ? "de" : "en", website::SitePage::About);
    }

    std::string templatePath() const override {
        return "pages/about.html";
    }

    std::string layoutPath() const override {
        return "layouts/main.html";
    }
};

using AboutPage = AboutPageFor<false>;
using GermanAboutPage = AboutPageFor<true>;
