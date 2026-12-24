# Builds the web UI into react-web/dist unless SKIP_WEB_BUILD is set.
if(NOT SKIP_WEB_BUILD AND NOT ENABLE_DESKTOP)
    # Check for Node.js
    find_program(NODEJS node)
    if(NOT NODEJS)
        message(FATAL_ERROR "Node.js not found! Please install Node.js.")
    endif()

    # Check for pnpm
    find_program(PNPM pnpm)
    if(NOT PNPM)
        message(FATAL_ERROR "pnpm not found! Please install pnpm.")
    endif()

    # Install React web dependencies
    add_custom_target(react_web_install ALL
        COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/install_deps.sh"
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        COMMENT "Installing React web dependencies"
    )

    # Build web version, depends on install
    add_custom_target(react_web_build ALL
        COMMAND ${PNPM} run build
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/react-web
        COMMENT "Building React web version"
        DEPENDS react_web_install
    )

    # Make main target depend on react_web_build
    add_dependencies(${PROJECT_NAME} react_web_build)
endif()
