#include "features/examples/examples_routes.hpp"
#include "features/examples/examples_page.hpp"

#include <drogular/app.hpp>

namespace website {

void registerExamplesRoutes(drogular::App& app) {
    app.page<ExamplesPage>("/examples");
    app.page<GermanExamplesPage>("/de/examples");
}

} // namespace website
