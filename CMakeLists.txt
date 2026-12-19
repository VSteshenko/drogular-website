cmake_minimum_required(VERSION 3.24)

project(drogular_website VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# Website and all Demo Runtime overlays consume the same audited Drogular tag.
# Update only this version after reviewing upstream compatibility.
set(WEBSITE_FRAMEWORK_VERSION "v0.27.1")

# Website is a separate consumer of Drogular; do not build the framework's
# examples, tests or tools as part of this application.
set(DROGULAR_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DROGULAR_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(DROGULAR_BUILD_TOOLS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    drogular
    GIT_REPOSITORY https://github.com/VSteshenko/drogular.git
    GIT_TAG "${WEBSITE_FRAMEWORK_VERSION}"
)
FetchContent_MakeAvailable(drogular)

# Documentation is always copied from the same pinned framework checkout.
# The sources in the Website repository are not a second, stale copy of docs/.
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
# MD4C 0.5.2 defaults BUILD_SHARED_LIBS to ON on Linux. Its old CMake
# policy scope can ignore an ordinary parent variable. Force the CACHE option
# while adding MD4C, then restore both cache and non-cache values so the
# website does not change how other dependencies are built.
get_property(_website_had_shared_cache CACHE BUILD_SHARED_LIBS PROPERTY TYPE SET)
if(_website_had_shared_cache)
    get_property(_website_prior_shared_cache CACHE BUILD_SHARED_LIBS PROPERTY VALUE)
endif()
if(DEFINED BUILD_SHARED_LIBS)
    set(_website_prior_build_shared_libs "${BUILD_SHARED_LIBS}")
    set(_website_had_build_shared_libs TRUE)
endif()
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build MD4C statically" FORCE)
set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(md4c
    GIT_REPOSITORY https://github.com/mity/md4c.git
    GIT_TAG release-0.5.2
)
FetchContent_MakeAvailable(md4c)
get_target_property(_website_md4c_type md4c TYPE)
get_target_property(_website_md4c_html_type md4c-html TYPE)
if(NOT _website_md4c_type STREQUAL "STATIC_LIBRARY" OR
   NOT _website_md4c_html_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "MD4C must be linked statically for the Website runtime image")
endif()
if(_website_had_shared_cache)
    set(BUILD_SHARED_LIBS "${_website_prior_shared_cache}" CACHE BOOL "" FORCE)
else()
    unset(BUILD_SHARED_LIBS CACHE)
endif()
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

# Separate executable: never put visitor stores inside the website process.
# Generate a reviewed adapter overlay from the pinned upstream Mini Store.
option(DROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO "Build the isolated Mini Store demo runtime" OFF)
if(DROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(MINI_STORE_DEMO_SOURCE_ROOT "${drogular_SOURCE_DIR}/examples/mini_store")
    set(MINI_STORE_DEMO_OVERLAY "${PROJECT_BINARY_DIR}/generated/mini_store_demo_overlay")
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/prepare_mini_store_demo.py"
                --source "${MINI_STORE_DEMO_SOURCE_ROOT}"
                --output "${MINI_STORE_DEMO_OVERLAY}"
        RESULT_VARIABLE _website_mini_store_adapter_result
        OUTPUT_VARIABLE _website_mini_store_adapter_output
        ERROR_VARIABLE _website_mini_store_adapter_error
    )
    if(NOT _website_mini_store_adapter_result EQUAL 0)
        message(FATAL_ERROR "Mini Store source adaptation rejected: ${_website_mini_store_adapter_error}")
    endif()
    message(STATUS "${_website_mini_store_adapter_output}")
    # Templates must come from the adapted overlay, not from Drogular's
    # unmodified example: the landing page and demo banners live there.
    foreach(_template IN ITEMS
            demo_welcome.html
            layouts/storefront.html
            layouts/staff.html)
        if(NOT EXISTS "${MINI_STORE_DEMO_OVERLAY}/templates/${_template}")
            message(FATAL_ERROR
                "Mini Store Demo template missing from generated overlay: ${_template}")
        endif()
    endforeach()
    # The generated demo overlays upstream public assets and translations.
    if(NOT EXISTS "${MINI_STORE_DEMO_OVERLAY}/public/demo-controls.css")
        message(FATAL_ERROR "Mini Store Demo controls stylesheet not generated")
    endif()
    foreach(_locale IN ITEMS en de)
        if(NOT EXISTS "${MINI_STORE_DEMO_OVERLAY}/resources/localization/${_locale}.json")
            message(FATAL_ERROR "Mini Store Demo ${_locale} translations not generated")
        endif()
    endforeach()
    configure_file(src/demo_runtime/mini_store_demo_build_config.hpp.in
        "${PROJECT_BINARY_DIR}/generated/mini_store_demo_build_config.hpp" @ONLY)
    add_executable(drogular_mini_store_demo src/demo_runtime/mini_store_demo_main.cpp)
    target_include_directories(drogular_mini_store_demo PRIVATE
        "${MINI_STORE_DEMO_OVERLAY}"
        src
        "${PROJECT_BINARY_DIR}/generated"
    )
    target_link_libraries(drogular_mini_store_demo PRIVATE
        website_demo_runtime Drogular::drogular)
    target_compile_features(drogular_mini_store_demo PRIVATE cxx_std_20)
endif()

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
        tests/demo_runtime/mini_store_demo_security_tests.cpp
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
    if(DROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO)
        target_sources(website_tests PRIVATE
            tests/demo_runtime/mini_store_demo_http_tests.cpp
        )
        target_compile_definitions(website_tests PRIVATE
            MINI_STORE_DEMO_TEST_BINARY="$<TARGET_FILE:drogular_mini_store_demo>"
        )
        add_dependencies(website_tests drogular_mini_store_demo)
    endif()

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
