#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>

inline constexpr LONG kProtocol = 7;
inline constexpr ULONGLONG kInitializationTimeoutMs = 30000;
inline constexpr ULONGLONG kControllerTimeoutMs = 8000;

enum Status : LONG {
    Starting,
    Running,
    Unsupported,
    Failed,
    Stopped
};
enum class InitStage : LONG {
    None,
    Layout,
    Window,
    Settings,
    Materials,
    Glow,
    Aim,
    Renderer,
    Complete
};

inline const char* InitStageText(InitStage stage) {
    switch (stage) {
        case InitStage::Layout:
            return "проверка кода игры";
        case InitStage::Window:
            return "ожидание окна игры";
        case InitStage::Settings:
            return "загрузка настроек";
        case InitStage::Materials:
            return "ожидание системы материалов игры";
        case InitStage::Glow:
            return "подключение визуализации";
        case InitStage::Aim:
            return "подключение обработки ввода";
        case InitStage::Renderer:
            return "создание графического интерфейса";
        case InitStage::Complete:
            return "запуск завершён";
        default:
            return "начало подключения";
    }
}

struct SharedState {
    LONG protocol;
    volatile LONG enabled;
    volatile LONG stop;
    volatile LONG status;
    volatile LONG creeps;
    volatile LONG heroes;
    volatile LONG projected;
    volatile LONG frames;
    volatile LONG heartbeat;
    volatile LONG sceneReady;
    volatile LONG initStage;
    char initError[256];
    volatile LONG controllerDetached;
    void* unloadStub;
    void* unloadData;
    char licenseToken[65];
};

inline void MappingName(DWORD pid, wchar_t (&name)[80]) {
    swprintf_s(name, L"Local\\RobrunXT_%lu", pid);
}

inline LONG ReadAtomic(volatile LONG* value) {
    return InterlockedCompareExchange(value, 0, 0);
}

inline bool ControllerHeartbeatExpired(SharedState& state, ULONGLONG elapsed) {
    return !ReadAtomic(&state.controllerDetached) && elapsed > kControllerTimeoutMs;
}

struct Vec3 {
    float x, y, z;
};

struct Matrix {
    float m[4][4];
};
