cmake_minimum_required(VERSION 3.20)
project(RetroU64 LANGUAGES C CXX)

if(NOT CAFEOS)
    message(FATAL_ERROR "Configure with devkitPro powerpc-eabi-cmake for Wii U")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(PPC_OBJCOPY NAMES powerpc-eabi-objcopy
    HINTS "${DEVKITPRO}/devkitPPC/bin" REQUIRED)

include(cmake/EngineSources.cmake)
set(PLAYER "${CMAKE_CURRENT_SOURCE_DIR}/platform/wiiu/player")
set(SERVICES "${CMAKE_CURRENT_SOURCE_DIR}/platform/wiiu/services")
set(GX2 "${CMAKE_CURRENT_SOURCE_DIR}/third_party/gliden64/src")
set(CAFEGLSL "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cafeglsl")
set(ADAPTED "${CMAKE_CURRENT_BINARY_DIR}/adapted")
set(portlib_includes "${DEVKITPRO}/portlibs/wiiu/include" "${DEVKITPRO}/portlibs/ppc/include")
file(MAKE_DIRECTORY "${ADAPTED}")

foreach(component audio video)
    if(component STREQUAL "audio")
        set(extension c)
    else()
        set(extension cpp)
    endif()
    set(patcher "${CMAKE_CURRENT_SOURCE_DIR}/tools/patch-n64-${component}.py")
    set(input "${PLAYER}/${component}.${extension}")
    add_custom_command(OUTPUT "${ADAPTED}/${component}.${extension}"
        COMMAND "${Python3_EXECUTABLE}" "${patcher}" "${input}" "${ADAPTED}/${component}.${extension}"
        DEPENDS "${patcher}" "${input}" VERBATIM)
endforeach()
set(glide_patcher "${CMAKE_CURRENT_SOURCE_DIR}/tools/patch-n64-gliden64.py")
add_custom_command(OUTPUT "${ADAPTED}/common.cpp" "${ADAPTED}/window.cpp"
    COMMAND "${Python3_EXECUTABLE}" "${glide_patcher}" "${GX2}"
        "${ADAPTED}/common.cpp" "${ADAPTED}/window.cpp"
    DEPENDS "${glide_patcher}" "${GX2}/common/CommonAPIImpl_common.cpp" "${GX2}/DisplayWindow.cpp"
    VERBATIM)

add_library(retrou64_rsp OBJECT platform/wiiu/player/rsp_lle.c
    third_party/cxd4/su.c third_party/cxd4/vu/vu.c third_party/cxd4/vu/multiply.c
    third_party/cxd4/vu/add.c third_party/cxd4/vu/select.c third_party/cxd4/vu/logical.c
    third_party/cxd4/vu/divide.c)
target_include_directories(retrou64_rsp PRIVATE third_party/cxd4)
target_compile_options(retrou64_rsp PRIVATE -std=gnu11 -fno-strict-aliasing)
add_custom_command(OUTPUT "${ADAPTED}/rsp.o"
    COMMAND "${CMAKE_C_COMPILER}" -r -nostdlib -o "${ADAPTED}/rsp-unfiltered.o" $<TARGET_OBJECTS:retrou64_rsp>
    COMMAND "${PPC_OBJCOPY}" -w "--keep-global-symbol=rsp_lle_*"
        "${ADAPTED}/rsp-unfiltered.o" "${ADAPTED}/rsp.o"
    DEPENDS retrou64_rsp $<TARGET_OBJECTS:retrou64_rsp>
    COMMAND_EXPAND_LISTS VERBATIM)

set(not64_includes platform/wiiu/shim "${SERVICES}" "${PLAYER}" third_party/not64 third_party/minilzo)
set(not64_defines HW_RVL NOASM USE_EXPANSION USE_RECOMP_CACHE PPC_DYNAREC FASTMEM RELEASE PROFILE)
set(platform_sources
    "${SERVICES}/retrou64_jit.c" "${SERVICES}/lwp_heap.c" "${SERVICES}/romcache.c"
    "${PLAYER}/plugins.c" "${PLAYER}/saves.c" "${PLAYER}/saves_wiiu.c"
    "${PLAYER}/states.c" "${PLAYER}/input.c" "${PLAYER}/writer.c"
    "${PLAYER}/gamedb.c" "${PLAYER}/tpak.c" "${PLAYER}/gb_tower_hle.c"
    "${ADAPTED}/audio.c")
add_library(retrou64_graphics OBJECT ${GLIDEN64_SOURCES}
    "${ADAPTED}/video.cpp" "${ADAPTED}/common.cpp" "${ADAPTED}/window.cpp"
    platform/wiiu/replay/source/core_wiiu.cpp)
target_include_directories(retrou64_graphics PRIVATE "${GX2}/Graphics/GX2Context/shim"
    "${GX2}" "${GX2}/inc" "${GX2}/osal" "${CAFEGLSL}/include" platform/wiiu/replay/inc
    "${SERVICES}" "${PLAYER}" ${portlib_includes})
target_compile_definitions(retrou64_graphics PRIVATE OS_LINUX MUPENPLUSAPI TXFILTER_LIB
    RETROU64_GX2_GFX NDEBUG REPORT_NO_CONSOLE)
target_compile_options(retrou64_graphics PRIVATE -ffp-contract=off $<$<CONFIG:Release>:-O2>)
# xxHash uses always_inline on indirect calls that devkitPPC cannot inline at -O0.
set_source_files_properties(third_party/gliden64/src/CRC_OPT.cpp PROPERTIES
    COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")

add_library(retrou64_engine STATIC ${NOT64_SOURCES} ${platform_sources}
    "${ADAPTED}/rsp.o" third_party/minilzo/minilzo.c $<TARGET_OBJECTS:retrou64_graphics>)
set_target_properties(retrou64_engine PROPERTIES OUTPUT_NAME retrou64)
target_include_directories(retrou64_engine PRIVATE ${not64_includes} ${portlib_includes})
target_compile_definitions(retrou64_engine PRIVATE ${not64_defines} RETROU64_RELEASE)
if(RETROU_RSP_SYNC_DIAGNOSTIC)
    set_property(SOURCE "${PLAYER}/plugins.c" APPEND PROPERTY COMPILE_DEFINITIONS RETROU_RSP_SYNC_DIAGNOSTIC=1)
    set_property(SOURCE "third_party/not64/r4300/ppc/Wrappers.c" APPEND PROPERTY COMPILE_DEFINITIONS RETROU64_COUNT_MEM=1)
endif()
if(RETROU_PROFILE_GX2)
    set_property(SOURCE "${ADAPTED}/video.cpp"
        "third_party/gliden64/src/Graphics/GX2Context/gx2_ContextImpl.cpp"
        APPEND PROPERTY COMPILE_DEFINITIONS RETROU_PROFILE_GX2=1)
endif()
if(RETROU_PROFILE_AUDIO_CORE0)
    set_property(SOURCE "${PLAYER}/plugins.c" APPEND PROPERTY COMPILE_DEFINITIONS RETROU_PROFILE_AUDIO_CORE0=1)
endif()
if(RETROU_PROFILE_GFX_WAIT_CAP)
    set_property(SOURCE "${PLAYER}/plugins.c" APPEND PROPERTY COMPILE_DEFINITIONS RETROU_PROFILE_GFX_WAIT_CAP=1)
endif()
target_compile_options(retrou64_engine PRIVATE -fno-strict-aliasing $<$<CONFIG:Release>:-O2>)
set_source_files_properties(${NOT64_SOURCES} PROPERTIES COMPILE_OPTIONS
    "-std=gnu11;-fgnu89-inline;-Wno-int-conversion;-Wno-incompatible-pointer-types;-Wno-error=implicit-function-declaration")
set_source_files_properties(${platform_sources} PROPERTIES COMPILE_OPTIONS
    "-std=gnu23;-fgnu89-inline;-Wno-int-conversion;-Wno-incompatible-pointer-types;-Wno-error=implicit-function-declaration")
target_link_libraries(retrou64_engine PUBLIC "${CAFEGLSL}/lib/libcafeglsl.a")

target_include_directories(retrou64_engine INTERFACE
    "${PLAYER}" "${SERVICES}" "${CMAKE_CURRENT_SOURCE_DIR}/platform/wiiu/shim"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/not64"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/minilzo"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libretro-common/include")
target_compile_definitions(retrou64_engine INTERFACE ${not64_defines})
