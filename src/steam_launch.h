#pragma once
#include "platform.h"
#include "operation.h"
#include <functional>

void LaunchWithSteam(Operation& operation,
                     const std::function<void()>& validate,
                     const std::function<void()>& prepare,
                     const std::function<void(launch::Stage)>& progress,
                     const std::function<void(DWORD)>& detected,
                     const std::function<void(DWORD, HANDLE)>& attach,
                     const std::function<void(HANDLE)>& trackGame = {});
