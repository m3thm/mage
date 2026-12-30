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

# Dear ImGui
add_library(imgui STATIC
    external/imgui/imgui.cpp
    external/imgui/imgui_draw.cpp
    external/imgui/imgui_tables.cpp
    external/imgui/imgui_widgets.cpp
    external/imgui/backends/imgui_impl_glfw.cpp
    external/imgui/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui SYSTEM PUBLIC
    ${PROJECT_SOURCE_DIR}/external/imgui
    ${PROJECT_SOURCE_DIR}/external/imgui/backends
)

target_link_libraries(imgui PRIVATE
    glfw
)

if(CMAKE_DL_LIBS)
    target_link_libraries(imgui PRIVATE ${CMAKE_DL_LIBS})
endif()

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
    option(MAGE_GL_TESTS "Run lighting tests requiring a desktop OpenGL context" OFF)
    if(MAGE_GL_TESTS)
        add_executable(mage_lighting_tests tests/LightingTests.cpp)
        target_link_libraries(mage_lighting_tests PRIVATE mage_engine)
        mage_enable_warnings(mage_lighting_tests)
        add_test(NAME mage_lighting_tests COMMAND mage_lighting_tests)
        set_tests_properties(mage_lighting_tests PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    endif()

    add_executable(mage_skin_tests tests/SkinTests.cpp)
    target_link_libraries(mage_skin_tests PRIVATE mage_engine)
    mage_enable_warnings(mage_skin_tests)
    add_test(NAME mage_skin_tests COMMAND mage_skin_tests "${PROJECT_SOURCE_DIR}/assets/models/Mage.glb")
    add_executable(mage_editor_tests tests/EditorTests.cpp)
    target_link_libraries(mage_editor_tests PRIVATE mage_engine)
    mage_enable_warnings(mage_editor_tests)
    add_test(NAME mage_editor_tests COMMAND mage_editor_tests)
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

        add_executable(mage_framebuffer_tests
        tests/FramebufferTests.cpp
    )

    target_link_libraries(
        mage_framebuffer_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_framebuffer_tests)

    add_test(
        NAME mage_framebuffer_tests
        COMMAND mage_framebuffer_tests
    )

        add_executable(mage_color_tests
        tests/ColorTests.cpp
    )

    target_link_libraries(
        mage_color_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_color_tests)

    add_test(
        NAME mage_color_tests
        COMMAND mage_color_tests
    )

    add_executable(mage_cubemap_tests
        tests/CubemapTests.cpp
    )

    target_link_libraries(
        mage_cubemap_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_cubemap_tests)

    add_test(
        NAME mage_cubemap_tests
        COMMAND mage_cubemap_tests
    )

    add_executable(mage_gltf_tests
        tests/GltfTests.cpp
    )

    target_link_libraries(
        mage_gltf_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_gltf_tests)

    add_test(
        NAME mage_gltf_tests
        COMMAND mage_gltf_tests
    )

        add_executable(mage_model_material_tests
        tests/ModelMaterialTests.cpp
    )

    target_link_libraries(
        mage_model_material_tests
        PRIVATE mage_engine
    )

    mage_enable_warnings(mage_model_material_tests)

    add_test(
        NAME mage_model_material_tests
        COMMAND mage_model_material_tests
    )
        add_executable(mage_sphere_tests tests/SphereTests.cpp)
    target_link_libraries(mage_sphere_tests PRIVATE mage_engine)
    mage_enable_warnings(mage_sphere_tests)
    add_test(NAME mage_sphere_tests COMMAND mage_sphere_tests)
    
    add_executable(mage_hdr_image_tests tests/HdrImageTests.cpp)
    target_link_libraries(mage_hdr_image_tests PRIVATE mage_engine)
    mage_enable_warnings(mage_hdr_image_tests)
    add_test(NAME mage_hdr_image_tests COMMAND mage_hdr_image_tests)

    add_executable(mage_pbr_asset_tests tests/PbrAssetTests.cpp)
    target_link_libraries(mage_pbr_asset_tests PRIVATE mage_engine)
    mage_enable_warnings(mage_pbr_asset_tests)
    add_test(
        NAME mage_pbr_asset_tests
        COMMAND mage_pbr_asset_tests "${PROJECT_SOURCE_DIR}/assets/models"
    )
endif()