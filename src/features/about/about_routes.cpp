#include "features/about/about_routes.hpp"
#include "features/about/about_page.hpp"

#include <drogular/app.hpp>

namespace website {

void registerAboutRoutes(drogular::App& app) {
    app.page<AboutPage>("/about");
    app.page<GermanAboutPage>("/de/about");
}

} // namespace website
