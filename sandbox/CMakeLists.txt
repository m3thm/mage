add_executable(sandbox
    src/Main.cpp
)

target_link_libraries(sandbox PRIVATE
    mage_engine
    glfw
)

target_compile_definitions(sandbox PRIVATE
    MAGE_SHADER_DIR="${PROJECT_SOURCE_DIR}/shaders"
    MAGE_TEXTURE_DIR="${PROJECT_SOURCE_DIR}/assets/textures"
)

mage_enable_warnings(sandbox)