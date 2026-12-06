#pragma once
#include "robrun_aim_settings.h"
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>

namespace robrun::aim_math {
    inline float SmoothStep(float delta, float factor, float seconds, AimSmooth mode) {
        const float amount = std::clamp(factor * .01f, 0.f, 1.f);
        const float dt = std::clamp(seconds, .001f, .05f);
        if (amount == 0.f)
            return delta;
        if (mode == AimSmooth::Linear) {
            const float speed = 30.f + 690.f * (1.f - amount);
            return std::clamp(delta, -speed * dt, speed * dt);
        }
        const float tau = .012f + .24f * amount;
        float alpha = 1.f - std::exp(-dt / tau);
        if (mode == AimSmooth::Humanized)
            alpha *= .55f + .45f * std::min(1.f, std::abs(delta) / 3.f);
        return delta * alpha;
    }

    inline float ResidualLimitDegrees(float radiusM, float distanceM) {
        return std::atan2(.2f * std::max(0.f, radiusM), std::max(.0254f, distanceM)) *
               (180.f / std::numbers::pi_v<float>);
    }

    inline float VerticalFocalScale(const std::array<float, 16>& projection) {
        const float w = projection[11];
        if (!std::isfinite(w) || w == 0.f || !std::isfinite(projection[5]))
            return 0.f;
        const float epsilon = 1.e-6f * std::abs(w);
        if (!(std::abs(projection[3]) <= epsilon && std::abs(projection[7]) <= epsilon &&
              std::abs(projection[15]) <= epsilon))
            return 0.f;
        const float focal = std::abs(projection[5] / w);
        return std::isfinite(focal) ? focal : 0.f;
    }

    inline float FovRadiusPixels(float verticalFocalScale, float heightPx, float halfAngleDegrees) {
        if (!std::isfinite(verticalFocalScale) || verticalFocalScale <= 0.f || !std::isfinite(heightPx) ||
            heightPx <= 0.f || !std::isfinite(halfAngleDegrees) || halfAngleDegrees <= 0.f || halfAngleDegrees >= 90.f)
            return 0.f;
        return .5f * heightPx * verticalFocalScale * std::tan(halfAngleDegrees * (std::numbers::pi_v<float> / 180.f));
    }

    inline std::uint32_t HumanizerHash(std::uint32_t x) {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        return x ^ (x >> 16);
    }

    inline unsigned HumanizerGroup(unsigned mask, std::uint32_t draw, const std::array<unsigned, 4>& weights) {
        unsigned total = 0;
        for (unsigned i = 0; i < weights.size(); ++i)
            if (mask & (1u << i))
                total += std::min(weights[i], 100u);
        unsigned choice = static_cast<unsigned>((static_cast<std::uint64_t>(draw) * total) >> 32);
        for (unsigned i = 0; i < weights.size(); ++i) {
            if (!(mask & (1u << i)))
                continue;
            const unsigned weight = std::min(weights[i], 100u);
            if (choice < weight)
                return 1u << i;
            choice -= weight;
        }
        return 0;
    }

    struct Offset {
        float x, y, z;
    };

    inline Offset HumanizerOffset(std::uint32_t seed, float radiusM) {
        const auto unit = [](std::uint32_t x) {
            return static_cast<float>(x >> 8) / 16777216.f;
        };
        const float z = 2.f * unit(HumanizerHash(seed)) - 1.f;
        const float azimuth = unit(HumanizerHash(seed ^ 0xb5297a4du)) * (2.f * std::numbers::pi_v<float>);
        const float radius =
            std::min(.0508f, .2f * std::max(0.f, radiusM)) * std::cbrt(unit(HumanizerHash(seed ^ 0x68e31da4u)));
        const float xy = std::sqrt(std::max(0.f, 1.f - z * z));
        return {radius * xy * std::cos(azimuth), radius * xy * std::sin(azimuth), radius * z};
    }

    struct Angles {
        double yaw{}, pitch{};
    };

    class InputSmoothing {
        bool ready_{};
        double epoch_{}, last_{};
        std::uint64_t tick_{};
        Angles previous_{}, older_{}, newer_{}, output_{};

        static Angles Blend(Angles a, Angles b, double fraction) {
            return {a.yaw + (b.yaw - a.yaw) * fraction, a.pitch + (b.pitch - a.pitch) * fraction};
        }

    public:
        void Reset() {
            *this = {};
        }

        std::optional<Angles> Push(double seconds, Angles input) {
            constexpr double tickRate = 64.0;
            constexpr double strength = static_cast<double>(AimSettings::inputSmoothing) / 100.0;
            if (!std::isfinite(seconds) || !std::isfinite(input.yaw) || !std::isfinite(input.pitch)) {
                Reset();
                return std::nullopt;
            }
            input.yaw = std::remainder(input.yaw, 360.);
            input.pitch = std::clamp(input.pitch, -89., 89.);
            if (!ready_ || seconds < last_ || seconds - last_ > .25) {
                ready_ = true;
                tick_ = 0;
                epoch_ = last_ = seconds;
                previous_ = older_ = newer_ = output_ = input;
                return output_;
            }
            input.yaw = previous_.yaw + std::remainder(input.yaw - previous_.yaw, 360.);
            if (seconds == last_) {
                previous_ = input;
                return output_;
            }
            const double elapsedTicks = (seconds - epoch_) * tickRate;
            const auto due = static_cast<std::uint64_t>(std::floor(elapsedTicks + 1e-7));
            while (tick_ < due) {
                const double boundary = epoch_ + static_cast<double>(++tick_) / tickRate;
                older_ = newer_;
                newer_ = Blend(previous_, input, std::clamp((boundary - last_) / (seconds - last_), 0., 1.));
            }
            const double fraction = std::clamp(elapsedTicks - static_cast<double>(tick_), 0., 1.);
            output_ = Blend(input, Blend(older_, newer_, fraction), strength);
            previous_ = input;
            last_ = seconds;
            return output_;
        }
    };
}
