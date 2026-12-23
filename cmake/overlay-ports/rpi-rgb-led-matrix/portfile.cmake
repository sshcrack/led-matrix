vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO sshcrack/rpi-rgb-led-matrix
    # v0.2.6 removes the CPU-paced pixel clock, which corrupted pixels.
    REF v0.2.6
    SHA512 5c59f2c2b208cc764a26d1209e17189bbabdbb0c6665fb49d1852f715f996927b25fd7c126a25707e52ee2f9e218dfd79fd23bed67f5d08e6c01d8a6e938401d
    HEAD_REF master
)

# `emulator` is the headless core (no dependencies); `emulator-sdl` adds the
# SDL window. ENABLE_EMULATOR_SDL is always passed so the library never picks
# SDL up just because it happens to be installed.
vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
    emulator ENABLE_EMULATOR
    emulator-sdl ENABLE_EMULATOR_SDL
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        ${FEATURE_OPTIONS}
)



vcpkg_cmake_install()

# CMake installs headers for both configurations; keep one copy. The Debug
# package config must remain until vcpkg_cmake_config_fixup() has merged it.
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")

vcpkg_copy_pdbs()
vcpkg_cmake_config_fixup(PACKAGE_NAME "rpi-rgb-led-matrix")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/share")

file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYING")
