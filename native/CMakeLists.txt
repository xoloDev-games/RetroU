cmake_minimum_required(VERSION 3.14)

# Native devkitPPC writes drive-letter paths in depfiles, which MSYS Make
# misreads when CMake prefixes them inside a subdirectory.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "MSYS" AND CMAKE_GENERATOR STREQUAL "Unix Makefiles")
    set(CMAKE_DEPENDS_USE_COMPILER FALSE)
endif()
project(RetroU C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(FCEUMM_CORE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fceumm/fceumm_libretro_wiiu.a"
    CACHE FILEPATH "fceumm static core")
set(SNES9X_CORE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/snes9x/libretro/snes9x_libretro_wiiu.a"
    CACHE FILEPATH "snes9x static core")
set(MGBA_CORE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/mgba/build/mgba_libretro.a"
    CACHE FILEPATH "mgba static core")
set(BLUEMSX_CORE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/bluemsx/bluemsx_libretro_wiiu.a" CACHE FILEPATH "blueMSX static core")
set(FBNEO_CORE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fbneo/src/burner/libretro/fbneo_libretro_wiiu.a" CACHE FILEPATH "FBNeo static core")
set(STELLA2014_CORE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/stella2014/stella2014_libretro_wiiu.a" CACHE FILEPATH "Stella 2014 Atari 2600 static core")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
option(RETROU_N64_ONLY "Configure only the RetroU N64 target" OFF)
option(RETROU_VR4300_DIAGNOSTIC "Build the standalone RetroU64 CPU diagnostic" OFF)
option(RETROU_RSP_SYNC_DIAGNOSTIC "Build the RetroU64 gameplay RSP diagnostic" OFF)
option(RETROU_PROFILE_AUDIO_CORE0 "Try audio RSP affinity on core 0 in the gameplay diagnostic" OFF)
option(RETROU_PROFILE_AUTORUN "Run a fixed input-free workload in the gameplay diagnostic" OFF)
option(RETROU_PROFILE_GX2 "Sample GPU work during the marked workload" OFF)
option(RETROU_PROFILE_GX2_TV_ONLY "Skip the GamePad scanout copy in the GPU diagnostic" OFF)
option(RETROU_PROFILE_GFX_WAIT_CAP "Cap timed graphics waits in the GPU diagnostic" OFF)
if(RETROU_PROFILE_GFX_WAIT_CAP AND (NOT RETROU_PROFILE_GX2 OR RETROU_PROFILE_GX2_TV_ONLY))
    message(FATAL_ERROR "RETROU_PROFILE_GFX_WAIT_CAP requires the dual-output GPU diagnostic")
endif()
if(RETROU_PROFILE_GX2_TV_ONLY AND NOT RETROU_PROFILE_GX2)
    message(FATAL_ERROR "RETROU_PROFILE_GX2_TV_ONLY requires RETROU_PROFILE_GX2")
endif()
if(RETROU_PROFILE_GX2 AND (NOT RETROU_RSP_SYNC_DIAGNOSTIC OR NOT RETROU_PROFILE_AUTORUN))
    message(FATAL_ERROR "RETROU_PROFILE_GX2 requires the automatic gameplay diagnostic")
endif()
if(RETROU_PROFILE_AUDIO_CORE0 AND NOT RETROU_RSP_SYNC_DIAGNOSTIC)
    message(FATAL_ERROR "RETROU_PROFILE_AUDIO_CORE0 requires RETROU_RSP_SYNC_DIAGNOSTIC")
endif()
set(RETROU_VR4300_MODE "file" CACHE STRING "Diagnostic mode: file, dynarec or interpreter")
if(RETROU_VR4300_DIAGNOSTIC AND NOT RETROU_N64_ONLY)
    message(FATAL_ERROR "RETROU_VR4300_DIAGNOSTIC requires RETROU_N64_ONLY")
endif()
if(RETROU_RSP_SYNC_DIAGNOSTIC AND (NOT RETROU_N64_ONLY OR RETROU_VR4300_DIAGNOSTIC))
    message(FATAL_ERROR "RETROU_RSP_SYNC_DIAGNOSTIC requires a standalone N64 build without the CPU diagnostic")
endif()
set(asset_systems nes snes gba n64 msx fbneo atari2600)
if(RETROU_N64_ONLY)
    set(asset_systems n64)
endif()
set(NEW_ASSETS "${CMAKE_CURRENT_BINARY_DIR}/generated-assets")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_console_assets.py"
    --systems ${asset_systems} --output "${NEW_ASSETS}" RESULT_VARIABLE ASSET_RESULT)
if(NOT ASSET_RESULT EQUAL 0)
    message(FATAL_ERROR "No se pudieron generar los assets MSX/FBNeo")
endif()
if(NOT RETROU_N64_ONLY AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fbneo/src/burner/libretro/libretro.cpp")
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_fbneo_catalog.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fbneo" "${CMAKE_CURRENT_BINARY_DIR}/generated/fbneo_catalog.inc" RESULT_VARIABLE CATALOG_RESULT)
    if(NOT CATALOG_RESULT EQUAL 0)
        message(FATAL_ERROR "Catalogo FBNeo incompleto")
    endif()
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_fbneo_registry.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fbneo" "${CMAKE_CURRENT_BINARY_DIR}/fbneo-registry/driverlist.h" RESULT_VARIABLE REGISTRY_RESULT)
    if(NOT REGISTRY_RESULT EQUAL 0)
        message(FATAL_ERROR "Registro FBNeo incompleto")
    endif()
endif()

set(LIBRETRO_COMMON "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fceumm/src/drivers/libretro/libretro-common")
set(RETRO_COMMON_SOURCES
    "${LIBRETRO_COMMON}/compat/compat_strl.c"
    "${LIBRETRO_COMMON}/file/file_path.c"
    "${LIBRETRO_COMMON}/file/file_path_io.c"
    "${LIBRETRO_COMMON}/streams/file_stream.c"
    "${LIBRETRO_COMMON}/streams/file_stream_transforms.c"
    "${LIBRETRO_COMMON}/streams/trans_stream.c"
    "${LIBRETRO_COMMON}/streams/trans_stream_pipe.c"
    "${LIBRETRO_COMMON}/streams/trans_stream_deflate.c"
    "${LIBRETRO_COMMON}/streams/memory_stream.c"
    "${LIBRETRO_COMMON}/encodings/encoding_deflate.c"
    "${LIBRETRO_COMMON}/string/stdstring.c"
    "${LIBRETRO_COMMON}/vfs/vfs_implementation.c"
)

set(OBJCOPY "/opt/devkitpro/devkitPPC/bin/powerpc-eabi-objcopy.exe")
set(FONT_OBJECT_DIR "${CMAKE_CURRENT_BINARY_DIR}/embedded_fonts")
set(FONT_REGULAR_OBJ "${FONT_OBJECT_DIR}/ui_ttf.o")
set(FONT_BOLD_OBJ "${FONT_OBJECT_DIR}/ui_bold_ttf.o")

add_custom_command(
    OUTPUT "${FONT_REGULAR_OBJ}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${FONT_OBJECT_DIR}"
    COMMAND "${OBJCOPY}" -I binary -O elf32-powerpc -B powerpc
            --rename-section .data=.rodata,alloc,load,readonly,data,contents
            ui.ttf "${FONT_REGULAR_OBJ}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/content"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/content/ui.ttf"
)

add_custom_command(
    OUTPUT "${FONT_BOLD_OBJ}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${FONT_OBJECT_DIR}"
    COMMAND "${OBJCOPY}" -I binary -O elf32-powerpc -B powerpc
            --rename-section .data=.rodata,alloc,load,readonly,data,contents
            ui-bold.ttf "${FONT_BOLD_OBJ}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/content"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/content/ui-bold.ttf"
)

# Per-console default thumbnail (the RetroU icon), embedded as an object so it
# does not depend on the SD card. The symbol is always _binary_icon_png_start.
set(ICON_OBJECT_DIR "${CMAKE_CURRENT_BINARY_DIR}/embedded_icons")
foreach(ICON_SYSTEM nes snes gba n64)
    set(ICON_OBJ_${ICON_SYSTEM} "${ICON_OBJECT_DIR}/${ICON_SYSTEM}_icon.o")
    add_custom_command(
        OUTPUT "${ICON_OBJ_${ICON_SYSTEM}}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${ICON_OBJECT_DIR}"
        COMMAND "${OBJCOPY}" -I binary -O elf32-powerpc -B powerpc
                --rename-section .data=.rodata,alloc,load,readonly,data,contents
                icon.png "${ICON_OBJ_${ICON_SYSTEM}}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/${ICON_SYSTEM}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/${ICON_SYSTEM}/icon.png"
    )
endforeach()

# CTRL-3: controller image per console (assets/controles/<system>.png),
# embedded so the mapping editor does not depend on the SD card.
set(PAD_OBJECT_DIR "${CMAKE_CURRENT_BINARY_DIR}/embedded_pads")
foreach(PAD_SYSTEM nes snes gba n64)
    set(PAD_OBJ_${PAD_SYSTEM} "${PAD_OBJECT_DIR}/${PAD_SYSTEM}_pad.o")
    add_custom_command(
        OUTPUT "${PAD_OBJ_${PAD_SYSTEM}}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${PAD_OBJECT_DIR}"
        COMMAND "${OBJCOPY}" -I binary -O elf32-powerpc -B powerpc
                --rename-section .data=.rodata,alloc,load,readonly,data,contents
                ${PAD_SYSTEM}.png "${PAD_OBJ_${PAD_SYSTEM}}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../assets/controles"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../assets/controles/${PAD_SYSTEM}.png"
    )
endforeach()

# CTRL-IMG-1: ilustraciones por tipo de mando para las tarjetas de Controles.
set(CONTROLLER_PAD_OBJS "")
foreach(CONTROLLER_PAD gamepad classic pro wiimote nunchuk)
    set(CONTROLLER_PAD_OBJ_${CONTROLLER_PAD} "${PAD_OBJECT_DIR}/controller_${CONTROLLER_PAD}.o")
    list(APPEND CONTROLLER_PAD_OBJS "${CONTROLLER_PAD_OBJ_${CONTROLLER_PAD}}")
    add_custom_command(
        OUTPUT "${CONTROLLER_PAD_OBJ_${CONTROLLER_PAD}}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${PAD_OBJECT_DIR}"
        COMMAND "${OBJCOPY}" -I binary -O elf32-powerpc -B powerpc
                --rename-section .data=.rodata,alloc,load,readonly,data,contents
                pad_${CONTROLLER_PAD}.png "${CONTROLLER_PAD_OBJ_${CONTROLLER_PAD}}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../assets/controles"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../assets/controles/pad_${CONTROLLER_PAD}.png"
    )
endforeach()

foreach(NEW_SYSTEM msx fbneo atari2600)
    set(ICON_OBJ_${NEW_SYSTEM} "${ICON_OBJECT_DIR}/${NEW_SYSTEM}_icon.o")
    set(PAD_OBJ_${NEW_SYSTEM} "${PAD_OBJECT_DIR}/${NEW_SYSTEM}_pad.o")
    add_custom_command(OUTPUT "${ICON_OBJ_${NEW_SYSTEM}}" "${PAD_OBJ_${NEW_SYSTEM}}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${ICON_OBJECT_DIR}" "${PAD_OBJECT_DIR}"
        COMMAND "${OBJCOPY}" -I binary -O elf32-powerpc -B powerpc --rename-section .data=.rodata,alloc,load,readonly,data,contents
            icon.png "${ICON_OBJ_${NEW_SYSTEM}}"
        COMMAND "${OBJCOPY}" -I binary -O elf32-powerpc -B powerpc --rename-section .data=.rodata,alloc,load,readonly,data,contents
            ${NEW_SYSTEM}.png "${PAD_OBJ_${NEW_SYSTEM}}"
        WORKING_DIRECTORY "${NEW_ASSETS}/${NEW_SYSTEM}"
        DEPENDS "${NEW_ASSETS}/${NEW_SYSTEM}/icon.png" "${NEW_ASSETS}/${NEW_SYSTEM}/${NEW_SYSTEM}.png")
endforeach()

# RetroU N64 uses the versioned RetroU64 motor.
add_subdirectory(cores/retrou64 EXCLUDE_FROM_ALL)
add_executable(retrou_n64_gx2 EXCLUDE_FROM_ALL
    src/gx2/gx2_core_test_main.cpp
    src/gx2/gx2_renderer.cpp
    src/gx2/gx2_text.cpp
    src/gx2/gx2_image.cpp
    src/gx2/retrou_data.cpp
    src/wpad_input.cpp
    src/retrou_assets.cpp
    src/updater.cpp
    src/updater_http.cpp
    src/n64/n64_engine.c
    src/n64/n64_report.c
    src/n64/n64_states.c
    src/n64/n64_video.cpp
    src/n64/n64_input.cpp
    src/n64/n64_session.cpp
    src/n64/n64_migration.cpp
    src/rom_paths.cpp
    src/core_options.cpp
    src/msx_keyboard.cpp
    src/rom_settings.cpp
    "${FONT_REGULAR_OBJ}"
    "${ICON_OBJ_n64}"
    "${PAD_OBJ_n64}"
    ${CONTROLLER_PAD_OBJS}
)
set_source_files_properties("${ICON_OBJ_n64}" "${PAD_OBJ_n64}" ${CONTROLLER_PAD_OBJS}
    PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
set_source_files_properties(src/n64/n64_engine.c src/n64/n64_states.c
    PROPERTIES COMPILE_OPTIONS
        "-std=gnu23;-fgnu89-inline;-fno-strict-aliasing;-Wno-old-style-declaration")
target_compile_definitions(retrou_n64_gx2 PRIVATE
    RETROU_N64_ENGINE=1
    RETROU_CORE_SYSTEM="n64"
    RETROU_CORE_LABEL="N64"
    RETROU_PAD_PNG=n64
)
target_include_directories(retrou_n64_gx2 PRIVATE
    src
    /opt/devkitpro/wut/include
    /opt/devkitpro/portlibs/wiiu/include
    /opt/devkitpro/portlibs/wiiu/include/SDL2
    /opt/devkitpro/portlibs/ppc/include
    /opt/devkitpro/portlibs/ppc/include/freetype2
)
target_compile_options(retrou_n64_gx2 PRIVATE -Wall -Wextra)
target_link_options(retrou_n64_gx2 PRIVATE -Wl,--wrap=doRspCycles -Wl,--wrap=ProcUIRegisterCallback
    -Wl,--wrap=GX2SetTVEnable -Wl,--wrap=GX2SetDRCEnable)
target_link_libraries(retrou_n64_gx2 PRIVATE
    retrou64_engine
    turbojpeg
    SDL2 curl mbedtls mbedx509 mbedcrypto
    freetype png16 z bz2 brotlidec brotlicommon m
)
wut_create_rpx(retrou_n64_gx2)
set(N64_BUNDLE_NAME "RetroU64")
if(RETROU_RSP_SYNC_DIAGNOSTIC)
    set(N64_BUNDLE_NAME "RetroU64 Profile")
    if(RETROU_PROFILE_AUDIO_CORE0)
        set(N64_BUNDLE_NAME "RetroU64 Audio Core 0")
    endif()
    if(RETROU_PROFILE_GX2)
        set(N64_BUNDLE_NAME "RetroU64 GX2 Profile")
        target_compile_definitions(retrou_n64_gx2 PRIVATE RETROU_PROFILE_GX2=1)
        if(RETROU_PROFILE_GFX_WAIT_CAP)
            set(N64_BUNDLE_NAME "RetroU64 GX2 Wait Cap")
            target_compile_definitions(retrou_n64_gx2 PRIVATE RETROU_PROFILE_GFX_WAIT_CAP=1)
        endif()
        if(RETROU_PROFILE_GX2_TV_ONLY)
            set(N64_BUNDLE_NAME "RetroU64 GX2 TV")
            target_compile_definitions(retrou_n64_gx2 PRIVATE RETROU_PROFILE_GX2_TV_ONLY=1)
        endif()
    endif()
    target_compile_definitions(retrou_n64_gx2 PRIVATE RETROU_RSP_SYNC_DIAGNOSTIC=1)
    if(RETROU_PROFILE_AUTORUN)
        target_compile_definitions(retrou_n64_gx2 PRIVATE RETROU_PROFILE_AUTORUN=1)
    endif()
    if(RETROU_PROFILE_AUDIO_CORE0)
        target_compile_definitions(retrou_n64_gx2 PRIVATE RETROU_PROFILE_AUDIO_CORE0=1)
    endif()
endif()
if(RETROU_VR4300_DIAGNOSTIC)
    target_compile_definitions(retrou_n64_gx2 PRIVATE RETROU_VR4300_DIAGNOSTIC=1)
    set(N64_BUNDLE_NAME "RetroU64 CPU Test")
    if(RETROU_VR4300_MODE STREQUAL "dynarec")
        set(N64_BUNDLE_NAME "RetroU64 Dynarec")
        set_property(SOURCE src/n64/n64_engine.c APPEND PROPERTY COMPILE_DEFINITIONS RETROU_VR4300_FIXED_MODE=1)
    elseif(RETROU_VR4300_MODE STREQUAL "interpreter")
        set(N64_BUNDLE_NAME "RetroU64 Interpreter")
        set_property(SOURCE src/n64/n64_engine.c APPEND PROPERTY COMPILE_DEFINITIONS RETROU_VR4300_FIXED_MODE=2)
    elseif(NOT RETROU_VR4300_MODE STREQUAL "file")
        message(FATAL_ERROR "Unknown RETROU_VR4300_MODE: ${RETROU_VR4300_MODE}")
    endif()
endif()
wut_create_wuhb(retrou_n64_gx2
    CONTENT    "${CMAKE_CURRENT_SOURCE_DIR}/content"
    NAME       "${N64_BUNDLE_NAME}"
    SHORTNAME  "${N64_BUNDLE_NAME}"
    AUTHOR     "xoloDev"
    ICON       "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/n64/icon.png"
    TVSPLASH   "${NEW_ASSETS}/n64/tv-splash.png"
    DRCSPLASH  "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/n64/drc-splash.png"
)
if(RETROU_VR4300_DIAGNOSTIC OR RETROU_RSP_SYNC_DIAGNOSTIC)
    return()
endif()
add_custom_target(stage_pair_n64
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroN64U"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/retrou_n64_gx2.wuhb"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroN64U/RetroN64U.wuhb"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/retrou_n64_gx2.rpx"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroN64U/RetroN64U.rpx"
    DEPENDS retrou_n64_gx2_wuhb
    COMMENT "Staging the RetroU N64 bundle"
)

add_custom_target(stage_n64 DEPENDS stage_pair_n64)

if(RETROU_N64_ONLY)
    return()
endif()

function(configure_retrou target)
    target_sources(${target} PRIVATE "${FONT_REGULAR_OBJ}" "${FONT_BOLD_OBJ}")
    set_source_files_properties("${FONT_REGULAR_OBJ}" "${FONT_BOLD_OBJ}"
        PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)

    target_include_directories(${target} PRIVATE
        src
        cores
        /opt/devkitpro/portlibs/wiiu/include
        /opt/devkitpro/portlibs/wiiu/include/SDL2
        /opt/devkitpro/portlibs/ppc/include
    )

    target_link_libraries(${target} PRIVATE
        SDL2_ttf
        SDL2_image
        webp
        curl
        mbedtls
        mbedx509
        mbedcrypto
        freetype
        harfbuzz
        png
        z
        bz2
        brotlidec
        brotlicommon
        SDL2
        m
    )

    target_compile_options(${target} PRIVATE -Wall -Wextra)
endfunction()

function(add_static_retrou target system label app_name core)
    add_executable(${target}
        src/core_options.cpp
        src/msx_keyboard.cpp
        src/rom_settings.cpp
        src/main.cpp
        src/wpad_input.cpp
        src/rpl_core.cpp
        src/rpl_loader.cpp
        ${RETRO_COMMON_SOURCES}
    )
    target_include_directories(${target} PRIVATE "${LIBRETRO_COMMON}/include")
    target_compile_definitions(${target} PRIVATE
        RETROU_STATIC_CORE=1
        RETROU_CORE_SYSTEM="${system}"
        RETROU_CORE_LABEL="${label}"
        RETROU_APP_NAME="${app_name}"
    )
    configure_retrou(${target})
    target_link_libraries(${target} PRIVATE "${core}" m z)
    wut_create_rpx(${target})
    wut_create_wuhb(${target}
        CONTENT    "${CMAKE_CURRENT_SOURCE_DIR}/content"
        NAME       "${app_name}"
        SHORTNAME  "${app_name}"
        AUTHOR     "xoloDev"
        ICON       "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/${system}/icon.png"
        TVSPLASH   "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/${system}/tv-splash.png"
        DRCSPLASH  "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/${system}/drc-splash.png"
    )
endfunction()

add_static_retrou(retrou_nes nes "NES" "RetroNES U" "${FCEUMM_CORE}")

# Netplay module for NES - Phase 1.10
set(NES_NETPLAY_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_format.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_format.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_buffer.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_buffer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_session.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_session.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_delay.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_delay.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_desync.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_desync.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_identity.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_identity.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_profile.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_profile.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_persistence.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_persistence.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_nat.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_nat.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_socket_lib.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_room.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_room.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_multi_transport.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_multi_transport.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_multi_session.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/netplay_multi_session.cpp"
)
target_sources(retrou_nes PRIVATE ${NES_NETPLAY_SOURCES})
add_static_retrou(retrou_snes snes "SNES" "RetroSNES U" "${SNES9X_CORE}")
add_static_retrou(retrou_gba gba "GBA" "RetroGBA U" "${MGBA_CORE}")

# GX2 renderer smoke test (not part of the default WUHB staging).
add_executable(retrou_gx2_test EXCLUDE_FROM_ALL
    src/gx2/gx2_test_main.cpp
    src/gx2/gx2_renderer.cpp
    src/gx2/gx2_text.cpp
    src/gx2/gx2_image.cpp
    src/gx2/retrou_data.cpp
    "${FONT_REGULAR_OBJ}"
)
set_source_files_properties("${FONT_REGULAR_OBJ}"
    PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
target_include_directories(retrou_gx2_test PRIVATE
    src
    /opt/devkitpro/wut/include
    /opt/devkitpro/portlibs/wiiu/include
    /opt/devkitpro/portlibs/ppc/include
    /opt/devkitpro/portlibs/ppc/include/freetype2
)
target_compile_options(retrou_gx2_test PRIVATE -Wall -Wextra)
target_link_libraries(retrou_gx2_test PRIVATE
    m
    freetype
    png
    bz2
    brotlidec
    brotlicommon
    z
)
wut_create_rpx(retrou_gx2_test)
wut_create_wuhb(retrou_gx2_test
    CONTENT    "${CMAKE_CURRENT_SOURCE_DIR}/content"
    NAME       "RetroU GX2 Test"
    SHORTNAME  "RetroU GX2 Test"
    AUTHOR     "xoloDev"
    ICON       "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/nes/icon.png"
    TVSPLASH   "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/nes/tv-splash.png"
    DRCSPLASH  "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/nes/drc-splash.png"
)

# Minimal GX2 clear/present diagnostic.
add_executable(retrou_gx2_diag EXCLUDE_FROM_ALL
    src/gx2/gx2_diag_main.cpp
    src/gx2/gx2_renderer.cpp
    src/gx2/gx2_text.cpp
    "${FONT_REGULAR_OBJ}"
)
set_source_files_properties("${FONT_REGULAR_OBJ}"
    PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
target_include_directories(retrou_gx2_diag PRIVATE
    src
    /opt/devkitpro/wut/include
    /opt/devkitpro/portlibs/wiiu/include
    /opt/devkitpro/portlibs/ppc/include
    /opt/devkitpro/portlibs/ppc/include/freetype2
)
target_compile_options(retrou_gx2_diag PRIVATE -Wall -Wextra)
target_link_libraries(retrou_gx2_diag PRIVATE
    m
    freetype
    png
    bz2
    brotlidec
    brotlicommon
    z
)
wut_create_rpx(retrou_gx2_diag)
wut_create_wuhb(retrou_gx2_diag
    CONTENT    "${CMAKE_CURRENT_SOURCE_DIR}/content"
    NAME       "RetroU GX2 Diag"
    SHORTNAME  "RetroU GX2 Diag"
    AUTHOR     "xoloDev"
    ICON       "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/nes/icon.png"
    TVSPLASH   "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/nes/tv-splash.png"
    DRCSPLASH  "${CMAKE_CURRENT_SOURCE_DIR}/../assets/console/nes/drc-splash.png"
)

# GX2 frontend per console: library UI + static core + GX2 frame present.
function(add_gx2_retrou target system label app_name core)
    add_executable(${target} EXCLUDE_FROM_ALL
        src/core_options.cpp
        src/msx_keyboard.cpp
        src/rom_settings.cpp
        src/rom_paths.cpp
        src/gx2/gx2_core_test_main.cpp
        src/gx2/gx2_renderer.cpp
        src/gx2/gx2_text.cpp
        src/gx2/gx2_image.cpp
        src/gx2/retrou_data.cpp
        src/wpad_input.cpp
        src/rpl_core.cpp
        src/rpl_loader.cpp
        src/retrou_assets.cpp
        src/updater.cpp
        src/updater_http.cpp
        ${RETRO_COMMON_SOURCES}
        "${FONT_REGULAR_OBJ}"
        "${ICON_OBJ_${system}}"
        "${PAD_OBJ_${system}}"
        ${CONTROLLER_PAD_OBJS}
    )
    if(system STREQUAL "fbneo" OR system STREQUAL "msx")
        target_sources(${target} PRIVATE src/retrou_bios.cpp)
    endif()
    set_source_files_properties("${FONT_REGULAR_OBJ}"
        PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    set_source_files_properties("${ICON_OBJ_${system}}"
        PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    set_source_files_properties("${PAD_OBJ_${system}}"
        PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    set_source_files_properties(${CONTROLLER_PAD_OBJS}
        PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    target_include_directories(${target} PRIVATE
        src
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
        "${LIBRETRO_COMMON}/include"
        /opt/devkitpro/wut/include
        /opt/devkitpro/portlibs/wiiu/include
        /opt/devkitpro/portlibs/wiiu/include/SDL2
        /opt/devkitpro/portlibs/ppc/include
        /opt/devkitpro/portlibs/ppc/include/freetype2
    )
    target_compile_definitions(${target} PRIVATE
        RETROU_STATIC_CORE=1
        RETROU_CORE_SYSTEM="${system}"
        RETROU_CORE_LABEL="${label}"
        RETROU_PAD_PNG=${system}
    )
    target_compile_options(${target} PRIVATE -Wall -Wextra)
    target_link_libraries(${target} PRIVATE
        "${core}"
        m
        SDL2
        curl
        mbedtls
        mbedx509
        mbedcrypto
        freetype
        png
        z
        bz2
        brotlidec
        brotlicommon
    )
    wut_create_rpx(${target})
    set(APP_ASSETS "${NEW_ASSETS}/${system}")
    wut_create_wuhb(${target}
        CONTENT    "${CMAKE_CURRENT_SOURCE_DIR}/content"
        NAME       "${app_name}"
        SHORTNAME  "${app_name}"
        AUTHOR     "xoloDev"
        ICON       "${APP_ASSETS}/icon.png"
        TVSPLASH   "${APP_ASSETS}/tv-splash.png"
        DRCSPLASH  "${APP_ASSETS}/drc-splash.png"
    )
endfunction()

# Three isolated static engines, one published Atari application/installation.
set(ATARI_ISOLATED_CORES)
foreach(ATARI_SPEC "atari2600;${STELLA2014_CORE}" "atari5200;${CMAKE_CURRENT_SOURCE_DIR}/../.cores/a5200/a5200_libretro_wiiu.a" "atari7800;${CMAKE_CURRENT_SOURCE_DIR}/../.cores/prosystem/prosystem_libretro_wiiu.a")
    list(GET ATARI_SPEC 0 ATARI_SYSTEM)
    list(GET ATARI_SPEC 1 ATARI_INPUT)
    set(ATARI_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/isolated/${ATARI_SYSTEM}.a")
    add_custom_command(OUTPUT "${ATARI_OUTPUT}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/isolate_core_symbols.py"
            "${ATARI_INPUT}" "${ATARI_OUTPUT}" "${ATARI_SYSTEM}_"
            --nm "${CMAKE_NM}" --objcopy "${CMAKE_OBJCOPY}" --ranlib "${CMAKE_RANLIB}"
        DEPENDS "${ATARI_INPUT}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/isolate_core_symbols.py" VERBATIM)
    list(APPEND ATARI_ISOLATED_CORES "${ATARI_OUTPUT}")
endforeach()
add_custom_target(atari_isolated_cores DEPENDS ${ATARI_ISOLATED_CORES})
add_gx2_retrou(retrou_atari2600_gx2 atari2600 "Atari" "RetroU Atari" "${ATARI_ISOLATED_CORES}")
add_dependencies(retrou_atari2600_gx2 atari_isolated_cores)
target_compile_definitions(retrou_atari2600_gx2 PRIVATE RETROU_ATARI_MULTI=1)
# a5200 expects these helpers from its matching libretro-common revision.
set(A5200_COMMON "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/a5200/libretro/libretro-common")
target_sources(retrou_atari2600_gx2 PRIVATE "${A5200_COMMON}/utils/md5.c" "${A5200_COMMON}/time/rtime.c")
set_source_files_properties("${A5200_COMMON}/utils/md5.c" "${A5200_COMMON}/time/rtime.c"
    PROPERTIES INCLUDE_DIRECTORIES "${A5200_COMMON}/include")
target_compile_definitions(retrou_atari2600_gx2 PRIVATE RETROU_ATARI2600=1)

add_gx2_retrou(retrou_nes_gx2 nes "NES" "RetroU NES" "${FCEUMM_CORE}")
add_gx2_retrou(retrou_snes_gx2 snes "SNES" "RetroU SNES" "${SNES9X_CORE}")
# Netplay debug connection (Fase 1.10) for production NES/SNES GX2 apps.
target_sources(retrou_nes_gx2 PRIVATE ${NES_NETPLAY_SOURCES})
target_compile_definitions(retrou_nes_gx2 PRIVATE RETROU_NETPLAY=1)
target_sources(retrou_snes_gx2 PRIVATE ${NES_NETPLAY_SOURCES})
target_compile_definitions(retrou_snes_gx2 PRIVATE RETROU_NETPLAY=1)
# RetroNet (NET-14/NET-15): descubrimiento, STUN/hole punching y relay WS para NES/SNES.
foreach(RETRONET_TARGET retrou_nes_gx2 retrou_snes_gx2)
    target_sources(${RETRONET_TARGET} PRIVATE src/netplay_retronet.cpp)
    target_compile_definitions(${RETRONET_TARGET} PRIVATE RETROU_RETRONET=1)
    target_link_libraries(${RETRONET_TARGET} PRIVATE retronet_client)
endforeach()
add_gx2_retrou(retrou_gba_gx2 gba "GBA" "RetroU GBA" "${MGBA_CORE}")
add_gx2_retrou(retrou_msx_gx2 msx "MSX" "RetroU MSX" "${BLUEMSX_CORE}")
target_sources(retrou_msx_gx2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/bluemsx/libretro-common/file/retro_dirent.c")
target_include_directories(retrou_msx_gx2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/bluemsx/libretro-common/include")
add_gx2_retrou(retrou_fbneo_gx2 fbneo "FBNeo" "RetroU FBNeo" "${FBNEO_CORE}")
target_sources(retrou_fbneo_gx2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fbneo/src/burner/libretro/libretro-common/file/retro_dirent.c")
target_include_directories(retrou_fbneo_gx2 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fbneo/src/burner/libretro/libretro-common/include")
target_compile_definitions(retrou_fbneo_gx2 PRIVATE RETROU_FBNEO=1)
target_sources(retrou_fbneo_gx2 PRIVATE ${NES_NETPLAY_SOURCES})
target_compile_definitions(retrou_fbneo_gx2 PRIVATE RETROU_NETPLAY=1)
# RetroNet multi-peer (salas neogeo/pocket/cps) para FBNeo; TCP+UPnP sigue como alternativa.
target_sources(retrou_fbneo_gx2 PRIVATE src/netplay_retronet.cpp)
target_compile_definitions(retrou_fbneo_gx2 PRIVATE RETROU_RETRONET=1)
target_link_libraries(retrou_fbneo_gx2 PRIVATE retronet_client)
target_compile_definitions(retrou_msx_gx2 PRIVATE RETROU_MSX=1)

# Use the same upstream module/ABI with a family-only registry. The full archive
# remains the source of CPU, audio, video and driver implementations.
set(FBNEO_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../.cores/fbneo/src")
add_library(fbneo_registry OBJECT "${FBNEO_SOURCE}/burn/burn.cpp")
target_include_directories(fbneo_registry PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/fbneo-registry"
    "${FBNEO_SOURCE}/burn" "${FBNEO_SOURCE}/burn/devices" "${FBNEO_SOURCE}/burner/libretro"
    "${FBNEO_SOURCE}/burner/libretro/libretro-common/include")
target_compile_definitions(fbneo_registry PRIVATE __LIBRETRO__ WORDS_BIGENDIAN __wiiu__ __wut__ GEKKO WIIU HW_RVL USE_SPEEDHACKS)
target_compile_options(fbneo_registry PRIVATE -UPPC -ffunction-sections -fdata-sections -fpermissive)
target_sources(retrou_fbneo_gx2 PRIVATE $<TARGET_OBJECTS:fbneo_registry>)

add_custom_target(stage_wuhb
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroNESU"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroSNESU"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroGBAU"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/retrou_nes_gx2.wuhb"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroNESU/RetroNESU.wuhb"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/retrou_snes_gx2.wuhb"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroSNESU/RetroSNESU.wuhb"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/retrou_gba_gx2.wuhb"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/RetroGBAU/RetroGBAU.wuhb"
    DEPENDS retrou_nes_gx2_wuhb retrou_snes_gx2_wuhb retrou_gba_gx2_wuhb
    COMMENT "Staging per-console WUHB files"
    VERBATIM
)

# Complete local test set, including RPX for Tiramisu.
add_custom_target(stage_apps ALL DEPENDS stage_pair_n64)
foreach(SYSTEM_APP "nes;RetroNESU" "snes;RetroSNESU" "gba;RetroGBAU" "msx;RetroMSXU" "fbneo;RetroFBNeoU" "atari2600;RetroAtari2600U")
    list(GET SYSTEM_APP 0 STAGE_SYSTEM)
    list(GET SYSTEM_APP 1 STAGE_NAME)
    add_custom_target(stage_pair_${STAGE_SYSTEM}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/${STAGE_NAME}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/retrou_${STAGE_SYSTEM}_gx2.wuhb"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/${STAGE_NAME}/${STAGE_NAME}.wuhb"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/retrou_${STAGE_SYSTEM}_gx2.rpx"
            "${CMAKE_CURRENT_SOURCE_DIR}/../dist/wiiu/apps/${STAGE_NAME}/${STAGE_NAME}.rpx"
        DEPENDS retrou_${STAGE_SYSTEM}_gx2_wuhb)
    add_dependencies(stage_apps stage_pair_${STAGE_SYSTEM})
endforeach()

# Production default: the seven stage_apps pairs. Legacy prototypes remain
# explicitly invocable; WUT's bundle targets otherwise add them back to ALL.
foreach(prototype retrou_nes retrou_snes retrou_gba retrou_gx2_test retrou_gx2_diag)
    foreach(candidate "${prototype}" "${prototype}_wuhb")
        if(TARGET "${candidate}")
            set_target_properties("${candidate}" PROPERTIES EXCLUDE_FROM_ALL TRUE)
        endif()
    endforeach()
endforeach()

# RetroNet: cliente C++/WUT aislado (descubrimiento HTTP, STUN/UDP, relay
# WebSocket con libcurl+mbedTLS y capa fiable). No se enlaza aun en las apps;
# se compila como biblioteca estatica para la integracion futura.
add_library(retronet_client STATIC
    src/retronet/rn_protocol.cpp
    src/retronet/rn_net.cpp
    src/retronet/rn_stun.cpp
    src/retronet/rn_rendezvous.cpp
    src/retronet/rn_reliable.cpp
    src/retronet/rn_session.cpp
    src/retronet/rn_curl.cpp
)
target_include_directories(retronet_client PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    /opt/devkitpro/wut/include
    /opt/devkitpro/portlibs/wiiu/include
    /opt/devkitpro/portlibs/ppc/include
)
target_compile_definitions(retronet_client PUBLIC RETRONET_ENABLE_CURL=1)
target_link_libraries(retronet_client PUBLIC curl mbedtls mbedx509 mbedcrypto)
