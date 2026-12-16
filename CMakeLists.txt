cmake_minimum_required(VERSION 3.10)
project(ReplicantX0X VERSION 0.0.3 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(RX_BUILD_APP   "Build the SDL2 handheld application" ON)
option(RX_BUILD_TOOLS "Build headless tools (render + tests)" ON)
option(RX_TARGET_A53  "Tune for Cortex-A53/A55 (RK3566, H700, RK3326)" OFF)

add_compile_options(-Wall -Wextra -Wno-unused-parameter)
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
  add_compile_options(-Wno-format-truncation)
endif()
add_compile_definitions(_POSIX_C_SOURCE=200809L _DEFAULT_SOURCE)
if(RX_TARGET_A53)
  add_compile_options(-mcpu=cortex-a53 -O2 -fno-math-errno)
endif()

# Portable DSP core: no OS, no heap. This is the part that moves to the
# Replicant Card soft-core later.
add_library(rxcore STATIC
  core/rx_math.c
  core/rx_acid.c
  core/rx_drums.c
  core/rx_midi.c
  core/rx_project.c
  core/rx_gen.c
  core/rx_engine.c)
target_include_directories(rxcore PUBLIC core)
target_link_libraries(rxcore PUBLIC m)

add_library(rxio STATIC io/rx_io.c)
target_link_libraries(rxio PUBLIC rxcore)

if(RX_BUILD_TOOLS)
  add_executable(rx_render tools/rx_render.c)
  target_link_libraries(rx_render rxio)
  add_executable(rx_test tools/rx_test.c)
  target_link_libraries(rx_test rxio)
  add_executable(rx_romdump tools/rx_romdump.c)
  target_link_libraries(rx_romdump rxcore)
  add_executable(rx_blade tools/rx_blade.c)
  target_link_libraries(rx_blade rxio)
  enable_testing()
  add_test(NAME core COMMAND rx_test)
endif()

if(RX_BUILD_APP)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(SDL2 REQUIRED sdl2)
  find_package(Threads REQUIRED)
  add_executable(replicantx0x
    platform/linux/main.c
    platform/linux/ui.c
    platform/linux/gfx.c
    platform/linux/input.c
    platform/linux/midi_linux.c)
  target_include_directories(replicantx0x PRIVATE ${SDL2_INCLUDE_DIRS})
  target_compile_options(replicantx0x PRIVATE ${SDL2_CFLAGS_OTHER})
  target_link_libraries(replicantx0x rxio ${SDL2_LDFLAGS} Threads::Threads)
endif()
