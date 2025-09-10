cmake_minimum_required(VERSION 3.21)
project(rest_rpc)


option(BUILD_EXAMPLES "Build examples" ON)
option(BUILD_UNIT_TESTS "Build unit tests" ON)
option(ENABLE_SSL "enable ssl" ON)
option(ENABLE_JAVA "enable java" OFF)
option(COVERAGE_TEST "Build with unit test coverage" OFF)


set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release")
endif()


if (BUILD_UNIT_TESTS)
    enable_testing()
endif ()



if (ENABLE_SSL)
    add_definitions(-DCINATRA_ENABLE_SSL)
    message(STATUS "Use SSL")
    find_package(Boost CONFIG COMPONENTS system filesystem REQUIRED)
endif ()



if (COVERAGE_TEST)
    if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        list(APPEND CMAKE_CXX_FLAGS  -fprofile-arcs -ftest-coverage --coverage)
    else ()
        list(APPEND CMAKE_CXX_FLAGS  -fprofile-instr-generate -fcoverage-mapping)
    endif ()
endif ()

add_definitions(-DMSGPACK_NO_BOOST)
include_directories(include)
if (BUILD_UNIT_TESTS)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/tests)
endif ()
if (BUILD_EXAMPLES)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/examples)
endif ()