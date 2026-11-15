#include "features/documentation/documentation_routes.hpp"
#include "features/documentation/documentation_config.hpp"
#include "features/documentation/documentation_pages.hpp"
#include "features/documentation/documentation_repository.hpp"
#include "ui/website_page_support.hpp"

#include <drogular/action_handler.hpp>
#include <drogular/action_renderer.hpp>
#include <drogular/app.hpp>

#include <json/json.h>

#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>

namespace website {
namespace {

std::filesystem::path docsRoot() {
    if (const char* overrideRoot = std::getenv("DROGULAR_WEBSITE_DOCS_ROOT");
        overrideRoot != nullptr && *overrideRoot != '\0'
    ) {
        return overrideRoot;
    }
    return WEBSITE_DEFAULT_DOCS_ROOT;
}

std::string canonicalPath(const DocumentationRepository& repo,
                          std::string_view version, std::string_view slug,
                          bool german
) {
    return repo.route(version, slug, german);
}

std::string encodedQuery(std::string_view query) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string encoded;
    for (unsigned char c : query) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'
        ) {
            encoded += static_cast<char>(c);
        } else {
            encoded += '%';
            encoded += hex[c >> 4];
            encoded += hex[c & 15];
        }
    }
    return encoded;
}

std::string pathSlug(const std::string& requestPath,
                     std::string_view version,
                     bool german
) {
    const auto prefix = (german ? "/de/docs/" : "/docs/") + std::string(version);
    if (requestPath == prefix) {
        return {};
    }
    if (requestPath.size() > prefix.size() &&
        requestPath.compare(0, prefix.size(), prefix) == 0 &&
        requestPath[prefix.size()] == '/'
    ) {
        return requestPath.substr(prefix.size() + 1);
    }

    return {}; // Non-matching version is rejected separately.
}

Json::Value sidebar(const DocumentationRepository& repo,
                    std::string_view version,
                    std::string_view slug, bool german
) {
    Json::Value sections(Json::arrayValue);
    const auto list = repo.articles(version);
    const auto addSection = [&](const std::string& key, const std::string& label) {
        Json::Value links(Json::arrayValue);
        for (auto* doc : list) {
            if (doc->slug.empty() || doc->section != key) {
                continue;
            }
            Json::Value link;
            link["title"] = doc->title;
            link["url"] = canonicalPath(repo, version, doc->slug, german);
            link["active"] = doc->slug == slug;
            links.append(link);
        }
        if (links.empty()) {
            return;
        }
        Json::Value section;
        section["title"] = label;
        section["links"] = links;
        sections.append(section);
    };
    addSection("getting-started", "Getting Started");
    addSection("cookbook", "Cookbook");
    addSection("architecture", "Architecture");
    addSection("reference", "API Reference");
    addSection("demos", "Demos");

    return sections;
}

void configureContext(drogular::RenderContext& context,
                      const DocumentationRepository& repo,
                      bool german, std::string_view version,
                      std::string_view slug,
                      std::string_view sourcePath = {}
) {
    WebsitePageSupport::applyLocalized(context, german ? "de" : "en", SitePage::Documentation);
    context.set("enUrl", canonicalPath(repo, version, slug, false));
    context.set("deUrl", canonicalPath(repo, version, slug, true));
    context.set("docsUrl", canonicalPath(repo, repo.currentVersion(), "", german));
    context.set("docsSearchUrl", (german ? "/de/docs/" : "/docs/") +
                                  std::string(version) + "/search");
    context.set("docVersion", std::string(version));
    context.set("docLanguageNotice", german);
    context.set("docSourceUrl", "https://github.com/VSteshenko/drogular/blob/" +
        std::string(version) + "/docs/" +
        std::string(sourcePath.empty() ? "README.md" : sourcePath));
    context.setJson("docSections", sidebar(repo, version, slug, german));

    Json::Value choices(Json::arrayValue);
    for (const auto& available : repo.versions()) {
        Json::Value choice;
        choice["label"] = available;
        choice["url"] = canonicalPath(repo, available, "", german);
        choice["current"] = available == version;
        choices.append(choice);
    }
    context.setJson("docVersions", choices);
}

class DocumentationSearchAction final : public drogular::ActionHandler {
public:
    drogular::ActionResult handle(drogular::ActionContext& context) override {
        const auto repo = context.requireService<DocumentationRepository>();
        const auto path = context.request()->path();
        const bool german = path.starts_with("/de/");
        const auto prefix = german ? std::string("/de/docs/") : std::string("/docs/");
        const auto version = path.substr(prefix.size(), path.size() - prefix.size() - 7); // "/search"
        const auto valid = repo->hasVersion(version);
        const auto query = context.request()->getParameter("q").substr(0, 120);
        const auto found = valid ? repo->search(version, query) : std::vector<const DocumentationArticle*>{};
        return drogular::ActionRenderer::render<DocumentationSearchPage>(
            context, [=](drogular::RenderContext& view) {
                configureContext(view, *repo, german, version, "");
                const auto suffix = std::string("/docs/") + version +
                    "/search" + (query.empty() ? "" : "?q=" + encodedQuery(query));
                view.set("enUrl", suffix);
                view.set("deUrl", "/de" + suffix);
                view.set("docQuery", query);
                view.set("docHasQuery", !query.empty());
                view.set("docResultCount", std::to_string(found.size()));

                Json::Value results(Json::arrayValue);
                for (const auto* article : found) {
                    Json::Value row;
                    row["title"] = article->title;
                    row["excerpt"] = article->excerpt;
                    row["url"] = canonicalPath(*repo, version, article->slug, german);
                    results.append(row);
                }
                view.setJson("docResults", results);
                view.set("docHasResults", !found.empty());
                WebsitePageSupport::apply(view,
                    german ? "Dokumentation durchsuchen" : "Search documentation",
                    "Search the versioned Drogular documentation");
            }, valid ? drogon::k200OK : drogon::k404NotFound);
    }
};

class DocumentationArticleAction final : public drogular::ActionHandler {
public:
    drogular::ActionResult handle(drogular::ActionContext& context) override {
        const auto repo = context.requireService<DocumentationRepository>();
        const auto path = context.request()->path();
        const bool german = path.starts_with("/de/");
        if (path == "/docs" || path == "/de/docs") {
            return drogular::ActionResult::redirect(
                canonicalPath(*repo, repo->currentVersion(), "", german));
        }
        const auto prefix = german ? std::string("/de/docs/") : std::string("/docs/");
        if (!path.starts_with(prefix)) return drogular::ActionResult::html("", drogon::k404NotFound);
        const auto remainder = path.substr(prefix.size());
        const auto slash = remainder.find('/');
        const auto version = remainder.substr(0, slash);
        const auto slug = pathSlug(path, version, german);
        if (slug == "search") {
            DocumentationSearchAction action;
            return action.handle(context);
        }
        const auto validVersion = repo->hasVersion(version);
        const auto* article = validVersion ? repo->find(version, slug) : nullptr;
        return drogular::ActionRenderer::render<DocumentationArticlePage>(
            context, [=](drogular::RenderContext& view) {
                configureContext(view, *repo, german, version, slug,
                    article != nullptr ? article->sourcePath : std::string_view{});
                if (article != nullptr) {
                    view.set("docTitle", article->title);
                    view.set("docHtml", german ? article->htmlDe : article->html);
                    view.set("docFound", true);
                    WebsitePageSupport::apply(view,
                        article->title + " — Drogular " + version,
                        article->excerpt.empty() ? article->title : article->excerpt);
                } else {
                    view.set("docTitle", german ? "Seite nicht gefunden" : "Page not found");
                    view.set("docHtml", std::string{});
                    view.set("docFound", false);
                    WebsitePageSupport::apply(view,
                        german ? "Dokumentation nicht gefunden" : "Documentation not found",
                        "The requested documentation page does not exist");
                }
            }, article == nullptr ? drogon::k404NotFound : drogon::k200OK);
    }
};

} // namespace

void registerDocumentationRoutes(drogular::App& app) {
    const auto root = docsRoot();
    if (!std::filesystem::is_regular_file(root / WEBSITE_FRAMEWORK_DOCS_VERSION / "README.md")) {
        throw std::runtime_error("Missing pinned documentation snapshot: " +
            (root / WEBSITE_FRAMEWORK_DOCS_VERSION).string());
    }
    app.services().addFactory<DocumentationRepository>(
        drogular::ServiceLifetime::Singleton,
        [root] {
            return std::make_shared<DocumentationRepository>(root, WEBSITE_FRAMEWORK_DOCS_VERSION);
        });
    for (const auto& locale : {std::string(""), std::string("/de")}) {
        app.get<DocumentationArticleAction>(locale + "/docs");
        app.get<DocumentationArticleAction>(locale + "/docs/{version}");
        app.get<DocumentationArticleAction>(locale + "/docs/{version}/{one}");
        app.get<DocumentationArticleAction>(locale + "/docs/{version}/{one}/{two}");
        app.get<DocumentationArticleAction>(locale + "/docs/{version}/{one}/{two}/{three}");
        app.get<DocumentationArticleAction>(locale + "/docs/{version}/{one}/{two}/{three}/{four}");
    }
}

} // namespace website
