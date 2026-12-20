cmake_minimum_required(VERSION 3.16)

project(mage LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# GLFW configuration
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(external/glfw)

# GLAD
add_library(glad STATIC
    external/glad/src/glad.c
)

target_include_directories(glad PUBLIC
    external/glad/include
)

if(CMAKE_DL_LIBS)
    target_link_libraries(glad PRIVATE ${CMAKE_DL_LIBS})
endif()

# OpenGL
find_package(OpenGL REQUIRED)

function(mage_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /W4 # High warning level in MSVC
            /permissive- # Stricter C++ standards conformance
        )
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()
endfunction()

# Project targets
add_subdirectory(engine)
add_subdirectory(sandbox)

include(CTest)

if(BUILD_TESTING)
    add_executable(mage_bounds_tests
        tests/AABBTests.cpp
    )

    target_link_libraries(
        mage_bounds_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_bounds_tests)

    add_test(
        NAME mage_bounds_tests
        COMMAND mage_bounds_tests
    )

    add_executable(mage_frustum_tests
        tests/FrustumTests.cpp
    )

    target_link_libraries(
        mage_frustum_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_frustum_tests)

    add_test(
        NAME mage_frustum_tests
        COMMAND mage_frustum_tests
    )

    add_executable(mage_sort_key_tests
        tests/SortKeyTests.cpp
    )

    target_link_libraries(
        mage_sort_key_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_sort_key_tests)

    add_test(
        NAME mage_sort_key_tests
        COMMAND mage_sort_key_tests
    )
endif()