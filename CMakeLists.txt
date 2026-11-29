cmake_minimum_required(VERSION 3.24)

project(drogular_website VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# Website is a separate consumer of Drogular; do not build the framework's
# examples, tests or tools as part of this application.
set(DROGULAR_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DROGULAR_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DROGULAR_BUILD_TOOLS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    drogular
    GIT_REPOSITORY https://github.com/VSteshenko/drogular.git
    GIT_TAG v0.26.1
)
FetchContent_MakeAvailable(drogular)

# Documentation is always copied from the same pinned framework checkout.
# The sources in the Website repository are not a second, stale copy of docs/.
set(WEBSITE_FRAMEWORK_VERSION "v0.26.1")
set(WEBSITE_BUILD_DOCS_ROOT "${PROJECT_BINARY_DIR}/website-docs")
file(MAKE_DIRECTORY "${WEBSITE_BUILD_DOCS_ROOT}/${WEBSITE_FRAMEWORK_VERSION}")
file(COPY "${drogular_SOURCE_DIR}/docs/"
    DESTINATION "${WEBSITE_BUILD_DOCS_ROOT}/${WEBSITE_FRAMEWORK_VERSION}")
# Keep the generated header path aligned with the include used by the sources.
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/generated/features/documentation")
configure_file(src/features/documentation/documentation_config.hpp.in
    "${PROJECT_BINARY_DIR}/generated/features/documentation/documentation_config.hpp" @ONLY)

# Small, native CommonMark renderer (MIT). No JS framework or Markdown CDN.
set(BUILD_MD2HTML_EXECUTABLE OFF CACHE BOOL "" FORCE)
# Static MD4C avoids an extra shared-library dependency on the Oracle VM.
if(DEFINED BUILD_SHARED_LIBS)
    set(_website_prior_build_shared_libs "${BUILD_SHARED_LIBS}")
    set(_website_had_build_shared_libs TRUE)
endif()
set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(md4c
    GIT_REPOSITORY https://github.com/mity/md4c.git
    GIT_TAG release-0.5.2
)
FetchContent_MakeAvailable(md4c)
if(_website_had_build_shared_libs)
    set(BUILD_SHARED_LIBS "${_website_prior_build_shared_libs}")
else()
    unset(BUILD_SHARED_LIBS)
endif()

configure_file(
    src/application/website_version.hpp.in
    "${PROJECT_BINARY_DIR}/generated/website_version.hpp"
    @ONLY
)

add_library(website_options STATIC
    src/application/website_options.cpp
)
target_include_directories(website_options PUBLIC src)
target_compile_features(website_options PUBLIC cxx_std_20)

# Both the executable and its tests use the very same application setup.
add_library(website_application STATIC
    src/application/website_application.cpp
    src/ui/website_page_support.cpp
    src/features/home/home_routes.cpp
    src/features/about/about_routes.cpp
    src/features/releases/releases_routes.cpp
    src/features/examples/demo_catalog_config.cpp
    src/features/examples/examples_routes.cpp
    src/features/documentation/documentation_repository.cpp
    src/features/documentation/documentation_routes.cpp
)
target_include_directories(website_application PUBLIC src)
target_include_directories(website_application PRIVATE
    "${PROJECT_BINARY_DIR}/generated" "${md4c_SOURCE_DIR}/src")
target_link_libraries(website_application PUBLIC website_options Drogular::drogular md4c-html)

# Prepared for a separate, explicitly opt-in Mini Store Demo Runtime.
# Website itself does not register this service or accept demo session cookies.
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
add_library(website_demo_runtime STATIC
    src/demo_runtime/secure_token.cpp
)
target_include_directories(website_demo_runtime PUBLIC src)
target_link_libraries(website_demo_runtime PUBLIC OpenSSL::Crypto)
target_compile_features(website_demo_runtime PUBLIC cxx_std_20)

add_executable(drogular_website src/main.cpp)
target_link_libraries(drogular_website PRIVATE website_application)
target_include_directories(drogular_website PRIVATE "${PROJECT_BINARY_DIR}/generated")

option(DROGULAR_WEBSITE_BUILD_TESTS "Build website tests" ON)
if(DROGULAR_WEBSITE_BUILD_TESTS)
    include(CTest)
    enable_testing()

    # Match the GoogleTest release used by Drogular itself. Prefer a compatible
    # installed package; otherwise fetch it as a website-only test dependency.
    find_package(GTest 1.17.0 CONFIG QUIET)
    if(NOT TARGET GTest::gtest_main)
        FetchContent_Declare(
            googletest
            URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    find_package(Threads REQUIRED)

    add_executable(website_tests
        tests/application/website_options_tests.cpp
        tests/application/website_application_tests.cpp
        tests/application/website_page_tests.cpp
        tests/examples/demo_catalog_config_tests.cpp
        tests/demo_runtime/demo_session_registry_tests.cpp
        tests/documentation/documentation_repository_tests.cpp
        tests/http/website_http_tests.cpp
        tests/support/website_test_support.cpp
    )
    target_link_libraries(website_tests PRIVATE website_application website_demo_runtime GTest::gtest_main Threads::Threads)
    target_include_directories(website_tests PRIVATE
        tests
        "${drogular_SOURCE_DIR}/examples/mini_store"
    )
    target_compile_definitions(website_tests PRIVATE
        WEBSITE_TEST_BINARY="$<TARGET_FILE:drogular_website>"
        WEBSITE_TEST_SOURCE_ROOT="${PROJECT_SOURCE_DIR}"
        WEBSITE_TEST_VERSION="${PROJECT_VERSION}"
        WEBSITE_TEST_DOCS_ROOT="${WEBSITE_BUILD_DOCS_ROOT}"
    )
    add_dependencies(website_tests drogular_website)

    include(GoogleTest)
    # Website resources (templates/, public/, resources/localization/) are
    # resolved relative to the source root, not the CMake build directory.
    # This is also where the website executable is expected to run locally.
    gtest_discover_tests(website_tests
        DISCOVERY_TIMEOUT 30
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        PROPERTIES TIMEOUT 35
    )
endif()
