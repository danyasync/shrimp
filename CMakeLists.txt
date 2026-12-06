cmake_minimum_required(VERSION 3.21)
project(
    RobrunLoader
    VERSION 0.1.66
    LANGUAGES C CXX RC ASM_MASM
)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT WIN32
   OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
   OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8
   OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64"
)
    message(FATAL_ERROR "Build with MSVC and the x64 Windows toolchain")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
add_compile_options(
    "$<$<COMPILE_LANGUAGE:CXX>:/W4;/WX;/utf-8;/permissive->"
    "$<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CONFIG:Release>>:/O2;/Gy>"
)
add_compile_options("$<$<COMPILE_LANGUAGE:ASM_MASM>:/W3;/WX>")
add_link_options("$<$<CONFIG:Release>:/OPT:REF;/OPT:ICF;/INCREMENTAL:NO;/DEBUG:NONE>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/${PROJECT_VERSION}")
foreach(config Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER "${config}" config_upper)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_SOURCE_DIR}/bin/${PROJECT_VERSION}")
endforeach()

configure_file(src/build_version.h.in "${CMAKE_BINARY_DIR}/generated/build_version.h" @ONLY)
configure_file("${CMAKE_SOURCE_DIR}/assets/driver/KKYUM.sys" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/KKYUM.sys" COPYONLY)
file(MAKE_DIRECTORY "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/licenses")
configure_file(vendor/imgui/LICENSE.txt "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/licenses/ImGui.txt" COPYONLY)
configure_file(assets/menu/Inter-LICENSE.txt "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/licenses/Inter.txt" COPYONLY)
add_library(
    CreepGui STATIC
    vendor/imgui/imgui.cpp vendor/imgui/imgui_draw.cpp vendor/imgui/imgui_tables.cpp vendor/imgui/imgui_widgets.cpp
    vendor/imgui/backends/imgui_impl_win32.cpp vendor/imgui/backends/imgui_impl_dx11.cpp
)
add_library(
    minhook STATIC vendor/minhook/src/buffer.c vendor/minhook/src/hook.c vendor/minhook/src/trampoline.c
                   vendor/minhook/src/hde/hde32.c vendor/minhook/src/hde/hde64.c
)
target_include_directories(minhook PUBLIC vendor/minhook/include vendor/minhook/src)
target_include_directories(CreepGui PUBLIC vendor/imgui vendor/imgui/backends "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(
    CreepGui
    PUBLIC user32
           gdi32
           d3d11
           dxgi
           d3dcompiler
           dwmapi
           imm32
)
add_executable(ShrimpShaderBuilder EXCLUDE_FROM_ALL tools/build/build_shaders.cpp)
set_target_properties(ShrimpShaderBuilder PROPERTIES RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools")
target_link_libraries(ShrimpShaderBuilder PRIVATE d3dcompiler)
set(SHRIMP_SHADERS
    "${CMAKE_BINARY_DIR}/generated/shrimp_preview_vs.h" "${CMAKE_BINARY_DIR}/generated/shrimp_preview_ps.h"
    "${CMAKE_BINARY_DIR}/generated/shrimp_interface_vs.h" "${CMAKE_BINARY_DIR}/generated/shrimp_interface_ps.h"
)
add_custom_command(
    OUTPUT ${SHRIMP_SHADERS}
    COMMAND ShrimpShaderBuilder "${CMAKE_BINARY_DIR}/generated"
    DEPENDS ShrimpShaderBuilder tools/build/build_shaders.cpp
    VERBATIM
)
add_custom_target(ShrimpShaders DEPENDS ${SHRIMP_SHADERS})
add_dependencies(CreepGui ShrimpShaders)
add_library(StellarLicensing STATIC src/licensing.cpp)
target_link_libraries(StellarLicensing PUBLIC winhttp bcrypt advapi32)

configure_file(src/launcher_resources.rc.in "${CMAKE_BINARY_DIR}/launcher_resources.rc" @ONLY)
add_executable(StellarIconBuilder EXCLUDE_FROM_ALL tools/build/build_icon.cpp)
set_target_properties(StellarIconBuilder PROPERTIES RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools")
target_link_libraries(StellarIconBuilder PRIVATE windowscodecs ole32)
add_custom_command(
    OUTPUT "${CMAKE_BINARY_DIR}/stellar.ico" "${CMAKE_BINARY_DIR}/logo_xt.png"
    COMMAND StellarIconBuilder "${CMAKE_SOURCE_DIR}/assets/icons/newlogo_xt.svg" "${CMAKE_BINARY_DIR}/stellar.ico"
            "${CMAKE_BINARY_DIR}/logo_xt.png"
    DEPENDS StellarIconBuilder "${CMAKE_SOURCE_DIR}/assets/icons/newlogo_xt.svg"
)
set(SHRIMP_MENU_ICON_OUTPUTS)
foreach(
    icon
    instant_loot
    wall
    health_fill
    box
    omni_sprint
    visibility_colors
    caried_value
    map_new
    auto_loot
    names_in_lockers
    lables
    cfg
)
    set(output "${CMAKE_BINARY_DIR}/generated/menu/${icon}.png")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND StellarIconBuilder --menu "${CMAKE_SOURCE_DIR}/assets/icons/${icon}.svg" "${output}"
        DEPENDS StellarIconBuilder "${CMAKE_SOURCE_DIR}/assets/icons/${icon}.svg"
        VERBATIM
    )
    list(APPEND SHRIMP_MENU_ICON_OUTPUTS "${output}")
endforeach()
add_custom_target(ShrimpMenuIcons DEPENDS ${SHRIMP_MENU_ICON_OUTPUTS})
add_dependencies(CreepGui ShrimpMenuIcons)
set_source_files_properties(
    "${CMAKE_BINARY_DIR}/launcher_resources.rc"
    PROPERTIES OBJECT_DEPENDS
               "${CMAKE_BINARY_DIR}/stellar.ico;${CMAKE_BINARY_DIR}/logo_xt.png;${SHRIMP_MENU_ICON_OUTPUTS}"
)
add_library(RobrunOverlay SHARED src/robrun_overlay.cpp "${CMAKE_BINARY_DIR}/launcher_resources.rc")
target_compile_options(RobrunOverlay PRIVATE /GS- /guard:cf-)
target_link_options(RobrunOverlay PRIVATE /BASE:0x7A00000000 /DYNAMICBASE:NO /ENTRY:OverlayEntry)
target_link_libraries(RobrunOverlay PRIVATE CreepGui StellarLicensing minhook dcomp windowscodecs ole32)
add_library(
    SentryProxy SHARED src/sentry_proxy/sentry_proxy.cpp src/sentry_proxy/sentry_stubs.asm src/sentry_proxy/sentry.def
                       src/sentry_proxy/sentry.rc
)
set_target_properties(SentryProxy PROPERTIES OUTPUT_NAME "SentryProxy")
target_link_libraries(SentryProxy PRIVATE user32)
add_custom_command(
    OUTPUT "${CMAKE_SOURCE_DIR}/release/release.generated.h"
    COMMAND "${CMAKE_COMMAND}" "-DMODULE=$<TARGET_FILE:RobrunOverlay>" "-DOUTPUT=${CMAKE_SOURCE_DIR}/release"
            "-DVERSION=${PROJECT_VERSION}" -P "${CMAKE_SOURCE_DIR}/cmake/GenerateRelease.cmake"
    DEPENDS RobrunOverlay "${CMAKE_SOURCE_DIR}/cmake/GenerateRelease.cmake"
    VERBATIM
)
add_custom_target(RobrunRelease DEPENDS "${CMAKE_SOURCE_DIR}/release/release.generated.h")

add_executable(
    CreepInjector WIN32
    src/injector.cpp
    src/steam_launch.cpp
    src/game_compatibility.cpp
    src/launcher_ui.cpp
    src/launcher_update.cpp
    src/manual_map.cpp
    src/manual_map_stub.asm
    src/proxy_payload.cpp
    src/eac_driver.cpp
    "${CMAKE_BINARY_DIR}/launcher_resources.rc"
    release/release.generated.h
)
set_target_properties(CreepInjector PROPERTIES OUTPUT_NAME "SHRIMP")
add_dependencies(CreepInjector RobrunRelease SentryProxy)
file(
    GENERATE
    OUTPUT "${CMAKE_BINARY_DIR}/launcher_payload.rc"
    CONTENT
        "106 RCDATA \"$<TARGET_FILE:SentryProxy>\"\n108 RCDATA \"${CMAKE_SOURCE_DIR}/assets/driver/KKYUM.sys\"\n109 RCDATA \"${CMAKE_SOURCE_DIR}/vendor/imgui/LICENSE.txt\"\n110 RCDATA \"${CMAKE_SOURCE_DIR}/assets/menu/Inter-LICENSE.txt\"\n119 RCDATA \"${CMAKE_SOURCE_DIR}/assets/driver/driver.stl\"\n"
)
target_sources(CreepInjector PRIVATE "${CMAKE_BINARY_DIR}/launcher_payload.rc")
set_source_files_properties(
    "${CMAKE_BINARY_DIR}/launcher_payload.rc"
    PROPERTIES
        OBJECT_DEPENDS
        "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/SentryProxy.dll;${CMAKE_SOURCE_DIR}/assets/driver/KKYUM.sys;${CMAKE_SOURCE_DIR}/vendor/imgui/LICENSE.txt;${CMAKE_SOURCE_DIR}/assets/menu/Inter-LICENSE.txt;${CMAKE_SOURCE_DIR}/assets/driver/driver.stl"
)
target_include_directories(CreepInjector PRIVATE "${CMAKE_BINARY_DIR}/generated" "${CMAKE_SOURCE_DIR}/release")
target_link_libraries(
    CreepInjector
    PRIVATE CreepGui
            StellarLicensing
            user32
            gdi32
            bcrypt
            comctl32
            shell32
            winhttp
            advapi32
            windowscodecs
            ole32
            dcomp
            psapi
            crypt32
            wevtapi
)
set(CREEP_BINARY_FILE "SHRIMP.exe")
set(CREEP_BINARY_DESCRIPTION "SHRIMP Launcher")
set(CREEP_BINARY_TYPE VFT_APP)
configure_file(src/version.rc.in "${CMAKE_BINARY_DIR}/generated/CreepInjector.version.rc" @ONLY)
target_sources(CreepInjector PRIVATE "${CMAKE_BINARY_DIR}/generated/CreepInjector.version.rc")

include(cmake/AdminTools.cmake)
include(cmake/DiscordBot.cmake)

install(TARGETS CreepInjector RUNTIME DESTINATION . COMPONENT Client)
install(
    FILES vendor/imgui/LICENSE.txt
    DESTINATION licenses
    RENAME ImGui.txt
    COMPONENT Client
)
install(
    FILES assets/menu/Inter-LICENSE.txt
    DESTINATION licenses
    RENAME Inter.txt
    COMPONENT Client
)
install(
    FILES vendor/minhook/LICENSE.txt
    DESTINATION licenses
    RENAME MinHook.txt
    COMPONENT Client
)
install(TARGETS ShrimpTools RUNTIME DESTINATION . COMPONENT Tools)
install(
    FILES vendor/imgui/LICENSE.txt
    DESTINATION licenses
    RENAME ImGui.txt
    COMPONENT Tools
)
install(
    FILES assets/menu/Inter-LICENSE.txt
    DESTINATION licenses
    RENAME Inter.txt
    COMPONENT Tools
)
install(
    FILES assets/icons/Lucide-LICENSE.txt
    DESTINATION licenses
    RENAME Lucide.txt
    COMPONENT Tools
)
set(CPACK_GENERATOR ZIP)
set(CPACK_SOURCE_GENERATOR "")
set(CPACK_PACKAGE_NAME SHRIMP)
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_SOURCE_DIR}/release/packages")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_ARCHIVE_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL Client Tools)
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_COMPONENT_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_ARCHIVE_CLIENT_FILE_NAME "SHRIMP-${PROJECT_VERSION}")
set(CPACK_ARCHIVE_TOOLS_FILE_NAME "SHRIMP-TOOLS-0.1.0")
include(CPack)
