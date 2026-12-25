# Touhou 16: Hidden Star in Four Seasons for Nintendo Switch: upstream's
# portable build of the game (upstream/port), with patches/switch.patch and
# the Switch files in src/. Configure with devkitPro's toolchain file
# (scripts/build_switch.sh does).
cmake_minimum_required(VERSION 3.16)
project(th16_switch CXX)

set(TH16_VERSION "1.00a-r1") # the game's version, then the port's

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g") # upstream's RelWithDebInfo

if(NOT NINTENDO_SWITCH)
    message(FATAL_ERROR "This builds the Switch version only: use scripts/build_switch.sh. "
                        "For a PC build, use upstream/port.")
endif()
set(UP "${CMAKE_SOURCE_DIR}/upstream")
if(NOT EXISTS "${UP}/.patched")
    message(FATAL_ERROR "upstream/ is missing: run scripts/fetch_upstream.sh first.")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# Upstream's game and platform layer, except its main() (src/switch_main.cpp
# instead) and its null renderer.
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS "${UP}/src/*.cpp" "${UP}/src/stub/*.cpp")
file(GLOB PORT_SOURCES CONFIGURE_DEPENDS "${UP}/port/src/*.cpp")
list(REMOVE_ITEM PORT_SOURCES "${UP}/port/src/main.cpp" "${UP}/port/src/d3d9_null.cpp")

set(PORTLIBS "${DEVKITPRO}/portlibs/switch")

add_library(th16_game OBJECT ${GAME_SOURCES} ${PORT_SOURCES} src/switch_main.cpp)
target_include_directories(th16_game PUBLIC
    "${UP}/port/include" "${UP}/src" "${UP}/port/src" src
    "${PORTLIBS}/include" "${PORTLIBS}/include/SDL2" "${PORTLIBS}/include/freetype2")
target_compile_definitions(th16_game PUBLIC
    TH16_PORT
    _FILE_OFFSET_BITS=64
    # g++ defines this on Linux, not for newlib (strcasestr in gdi_text.cpp).
    _GNU_SOURCE
    # PNG images (the help manual's pages).
    TH16_PNG
    TH16_SWITCH_VERSION="${TH16_VERSION}")
# Upstream's flags (port/CMakeLists.txt): the semantics the decompiled code
# assumes from MSVC.
target_compile_options(th16_game PRIVATE
    -include "${UP}/port/include/port_prelude.h"
    -fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks -fsigned-char
    # Float results must not depend on the compiler fusing operations (GCC
    # fuses by default on AArch64).
    -ffp-contract=off -fno-fast-math
    -fno-aggressive-loop-optimizations
    -Wall -Wno-unknown-pragmas -Wno-invalid-offsetof -Wno-unused-variable
    -Wno-unused-but-set-variable -Wno-unused-function -Wno-unused-value -Wno-multichar
    -Wno-write-strings -Wno-parentheses -Wno-sign-compare -Wno-missing-braces
    -Wno-char-subscripts -Wno-comment -Wno-switch -Wno-class-memaccess
    -Wno-maybe-uninitialized -Wno-unused-local-typedefs -Wno-narrowing -Wno-psabi)

# CP932 tables for the iconv in src/switch_libc.cpp.
set(CP932_TABLE "${CMAKE_BINARY_DIR}/generated/cp932_table.inc")
add_custom_command(OUTPUT "${CP932_TABLE}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/generated"
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/scripts/gen_cp932.py" "${CP932_TABLE}"
    DEPENDS "${CMAKE_SOURCE_DIR}/scripts/gen_cp932.py"
    COMMENT "Generating CP932 tables" VERBATIM)

add_executable(touhou16 src/switch_libc.cpp src/switch_system.cpp "${CP932_TABLE}")
target_include_directories(touhou16 PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_compile_options(touhou16 PRIVATE -Wall -Wno-unused-parameter)
set_source_files_properties(src/switch_libc.cpp PROPERTIES COMPILE_OPTIONS "-fno-builtin")

# Static libraries: dependents before their dependencies.
target_link_directories(touhou16 PRIVATE "${PORTLIBS}/lib")
target_link_libraries(touhou16 PRIVATE th16_game
    SDL2 EGL glapi drm_nouveau freetype harfbuzz png bz2 z nx m)
# th16.exe's float math (src/switch_libc.cpp).
target_link_options(touhou16 PRIVATE
    -Wl,--wrap=sinf,--wrap=cosf,--wrap=tanf,--wrap=acosf,--wrap=atanf,--wrap=atan2f,--wrap=powf)

# hbmenu shows the Japanese title on Japanese consoles only.
nx_generate_nacp(OUTPUT "${CMAKE_BINARY_DIR}/touhou16-base.nacp"
    NAME "Touhou 16: Hidden Star in Four Seasons"
    AUTHOR "ZUN / Team Shanghai Alice"
    VERSION "${TH16_VERSION}")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/touhou16.nacp"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/nacp_lang.py"
            "${CMAKE_BINARY_DIR}/touhou16-base.nacp" "${CMAKE_BINARY_DIR}/touhou16.nacp"
            --lang Japanese
            --name "東方天空璋　～ Hidden Star in Four Seasons"
            --author "上海アリス幻樂団"
            --fill-empty-name "Touhou 16: Hidden Star in Four Seasons"
            --fill-empty-author "ZUN / Team Shanghai Alice"
    DEPENDS "${CMAKE_BINARY_DIR}/touhou16-base.nacp" "${CMAKE_SOURCE_DIR}/scripts/nacp_lang.py"
    COMMENT "Adding the Japanese title to the NACP" VERBATIM)
nx_create_nro(touhou16
    ICON "${CMAKE_SOURCE_DIR}/platform/switch/icon.jpg"
    NACP "${CMAKE_BINARY_DIR}/touhou16.nacp")
