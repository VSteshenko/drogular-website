#pragma once

#include "features/examples/demo_catalog_config.hpp"
#include "ui/website_page_support.hpp"

#include <drogular/page.hpp>
#include <string>

template <bool German>
class ExamplesPageFor final : public drogular::TemplatePage {
public:
    void onInit(drogular::RenderContext& context) override {
        website::WebsitePageSupport::applyLocalized(
            context, German ? "de" : "en", website::SitePage::Examples);
        const auto config = context.service<website::DemoCatalogConfig>();
        const bool live = config && config->miniStoreUrl.has_value();
        context.set("miniStoreLive", live);
        context.set("miniStoreUrl", live ? *config->miniStoreUrl : std::string{});
    }

    std::string templatePath() const override {
        return "pages/examples.html";
    }

    std::string layoutPath() const override {
        return "layouts/main.html";
    }
};

using ExamplesPage = ExamplesPageFor<false>;
using GermanExamplesPage = ExamplesPageFor<true>;
