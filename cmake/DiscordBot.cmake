add_executable(ShrimpBotCore discord_bot/bot.cpp)
set_target_properties(
    ShrimpBotCore PROPERTIES OUTPUT_NAME "shrimp-bot-core" RUNTIME_OUTPUT_DIRECTORY_RELEASE
                                                           "${CMAKE_SOURCE_DIR}/discord_bot/dist"
)
file(GLOB SHRIMP_WASI_COMPILERS "${CMAKE_BINARY_DIR}/wasi-sdk-*/bin/clang++.exe")
if(SHRIMP_WASI_COMPILERS)
    list(GET SHRIMP_WASI_COMPILERS 0 SHRIMP_WASI_CXX)
    add_custom_command(
        OUTPUT "${CMAKE_SOURCE_DIR}/discord_bot/dist/bot.wasm"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_SOURCE_DIR}/discord_bot/dist"
        COMMAND
            "${SHRIMP_WASI_CXX}" -std=c++20 -O2 -Wall -Wextra -Werror -fno-exceptions -mexec-model=reactor
            -Wl,--max-memory=67108864 "${CMAKE_SOURCE_DIR}/discord_bot/bot.cpp" -o
            "${CMAKE_SOURCE_DIR}/discord_bot/dist/bot.wasm"
        DEPENDS discord_bot/bot.cpp discord_bot/vendor/json.hpp
        VERBATIM
    )
    add_custom_target(ShrimpBotWasm ALL DEPENDS "${CMAKE_SOURCE_DIR}/discord_bot/dist/bot.wasm")
endif()
