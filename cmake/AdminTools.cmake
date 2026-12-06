add_executable(StellarAdmin EXCLUDE_FROM_ALL tools/admin/stellar_admin.cpp)
target_include_directories(StellarAdmin PRIVATE src)
target_link_libraries(StellarAdmin PRIVATE winhttp bcrypt advapi32 version shell32 ole32)
set_target_properties(
    StellarAdmin PROPERTIES OUTPUT_NAME "stellar-admin" RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_SOURCE_DIR}/admin"
)

configure_file(src/admin/resources.rc.in "${CMAKE_BINARY_DIR}/tools_resources.rc" @ONLY)
set_source_files_properties(
    "${CMAKE_BINARY_DIR}/tools_resources.rc"
    PROPERTIES
        OBJECT_DEPENDS
        "${CMAKE_BINARY_DIR}/stellar.ico;${CMAKE_BINARY_DIR}/logo_xt.png;${CMAKE_SOURCE_DIR}/assets/icons/tools-icons.svg;${CMAKE_SOURCE_DIR}/assets/icons/arrow2.png"
)
add_executable(ShrimpTools WIN32 src/admin/main.cpp "${CMAKE_BINARY_DIR}/tools_resources.rc")

target_include_directories(ShrimpTools PRIVATE src)
target_link_libraries(
    ShrimpTools
    PRIVATE CreepGui
            dcomp
            windowscodecs
            ole32
            d2d1
            winhttp
            bcrypt
            advapi32
            comdlg32
)
set_target_properties(
    ShrimpTools PROPERTIES OUTPUT_NAME "SHRIMP TOOLS" RUNTIME_OUTPUT_DIRECTORY_RELEASE
                                                      "${CMAKE_SOURCE_DIR}/admin/tools"
)
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/admin/tools/licenses")
configure_file(vendor/imgui/LICENSE.txt "${CMAKE_SOURCE_DIR}/admin/tools/licenses/ImGui.txt" COPYONLY)
configure_file(assets/menu/Inter-LICENSE.txt "${CMAKE_SOURCE_DIR}/admin/tools/licenses/Inter.txt" COPYONLY)
configure_file(assets/icons/Lucide-LICENSE.txt "${CMAKE_SOURCE_DIR}/admin/tools/licenses/Lucide.txt" COPYONLY)
add_executable(ShrimpToolsSetup EXCLUDE_FROM_ALL tools/admin/tools_setup.cpp)
target_include_directories(ShrimpToolsSetup PRIVATE src)
target_link_libraries(ShrimpToolsSetup PRIVATE winhttp bcrypt advapi32 ole32)
set_target_properties(ShrimpToolsSetup PROPERTIES RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools")
