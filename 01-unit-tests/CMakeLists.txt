cmake_minimum_required(VERSION 3.14)
project(cjson_unit_tests C CXX)

# Ovde se nalazi kod koji se testira
set(CJSON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../cJSON)


# Ukljucujemo brojace, merimo pokrivenost 
option(COVERAGE "Prevedi sa brojacima za pokrivenost koda (lcov)" OFF)
if(COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

# cJSON biblioteka koju testiram
add_library(cjson_pod_testom STATIC
    ${CJSON_DIR}/cJSON.c
    ${CJSON_DIR}/cJSON_Utils.c
)
target_include_directories(cjson_pod_testom PUBLIC ${CJSON_DIR})

find_package(GTest REQUIRED)

# Od fajlova sa testovima napravljen program unit_tests
add_executable(unit_tests
    test_smoke.cpp
    test_generate_merge_patch_cs.cpp
    test_json_pointer_escape.cpp
    test_generate_merge_patch.cpp
    test_malloc_otkaz.cpp
)
target_link_libraries(unit_tests PRIVATE cjson_pod_testom GTest::gtest_main)

enable_testing()
include(GoogleTest)
# Svi testovi programa se izlistaju za ctest
gtest_discover_tests(unit_tests)