# CPack pre-build hook (CPACK_PRE_BUILD_SCRIPTS): moves the DWARF debug info of
# every staged ELF file into <package>-debug-symbols.tar.xz, so the Pi package
# only carries code. Function names (.symtab) stay in the package.
#
# The archive has the layout gdb expects below /usr/lib/debug:
#   .build-id/ab/cdef….debug      files with a GNU build ID
#   <install path>.debug          the rest, found through .gnu_debuglink
#
# Inputs: CPACK_TEMPORARY_INSTALL_DIRECTORY (staged files), and from
# CPackConfig.cmake CPACK_LED_MATRIX_OBJCOPY, CPACK_LED_MATRIX_READELF and
# CPACK_LED_MATRIX_SYMBOLS_FILE (absolute path of the archive to write).
cmake_minimum_required(VERSION 3.25)

foreach(required CPACK_TEMPORARY_INSTALL_DIRECTORY CPACK_LED_MATRIX_OBJCOPY
        CPACK_LED_MATRIX_READELF CPACK_LED_MATRIX_SYMBOLS_FILE)
    if(NOT ${required})
        message(FATAL_ERROR "split_debug_symbols: ${required} is not set")
    endif()
endforeach()

set(stage "${CPACK_TEMPORARY_INSTALL_DIRECTORY}")
set(symbols "${stage}-debug-symbols")
file(REMOVE_RECURSE "${symbols}")
file(MAKE_DIRECTORY "${symbols}")

set(split_count 0)
file(GLOB_RECURSE staged_files LIST_DIRECTORIES false "${stage}/*")
foreach(file IN LISTS staged_files)
    if(IS_SYMLINK "${file}")
        continue()
    endif()
    file(READ "${file}" magic LIMIT 4 HEX)
    if(NOT magic STREQUAL "7f454c46")
        continue()
    endif()

    execute_process(COMMAND "${CPACK_LED_MATRIX_READELF}" -SnW "${file}"
        OUTPUT_VARIABLE elf_info COMMAND_ERROR_IS_FATAL ANY)
    if(NOT elf_info MATCHES "\\.debug_info")
        continue()
    endif()

    if(elf_info MATCHES "Build ID: ([0-9a-f][0-9a-f])([0-9a-f]+)")
        set(debug_file "${symbols}/.build-id/${CMAKE_MATCH_1}/${CMAKE_MATCH_2}.debug")
    else()
        file(RELATIVE_PATH install_path "${stage}" "${file}")
        set(debug_file "${symbols}/${install_path}.debug")
    endif()
    get_filename_component(debug_dir "${debug_file}" DIRECTORY)
    file(MAKE_DIRECTORY "${debug_dir}")

    execute_process(COMMAND "${CPACK_LED_MATRIX_OBJCOPY}" --only-keep-debug
        --compress-debug-sections=none "${file}" "${debug_file}" COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${CPACK_LED_MATRIX_OBJCOPY}" --strip-debug
        "--add-gnu-debuglink=${debug_file}" "${file}" COMMAND_ERROR_IS_FATAL ANY)
    math(EXPR split_count "${split_count} + 1")
endforeach()

# Every generator stages and strips its own copy; the symbols are the same.
if(split_count GREATER 0)
    file(REMOVE "${CPACK_LED_MATRIX_SYMBOLS_FILE}")
    execute_process(COMMAND "${CMAKE_COMMAND}" -E tar cJf "${CPACK_LED_MATRIX_SYMBOLS_FILE}" .
        WORKING_DIRECTORY "${symbols}" COMMAND_ERROR_IS_FATAL ANY)
endif()
file(REMOVE_RECURSE "${symbols}")
message(STATUS "Moved the debug info of ${split_count} files to ${CPACK_LED_MATRIX_SYMBOLS_FILE}")
