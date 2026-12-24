# Everything `cmake --install` and the packages contain, apart from the plugins.
# Included after all targets exist.
# LICENSE destination differs: FHS doc path for desktop DEB, flat dir for matrix TGZ
if(ENABLE_DESKTOP)
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
        DESTINATION share/doc/led-matrix-desktop
    )
else()
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
        DESTINATION share/doc/led-matrix
        RENAME copyright
    )
endif()

# Install update script for matrix builds (not for desktop)
if(NOT ENABLE_DESKTOP)
    install(FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/scripts/update_service.sh
        DESTINATION lib/led-matrix
        PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE
    )
    # led-matrix.service starts the app through it: the updated version below
    # /var/lib/led-matrix-app, or this package's own binary.
    install(PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/launcher.sh
        DESTINATION lib/led-matrix
        RENAME launcher
    )
    # Root side of recovery mode (repair/reset the data partition), docs/RECOVERY.md.
    install(PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/recovery_action.sh DESTINATION lib/led-matrix)
    # Root side of the panel hardware settings in the web UI (GET/POST /hardware).
    install(PROGRAMS ${CMAKE_CURRENT_SOURCE_DIR}/scripts/apply_hardware.sh DESTINATION lib/led-matrix)

    # Configure and install systemd service unit
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix.service.in"
        "${CMAKE_BINARY_DIR}/led-matrix.service"
        @ONLY
    )
    install(FILES "${CMAKE_BINARY_DIR}/led-matrix.service"
        DESTINATION "lib/systemd/system"
    )
    # Root-side half of the web UI update: the hardened daemon cannot sudo, so it queues a request file.
    install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-update.path"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-update.service"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-recovery.path"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-recovery.service"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-hardware.path"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/led-matrix-hardware.service"
        DESTINATION "lib/systemd/system"
    )
endif()

if(NOT ENABLE_DESKTOP)
    # Install scene previews from scene_previews/. The GIFs are NOT tracked in git
    # (they bloated clones): fetch them from the `scene-previews` release with
    # ./scripts/fetch_scene_previews.sh, regenerate with
    # ./scripts/generate_scene_previews.sh and publish with
    # ./scripts/publish_scene_previews.sh.
    file(GLOB _scene_preview_gifs "${CMAKE_CURRENT_SOURCE_DIR}/scene_previews/*.gif")
    if(NOT _scene_preview_gifs)
        message(WARNING "scene_previews/ has no GIFs; the package will have no scene thumbnails. Run scripts/fetch_scene_previews.sh")
    endif()

    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/scene_previews/"
        DESTINATION share/led-matrix/scene_previews
        OPTIONAL
        FILES_MATCHING PATTERN "*.gif"
    )
endif()

set(INSTALL_DESTINATION "bin")

# Install target
install(TARGETS ${PROJECT_NAME}
    DESTINATION ${INSTALL_DESTINATION}
)

# Install vcpkg package licenses
# Find all copyright files during configure step
file(GLOB_RECURSE COPYRIGHT_FILES
    "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/share/*/copyright")

# Only set up install rules for directories that actually contain copyright files
foreach(COPYRIGHT_FILE ${COPYRIGHT_FILES})
    get_filename_component(PACKAGE_DIR "${COPYRIGHT_FILE}" DIRECTORY)
    get_filename_component(PACKAGE_NAME "${PACKAGE_DIR}" NAME)

    if(ENABLE_DESKTOP)
        install(FILES "${COPYRIGHT_FILE}"
            DESTINATION "share/doc/led-matrix-desktop/licenses/${PACKAGE_NAME}")
    else()
        install(FILES "${COPYRIGHT_FILE}"
            DESTINATION "share/doc/led-matrix/licenses/${PACKAGE_NAME}")
    endif()
endforeach()

# Create plugins directory
if(ENABLE_DESKTOP)
    install(DIRECTORY DESTINATION "lib/led-matrix-desktop/plugins")
else()
    install(DIRECTORY DESTINATION "lib/led-matrix/plugins")
endif()

if(NOT ENABLE_DESKTOP)
    # Install whatever frontend build is present, unconditionally.
    #
    # SKIP_WEB_BUILD must only skip *building* react-web/dist (see the
    # react_web_* targets above). Gating this install rule on SKIP_WEB_BUILD
    # used to silently ship a package with no web UI at all, because CI builds
    # the frontend in the `prepare` job and passes the result in via the
    # web-build artifact while configuring with -DSKIP_WEB_BUILD=ON.
    # OPTIONAL keeps a fresh tree that has never built the frontend working.
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/react-web/dist/
        DESTINATION share/led-matrix/web
        OPTIONAL
    )

    # Add sync to RPI if enabled
    option(SYNC_TO_RPI "Sync to Raspberry Pi after install" OFF)
    if(SYNC_TO_RPI)
        install(CODE "execute_process(COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/sync.sh)")
    endif()

    install(TARGETS SharedToolsCommon SharedToolsMatrix
        RUNTIME DESTINATION lib/led-matrix      # .dll (Windows)
        ARCHIVE DESTINATION lib/led-matrix      # .lib (Windows static or import lib)
        LIBRARY DESTINATION lib/led-matrix      # .so/.dylib (Unix)
    )

    # Install fonts to shared data directory
    install(FILES
        "${RPI_RGB_LED_MATRIX_FONTS_DIR}/7x13.bdf"
        DESTINATION "share/led-matrix"
    )
else()
    set(DESKTOP_SHARED_TARGETS SharedToolsCommon SharedToolsDesktop)
    if(ENABLE_SCENE_WORKER)
        list(APPEND DESKTOP_SHARED_TARGETS SharedToolsMatrix)
    endif()
    install(TARGETS ${DESKTOP_SHARED_TARGETS}
        RUNTIME DESTINATION bin                         # .dll (Windows)
        ARCHIVE DESTINATION lib/led-matrix-desktop      # .lib (Windows static or import lib)
        LIBRARY DESTINATION lib/led-matrix-desktop      # .so/.dylib (Unix)
    )
    if(WIN32)
        # The Windows triplet uses dynamic linkage. CMake/vcpkg applocal makes
        # build-tree targets runnable, but CPack only sees explicit install
        # rules. Bundle the release vcpkg DLL set so the desktop executable,
        # scene worker, and dynamically loaded scene plugins are self-contained.
        install(DIRECTORY
            "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/bin/"
            DESTINATION bin
            FILES_MATCHING PATTERN "*.dll"
        )
    endif()
    if(ENABLE_SCENE_WORKER AND NOT WIN32)
        # The headless worker directly imports the emulator build of the matrix
        # library. Unlike Windows (where vcpkg DLLs are copied to bin by the
        # desktop runtime install rules), Unix packages must install this vcpkg
        # shared object explicitly beside SharedToolsMatrix.
        find_package(rpi-rgb-led-matrix CONFIG REQUIRED)
        install(FILES "$<TARGET_FILE:rpi_rgb_led_matrix::rpi-rgb-led-matrix>"
            DESTINATION lib/led-matrix-desktop
        )
    endif()

endif()
