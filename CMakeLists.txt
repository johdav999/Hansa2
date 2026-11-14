cmake_minimum_required(VERSION 3.22)
project(Hansa2 VERSION 0.1.0 LANGUAGES C CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Hansa 2 requires Windows x64 and the MSVC C++ toolchain.")
endif()

set(engine_source "${CMAKE_CURRENT_SOURCE_DIR}/external/WebEngine")
if(NOT EXISTS "${engine_source}/CMakeLists.txt")
  message(FATAL_ERROR "Run git submodule update --init before configuring Hansa 2.")
endif()

set(engine_sdks "${engine_source}/build/dependencies/windows")
set(sdl_sdk "${engine_sdks}/sdl/SDL3-3.4.18")
set(WEBENGINE_DXC_DIR "${engine_sdks}/dxc" CACHE PATH "WebEngine's pinned DXC SDK")
if(NOT EXISTS "${WEBENGINE_DXC_DIR}/bin/x64/dxc.exe" OR NOT EXISTS "${sdl_sdk}/cmake/SDL3Config.cmake")
  message(FATAL_ERROR "Run external/WebEngine/scripts/setup-windows.ps1 before configuring Hansa 2.")
endif()
find_package(SDL3 3.4.18 EXACT CONFIG REQUIRED PATHS "${sdl_sdk}" NO_DEFAULT_PATH)

set(WEBENGINE_BUILD_WINDOWS ON)
set(WEBENGINE_WINDOWS_DAWN OFF)
set(WEBENGINE_WINDOWS_D3D12 ON)
set(BUILD_TESTING OFF)
add_subdirectory("${engine_source}" webengine EXCLUDE_FROM_ALL)

add_executable(Hansa2 src/main.cpp)
target_compile_features(Hansa2 PRIVATE cxx_std_20)
target_compile_options(Hansa2 PRIVATE /W4 /utf-8)
target_link_libraries(Hansa2 PRIVATE WebEngine::Desktop)

add_custom_command(TARGET Hansa2 POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Hansa2>/assets/fonts"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "$<TARGET_FILE:SDL3::SDL3-shared>"
    "${WEBENGINE_DXC_DIR}/bin/x64/dxcompiler.dll"
    "${WEBENGINE_DXC_DIR}/bin/x64/dxil.dll"
    "$<TARGET_FILE_DIR:Hansa2>"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${engine_source}/third_party/noto/NotoSans-Regular.ttf"
    "$<TARGET_FILE_DIR:Hansa2>/assets/fonts"
  VERBATIM)
