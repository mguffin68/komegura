cmake_minimum_required(VERSION 3.21)
project(komegura VERSION 0.1.10 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Network DBus OpenGL)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

add_executable(komegura
  src/main.cpp
  src/theme.cpp src/theme.h
  src/palette.cpp src/palette.h
  src/api.cpp src/api.h
  src/mpvconfig.cpp src/mpvconfig.h
  src/mpvitem.cpp src/mpvitem.h
  src/hdr.cpp src/hdr.h
  src/playback.cpp src/playback.h
  src/mpris.cpp src/mpris.h
  qml/qml.qrc
)
target_compile_definitions(komegura PRIVATE APP_VERSION="${PROJECT_VERSION}" QT_NO_CAST_FROM_BYTEARRAY)
target_compile_options(komegura PRIVATE -Wall -Wextra)
target_link_libraries(komegura PRIVATE
  Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::DBus Qt6::OpenGL PkgConfig::MPV)

# HDR video needs Wayland. Without these parts it is converted, as elsewhere.
enable_language(C)
pkg_check_modules(WAYLAND IMPORTED_TARGET wayland-client wayland-egl egl)
find_program(WAYLAND_SCANNER wayland-scanner)
if(WAYLAND_FOUND AND WAYLAND_SCANNER)
  foreach(protocol color-management-v1 viewporter)
    set(xml ${CMAKE_CURRENT_SOURCE_DIR}/protocols/${protocol}.xml)
    set(header ${CMAKE_CURRENT_BINARY_DIR}/${protocol}-client-protocol.h)
    set(code ${CMAKE_CURRENT_BINARY_DIR}/${protocol}-protocol.c)
    add_custom_command(OUTPUT ${header} COMMAND ${WAYLAND_SCANNER} client-header ${xml} ${header} DEPENDS ${xml})
    add_custom_command(OUTPUT ${code} COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${code} DEPENDS ${xml})
    target_sources(komegura PRIVATE ${header} ${code})
  endforeach()
  target_include_directories(komegura PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_compile_definitions(komegura PRIVATE KOMEGURA_WAYLAND)
  target_link_libraries(komegura PRIVATE PkgConfig::WAYLAND)
else()
  message(STATUS "Building without HDR output: wayland-client, wayland-egl, egl or wayland-scanner is missing")
endif()

include(GNUInstallDirs)
install(TARGETS komegura RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/komegura.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/komegura.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

option(BUILD_TESTING "Build the unit tests" ON)
if(BUILD_TESTING)
  enable_testing()
  find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
  add_executable(tst_palette tests/tst_palette.cpp src/palette.cpp src/palette.h)
  target_include_directories(tst_palette PRIVATE src)
  target_link_libraries(tst_palette PRIVATE Qt6::Test Qt6::Gui)
  add_test(NAME palette COMMAND tst_palette)
  add_executable(tst_api tests/tst_api.cpp src/api.cpp src/api.h)
  target_include_directories(tst_api PRIVATE src)
  target_compile_definitions(tst_api PRIVATE APP_VERSION="${PROJECT_VERSION}")
  target_link_libraries(tst_api PRIVATE Qt6::Test Qt6::Gui Qt6::Qml Qt6::Network)
  add_test(NAME api COMMAND tst_api)
  add_executable(tst_mpvconfig tests/tst_mpvconfig.cpp src/mpvconfig.cpp src/mpvconfig.h)
  target_include_directories(tst_mpvconfig PRIVATE src)
  target_link_libraries(tst_mpvconfig PRIVATE Qt6::Test Qt6::Core PkgConfig::MPV)
  add_test(NAME mpvconfig COMMAND tst_mpvconfig)
endif()
