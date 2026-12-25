cmake_minimum_required(VERSION 3.25)
project(Shittim-Chest-Studio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(nlohmann_json)

if(WIN32)
  set(WEBVIEW2_VERSION "1.0.2903.40")
  set(WEBVIEW2_DIR "${CMAKE_BINARY_DIR}/webview2")
  set(WEBVIEW2_NUPKG "${CMAKE_BINARY_DIR}/webview2.${WEBVIEW2_VERSION}.nupkg")

  if(NOT EXISTS "${WEBVIEW2_DIR}/build/native/include/WebView2.h")
    message(STATUS "Downloading Microsoft.Web.WebView2 ${WEBVIEW2_VERSION}...")
    file(DOWNLOAD
      "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${WEBVIEW2_VERSION}"
      "${WEBVIEW2_NUPKG}"
      STATUS WEBVIEW2_DL_STATUS
      SHOW_PROGRESS
    )
    list(GET WEBVIEW2_DL_STATUS 0 WEBVIEW2_DL_CODE)
    if(NOT WEBVIEW2_DL_CODE EQUAL 0)
      list(GET WEBVIEW2_DL_STATUS 1 WEBVIEW2_DL_MSG)
      message(FATAL_ERROR "Failed to download WebView2 NuGet package: ${WEBVIEW2_DL_MSG}")
    endif()
    file(MAKE_DIRECTORY "${WEBVIEW2_DIR}")
    file(ARCHIVE_EXTRACT INPUT "${WEBVIEW2_NUPKG}" DESTINATION "${WEBVIEW2_DIR}")
  endif()

  add_library(bafx_fx_core STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/src/theme_color.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/src/unity_bloom.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/src/unity_ring_mesh.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/src/unity_trail_mesh.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/src/simulation.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/src/simulation_runtime.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/src/packed_fx_textures.cpp"
  )
  target_include_directories(bafx_fx_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/third_party/bafx/include"
  )
  target_compile_features(bafx_fx_core PUBLIC cxx_std_20)
  if(MSVC)
    target_compile_options(bafx_fx_core PRIVATE /W0 /utf-8)
  endif()

  set(STUDIO_CLICKFX_SHADER "${CMAKE_CURRENT_SOURCE_DIR}/../player/shaders/click_fx_d3d11.hlsl")
  set(STUDIO_EMBEDDED_SHADERS_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedShaders.h")
  add_custom_command(
    OUTPUT "${STUDIO_EMBEDDED_SHADERS_HEADER}"
    COMMAND "${CMAKE_COMMAND}"
      -DSHADER_FILE="${STUDIO_CLICKFX_SHADER}"
      -DOUT_HEADER="${STUDIO_EMBEDDED_SHADERS_HEADER}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedClickFxShader.cmake"
    DEPENDS "${STUDIO_CLICKFX_SHADER}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedClickFxShader.cmake"
    COMMENT "Embedding click_fx_d3d11.hlsl into EmbeddedShaders.h"
  )
  add_custom_target(studio_embed_clickfx_shader DEPENDS "${STUDIO_EMBEDDED_SHADERS_HEADER}")

  add_executable(Shittim-Chest-Studio WIN32
    src/main.cpp
    src/StudioApp.cpp
    src/StudioClickFxOverlay.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src/gfx/ClickFxD3D11.cpp"
    src/LibraryScanner.cpp
    src/DevSaveBridge.cpp
    src/WallpaperExporter.cpp
    src/WallpaperHost.cpp
    src/ProjectProperties.cpp
    src/PropertiesDialog.cpp
    src/platform/StudioPlatform.cpp
    resources/app.rc
  )
  add_dependencies(Shittim-Chest-Studio studio_embed_clickfx_shader)
  target_include_directories(Shittim-Chest-Studio PRIVATE
    src
    "${CMAKE_CURRENT_SOURCE_DIR}/../player/src"
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    "${WEBVIEW2_DIR}/build/native/include"
  )
  target_compile_definitions(Shittim-Chest-Studio PRIVATE
    UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
  )
  if(MSVC)
    target_compile_options(Shittim-Chest-Studio PRIVATE /utf-8 /W4)
  endif()
  target_link_libraries(Shittim-Chest-Studio PRIVATE
    nlohmann_json::nlohmann_json
    bafx_fx_core
    "${WEBVIEW2_DIR}/build/native/x64/WebView2LoaderStatic.lib"
    d3d11
    dxgi
    dcomp
    d3dcompiler
    shlwapi
    ole32
    comdlg32
    comctl32
    shell32
    gdi32
    user32
    dwmapi
    advapi32
    version
    wtsapi32
  )
  add_custom_command(TARGET Shittim-Chest-Studio POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Shittim-Chest-Studio>/shaders"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      "${STUDIO_CLICKFX_SHADER}"
      "$<TARGET_FILE_DIR:Shittim-Chest-Studio>/shaders/click_fx_d3d11.hlsl"
    COMMENT "Copying click_fx_d3d11.hlsl alongside Shittim-Chest-Studio.exe"
  )
else()
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(GTK4 gtk4)
    pkg_check_modules(WEBKIT webkitgtk-6.0)
  endif()

  if(GTK4_FOUND AND WEBKIT_FOUND)
    add_executable(Shittim-Chest-Studio
      src/main_linux.cpp
      src/linux/LinuxStudioApp.cpp
      src/linux/LinuxWallpaperHost.cpp
      src/LibraryScanner.cpp
      src/DevSaveBridge.cpp
      src/WallpaperExporter.cpp
      src/ProjectProperties.cpp
      src/platform/StudioPlatform.cpp
    )
    target_include_directories(Shittim-Chest-Studio PRIVATE
      src
      ${GTK4_INCLUDE_DIRS}
      ${WEBKIT_INCLUDE_DIRS}
    )
    target_compile_options(Shittim-Chest-Studio PRIVATE
      -Wall -Wextra
      ${GTK4_CFLAGS_OTHER}
      ${WEBKIT_CFLAGS_OTHER}
    )
    target_link_directories(Shittim-Chest-Studio PRIVATE
      ${GTK4_LIBRARY_DIRS}
      ${WEBKIT_LIBRARY_DIRS}
    )
    target_link_libraries(Shittim-Chest-Studio PRIVATE
      nlohmann_json::nlohmann_json
      ${GTK4_LIBRARIES}
      ${WEBKIT_LIBRARIES}
      pthread
    )
  else()
    message(STATUS "GTK4 or WebKitGTK 6.0 not found; skipping Shittim-Chest-Studio Linux GUI target.")
  endif()
endif()

add_executable(studio_tests
  tests/smoke_test.cpp
  src/LibraryScanner.cpp
  src/DevSaveBridge.cpp
  src/WallpaperExporter.cpp
  src/ProjectProperties.cpp
  src/platform/StudioPlatform.cpp
)
target_include_directories(studio_tests PRIVATE src)
target_link_libraries(studio_tests PRIVATE
  nlohmann_json::nlohmann_json
)
if(WIN32)
  target_compile_definitions(studio_tests PRIVATE
    UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
  )
  target_link_libraries(studio_tests PRIVATE
    shlwapi
    ole32
    shell32
  )
endif()
if(MSVC)
  target_compile_options(studio_tests PRIVATE /utf-8 /W4)
else()
  target_compile_options(studio_tests PRIVATE -Wall -Wextra)
endif()
