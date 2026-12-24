# Emulator build only.
# ---------------------------------------------------------------------------
# preview_gen: headless scene-preview GIF generator (emulator builds only)
# ---------------------------------------------------------------------------
if(ENABLE_EMULATOR)
    # Tunable preview parameters - override on the command line as needed.
    set(PREVIEW_FPS "15" CACHE STRING "Frames per second for scene preview GIFs")
    set(PREVIEW_FRAMES "90" CACHE STRING "Total frames per scene preview GIF (90 @ 15fps = 6 s)")
    set(PREVIEW_WIDTH "128" CACHE STRING "Preview GIF width (pixels)")
    set(PREVIEW_HEIGHT "128" CACHE STRING "Preview GIF height (pixels)")

    add_executable(preview_gen
        ${CMAKE_CURRENT_SOURCE_DIR}/src_preview_gen/main.cpp
    )

    target_compile_features(preview_gen PRIVATE cxx_std_23)
    target_compile_definitions(preview_gen PRIVATE ENABLE_EMULATOR)

    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GraphicsMagick REQUIRED IMPORTED_TARGET GraphicsMagick++)
    target_link_libraries(preview_gen PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        spdlog::spdlog
        nlohmann_json::nlohmann_json
        PkgConfig::GraphicsMagick
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        ${CMAKE_DL_LIBS}
    )

    # preview_gen loads plugins dynamically at runtime, so make the dependency
    # explicit when building this target (and the CTest smoke tests) directly.
    get_property(MATRIX_PLUGIN_TARGETS GLOBAL PROPERTY MATRIX_PLUGIN_TARGETS)
    if(MATRIX_PLUGIN_TARGETS)
        add_dependencies(preview_gen ${MATRIX_PLUGIN_TARGETS})
    endif()

    # Install the binary itself so users can manually generate/regenerate previews
    install(TARGETS preview_gen
        DESTINATION bin
    )
endif()
