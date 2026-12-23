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

  add_executable(Shittim-Chest-Studio WIN32
    src/main.cpp
    src/StudioApp.cpp
    src/LibraryScanner.cpp
    src/DevSaveBridge.cpp
    src/WallpaperExporter.cpp
    src/WallpaperHost.cpp
    src/ProjectProperties.cpp
    src/PropertiesDialog.cpp
    src/platform/StudioPlatform.cpp
    resources/app.rc
  )
  target_include_directories(Shittim-Chest-Studio PRIVATE
    src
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
    "${WEBVIEW2_DIR}/build/native/x64/WebView2LoaderStatic.lib"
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
