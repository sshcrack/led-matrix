# Tests that run in the desktop and the emulator build.
# CrashReporter is shared by the Linux/Pi daemon, Linux/Windows desktop, and
# scene worker. Native development builds exercise both std::terminate and the
# OS fatal-crash path in a subprocess so the handler itself is regression-tested.
if(ENABLE_DESKTOP OR ENABLE_EMULATOR)
    add_executable(spotify_mv_track_requests_smoke
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/spotify_mv_track_requests_smoke.cpp
    )
    target_compile_features(spotify_mv_track_requests_smoke PRIVATE cxx_std_23)
    target_include_directories(spotify_mv_track_requests_smoke PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME spotify_mv_track_requests_smoke COMMAND $<TARGET_FILE:spotify_mv_track_requests_smoke>)

    add_executable(crash_reporter_probe tests/crash_reporter_probe.cpp)
    target_compile_features(crash_reporter_probe PRIVATE cxx_std_23)
    find_package(spdlog CONFIG REQUIRED)
    target_link_libraries(crash_reporter_probe PRIVATE SharedToolsCommon spdlog::spdlog)
    if(WIN32)
        # Project DLLs are not covered by vcpkg's applocal step. Keep the probe
        # self-contained so native Windows CTest can exercise the real handler.
        add_custom_command(TARGET crash_reporter_probe POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:SharedToolsCommon>"
                $<TARGET_RUNTIME_DLLS:crash_reporter_probe>
                "$<TARGET_FILE_DIR:crash_reporter_probe>"
            COMMAND_EXPAND_LISTS
        )
    else()
        target_link_options(crash_reporter_probe PRIVATE -rdynamic)
        set_target_properties(crash_reporter_probe PROPERTIES
            BUILD_WITH_INSTALL_RPATH FALSE
            BUILD_RPATH "$<TARGET_FILE_DIR:SharedToolsCommon>"
        )
    endif()

    foreach(CRASH_MODE terminate segfault exception)
        add_test(NAME crash_reporter_${CRASH_MODE}_smoke
            COMMAND ${CMAKE_COMMAND}
                -DPROBE=$<TARGET_FILE:crash_reporter_probe>
                -DCRASH_DIR=${CMAKE_BINARY_DIR}/crash-reporter-${CRASH_MODE}
                -DMODE=${CRASH_MODE}
                -DWIN32_TEST=${WIN32}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_reporter_smoke.cmake
        )
        set_tests_properties(crash_reporter_${CRASH_MODE}_smoke PROPERTIES RUN_SERIAL TRUE)
    endforeach()

    add_test(NAME crash_reporter_retention_smoke
        COMMAND ${CMAKE_COMMAND}
            -DPROBE=$<TARGET_FILE:crash_reporter_probe>
            -DCRASH_DIR=${CMAKE_BINARY_DIR}/crash-reporter-retention
            -DMODE=exception
            -DSEED_OLD_REPORTS=30
            -DWIN32_TEST=${WIN32}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_reporter_smoke.cmake
    )
    set_tests_properties(crash_reporter_retention_smoke PROPERTIES RUN_SERIAL TRUE)
endif()
