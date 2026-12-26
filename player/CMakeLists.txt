cmake_minimum_required(VERSION 3.24)
project(BA-L2D-Windows VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)
if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
endif()

# ------------------------------------------------------------------------------
# 1. SDL3 (Windowing & Input)
# ------------------------------------------------------------------------------
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.2.8
    GIT_SHALLOW    TRUE
)

# ------------------------------------------------------------------------------
# 2. Official spine-cpp 4.2 (EsotericSoftware/spine-runtimes branch 4.2)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    spine_runtimes
    GIT_REPOSITORY https://github.com/EsotericSoftware/spine-runtimes.git
    GIT_TAG        4.2
    GIT_SHALLOW    TRUE
)

# ------------------------------------------------------------------------------
# 3. Dear ImGui (HUD & DevTools)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.91.9
    GIT_SHALLOW    TRUE
)

# ------------------------------------------------------------------------------
# 4. nlohmann/json (info.json / playRule.json / subtitles.json / effects/*.json)
# ------------------------------------------------------------------------------
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)

# ------------------------------------------------------------------------------
# 5. stb (stb_image.h for PNG atlases + stb_vorbis.c for Ogg Vorbis)
# ------------------------------------------------------------------------------
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE
)

# ------------------------------------------------------------------------------
# 6. miniaudio + Ogg Opus (libogg + libopus + opusfile) for BA .ogg BGM & Voice
# ------------------------------------------------------------------------------
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        0.11.21
    GIT_SHALLOW    TRUE
)

set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(INSTALL_DOCS OFF CACHE BOOL "" FORCE)
set(INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(INSTALL_CMAKE_PACKAGE_MODULE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    libogg
    GIT_REPOSITORY https://github.com/xiph/ogg.git
    GIT_TAG        v1.3.5
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES ""
)

set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
set(OPUS_BUILD_SHARED_LIBRARY OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    libopus
    GIT_REPOSITORY https://github.com/xiph/opus.git
    GIT_TAG        v1.5.2
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES ""
)

FetchContent_Declare(
    opusfile
    GIT_REPOSITORY https://github.com/xiph/opusfile.git
    GIT_TAG        v0.12
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES ""
)

FetchContent_MakeAvailable(SDL3 nlohmann_json libogg libopus)
FetchContent_Populate(spine_runtimes)
if(WIN32)
    FetchContent_Populate(imgui)
endif()
FetchContent_Populate(stb)
FetchContent_Populate(miniaudio)
FetchContent_Populate(opusfile)

# ------------------------------------------------------------------------------
# Build opusfile static library (local file decoding only, no OpenSSL)
# ------------------------------------------------------------------------------
add_library(opusfile_lib STATIC
    "${opusfile_SOURCE_DIR}/src/info.c"
    "${opusfile_SOURCE_DIR}/src/internal.c"
    "${opusfile_SOURCE_DIR}/src/opusfile.c"
    "${opusfile_SOURCE_DIR}/src/stream.c"
)
target_include_directories(opusfile_lib PUBLIC
    "${opusfile_SOURCE_DIR}/include"
    "${libopus_SOURCE_DIR}/include"
    "${libogg_SOURCE_DIR}/include"
    "${libogg_BINARY_DIR}/include"
)
target_link_libraries(opusfile_lib PUBLIC opus ogg)
if(MSVC)
    target_compile_options(opusfile_lib PRIVATE /W0)
endif()

# ------------------------------------------------------------------------------
# Build spine-cpp 4.2 static library directly
# ------------------------------------------------------------------------------
file(GLOB_RECURSE SPINE_CPP_SOURCES
    "${spine_runtimes_SOURCE_DIR}/spine-cpp/spine-cpp/src/spine/*.cpp"
)
if(NOT SPINE_CPP_SOURCES)
    file(GLOB_RECURSE SPINE_CPP_SOURCES
        "${spine_runtimes_SOURCE_DIR}/spine-cpp/src/spine/*.cpp"
    )
    set(SPINE_CPP_INCLUDE_DIR "${spine_runtimes_SOURCE_DIR}/spine-cpp/include")
else()
    set(SPINE_CPP_INCLUDE_DIR "${spine_runtimes_SOURCE_DIR}/spine-cpp/spine-cpp/include")
endif()

add_library(spine_cpp STATIC ${SPINE_CPP_SOURCES})
target_include_directories(spine_cpp PUBLIC "${SPINE_CPP_INCLUDE_DIR}")
if(MSVC)
    target_compile_options(spine_cpp PRIVATE /W0)
endif()

# ------------------------------------------------------------------------------
# Build Dear ImGui static library (Windows D3D11 DevTools only)
# ------------------------------------------------------------------------------
if(WIN32)
    add_library(imgui_lib STATIC
        "${imgui_SOURCE_DIR}/imgui.cpp"
        "${imgui_SOURCE_DIR}/imgui_draw.cpp"
        "${imgui_SOURCE_DIR}/imgui_tables.cpp"
        "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp"
    )
    target_include_directories(imgui_lib PUBLIC
        "${imgui_SOURCE_DIR}"
        "${imgui_SOURCE_DIR}/backends"
    )
    target_link_libraries(imgui_lib PUBLIC SDL3::SDL3-static d3d11)
endif()

# ------------------------------------------------------------------------------
# Authentic CialloKing/ba-click-fx-desktop FX Core (GPL-2.0, no overlay/WGC/DComp/Spout2)
# ------------------------------------------------------------------------------
add_library(bafx_fx_core STATIC
    src/third_party/bafx/src/theme_color.cpp
    src/third_party/bafx/src/unity_bloom.cpp
    src/third_party/bafx/src/unity_ring_mesh.cpp
    src/third_party/bafx/src/unity_trail_mesh.cpp
    src/third_party/bafx/src/simulation.cpp
    src/third_party/bafx/src/simulation_runtime.cpp
    src/third_party/bafx/src/packed_fx_textures.cpp
)
target_include_directories(bafx_fx_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src/third_party/bafx/include"
)
target_compile_features(bafx_fx_core PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(bafx_fx_core PRIVATE /W0 /utf-8)
endif()

# ------------------------------------------------------------------------------
# Embedded HLSL Shaders + Optional SPIR-V Compilation
# ------------------------------------------------------------------------------
set(BA_SHADER_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/spine.hlsl"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/subtitle.hlsl"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/click_fx.hlsl"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/postprocess.hlsl"
    "${CMAKE_CURRENT_SOURCE_DIR}/shaders/vfx_layers.hlsl"
)
set(BA_EMBEDDED_SHADERS_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedShaders.h")
add_custom_command(
    OUTPUT "${BA_EMBEDDED_SHADERS_HEADER}"
    COMMAND ${CMAKE_COMMAND}
        -DSHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
        -DOUT_HEADER="${BA_EMBEDDED_SHADERS_HEADER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedShaders.cmake"
    DEPENDS ${BA_SHADER_FILES} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedShaders.cmake"
    COMMENT "Embedding HLSL shaders into EmbeddedShaders.h"
)
add_custom_target(ba_embed_shaders DEPENDS "${BA_EMBEDDED_SHADERS_HEADER}")

find_program(DXC_EXECUTABLE
    NAMES dxc
    HINTS
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/dxc/bin/x64"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/dxc/bin"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/linux_dxc/bin"
        "$ENV{VULKAN_SDK}/bin"
    NO_DEFAULT_PATH
)
if(NOT DXC_EXECUTABLE)
    find_program(DXC_EXECUTABLE NAMES dxc)
endif()

set(_ba_dxc_has_spirv OFF)
if(DXC_EXECUTABLE)
    execute_process(
        COMMAND "${DXC_EXECUTABLE}" --help
        OUTPUT_VARIABLE _dxc_help
        ERROR_VARIABLE _dxc_err
        RESULT_VARIABLE _dxc_rc
    )
    if(_dxc_rc EQUAL 0 AND (_dxc_help MATCHES "-spirv" OR _dxc_err MATCHES "-spirv"))
        set(_ba_dxc_has_spirv ON)
    endif()
endif()

option(BA_COMPILE_SPIRV "Compile HLSL shaders to SPIR-V if SPIR-V-capable dxc is available" ${_ba_dxc_has_spirv})
set(BA_HAS_EMBEDDED_SPIRV OFF)
if(BA_COMPILE_SPIRV)
    if(DXC_EXECUTABLE AND _ba_dxc_has_spirv)
        message(STATUS "SPIR-V compilation enabled via DXC: ${DXC_EXECUTABLE}")
        set(_spirv_out_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
        set(_spirv_outputs)
        set(_dxil_outputs)
        set(_dxil_embed_arg)
        if(WIN32)
            set(_dxil_embed_arg "-DDXIL_DIR=${_spirv_out_dir}")
        endif()
        set(_spirv_specs
            "spine.hlsl:VSMain:vs_6_0"
            "spine.hlsl:PSMain:ps_6_0"
            "spine.hlsl:SoftMaskVSMain:vs_6_0"
            "spine.hlsl:SoftMaskPSMain:ps_6_0"
            "spine.hlsl:FadeVSMain:vs_6_0"
            "spine.hlsl:FadePSMain:ps_6_0"
            "subtitle.hlsl:VSMain:vs_6_0"
            "subtitle.hlsl:PSMain:ps_6_0"
            "click_fx.hlsl:SpriteVertex:vs_6_0"
            "click_fx.hlsl:FullscreenVertex:vs_6_0"
            "click_fx.hlsl:CrossPixel:ps_6_0"
            "click_fx.hlsl:DissolvePixel:ps_6_0"
            "click_fx.hlsl:AdditivePixel:ps_6_0"
            "click_fx.hlsl:TrailPixel:ps_6_0"
            "click_fx.hlsl:PrefilterPixel:ps_6_0"
            "click_fx.hlsl:DownsamplePixel:ps_6_0"
            "click_fx.hlsl:UpsamplePixel:ps_6_0"
            "click_fx.hlsl:FinalPremulCompositePixel:ps_6_0"
            "postprocess.hlsl:VSMain:vs_6_0"
            "postprocess.hlsl:PSMain:ps_6_0"
            "vfx_layers.hlsl:VSMain:vs_6_0"
            "vfx_layers.hlsl:PSBokeh:ps_6_0"
            "vfx_layers.hlsl:PSGlitter:ps_6_0"
        )
        foreach(_spec IN LISTS _spirv_specs)
            string(REPLACE ":" ";" _parts "${_spec}")
            list(GET _parts 0 _file)
            list(GET _parts 1 _entry)
            list(GET _parts 2 _profile)
            get_filename_component(_stem "${_file}" NAME_WE)
            set(_spv "${_spirv_out_dir}/${_stem}_${_entry}.spv")
            if(_profile MATCHES "^vs_")
                set(_stage_define "BA_STAGE_VS")
            else()
                set(_stage_define "BA_STAGE_PS")
            endif()
            add_custom_command(
                OUTPUT "${_spv}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${_spirv_out_dir}"
                COMMAND "${DXC_EXECUTABLE}" -spirv -fspv-target-env=vulkan1.2 -T "${_profile}" -E "${_entry}"
                        -D "${_stage_define}" -Fo "${_spv}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_file}"
                DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_file}"
                COMMENT "Compiling SPIR-V ${_stem}_${_entry}.spv"
            )
            list(APPEND _spirv_outputs "${_spv}")
            if(WIN32)
                set(_dxil "${_spirv_out_dir}/${_stem}_${_entry}.dxil")
                add_custom_command(
                    OUTPUT "${_dxil}"
                    COMMAND ${CMAKE_COMMAND} -E make_directory "${_spirv_out_dir}"
                    COMMAND "${DXC_EXECUTABLE}" -T "${_profile}" -E "${_entry}"
                            -D "${_stage_define}" -D BA_DXIL -Fo "${_dxil}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_file}"
                    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_file}"
                    COMMENT "Compiling DXIL ${_stem}_${_entry}.dxil"
                )
                list(APPEND _dxil_outputs "${_dxil}")
            endif()
        endforeach()

        set(BA_EMBEDDED_SPIRV_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedSpirvShaders.h")
        add_custom_command(
            OUTPUT "${BA_EMBEDDED_SPIRV_HEADER}"
            COMMAND ${CMAKE_COMMAND}
                -DSPIRV_DIR="${_spirv_out_dir}"
                ${_dxil_embed_arg}
                -DOUT_HEADER="${BA_EMBEDDED_SPIRV_HEADER}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake"
            DEPENDS ${_spirv_outputs} ${_dxil_outputs} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedSpirv.cmake"
            COMMENT "Embedding SPIR-V/DXIL shaders into EmbeddedSpirvShaders.h"
        )
        add_custom_target(ba_embed_spirv ALL DEPENDS "${BA_EMBEDDED_SPIRV_HEADER}")
        set(BA_HAS_EMBEDDED_SPIRV ON)
    else()
        message(STATUS "BA_COMPILE_SPIRV=ON but SPIR-V-capable dxc was not found; skipping SPIR-V compilation.")
    endif()
endif()

# ------------------------------------------------------------------------------
# Main Executable: ba_l2d_windows (WIN32) / ba_l2d_linux (Linux/POSIX)
# ------------------------------------------------------------------------------
if(WIN32)
    add_executable(ba_l2d_windows
        src/main.cpp
        src/core/CharacterConfig.cpp
        src/core/ProjectProperties.cpp
        src/platform/PlatformUtils.cpp
        src/gfx/D3D11Context.cpp
        src/gfx/D3D11TextureLoader.cpp
        src/gfx/GpuContext.cpp
        src/gfx/GpuPlayerRunner.cpp
        src/gfx/PreviewCaptureEncoder.cpp
        src/gfx/GpuTextureLoader.cpp
        src/gfx/SpineRendererD3D11.cpp
        src/gfx/SpineRendererGpu.cpp
        src/gfx/OverlayRasterizer.cpp
        src/gfx/SubtitleRendererD3D11.cpp
        src/gfx/SubtitleRendererGpu.cpp
        src/gfx/PostProcessD3D11.cpp
        src/gfx/PostProcessGpu.cpp
        src/gfx/VfxLayersCore.cpp
        src/gfx/VfxLayersD3D11.cpp
        src/gfx/VfxLayersGpu.cpp
        src/gfx/ClickFxD3D11.cpp
        src/gfx/ClickFxGpu.cpp
        src/gfx/ClassroomSceneD3D11.cpp
        src/gfx/ShittimWallpaperRunner.cpp
        src/spine/CameraMaskLag.cpp
        src/spine/SpineCharacter.cpp
        src/spine/TouchPhysics.cpp
        src/audio/AudioEngine.cpp
        src/ui/DevToolsPanel.cpp
        src/third_party/third_party_impl.cpp
        src/win/WallpaperHost.cpp
        src/ipc/PipeServer.cpp
    )

    add_dependencies(ba_l2d_windows ba_embed_shaders)
    if(NOT BA_HAS_EMBEDDED_SPIRV)
        message(FATAL_ERROR "dxc is required to build ba_l2d_windows (EmbeddedSpirvShaders.h)")
    endif()
    add_dependencies(ba_l2d_windows ba_embed_spirv)

    target_include_directories(ba_l2d_windows PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
        "${stb_SOURCE_DIR}"
        "${miniaudio_SOURCE_DIR}"
        "${miniaudio_SOURCE_DIR}/extras"
    )

    target_compile_definitions(ba_l2d_windows PRIVATE
        UNICODE
        _UNICODE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )

    if(MSVC)
        target_compile_options(ba_l2d_windows PRIVATE /W4 /Zi /utf-8 /permissive-)
        target_link_options(ba_l2d_windows PRIVATE /DEBUG /OPT:REF /OPT:ICF)
    endif()

    target_link_libraries(ba_l2d_windows PRIVATE
        SDL3::SDL3-static
        spine_cpp
        imgui_lib
        bafx_fx_core
        nlohmann_json::nlohmann_json
        opusfile_lib
        d3d11
        dxgi
        dxguid
        d3dcompiler
        dbghelp
        psapi
        wtsapi32
        dwmapi
        shell32
        ole32
        winmm
    )

    # Copy D3D11 shaders next to executable
    add_custom_command(TARGET ba_l2d_windows POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ba_l2d_windows>/shaders"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/spine_d3d11.hlsl"
            "$<TARGET_FILE_DIR:ba_l2d_windows>/shaders/spine_d3d11.hlsl"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/postprocess_d3d11.hlsl"
            "$<TARGET_FILE_DIR:ba_l2d_windows>/shaders/postprocess_d3d11.hlsl"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/bokeh_glitter_d3d11.hlsl"
            "$<TARGET_FILE_DIR:ba_l2d_windows>/shaders/bokeh_glitter_d3d11.hlsl"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/click_fx_d3d11.hlsl"
            "$<TARGET_FILE_DIR:ba_l2d_windows>/shaders/click_fx_d3d11.hlsl"
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ba_l2d_windows>/assets/fonts"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/NotoSans-Medium.ttf"
            "$<TARGET_FILE_DIR:ba_l2d_windows>/assets/fonts/NotoSans-Medium.ttf"
    )
else()
    if(NOT BA_HAS_EMBEDDED_SPIRV)
        message(FATAL_ERROR "ba_l2d_linux requires SPIR-V-capable dxc to generate EmbeddedSpirvShaders.h")
    endif()

    add_executable(ba_l2d_linux
        src/main_linux.cpp
        src/core/CharacterConfig.cpp
        src/core/ProjectProperties.cpp
        src/platform/PlatformUtils.cpp
        src/ipc/UnixSocketServer.cpp
        src/linux/LinuxWallpaperHost.cpp
        src/gfx/GpuContext.cpp
        src/gfx/GpuPlayerRunner.cpp
        src/gfx/PreviewCaptureEncoder.cpp
        src/gfx/GpuTextureLoader.cpp
        src/gfx/SpineRendererGpu.cpp
        src/gfx/OverlayRasterizer.cpp
        src/gfx/SubtitleRendererGpu.cpp
        src/gfx/PostProcessGpu.cpp
        src/gfx/VfxLayersCore.cpp
        src/gfx/VfxLayersGpu.cpp
        src/gfx/ClickFxGpu.cpp
        src/spine/CameraMaskLag.cpp
        src/spine/SpineCharacter.cpp
        src/spine/TouchPhysics.cpp
        src/audio/AudioEngine.cpp
        src/third_party/third_party_impl.cpp
    )

    add_dependencies(ba_l2d_linux ba_embed_spirv)

    target_include_directories(ba_l2d_linux PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
        "${stb_SOURCE_DIR}"
        "${miniaudio_SOURCE_DIR}"
        "${miniaudio_SOURCE_DIR}/extras"
    )

    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(ba_l2d_linux PRIVATE -Wall -Wextra)
    endif()

    target_link_libraries(ba_l2d_linux PRIVATE
        SDL3::SDL3-static
        spine_cpp
        bafx_fx_core
        nlohmann_json::nlohmann_json
        opusfile_lib
        pthread
        dl
        m
    )

    add_custom_command(TARGET ba_l2d_linux POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:ba_l2d_linux>/assets/fonts"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/NotoSans-Medium.ttf"
            "$<TARGET_FILE_DIR:ba_l2d_linux>/assets/fonts/NotoSans-Medium.ttf"
    )

    find_program(WAYLAND_SCANNER_EXECUTABLE NAMES wayland-scanner)
    find_path(WLR_LAYER_SHELL_XML_DIR
        NAMES wlr-layer-shell-unstable-v1.xml
        HINTS
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols"
            "/usr/share/wlr-protocols/unstable"
            "/usr/local/share/wlr-protocols/unstable"
    )
    find_library(WAYLAND_CLIENT_LIB NAMES wayland-client)
    if(WAYLAND_SCANNER_EXECUTABLE AND WLR_LAYER_SHELL_XML_DIR AND WAYLAND_CLIENT_LIB)
        set(_wlr_xml "${WLR_LAYER_SHELL_XML_DIR}/wlr-layer-shell-unstable-v1.xml")
        set(_wlr_gen_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
        set(_wlr_hdr "${_wlr_gen_dir}/wlr-layer-shell-unstable-v1-client-protocol.h")
        set(_wlr_src "${_wlr_gen_dir}/wlr-layer-shell-unstable-v1-protocol.c")
        add_custom_command(
            OUTPUT "${_wlr_hdr}" "${_wlr_src}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${_wlr_gen_dir}"
            COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" client-header "${_wlr_xml}" "${_wlr_hdr}"
            COMMAND "${WAYLAND_SCANNER_EXECUTABLE}" private-code "${_wlr_xml}" "${_wlr_src}"
            DEPENDS "${_wlr_xml}"
            COMMENT "Generating wlr-layer-shell Wayland client protocol"
        )
        target_sources(ba_l2d_linux PRIVATE "${_wlr_src}" "${_wlr_hdr}")
        target_compile_definitions(ba_l2d_linux PRIVATE BA_HAVE_WLR_LAYER_SHELL=1)
        target_link_libraries(ba_l2d_linux PRIVATE "${WAYLAND_CLIENT_LIB}")
        message(STATUS "Wayland wlr-layer-shell enabled: ${_wlr_xml}")
    else()
        message(STATUS "Wayland wlr-layer-shell protocol XML/scanner not found; using borderless Wayland fallback.")
    endif()
endif()
