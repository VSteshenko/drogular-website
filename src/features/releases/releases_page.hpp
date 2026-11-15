#pragma once

#include "ui/website_page_support.hpp"

#include <drogular/page.hpp>
#include <string>

template <bool German>
class ReleasesPageFor final : public drogular::TemplatePage {
public:
    void onInit(drogular::RenderContext& context) override {
        website::WebsitePageSupport::applyLocalized(
            context, German ? "de" : "en", website::SitePage::Releases);
    }

    std::string templatePath() const override {
        return "pages/releases.html";
    }

    std::string layoutPath() const override {
        return "layouts/main.html";
    }
};

using ReleasesPage = ReleasesPageFor<false>;
using GermanReleasesPage = ReleasesPageFor<true>;
