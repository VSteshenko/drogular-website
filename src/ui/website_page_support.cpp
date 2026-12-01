#include "ui/website_page_support.hpp"
#include "features/documentation/documentation_config.hpp"

#include <drogular/translation_support.hpp>

#include <array>
#include <string>
#include <string_view>

namespace website {
namespace {

constexpr auto translationKeys = std::to_array<std::string_view>({
        "site.title",
        "site.description",
        "common.skip",
        "common.theme",
        "common.menu",
        "common.github",
        "nav.home",
        "nav.features",
        "nav.documentation",
        "nav.examples",
        "examples.meta.title",
        "examples.meta.description",
        "examples.eyebrow",
        "examples.title",
        "examples.highlight",
        "examples.intro",
        "examples.gallery.title",
        "examples.gallery.intro",
        "examples.status.live",
        "examples.status.planned",
        "examples.mini.description",
        "examples.mini.pending",
        "examples.portal.description",
        "examples.jobs.description",
        "examples.todo.description",
        "examples.monitor.description",
        "examples.auth.description",
        "examples.cap.catalog",
        "examples.cap.cart",
        "examples.cap.staff",
        "examples.launch",
        "examples.source",
        "examples.docs",
        "examples.browse",
        "examples.safety.eyebrow",
        "examples.safety.title",
        "examples.safety.description",
        "nav.playground",
        "nav.about",
        "nav.releases",
        "footer.tagline",
        "footer.docs",
        "footer.source",
        "footer.open",
        "footer.version",
        "home.meta.title",
        "home.meta.description",
        "home.hero.badge",
        "home.hero.title",
        "home.hero.highlight",
        "home.hero.description",
        "home.hero.start",
        "home.hero.source",
        "home.hero.note",
        "home.code.ready",
        "home.code.powered",
        "home.features.eyebrow",
        "home.features.title",
        "home.features.highlight",
        "home.features.description",
        "home.feature.templates.title",
        "home.feature.templates.description",
        "home.feature.interactive.title",
        "home.feature.interactive.description",
        "home.feature.drogon.title",
        "home.feature.drogon.description",
        "home.docs.eyebrow",
        "home.docs.title",
        "home.docs.highlight",
        "home.docs.description",
        "home.docs.link",
        "home.docs.panel",
        "home.docs.soon",
        "home.docs.topic1",
        "home.docs.topic2",
        "home.docs.topic3",
        "home.docs.topic4",
        "home.examples.eyebrow",
        "home.examples.title",
        "home.examples.description",
        "home.examples.portal",
        "home.examples.store",
        "home.examples.jobs",
        "home.examples.view",
        "home.examples.explore",
        "home.examples.gallery",
        "home.playground.eyebrow",
        "home.playground.title",
        "home.playground.description",
        "home.playground.soon",
        "about.meta.title",
        "about.meta.description",
        "about.eyebrow",
        "about.title",
        "about.highlight",
        "about.intro",
        "about.principles.title",
        "about.principles.one.title",
        "about.principles.one.text",
        "about.principles.two.title",
        "about.principles.two.text",
        "about.principles.three.title",
        "about.principles.three.text",
        "about.open.title",
        "about.open.text",
        "about.open.repo",
        "about.open.issues",
        "releases.meta.title",
        "releases.meta.description",
        "releases.eyebrow",
        "releases.title",
        "releases.intro",
        "releases.current",
        "releases.current.text",
        "releases.history",
        "releases.v027",
        "releases.v026",
        "releases.v025",
        "releases.v024",
        "releases.details",
        "releases.all",
        "common.primary_navigation",
        "common.mobile_navigation",
        "common.footer_navigation",
        "common.language_navigation",
        "common.toggle_navigation",
        "common.dark_mode",
        "common.light_mode",
        "common.switch_to_dark",
        "common.switch_to_light",
        "home.code.label",
        "home.docs.preview",
        "docs.meta.title",
        "docs.meta.description",
        "docs.search.label",
        "docs.search.placeholder",
        "docs.search.button",
        "docs.search.results",
        "docs.search.empty",
        "docs.search.hint",
        "docs.version",
        "docs.source",
        "docs.notice",
        "docs.notfound",
        "docs.back",
        "docs.overview"
});

std::string translate(drogular::RenderContext& context,
                      const std::string& locale,
                      std::string_view key
) {
    return drogular::TranslationSupport::translate(context, locale,
                                                   std::string(key));
}

} // namespace

void WebsitePageSupport::applyLocalized(drogular::RenderContext& context,
                                        const std::string& locale,
                                        SitePage page
) {
    const bool german = locale == "de";
    const char* pageName = page == SitePage::Home ? "home"
                         : page == SitePage::About ? "about"
                         : page == SitePage::Documentation ? "docs"
                         : page == SitePage::Examples ? "examples" : "releases";
    const auto localizedTitle = translate(context, locale,
                                          std::string(pageName) + ".meta.title");
    const auto localizedDescription = translate(context, locale,
                                                std::string(pageName) + ".meta.description");
    apply(context, localizedTitle, localizedDescription);

    context.set("locale", german ? std::string("de") : std::string("en"));
    context.set("isEnglish", !german);
    context.set("isGerman", german);
    context.set("isHome", page == SitePage::Home);
    context.set("isAbout", page == SitePage::About);
    context.set("isReleases", page == SitePage::Releases);
    context.set("isExamples", page == SitePage::Examples);
    context.set("isDocumentation", page == SitePage::Documentation);
    context.set("homeUrl", german ? std::string("/de") : std::string("/"));
    context.set("aboutUrl", german ? std::string("/de/about") : std::string("/about"));
    context.set("examplesUrl", german ? std::string("/de/examples") : std::string("/examples"));
    context.set("releasesUrl", german ? std::string("/de/releases") : std::string("/releases"));
    context.set("docsUrl", german ? std::string("/de/docs/") + WEBSITE_FRAMEWORK_DOCS_VERSION
                           : std::string("/docs/") + WEBSITE_FRAMEWORK_DOCS_VERSION);
    const std::string englishPath = page == SitePage::Home ? "/"
                                    : page == SitePage::About ? "/about"
                                    : page == SitePage::Documentation ? (std::string("/docs/") + WEBSITE_FRAMEWORK_DOCS_VERSION)
                                    : page == SitePage::Examples ? "/examples" : "/releases";
    context.set("enUrl", englishPath);
    context.set("deUrl", englishPath == "/" ? std::string("/de")
                        : std::string("/de") + englishPath);

    // A flat catalog maps directly to simple escaped template bindings.
    // Translation resolution always uses the URL locale, not a visitor cookie.
    for (const auto key : translationKeys) {
        std::string name = "tr_";
        for (const auto c : key) {
            name.push_back(c == '.' ? '_' : c);
        }
        context.set(std::move(name), translate(context, locale, key));
    }
}

} // namespace website
