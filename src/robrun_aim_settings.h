#pragma once
#include <windows.h>
#include <algorithm>
#include <array>

namespace robrun {
    enum class AimType : int {
        PSilent = 1
    };
    enum class AimMode : int {
        Default,
        Humanizer
    };
    enum class AimSmooth : int {
        Humanized,
        Exponential,
        Linear
    };
    enum class AimSelection : int {
        Fov,
        Distance,
        Health,
        HealthPercent
    };

    enum AimTarget : unsigned {
        AimCivilian = 1,
        AimRobs = 2,
        AimPolice = 4
    };

    enum AimBone : unsigned {
        AimHead = 1,
        AimBody = 2,
        AimArms = 4,
        AimLegs = 8
    };

    struct AimSettings {
        bool enabled = false, onlyYaw = false, lockTarget = true;
        static constexpr AimType type = AimType::PSilent;
        AimMode mode = AimMode::Humanizer;
        AimSmooth smooth = AimSmooth::Humanized;
        AimSelection selection = AimSelection::Fov;
        int bind = VK_LBUTTON;
        static constexpr float inputSmoothing = 55.f;
        float fov = 4.f, pitch = 42.f, yaw = 58.f, hitchance = 92.f;
        unsigned targets = AimCivilian | AimRobs | AimPolice, autoFire = 0, bones = AimHead | AimBody;
        std::array<unsigned, 4> boneWeights{20, 80, 15, 15};
        bool ignoreInvulnerable = true, ignoreKnock = true, ignoreClanMembers = true;
        bool ignoreCars = false;
        float vehicleHitchance = 92.f;
        bool renderFov = true;
        std::array<float, 4> fovColor{1.f, .357f, .122f, .85f};
        bool operator==(const AimSettings&) const = default;
    };

    inline unsigned AimBoneCount(unsigned mask) {
        unsigned count = 0;
        for (mask &= 15; mask; mask &= mask - 1)
            ++count;
        return count;
    }

    inline void DistributeAimBones(AimSettings& s, unsigned mask, unsigned percent) {
        mask &= 15;
        const auto count = AimBoneCount(mask);
        if (!count)
            return;
        unsigned total = 0, assigned = 0;
        std::array<unsigned, 4> remainders{};
        for (unsigned i = 0; i < 4; ++i)
            if (mask & (1u << i))
                total += s.boneWeights[i];
        const bool equal = total == 0;
        if (equal)
            total = count;
        for (unsigned i = 0; i < 4; ++i)
            if (mask & (1u << i)) {
                const auto scaled = percent * (equal ? 1u : s.boneWeights[i]);
                s.boneWeights[i] = scaled / total;
                remainders[i] = scaled % total;
                assigned += s.boneWeights[i];
            }
        while (assigned < percent) {
            unsigned best = 4;
            for (unsigned i = 0; i < 4; ++i)
                if ((mask & (1u << i)) && (best == 4 || remainders[i] > remainders[best]))
                    best = i;
            ++s.boneWeights[best];
            remainders[best] = 0;
            ++assigned;
        }
    }

    inline void NormalizeAimBones(AimSettings& s) {
        s.bones &= 15;
        if (!s.bones)
            s.bones = AimHead;
        for (auto& weight : s.boneWeights)
            weight = std::min(weight, 100u);
        DistributeAimBones(s, s.bones, 100);
    }

    inline void SetAimBoneWeight(AimSettings& s, unsigned index, unsigned percent) {
        if (index >= 4 || !(s.bones & (1u << index)))
            return;
        NormalizeAimBones(s);
        const auto others = s.bones & ~(1u << index);
        s.boneWeights[index] = others ? std::min(percent, 100u) : 100u;
        if (others)
            DistributeAimBones(s, others, 100 - s.boneWeights[index]);
    }
}
