# CPack: desktop packages, or the Pi package with its debug symbols.
if(ENABLE_DESKTOP)

    # -------------------
    # CPack configuration
    # -------------------
    if(WIN32)
        # Ship the MSVC runtime next to the exe (app-local), so the per-user
        # install runs without the VC++ Redistributable. InstallRequiredSystemLibraries
        # does nothing with clang++, so pick the newest CRT redist folder ourselves.
        set(_crt_dirs "")
        if(DEFINED ENV{VCToolsRedistDir})
            file(TO_CMAKE_PATH "$ENV{VCToolsRedistDir}" _redist)
            file(GLOB _crt_dirs LIST_DIRECTORIES true "${_redist}/x64/Microsoft.VC*.CRT")
        endif()
        if(NOT _crt_dirs)
            set(_pf86 "ProgramFiles(x86)")
            find_program(LED_MATRIX_VSWHERE vswhere PATHS "$ENV{${_pf86}}/Microsoft Visual Studio/Installer")
            if(LED_MATRIX_VSWHERE)
                execute_process(COMMAND "${LED_MATRIX_VSWHERE}" -latest -products * -property installationPath
                    OUTPUT_VARIABLE _vs_path OUTPUT_STRIP_TRAILING_WHITESPACE)
                file(TO_CMAKE_PATH "${_vs_path}" _vs_path)
                file(GLOB _crt_dirs LIST_DIRECTORIES true "${_vs_path}/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT")
            endif()
        endif()
        if(_crt_dirs)
            list(SORT _crt_dirs COMPARE NATURAL ORDER DESCENDING)
            list(GET _crt_dirs 0 _crt_dir)
            file(GLOB _crt_dlls "${_crt_dir}/*.dll")
            install(FILES ${_crt_dlls} DESTINATION bin)
            message(STATUS "Bundling the MSVC runtime from ${_crt_dir}")
        else()
            message(WARNING "MSVC runtime redist not found: the desktop package will need the VC++ Redistributable")
        endif()
    endif()
    set(CPACK_PACKAGE_NAME "led-matrix-desktop")
    set(CPACK_PACKAGE_VENDOR "sshcrack")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "LED Matrix Project Desktop Application (used to control led-matrix)")
    set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
    set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
    set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
    set(CPACK_PACKAGE_CONTACT "hendrik@sshcrack.me")

    if(WIN32)
        # A ZIP plus a per-user setup .exe built from it (packaging/windows/):
        # the app installs to %LOCALAPPDATA% and updates itself, no admin rights.
        set(CPACK_GENERATOR "ZIP")
        set(CPACK_SYSTEM_NAME "win64")
        set(CPACK_LED_MATRIX_SETUP_NSI "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/setup.nsi")
        set(CPACK_LED_MATRIX_SETUP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.ico")
        set(CPACK_POST_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/build_setup.cmake")
    else()
        set(CPACK_GENERATOR "DEB;TGZ")

        # --- Debian-specific settings ---
        # Install prefix for DEB packages (files land at /usr/bin, /usr/lib/..., etc.)
        set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")

        set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
        set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "amd64")

        # Runtime dependencies: dbus (used via pkg-config), and common GUI libs
        # pulled in by hello-imgui / SDL / X11.  List only what dpkg won't
        # auto-detect via shlibs so the package still installs on a minimal system.
        set(CPACK_DEBIAN_PACKAGE_DEPENDS
            "libc6 (>= 2.17), libstdc++6 (>= 10), libdbus-1-3, libgl1")

        set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
            "LED Matrix Desktop Controller\n"
            " A desktop application for controlling RGB LED matrix panels\n"
            " connected to a Raspberry Pi.  Communicates with the on-device\n"
            " led-matrix service over the network.")

        # Generate a proper changelog.Debian.gz so lintian is happy
        # (content is minimal; a real changelog lives in the git history)
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/changelog.Debian"
            "led-matrix-desktop (${PROJECT_VERSION}) stable; urgency=low\n\n"
            "  * See https://github.com/sshcrack/led-matrix/releases\n\n"
            " -- sshcrack <hendrik@sshcrack.me>  Sat, 01 Jan 2000 00:00:00 +0000\n")
        set(CPACK_DEBIAN_CHANGELOG "${CMAKE_CURRENT_BINARY_DIR}/changelog.Debian")

        # Install a .desktop file so the app appears in application launchers
        set(DESKTOP_FILE_CONTENT
            "[Desktop Entry]\nType=Application\nName=LED Matrix Controller\n"
            "Comment=Control your RGB LED matrix panels\n"
            "Exec=/usr/bin/led-matrix-desktop\n"
            "Icon=led-matrix-desktop\n"
            "Categories=Utility;\n"
            "Terminal=false\n")
        file(WRITE "${CMAKE_BINARY_DIR}/led-matrix-desktop.desktop" ${DESKTOP_FILE_CONTENT})
        install(FILES "${CMAKE_BINARY_DIR}/led-matrix-desktop.desktop"
            DESTINATION share/applications)

        # Install app icon so the desktop entry finds it
        install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.png"
            DESTINATION share/icons/hicolor/512x512/apps
            RENAME led-matrix-desktop.png
        )
        install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.svg"
            DESTINATION share/icons/hicolor/scalable/apps
            RENAME led-matrix-desktop.svg
        )
        install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/src_desktop/assets/app_settings/icon.png"
            DESTINATION share/pixmaps
            RENAME led-matrix-desktop.png
        )

        # Post-install / pre-remove scripts are not strictly needed but make
        # dpkg -i work cleanly on a system without the icon cache already primed.
        set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian/postinst"
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian/prerm")
    endif()
    include(CPack)
else()
    include(InstallRequiredSystemLibraries)
    set(CPACK_PACKAGE_NAME "led-matrix")
    set(CPACK_PACKAGE_VENDOR "sshcrack")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "LED Matrix Controller (Raspberry Pi)")
    set(CPACK_PACKAGE_VERSION_MAJOR "${PROJECT_VERSION_MAJOR}")
    set(CPACK_PACKAGE_VERSION_MINOR "${PROJECT_VERSION_MINOR}")
    set(CPACK_PACKAGE_VERSION_PATCH "${PROJECT_VERSION_PATCH}")
    set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
    set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
    set(CPACK_PACKAGE_CONTACT "hendrik@sshcrack.me")

    # --- DEB + TGZ ---
    set(CPACK_GENERATOR "DEB;TGZ")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_SYSTEM_NAME "arm64")
    set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE "arm64")
    set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
        "libc6 (>= 2.17), libstdc++6 (>= 12), debconf, jq, curl, ca-certificates, util-linux, systemd")
    # Collects core dumps of the service (see LimitCORE in led-matrix.service).
    set(CPACK_DEBIAN_PACKAGE_SUGGESTS "systemd-coredump, gdb")
    set(CPACK_DEBIAN_PACKAGE_DESCRIPTION
        "LED Matrix Controller (Raspberry Pi)\n"
        " Service binary for driving RGB LED matrix panels on arm64 Raspberry Pi.\n"
        " Controls the display hardware and serves a web-based UI for configuration.\n"
        " After GPIO initialisation the process drops privileges to pi:pi.\n"
        " See https://github.com/sshcrack/led-matrix")

    set(CPACK_DEBIAN_PACKAGE_CONTROL_EXTRA
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/config"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/templates"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/postinst"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/prerm"
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/debian-matrix/postrm")

    # NB: the DEB generator ignores CPACK_PACKAGE_FILE_NAME and uses
    # CPACK_DEBIAN_FILE_NAME instead ("CPACK_DEBIAN_PACKAGE_FILE_NAME" is not
    # a real variable — a previous typo of that name silently produced the
    # default hyphenated name and broke the release upload expecting "_arm64").
    set(CPACK_PACKAGE_FILE_NAME "led-matrix-${PROJECT_VERSION}-arm64")
    set(CPACK_DEBIAN_FILE_NAME "led-matrix-${PROJECT_VERSION}_arm64.deb")
    # xz: about half the download of the default gzip.
    set(CPACK_DEBIAN_COMPRESSION_TYPE xz)

    # Debug info goes to its own archive, not to the Pi (docs/DEBUG_SYMBOLS.md).
    if(CMAKE_CROSSCOMPILING)
        set(CPACK_LED_MATRIX_OBJCOPY "${CMAKE_OBJCOPY}")
        set(CPACK_LED_MATRIX_READELF "${CMAKE_READELF}")
        set(CPACK_LED_MATRIX_SYMBOLS_FILE
            "${CMAKE_BINARY_DIR}/led-matrix-${PROJECT_VERSION}-arm64-debug-symbols.tar.xz")
        set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/split_debug_symbols.cmake")
    endif()

    # Refuse to build a DEB/TGZ without the web UI instead of shipping a
    # package whose matrix serves 403 {"error":"Invalid path"} for /web/.
    # Must be set before include(CPack). CPack `include()`s this file right
    # after reading its own configuration, so it is the reliable hook here —
    # a `package` target does not exist yet at configure time to depend on.
    set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_BINARY_DIR}/cpack_verify_web_assets.cmake")
    file(WRITE "${CPACK_PROJECT_CONFIG_FILE}"
"set(LED_MATRIX_SKIP_WEB_BUILD \"${SKIP_WEB_BUILD}\")\n"
"set(LED_MATRIX_WEB_DIST \"${CMAKE_CURRENT_SOURCE_DIR}/react-web/dist\")\n"
"include(\"${CMAKE_CURRENT_SOURCE_DIR}/cmake/verify_web_assets.cmake\")\n")

    include(CPack)
endif()
