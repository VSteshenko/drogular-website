#pragma once

#include <drogular/page.hpp>

#include <string>

namespace website {

class DocumentationArticlePage final : public drogular::TemplatePage {
public:
    std::string templatePath() const override {
        return "pages/documentation_article.html";
    }

    std::string layoutPath() const override {
        return "layouts/main.html";
    }
};

class DocumentationSearchPage final : public drogular::TemplatePage {
public:
    std::string templatePath() const override {
        return "pages/documentation_search.html";
    }

    std::string layoutPath() const override {
        return "layouts/main.html";
    }
};

}
