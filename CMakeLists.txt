cmake_minimum_required(VERSION 3.16)
project(sogou-phosh-ime LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED
    libpinyin
    gtk+-3.0
    gtk-layer-shell-0
    wayland-client
    xkbcommon
    gio-2.0
    gio-unix-2.0
)

add_executable(sogou-phosh-ime
    src/main.cpp
    src/scel_parser.cpp
    src/pinyin_engine.cpp
    src/wayland_bridge.cpp
    src/keyboard_ui.cpp
    protocols/input-method-unstable-v2-protocol.c
    protocols/virtual-keyboard-unstable-v1-protocol.c
)

target_include_directories(sogou-phosh-ime PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols
    ${DEPS_INCLUDE_DIRS}
)

target_link_libraries(sogou-phosh-ime PRIVATE
    ${DEPS_LIBRARIES}
)

target_compile_options(sogou-phosh-ime PRIVATE
    -Wall -Wextra -O2
    ${DEPS_CFLAGS_OTHER}
)

# Unit test for ScelParser & PinyinEngine
add_executable(test_pinyin_scel
    tools/test_pinyin_scel.cpp
    src/scel_parser.cpp
    src/pinyin_engine.cpp
)

target_include_directories(test_pinyin_scel PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${DEPS_INCLUDE_DIRS}
)

target_link_libraries(test_pinyin_scel PRIVATE
    ${DEPS_LIBRARIES}
)

target_compile_options(test_pinyin_scel PRIVATE
    -Wall -Wextra -O2
    ${DEPS_CFLAGS_OTHER}
)

install(TARGETS sogou-phosh-ime RUNTIME DESTINATION bin)
