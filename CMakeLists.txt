cmake_minimum_required(VERSION 3.21)
project(komegura VERSION 0.1.6 LANGUAGES CXX)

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
  src/playback.cpp src/playback.h
  src/mpris.cpp src/mpris.h
  qml/qml.qrc
)
target_compile_definitions(komegura PRIVATE APP_VERSION="${PROJECT_VERSION}" QT_NO_CAST_FROM_BYTEARRAY)
target_compile_options(komegura PRIVATE -Wall -Wextra)
target_link_libraries(komegura PRIVATE
  Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::DBus Qt6::OpenGL PkgConfig::MPV)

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
