# Tests of the Switch-only code on a PC, without game data (x86-64 Linux):
#   cmake -S tests -B /tmp/th16-tests && cmake --build /tmp/th16-tests
#   ctest --test-dir /tmp/th16-tests
# Needs upstream/ (scripts/fetch_upstream.sh), SDL2, FreeType, Python 3 and
# a Noto CJK font (standing in for the Switch's system font).
cmake_minimum_required(VERSION 3.16)
project(th16_switch_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(UP "${ROOT}/upstream")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(SDL2 REQUIRED CONFIG)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)

set(CP932_TABLE "${CMAKE_BINARY_DIR}/generated/cp932_table.inc")
add_custom_command(OUTPUT "${CP932_TABLE}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/generated"
    COMMAND ${Python3_EXECUTABLE} "${ROOT}/scripts/gen_cp932.py" "${CP932_TABLE}"
    DEPENDS "${ROOT}/scripts/gen_cp932.py" VERBATIM)
add_custom_target(cp932_table DEPENDS "${CP932_TABLE}")

# iconv against glibc's CP932, with the Switch's renamed out of the way.
add_library(switch_iconv OBJECT "${ROOT}/src/switch_libc.cpp")
add_dependencies(switch_iconv cp932_table)
target_include_directories(switch_iconv PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_compile_definitions(switch_iconv PRIVATE
    iconv_open=switch_iconv_open iconv=switch_iconv iconv_close=switch_iconv_close)
add_executable(iconv_test iconv_test.cpp $<TARGET_OBJECTS:switch_iconv>)

# The fsincos stand-ins against the x87 instruction.
add_executable(fpu_test fpu_test.cpp)
target_include_directories(fpu_test PRIVATE "${UP}/port/include")
target_compile_definitions(fpu_test PRIVATE __SWITCH__)
target_compile_options(fpu_test PRIVATE -ffp-contract=off -fno-fast-math)

# The platform layer's Switch code paths: threads, pad, text, message box.
add_executable(switch_port_test switch_port_test.cpp "${ROOT}/src/switch_libc.cpp"
    "${UP}/port/src/crt_compat.cpp" "${UP}/port/src/win32_kernel.cpp" "${UP}/port/src/win32_thread.cpp"
    "${UP}/port/src/win32_user.cpp" "${UP}/port/src/win32_misc.cpp" "${UP}/port/src/port_vfs.cpp"
    "${UP}/port/src/port_text.cpp" "${UP}/port/src/input_sdl.cpp" "${UP}/port/src/dinput_sdl.cpp"
    "${UP}/port/src/gdi_text.cpp")
add_dependencies(switch_port_test cp932_table)
target_include_directories(switch_port_test PRIVATE "${UP}/port/include" "${UP}/port/src" "${ROOT}/src"
    "${CMAKE_BINARY_DIR}/generated")
target_compile_definitions(switch_port_test PRIVATE __SWITCH__ TH16_PORT _FILE_OFFSET_BITS=64)
target_compile_options(switch_port_test PRIVATE
    -include "${UP}/port/include/port_prelude.h" -fsigned-char -ffp-contract=off -Wall -Wno-unknown-pragmas)
find_package(Threads REQUIRED)
target_link_libraries(switch_port_test PRIVATE SDL2::SDL2 PkgConfig::FREETYPE Threads::Threads m)

add_executable(frame_pacing_test frame_pacing_test.cpp)
target_include_directories(frame_pacing_test PRIVATE "${ROOT}/src")

enable_testing()
add_test(NAME frame_pacing COMMAND frame_pacing_test)
add_test(NAME iconv COMMAND iconv_test)
add_test(NAME fpu COMMAND fpu_test)
add_test(NAME switch_port COMMAND switch_port_test "${CMAKE_BINARY_DIR}/switch_port_work")
set_tests_properties(switch_port PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_JOYSTICK_HIDAPI=0")
