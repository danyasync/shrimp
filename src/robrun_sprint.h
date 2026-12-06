#pragma once
#include <cmath>

namespace robrun::sprint {
    struct Vector {
        float x{}, y{};
    };

    inline bool Moving(Vector value) {
        return std::isfinite(value.x) && std::isfinite(value.y) && value.x * value.x + value.y * value.y > .0001f &&
               std::abs(value.x) <= 1.01f && std::abs(value.y) <= 1.01f;
    }

    inline bool Heading(Vector movement, float& yaw) {
        if (!Moving(movement))
            return false;
        yaw = std::atan2(movement.x, movement.y);
        return true;
    }
}
