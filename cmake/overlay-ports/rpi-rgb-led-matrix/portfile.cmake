vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)

vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO sshcrack/rpi-rgb-led-matrix
    # Brightness compensation (steady brightness) since v0.2.7, faster uploads since v0.2.8.
    REF v0.2.8
    SHA512 6d725425d317b0eb99b7b7aee8b238b69f91bedcefdd74590dac8b9fe1f5461c75b186f430022a328178f8966205453633f4eb1d3a3ac023ed309fdaea420db1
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
