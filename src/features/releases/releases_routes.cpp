#include "features/releases/releases_routes.hpp"
#include "features/releases/releases_page.hpp"

#include <drogular/app.hpp>

namespace website {

void registerReleaseRoutes(drogular::App& app) {
    app.page<ReleasesPage>("/releases");
    app.page<GermanReleasesPage>("/de/releases");
}

} // namespace website
