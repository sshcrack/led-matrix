# Desktop scene worker: its executable, plugin copies, runtime library and tests.
# Generic desktop scene execution lives in a child process. It links the matrix
# scene runtime while the GUI links the desktop runtime, avoiding symbol/type
# collisions between the two plugin managers. Worker plugin DSOs are copies of
# the normal matrix plugin halves and therefore pick up new scenes automatically.
if(ENABLE_DESKTOP AND ENABLE_SCENE_WORKER)
    add_executable(led-matrix-scene-worker
        ${CMAKE_CURRENT_SOURCE_DIR}/src_scene_worker/main.cpp
    )
    target_link_libraries(led-matrix-scene-worker PRIVATE SceneWorkerRuntime)
    target_compile_features(led-matrix-scene-worker PRIVATE cxx_std_23)
    target_compile_definitions(led-matrix-scene-worker PRIVATE ENABLE_EMULATOR SCENE_WORKER)
    if(NOT WIN32)
        target_link_options(led-matrix-scene-worker PRIVATE -rdynamic)
    endif()

    # The installed worker lives beside led-matrix-desktop and resolves shared
    # libraries from ../lib/led-matrix-desktop. In the build tree those same
    # libraries live under shared/{common,matrix}, so give the worker an
    # explicit build-only RPATH instead of forcing the install RPATH while
    # developing/testing.
    if(NOT WIN32)
        set_target_properties(led-matrix-scene-worker PROPERTIES
            BUILD_WITH_INSTALL_RPATH FALSE
            BUILD_RPATH "$<TARGET_FILE_DIR:SharedToolsCommon>;$<TARGET_FILE_DIR:SharedToolsMatrix>"
            INSTALL_RPATH "$ORIGIN/../lib/led-matrix-desktop"
        )
    endif()

    find_package(ixwebsocket CONFIG REQUIRED)
    find_package(rpi-rgb-led-matrix CONFIG REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GraphicsMagick REQUIRED IMPORTED_TARGET GraphicsMagick++)
    find_package(magic_enum CONFIG REQUIRED)
    find_package(restinio REQUIRED)
    find_package(nlohmann_json 3.2.0 REQUIRED)
    find_package(spdlog CONFIG REQUIRED)

    target_link_libraries(led-matrix-scene-worker PRIVATE
        SharedToolsCommon
        SharedToolsMatrix
        ixwebsocket::ixwebsocket
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        PkgConfig::GraphicsMagick
        magic_enum::magic_enum
        restinio::restinio
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        ${CMAKE_DL_LIBS}
    )
    if(WIN32)
        target_link_libraries(led-matrix-scene-worker PRIVATE ws2_32)
        # Windows has no RPATH. Stage every DLL known to the worker's link graph
        # beside the executable so build-tree smoke tests and dynamically loaded
        # scene plugins see the same runtime environment as the installed app.
        add_custom_command(TARGET led-matrix-scene-worker POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SharedToolsCommon>"
                "$<TARGET_FILE:SharedToolsMatrix>"
                $<TARGET_RUNTIME_DLLS:led-matrix-scene-worker>
                "$<TARGET_FILE_DIR:led-matrix-scene-worker>"
            COMMAND_EXPAND_LISTS
        )
    endif()

    get_property(SCENE_WORKER_PLUGIN_TARGETS GLOBAL PROPERTY SCENE_WORKER_PLUGIN_TARGETS)
    if(SCENE_WORKER_PLUGIN_TARGETS)
        add_dependencies(led-matrix-scene-worker ${SCENE_WORKER_PLUGIN_TARGETS})
    endif()

    # The worker is part of the desktop runtime, not an optional standalone
    # tool. Keep targeted/IDE builds of the desktop executable from producing
    # a GUI that cannot offload scenes.
    add_dependencies(${PROJECT_NAME} led-matrix-scene-worker)

    install(TARGETS led-matrix-scene-worker
        RUNTIME DESTINATION bin
    )

    add_test(NAME scene_worker_registry_smoke
        COMMAND $<TARGET_FILE:led-matrix-scene-worker>
            --list-scenes
            --plugin-dir ${CMAKE_BINARY_DIR}/scene_plugins
    )
    # These are representative CPU-heavy / data-driven scenes that should be
    # present without any hand-written desktop renderer. The output is sorted.
    set_tests_properties(scene_worker_registry_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "boids.*julia_set.*metablob.*reaction_diffusion.*spotify"
    )

    add_test(NAME scene_worker_render_smoke
        COMMAND $<TARGET_FILE:led-matrix-scene-worker>
            --self-test
            --plugin-dir ${CMAKE_BINARY_DIR}/scene_plugins
    )
    set_tests_properties(scene_worker_render_smoke PROPERTIES
        PASS_REGULAR_EXPRESSION "\"ok\":true"
    )

    add_test(NAME scene_worker_contract_smoke
        COMMAND $<TARGET_FILE:led-matrix-scene-worker>
            --self-test --contract-fixture ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/remote_metablob_contract_v2.json
            --plugin-dir ${CMAKE_BINARY_DIR}/scene_plugins)
    set_tests_properties(scene_worker_contract_smoke PROPERTIES PASS_REGULAR_EXPRESSION "\"ok\":true")
    # A payload saved for an older contract of the scene must be refused.
    add_test(NAME scene_worker_outdated_contract_smoke
        COMMAND $<TARGET_FILE:led-matrix-scene-worker>
            --self-test --contract-fixture ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/remote_metablob_contract_v1.json
            --plugin-dir ${CMAKE_BINARY_DIR}/scene_plugins)
    set_tests_properties(scene_worker_outdated_contract_smoke PROPERTIES WILL_FAIL TRUE)

    # Parallel workers share one temp config; a save must never expose a
    # truncated file to another process reading it (#180).
    if(NOT WIN32)
        add_executable(main_config_atomic_save_smoke
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/main_config_atomic_save_smoke.cpp
        )
        target_compile_features(main_config_atomic_save_smoke PRIVATE cxx_std_23)
        target_link_libraries(main_config_atomic_save_smoke PRIVATE
            SharedToolsCommon SharedToolsMatrix PkgConfig::GraphicsMagick spdlog::spdlog nlohmann_json::nlohmann_json)
        add_test(NAME main_config_atomic_save_smoke COMMAND $<TARGET_FILE:main_config_atomic_save_smoke>)
        set_tests_properties(main_config_atomic_save_smoke PROPERTIES ENVIRONMENT
            "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:SharedToolsMatrix>:$<TARGET_FILE_DIR:SharedToolsCommon>:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")
    endif()

    add_executable(scene_worker_singleton_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scene_worker_singleton_smoke.cpp
    )
    target_compile_features(scene_worker_singleton_smoke PRIVATE cxx_std_23)
    add_test(NAME scene_worker_singleton_smoke
        COMMAND $<TARGET_FILE:scene_worker_singleton_smoke>
            $<TARGET_FILE:led-matrix-scene-worker>
            ${CMAKE_BINARY_DIR}/scene_plugins
    )
    set_tests_properties(scene_worker_singleton_smoke PROPERTIES RUN_SERIAL TRUE)

    add_test(NAME desktop_scene_worker_build_dependency_smoke
        COMMAND ${CMAKE_COMMAND}
            -DBUILD_DIR=${CMAKE_BINARY_DIR}
            -DWORKER_FILE=$<TARGET_FILE:led-matrix-scene-worker>
            -DCONFIG=$<CONFIG>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_scene_worker_build_dependency_smoke.cmake
    )
    set_tests_properties(desktop_scene_worker_build_dependency_smoke PROPERTIES
        RUN_SERIAL TRUE
    )
endif()
# The scene worker's render state (`RenderRuntime`) is a library of its own so tests can run
# it in-process instead of through the worker executable. It is built next to the worker and
# in the emulator build, where CI runs the full suite. It links the matrix runtime only (never
# the desktop one), like the worker does.
if(ENABLE_EMULATOR OR (ENABLE_DESKTOP AND ENABLE_SCENE_WORKER))
    find_package(rpi-rgb-led-matrix CONFIG REQUIRED)
    find_package(nlohmann_json 3.2.0 REQUIRED)
    find_package(spdlog CONFIG REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GraphicsMagick REQUIRED IMPORTED_TARGET GraphicsMagick++)

    add_library(SceneWorkerRuntime STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src_scene_worker/RenderRuntime.cpp
    )
    target_compile_features(SceneWorkerRuntime PUBLIC cxx_std_23)
    target_compile_definitions(SceneWorkerRuntime PUBLIC ENABLE_EMULATOR)
    target_include_directories(SceneWorkerRuntime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src_scene_worker)
    set_target_properties(SceneWorkerRuntime PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(SceneWorkerRuntime PUBLIC
        SharedToolsCommon
        SharedToolsMatrix
        rpi_rgb_led_matrix::rpi-rgb-led-matrix
        nlohmann_json::nlohmann_json
        spdlog::spdlog
        PkgConfig::GraphicsMagick
    )

    # The composer is shared by the Pi's TransitionEngine and the worker; these run it, and the
    # worker's RenderRuntime, in-process with a stepped clock.
    foreach(TEST_NAME transition_composer_smoke scene_worker_runtime_smoke)
        add_executable(${TEST_NAME} ${CMAKE_CURRENT_SOURCE_DIR}/tests/${TEST_NAME}.cpp)
        target_compile_features(${TEST_NAME} PRIVATE cxx_std_23)
        target_compile_definitions(${TEST_NAME} PRIVATE ENABLE_EMULATOR)
        target_link_libraries(${TEST_NAME} PRIVATE SceneWorkerRuntime fmt::fmt)
        add_test(NAME ${TEST_NAME} COMMAND $<TARGET_FILE:${TEST_NAME}>)
        if(WIN32)
            add_custom_command(TARGET ${TEST_NAME} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "$<TARGET_FILE:SharedToolsCommon>"
                    "$<TARGET_FILE:SharedToolsMatrix>"
                    $<TARGET_RUNTIME_DLLS:${TEST_NAME}>
                    "$<TARGET_FILE_DIR:${TEST_NAME}>"
                COMMAND_EXPAND_LISTS
            )
        else()
            set_tests_properties(${TEST_NAME} PROPERTIES ENVIRONMENT
                "LD_LIBRARY_PATH=$<TARGET_FILE_DIR:SharedToolsMatrix>:$<TARGET_FILE_DIR:SharedToolsCommon>:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")
        endif()
    endforeach()
endif()
