cmake_minimum_required(VERSION 3.22)
project(air_swing LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# NDK baru: fmt 11.2.0 butuh malloc/free dari stdlib.h
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include stdlib.h>")

include(FetchContent)
FetchContent_Declare(
  preloader
  GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
  GIT_TAG cc08b40a31471d3e2dedb267f5f17b28da2b0604)
FetchContent_MakeAvailable(preloader)

add_library(air_swing SHARED src/AirSwingMod.cpp)
target_link_libraries(air_swing PRIVATE preloader log)
target_link_options(air_swing PRIVATE -Wl,-z,max-page-size=16384)

# .levipack = zip berisi folder air_swing/{manifest.json, libair_swing.so}
set(PACK ${CMAKE_BINARY_DIR}/pack)
add_custom_command(TARGET air_swing POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory ${PACK}/air_swing
  COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:air_swing> ${CMAKE_SOURCE_DIR}/manifest.json ${PACK}/air_swing
  COMMAND ${CMAKE_COMMAND} -E chdir ${PACK} ${CMAKE_COMMAND} -E tar cf ${CMAKE_BINARY_DIR}/air_swing.levipack --format=zip air_swing)
