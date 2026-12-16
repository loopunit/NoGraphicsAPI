include(NoGraphicsAPI_slang.cmake)

add_library(NoGraphicsAPI_example_support STATIC
    common/example_support.cpp
    common/example_support.hpp
)
if(APPLE)
    target_sources(NoGraphicsAPI_example_support PRIVATE common/example_window_macos.mm)
    target_link_libraries(NoGraphicsAPI_example_support PRIVATE "-framework AppKit" "-framework QuartzCore")
    target_compile_options(NoGraphicsAPI_example_support PRIVATE -fno-objc-arc)
elseif(WIN32)
    target_sources(NoGraphicsAPI_example_support PRIVATE common/example_window_win32.cpp)
elseif(LINUX)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
    pkg_get_variable(WAYLAND_CLIENT_PATH wayland-client pkgdatadir)
    pkg_get_variable(WAYLAND_INCLUDE_DIRS wayland-client includedir)

    pkg_check_modules(WAYLAND_SCANNER REQUIRED wayland-scanner)
    pkg_get_variable(WAYLAND_SCANNER_EXECUTABLE wayland-scanner wayland_scanner)
    pkg_get_variable(WAYLAND_SCANNER_PATH wayland-scanner pkgdatadir)

    pkg_check_modules(WAYLAND_PROTOCOLS REQUIRED wayland-protocols)
    pkg_get_variable(WAYLAND_PROTOCOLS_PATH wayland-protocols pkgdatadir)

    # Note: the scanner path is what works on nixos (and probably in devenv on other distros)
    if (EXISTS ${WAYLAND_SCANNER_PATH}/wayland.xml)
        set(WAYLAND_CODE_PROTOCOL ${WAYLAND_SCANNER_PATH}/wayland.xml)
    else()
        set(WAYLAND_CODE_PROTOCOL ${WAYLAND_CLIENT_PATH}/wayland.xml)
    endif()

    set(XDG_SHELL_PROTOCOL ${WAYLAND_PROTOCOLS_PATH}/stable/xdg-shell/xdg-shell.xml)
    set(XDG_DECORATION_PROTOCOL ${WAYLAND_PROTOCOLS_PATH}/unstable/xdg-decoration/xdg-decoration-unstable-v1.xml)

    message(DEBUG "WAYLAND_SCANNER_PATH = ${WAYLAND_SCANNER_PATH}")
    message(DEBUG "WAYLAND_SCANNER_EXECUTABLE = ${WAYLAND_SCANNER_EXECUTABLE}")
    message(DEBUG "WAYLAND_CLIENT_PATH = ${WAYLAND_CLIENT_PATH}")
    message(DEBUG "WAYLAND_PROTOCOLS_PATH = ${WAYLAND_PROTOCOLS_PATH}")

    add_custom_command(COMMENT "Generating wayland client protocol dispatch data"
                      OUTPUT wayland-client.c
                      COMMAND ${WAYLAND_SCANNER_EXECUTABLE}
                              private-code
                              ${WAYLAND_CODE_PROTOCOL}
                              ${CMAKE_CURRENT_BINARY_DIR}/wayland-client.c
                      MAIN_DEPENDENCY ${WAYLAND_CODE_PROTOCOL}
                      DEPENDS ${WAYLAND_CODE_PROTOCOL} ${WAYLAND_SCANNER_EXECUTABLE})

    add_custom_command(COMMENT "Generating xdg-shell protocol dispatch data"
                       OUTPUT xdg-shell-code.c
                       COMMAND ${WAYLAND_SCANNER_EXECUTABLE}
                               private-code
                               ${XDG_SHELL_PROTOCOL}
                               ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-code.c
                       MAIN_DEPENDENCY ${XDG_SHELL_PROTOCOL}
                       DEPENDS ${XDG_SHELL_PROTOCOL} ${WAYLAND_SCANNER_EXECUTABLE})

    add_custom_command(COMMENT "Generating xdg-shell protocol header"
                       OUTPUT xdg-shell-client-header.h
                       COMMAND ${WAYLAND_SCANNER_EXECUTABLE}
                               client-header
                               ${XDG_SHELL_PROTOCOL}
                               ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-client-header.h
                       MAIN_DEPENDENCY ${XDG_SHELL_PROTOCOL}
                       DEPENDS ${XDG_SHELL_PROTOCOL} ${WAYLAND_SCANNER_EXECUTABLE})

    add_custom_command(COMMENT "Generating xdg-decoration protocol dispatch data"
                       OUTPUT xdg-decoration-code.c
                       COMMAND ${WAYLAND_SCANNER_EXECUTABLE}
                               private-code
                               ${XDG_DECORATION_PROTOCOL}
                               ${CMAKE_CURRENT_BINARY_DIR}/xdg-decoration-code.c
                       MAIN_DEPENDENCY ${XDG_DECORATION_PROTOCOL}
                       DEPENDS ${XDG_DECORATION_PROTOCOL} ${WAYLAND_SCANNER_EXECUTABLE})

    add_custom_command(COMMENT "Generating xdg-decoration protocol header"
                       OUTPUT xdg-decoration-client-header.h
                       COMMAND ${WAYLAND_SCANNER_EXECUTABLE}
                               client-header
                               ${XDG_DECORATION_PROTOCOL}
                               ${CMAKE_CURRENT_BINARY_DIR}/xdg-decoration-client-header.h
                       MAIN_DEPENDENCY ${XDG_DECORATION_PROTOCOL}
                       DEPENDS ${XDG_DECORATION_PROTOCOL} ${WAYLAND_SCANNER_EXECUTABLE})

    set(WAYLAND_ADDITIONAL_SOURCES
                       ${CMAKE_CURRENT_BINARY_DIR}/wayland-client.c
                       ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-code.c
                       ${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-client-header.h
                       ${CMAKE_CURRENT_BINARY_DIR}/xdg-decoration-code.c
                       ${CMAKE_CURRENT_BINARY_DIR}/xdg-decoration-client-header.h
                       common/example_window_wayland.cpp)

    target_sources(NoGraphicsAPI_example_support PRIVATE ${WAYLAND_ADDITIONAL_SOURCES})
    target_include_directories(NoGraphicsAPI_example_support PUBLIC "${CMAKE_CURRENT_BINARY_DIR}")
else()
endif()
NoGraphicsAPI_disable_exceptions(NoGraphicsAPI_example_support)
target_link_libraries(NoGraphicsAPI_example_support PUBLIC NoGraphicsAPI::NoGraphicsAPI wayland-client)
target_include_directories(NoGraphicsAPI_example_support PUBLIC common)
if(WIN32)
    target_link_libraries(NoGraphicsAPI_example_support PUBLIC user32)
    target_compile_definitions(NoGraphicsAPI_example_support PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

add_subdirectory(triangle)
add_subdirectory(cube)
add_subdirectory(deferred_renderer)

function(NoGraphicsAPI_make_release_gui target)
    if(WIN32)
        set_target_properties(${target} PROPERTIES
            WIN32_EXECUTABLE "$<$<CONFIG:Release>:TRUE>"
        )
        target_link_options(${target} PRIVATE
            "$<$<CONFIG:Release>:/ENTRY:mainCRTStartup>"
        )
    endif()
endfunction()

NoGraphicsAPI_make_release_gui(example_triangle)
NoGraphicsAPI_make_release_gui(example_cube)
NoGraphicsAPI_make_release_gui(example_deferred_renderer)
