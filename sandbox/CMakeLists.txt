add_executable(sandbox
    src/Main.cpp
    src/Sandbox.h
    src/Sandbox.cpp
)

target_link_libraries(sandbox PRIVATE
    mage_engine
)

set(sandbox_runtime_dir "${CMAKE_CURRENT_BINARY_DIR}/bin/$<CONFIG>")
set_target_properties(sandbox PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${sandbox_runtime_dir}")

add_custom_target(sandbox_assets

    COMMAND ${CMAKE_COMMAND} -E make_directory "${sandbox_runtime_dir}"

    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/shaders" "${sandbox_runtime_dir}/shaders"

    COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/assets/models" "${sandbox_runtime_dir}/assets/models"

    COMMAND ${CMAKE_COMMAND}
        "-DSOURCE_HDR=${PROJECT_SOURCE_DIR}/assets/environments/workshop.hdr"
        "-DOUTPUT_DIR=${sandbox_runtime_dir}/assets/environments"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CopyLabEnvironment.cmake"

    COMMENT "Copying Mage runtime assets"

    VERBATIM
)

add_dependencies(sandbox sandbox_assets)

mage_enable_warnings(sandbox)