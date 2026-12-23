cmake_minimum_required(VERSION 3.20)
project(lyte VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)

option(LYTE_BUILD_TESTS "Build Qt6::Test offscreen test suite" ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Gui Core DBus)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MD4C_HTML REQUIRED IMPORTED_TARGET md4c-html)

add_library(lyte_core STATIC
    src/theme.hpp
    src/theme.cpp
    src/markdown.hpp
    src/markdown.cpp
    src/editor.hpp
    src/editor.cpp
    src/window.hpp
    src/window.cpp
)

target_include_directories(lyte_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(lyte_core PUBLIC LYTE_VERSION="${PROJECT_VERSION}")
target_link_libraries(lyte_core PUBLIC
    Qt6::Widgets
    Qt6::Gui
    Qt6::Core
    Qt6::DBus
    PkgConfig::MD4C_HTML
)
target_compile_options(lyte_core PRIVATE -O2 -Wall -Wextra -Werror)

add_executable(lyte src/main.cpp)
target_link_libraries(lyte PRIVATE lyte_core)
target_compile_options(lyte PRIVATE -O2 -Wall -Wextra -Werror)

install(TARGETS lyte
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES assets/lyte.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)
install(FILES assets/lyte.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)

if(LYTE_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(test_lyte_core tests/test_lyte_core.cpp)
    target_link_libraries(test_lyte_core PRIVATE lyte_core Qt6::Test)
    target_compile_options(test_lyte_core PRIVATE -O2 -Wall -Wextra -Werror)
    add_test(NAME test_lyte_core COMMAND test_lyte_core)
    set_tests_properties(test_lyte_core PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;WAYLAND_DISPLAY=;DISPLAY="
    )

    add_executable(test_lyte_window tests/test_lyte_window.cpp)
    target_link_libraries(test_lyte_window PRIVATE lyte_core Qt6::Test)
    target_compile_options(test_lyte_window PRIVATE -O2 -Wall -Wextra -Werror)
    add_test(NAME test_lyte_window COMMAND test_lyte_window)
    set_tests_properties(test_lyte_window PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;WAYLAND_DISPLAY=;DISPLAY="
    )

    add_executable(test_lyte_cli tests/test_lyte_cli.cpp)
    target_link_libraries(test_lyte_cli PRIVATE lyte_core Qt6::Test)
    target_compile_definitions(test_lyte_cli PRIVATE LYTE_BINARY_PATH="$<TARGET_FILE:lyte>")
    target_compile_options(test_lyte_cli PRIVATE -O2 -Wall -Wextra -Werror)
    add_dependencies(test_lyte_cli lyte)
    add_test(NAME test_lyte_cli COMMAND test_lyte_cli)
    set_tests_properties(test_lyte_cli PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;WAYLAND_DISPLAY=;DISPLAY="
    )
endif()

set(CPACK_PACKAGE_NAME "lyte")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight native Qt6 + md4c text and Markdown editor")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/mqrkin/lyte")
set(CPACK_PACKAGE_CONTACT "mqrkin")
set(CPACK_STRIP_FILES ON)
set(CPACK_DEBIAN_PACKAGE_SECTION "editors")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "MIT")
set(CPACK_RPM_PACKAGE_GROUP "Applications/Editors")
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    "/usr/share/applications"
    "/usr/share/icons"
    "/usr/share/icons/hicolor"
    "/usr/share/icons/hicolor/scalable"
    "/usr/share/icons/hicolor/scalable/apps"
)

find_program(DPKG_SHLIBDEPS dpkg-shlibdeps)
if(DPKG_SHLIBDEPS)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
else()
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt6widgets6t64 | libqt6widgets6, libqt6gui6t64 | libqt6gui6, libqt6core6t64 | libqt6core6, libqt6dbus6t64 | libqt6dbus6, libmd4c-html0")
endif()
include(CPack)
