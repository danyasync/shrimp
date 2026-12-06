#pragma once
#include "robrun_aim_math.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#ifdef AIM_DEBUG
#include <cstdio>
#endif

namespace robrun::aim {
    struct Vec3 {
        float x{}, y{}, z{};

        Vec3 operator+(const Vec3& other) const {
            return {x + other.x, y + other.y, z + other.z};
        }

        Vec3 operator-(const Vec3& other) const {
            return {x - other.x, y - other.y, z - other.z};
        }

        Vec3 operator*(float scale) const {
            return {x * scale, y * scale, z * scale};
        }
    };

    inline float Dot(const Vec3& a, const Vec3& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    inline float Length(const Vec3& value) {
        return std::sqrt(Dot(value, value));
    }

    inline bool Finite(const Vec3& value) {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    inline float Wrap(float value) {
        return std::remainder(value, 360.f);
    }

    inline Vec3 Direction(float yaw, float pitch) {
        const float p = pitch * std::numbers::pi_v<float> / 180.f;
        const float y = yaw * std::numbers::pi_v<float> / 180.f;
        return {std::cos(p) * std::sin(y), std::sin(p), std::cos(p) * std::cos(y)};
    }

    inline float AngleBetween(const Vec3& a, const Vec3& b) {
        const float scale = Length(a) * Length(b);
        if (!std::isfinite(scale) || scale < 1.e-12f)
            return 0.f;
        const float ax = a.x / Length(a), ay = a.y / Length(a), az = a.z / Length(a);
        const float bx = b.x / Length(b), by = b.y / Length(b), bz = b.z / Length(b);
        const float crossX = ay * bz - az * by;
        const float crossY = az * bx - ax * bz;
        const float crossZ = ax * by - ay * bx;
        return std::atan2(std::sqrt(crossX * crossX + crossY * crossY + crossZ * crossZ),
                          std::clamp(ax * bx + ay * by + az * bz, -1.f, 1.f)) *
               180.f / std::numbers::pi_v<float>;
    }

    enum class Result : unsigned {
        Disabled,
        Menu,
        NoView,
        NoCandidate,
        Waiting,
        Selected
    };

    struct Sample {
        std::uint64_t id{};
        void* owner{};
        std::array<Vec3, 15> bones{};
        std::array<bool, 15> valid{};
        float health{-1.f}, maxHealth{};
        unsigned kind{};
        bool ally{}, local{}, dead{}, immune{}, knocked{}, clanMember{}, inVehicle{};
    };

    struct View {
        Vec3 eye{}, look{};
        float dt{1.f / 64.f};
        bool bound{}, menuOpen{}, focused{};
        bool weaponReady{}, firing{};
        unsigned shotIndex{};
        float weaponRange{600.f};
    };

    struct Placement {
        Vec3 bone{}, point{};
        unsigned group{}, weaponGroup{}, boneIndex{};
        float radius{};
        float angle{std::numeric_limits<float>::max()};
        bool visible{};
    };

    struct Output {
        Result state{Result::Disabled};
        std::uint64_t targetId{};
        Vec3 source{}, direction{};
        float yaw{}, pitch{}, error{};
        unsigned group{}, candidates{};
        bool chancePassed{};
        double chancePercent{100.0};
        void* owner{};
        unsigned boneIndex{};
        Vec3 aimPoint{};
    };

    using Visibility = bool (*)(void*, const Vec3&, const Vec3&, void*);
    using Write = void (*)(void*, const Vec3&, float, float);
    using Trigger = void (*)(void*);
    using Surface = bool (*)(void*, const Vec3&, const Vec3&, float, void*, Vec3&);

    struct Sink {
        void* context{};
        Visibility visible{};
        Write write{};
        Trigger trigger{};
        Surface surface{};
    };

    class Runtime {
        struct Anchor {
            std::uint64_t target{};
            unsigned group{}, bone{};
            Vec3 offset{};
            bool valid{};
        };

        struct Snapshot {
            std::uint64_t time{};
            std::array<Vec3, 15> bones{};
            std::array<bool, 15> valid{};
        };

        struct History {
            std::uint64_t id{};
            unsigned count{}, write{};
            std::array<Snapshot, 8> samples{};
        };

        struct SurfaceSearch {
            std::uint64_t id{}, used{};
            void* owner{};
            unsigned cursor{}, bone{};
            Vec3 offset{};
            bool valid{};
        };

        static constexpr std::array<unsigned, 15> groups{2, 2, 1, 4, 4, 4, 4, 4, 4, 8, 8, 8, 8, 8, 8};
        static constexpr std::array<float, 15> radii{
            .24f, .24f, .135f, .085f, .075f, .065f, .085f, .075f, .065f, .12f, .10f, .08f, .12f, .10f, .08f};
        std::uint32_t base_{std::random_device{}()};
        std::uint32_t delaySalt_{}, jitterSalt_{}, overshootSalt_{}, groupSalt_{}, chanceSalt_{};
        std::array<History, 8> history_{};
        std::array<SurfaceSearch, 64> surfaces_{};
        std::uint64_t surfaceUse_{};
        size_t surfaceTurn_{};
        Anchor anchor_{};
        std::uint64_t target_{};
        std::uint64_t acquired_{};
        std::uint64_t lastSeen_{};
        std::uint64_t overshootAt_{};
        std::uint64_t correctedAt_{};
        std::uint64_t nextJitter_{};
        unsigned shotSerial_{};
        unsigned lastShotIndex_{};
        unsigned targetChanges_{};
        unsigned jitterSerial_{};
        AimMode mode_{AimMode::Humanizer};
        float delayMs_{100.f}, jitterDeg_{.08f};
        float overshootYaw_{}, overshootPitch_{};
        float jitterYaw_{}, jitterPitch_{}, jitterTargetYaw_{}, jitterTargetPitch_{};
        float previousYaw_{}, previousPitch_{};
        bool smoothValid_{};
        bool corrected_{};
        bool visibilityLost_{};

        static std::uint32_t Mix(std::uint32_t value) {
            return aim_math::HumanizerHash(value);
        }

        static float Unit(std::uint32_t value) {
            return static_cast<float>(value >> 8) / 16777216.f;
        }

        static std::uint64_t Now() {
            return GetTickCount64();
        }

        std::uint32_t Draw(std::uint32_t salt, unsigned serial, std::uint64_t target) const {
            const std::uint32_t shot = Mix(base_ ^ Mix(serial + 0x9e3779b9u));
            return Mix(shot ^ salt ^ static_cast<std::uint32_t>(target) ^ static_cast<std::uint32_t>(target >> 32));
        }

        static bool InFov(const View& view, const Vec3& point, float radius, float& angle) {
            const Vec3 offset = point - view.eye;
            const float distance = Length(offset);
            if (!Finite(offset) || !std::isfinite(distance) || distance < .05f)
                return false;
            const float center = AngleBetween(view.look, offset * (1.f / distance));
            const float extent = std::asin(std::clamp(radius / distance, 0.f, 1.f)) * 180.f / std::numbers::pi_v<float>;
            angle = std::max(0.f, center - extent);
            return true;
        }

        SurfaceSearch& TrackSurface(const Sample& sample) {
            SurfaceSearch* oldest = &surfaces_.front();
            for (auto& entry : surfaces_) {
                if (entry.id == sample.id && entry.owner == sample.owner) {
                    entry.used = ++surfaceUse_;
                    return entry;
                }
                if (entry.used < oldest->used)
                    oldest = &entry;
            }
            *oldest = {};
            oldest->id = sample.id;
            oldest->owner = sample.owner;
            oldest->used = ++surfaceUse_;
            return *oldest;
        }

        static float SurfaceFraction(unsigned index, unsigned base) {
            float value = 0.f, scale = 1.f;
            while (index) {
                scale /= static_cast<float>(base);
                value += static_cast<float>(index % base) * scale;
                index /= base;
            }
            return value;
        }

        static bool SurfacePlacement(const Sample& sample,
                                     const View& view,
                                     const Vec3& look,
                                     const Vec3& contact,
                                     float range,
                                     float fov,
                                     bool onlyYaw,
                                     const Sink& sink,
                                     Placement& point) {
            if (!Finite(contact))
                return false;
            const Vec3 offset = contact - view.eye;
            const float distance = Length(offset), angle = AngleBetween(look, offset);
            if (!std::isfinite(distance) || distance < 1.f || distance > range || angle > fov ||
                (onlyYaw && std::abs(offset.y / distance - look.y) > .001f))
                return false;
            unsigned bone = 15;
            float nearest = std::numeric_limits<float>::max();
            for (unsigned i = 0; i < sample.bones.size(); ++i)
                if (sample.valid[i] && Finite(sample.bones[i])) {
                    const float gap = Length(contact - sample.bones[i]);
                    if (gap < nearest) {
                        nearest = gap;
                        bone = i;
                    }
                }
            if (bone == 15 || !sink.visible || !sink.visible(sink.context, view.eye, contact, sample.owner))
                return false;
            point = {sample.bones[bone], contact, groups[bone], sample.kind, bone, radii[bone], angle, true};
            return true;
        }

        static bool FindSurface(SurfaceSearch& search,
                                const Sample& sample,
                                const View& view,
                                const Vec3& look,
                                float range,
                                float fov,
                                bool onlyYaw,
                                unsigned budget,
                                const Sink& sink,
                                Placement& point) {
            if (!sink.surface || !sink.visible || !budget)
                return false;
            static constexpr std::array<unsigned, 15> order{11, 14, 10, 13, 9, 12, 5, 8, 4, 7, 3, 6, 0, 1, 2};
            static constexpr std::array<unsigned, 15> parents{0, 0, 1, 1, 3, 4, 1, 6, 7, 0, 9, 10, 0, 12, 13};
            const float horizontal = std::hypot(look.x, look.z);
            const Vec3 right =
                horizontal > .001f ? Vec3{look.z / horizontal, 0.f, -look.x / horizontal} : Vec3{1.f, 0.f, 0.f};
            const Vec3 up{-look.y * right.z, look.z * right.x - look.x * right.z, look.y * right.x};
            unsigned queries = 0;
            for (unsigned attempt = 0; attempt < budget * 15u && queries < budget; ++attempt) {
                const unsigned serial = search.cursor++;
                Vec3 direction = look;
                float queryRange = range;
                if (serial) {
                    const unsigned i = order[(serial - 1u) % order.size()];
                    if (!sample.valid[i] || !Finite(sample.bones[i]))
                        continue;
                    const unsigned parent = parents[i], phase = (serial - 1u) / static_cast<unsigned>(order.size());
                    const Vec3 end =
                        sample.valid[parent] && Finite(sample.bones[parent]) ? sample.bones[parent] : sample.bones[i];
                    const Vec3 midpoint = (sample.bones[i] + end) * .5f;
                    const float radius = i == 11 || i == 14 ? .22f : radii[i];
                    Vec3 probe{};
                    if (phase == 0)
                        probe = sample.bones[i] - up * (radius * .5f);
                    else if (phase == 1)
                        probe = midpoint;
                    else if (phase == 2)
                        probe = sample.bones[i] + right * (radius * .75f);
                    else if (phase == 3)
                        probe = sample.bones[i] - right * (radius * .75f);
                    else if (phase == 4)
                        probe = sample.bones[i] + up * (radius * .5f);
                    else {
                        const Vec3 half = (sample.bones[i] - end) * .5f;
                        const float width = std::abs(Dot(half, right)) + radius;
                        const float height = std::abs(Dot(half, up)) + radius;
                        probe = midpoint + right * ((2.f * SurfaceFraction(phase - 4u, 2u) - 1.f) * width) +
                                up * ((2.f * SurfaceFraction(phase - 4u, 3u) - 1.f) * height);
                    }
                    const Vec3 offset = probe - view.eye;
                    const float distance = Length(offset);
                    if (!Finite(offset) || !std::isfinite(distance) || distance < .05f || distance > range + .5f)
                        continue;
                    direction = offset * (1.f / distance);
                    if (AngleBetween(look, direction) > fov || (onlyYaw && std::abs(direction.y - look.y) > .001f))
                        continue;
                    queryRange = std::min(range, distance + 1.f);
                }
                ++queries;
                Vec3 contact{};
                if (!sink.surface(sink.context, view.eye, direction, queryRange, sample.owner, contact) ||
                    !SurfacePlacement(sample, view, look, contact, range, fov, onlyYaw, sink, point))
                    continue;
                search.bone = point.boneIndex;
                search.offset = point.point - point.bone;
                search.valid = true;
                return true;
            }
            return false;
        }

        History& Track(std::uint64_t id) {
            for (auto& entry : history_)
                if (entry.id == id)
                    return entry;
            History* slot = &history_[targetChanges_ % history_.size()];
            *slot = {};
            slot->id = id;
            return *slot;
        }

        void Remember(const Sample& sample, std::uint64_t now) {
            if (!sample.id)
                return;
            History& track = Track(sample.id);
            Snapshot snapshot{};
            snapshot.time = now;
            for (size_t i = 0; i < snapshot.bones.size(); ++i) {
                snapshot.bones[i] = sample.bones[i];
                snapshot.valid[i] = sample.valid[i];
            }
            track.samples[track.write % track.samples.size()] = snapshot;
            ++track.write;
            track.count = std::min<unsigned>(track.count + 1, static_cast<unsigned>(track.samples.size()));
        }

        bool
        Recent(const Sample& sample, std::uint64_t now, unsigned group, const View& view, Placement& placement) const {
            const History* track = nullptr;
            for (const auto& entry : history_)
                if (entry.id == sample.id)
                    track = &entry;
            if (!track || !track->count)
                return false;
            bool found = false;
            for (unsigned n = 0; n < track->count; ++n) {
                const auto& snapshot =
                    track->samples[(track->write + track->samples.size() - 1 - n) % track->samples.size()];
                if (now < snapshot.time || now - snapshot.time > 100)
                    continue;
                for (unsigned i = 0; i < snapshot.bones.size(); ++i) {
                    if (!(groups[i] & group) || !snapshot.valid[i])
                        continue;
                    float angle{};
                    if (!InFov(view, snapshot.bones[i], radii[i], angle))
                        continue;
                    if (angle > placement.angle)
                        continue;
                    placement = {
                        snapshot.bones[i], snapshot.bones[i], groups[i], sample.kind, i, radii[i], angle, true};
                    found = true;
                }
            }
            return found;
        }

        static float Factor(float distance, float offset, float fov) {
            const float range = .8f + .4f * std::clamp(distance / 120.f, 0.f, 1.f);
            const float edge = 1.f + .4f * std::clamp(offset / std::max(fov, .1f), 0.f, 1.f);
            return range * edge;
        }

    public:
        Runtime() {
            delaySalt_ = Mix(base_ ^ 0x6a09e667u);
            jitterSalt_ = Mix(base_ ^ 0xbb67ae85u);
            overshootSalt_ = Mix(base_ ^ 0x3c6ef372u);
            groupSalt_ = Mix(base_ ^ 0xa54ff53au);
            chanceSalt_ = Mix(base_ ^ 0x510e527fu);
        }

        void Reset() {
            anchor_ = {};
            target_ = 0;
            acquired_ = 0;
            lastSeen_ = 0;
            overshootAt_ = nextJitter_ = correctedAt_ = 0;
            shotSerial_ = lastShotIndex_ = targetChanges_ = 0;
            jitterSerial_ = 0;
            delayMs_ = 100.f;
            jitterDeg_ = .08f;
            overshootYaw_ = overshootPitch_ = 0.f;
            jitterYaw_ = jitterPitch_ = jitterTargetYaw_ = jitterTargetPitch_ = 0.f;
            smoothValid_ = corrected_ = false;
            visibilityLost_ = false;
            for (auto& entry : history_)
                entry = {};
            for (auto& entry : surfaces_)
                entry = {};
            surfaceUse_ = 0;
            surfaceTurn_ = 0;
        }

        Output
        Evaluate(const AimSettings& settings, const View& view, std::span<const Sample> samples, const Sink& sink) {
            Output output;
            if (mode_ != settings.mode) {
                Reset();
                mode_ = settings.mode;
            }
            if (!settings.enabled) {
                Reset();
                output.state = Result::Disabled;
                return output;
            }
            if (view.menuOpen || !view.focused) {
                Reset();
                output.state = Result::Menu;
                return output;
            }
            if (!Finite(view.eye) || !Finite(view.look) || Length(view.look) < .5f) {
                Reset();
                output.state = Result::NoView;
                return output;
            }
            const Vec3 look = view.look * (1.f / Length(view.look));
            const std::uint64_t now = Now();
            if (view.shotIndex != lastShotIndex_) {
                lastShotIndex_ = view.shotIndex;
                ++shotSerial_;
                anchor_ = {};
            }
            const float yaw = std::atan2(look.x, look.z) * 180.f / std::numbers::pi_v<float>;
            const float pitch = std::asin(std::clamp(look.y, -1.f, 1.f)) * 180.f / std::numbers::pi_v<float>;
            const bool engaged = view.bound || view.firing;
            if (!engaged) {
                smoothValid_ = corrected_ = false;
                anchor_ = {};
            }
            const unsigned allowedRoles = settings.targets & (AimCivilian | AimRobs | AimPolice);
            if (!allowedRoles || !(settings.bones & 15u)) {
                Reset();
                output.state = Result::NoCandidate;
                return output;
            }
            unsigned preferredBones = 0;
            for (unsigned i = 0; i < settings.boneWeights.size(); ++i)
                if ((settings.bones & (1u << i)) && settings.boneWeights[i])
                    preferredBones |= 1u << i;
            if (!preferredBones)
                preferredBones = settings.bones & 15u;
            const float fov = std::clamp(settings.fov, .1f, 30.f);
            Placement best{};
            std::uint64_t bestTarget = 0;
            Placement held{};
            void* bestOwner{};
            void* heldOwner{};
            float bestScore = std::numeric_limits<float>::max();
            float heldScore = std::numeric_limits<float>::max();
            unsigned candidates = 0;
            bool retainedEligible = false;
            const size_t surfaceStart = samples.empty() ? 0 : surfaceTurn_ % samples.size();
            if (!samples.empty())
                surfaceTurn_ = (surfaceStart + 48u) % samples.size();
            for (size_t sampleIndex = 0; sampleIndex < samples.size(); ++sampleIndex) {
                const auto& sample = samples[sampleIndex];
                if (!sample.id || sample.local || sample.dead)
                    continue;
                if (!(sample.kind & allowedRoles))
                    continue;
                if (settings.ignoreInvulnerable && sample.immune)
                    continue;
                if (settings.ignoreKnock && sample.knocked)
                    continue;
                if (settings.ignoreClanMembers && sample.clanMember)
                    continue;
                if (settings.ignoreCars && sample.inVehicle)
                    continue;
                const auto firstValid = std::find(sample.valid.begin(), sample.valid.end(), true);
                if (firstValid == sample.valid.end())
                    continue;
                const Vec3 body = sample.valid[1] ? sample.bones[1]
                                  : sample.valid[0]
                                      ? sample.bones[0]
                                      : sample.bones[static_cast<size_t>(firstValid - sample.valid.begin())];
                const float distance = Length(body - view.eye);
                const float range = std::max(2.f, std::min(view.weaponRange > 1.f ? view.weaponRange : 600.f, 600.f));
                if (!std::isfinite(distance) || distance < 1.f || distance > range)
                    continue;
                float closest = std::numeric_limits<float>::max();
                for (unsigned i = 0; i < sample.bones.size(); ++i) {
                    if (!sample.valid[i])
                        continue;
                    float angle{};
                    if (InFov(view, sample.bones[i], radii[i], angle))
                        closest = std::min(closest, angle);
                }
                if (closest > fov && !sink.surface)
                    continue;
                ++candidates;
                std::array<Placement, 15> points{};
                unsigned count = 0;
                unsigned available = 0;
                SurfaceSearch& search = TrackSurface(sample);
                for (unsigned pass = 0; pass < 2 && !count; ++pass) {
                    if (pass == 1 && search.valid) {
                        Placement cached{};
                        search.valid = search.bone < sample.bones.size() && sample.valid[search.bone] &&
                                       SurfacePlacement(sample,
                                                        view,
                                                        look,
                                                        sample.bones[search.bone] + search.offset,
                                                        range,
                                                        fov,
                                                        settings.onlyYaw,
                                                        sink,
                                                        cached);
                        if (search.valid) {
                            points[count++] = cached;
                            available = cached.group;
                            break;
                        }
                    }
                    for (unsigned i = 0; i < sample.bones.size(); ++i) {
                        if (!sample.valid[i] || !(groups[i] & (pass == 0 ? preferredBones : (15u & ~preferredBones))))
                            continue;
                        float angle{};
                        if (!InFov(view, sample.bones[i], radii[i], angle) || angle > fov)
                            continue;
                        if (sample.id == target_)
                            retainedEligible = true;
                        Vec3 point = sample.bones[i];
                        if (settings.mode == AimMode::Humanizer) {
                            const auto offset = aim_math::HumanizerOffset(
                                Draw(jitterSalt_ ^ 0x51ed270bu, shotSerial_, sample.id) ^ i, radii[i]);
                            point = point + Vec3{offset.x, offset.y, offset.z};
                        }
                        bool visible = sink.visible && sink.visible(sink.context, view.eye, point, sample.owner);
                        if (!visible && settings.mode == AimMode::Humanizer) {
                            point = sample.bones[i];
                            visible = sink.visible && sink.visible(sink.context, view.eye, point, sample.owner);
                        }
                        if (!visible && sink.visible) {
                            const float horizontal = std::hypot(look.x, look.z);
                            const Vec3 right = horizontal > .001f ? Vec3{look.z / horizontal, 0.f, -look.x / horizontal}
                                                                  : Vec3{1.f, 0.f, 0.f};
                            const Vec3 up{-look.y * right.z, look.z * right.x - look.x * right.z, look.y * right.x};
                            const float step = radii[i] * .5f;
                            float visibleAngle = std::numeric_limits<float>::max();
                            for (const Vec3 offset : {right * step, right * -step, up * step, up * -step}) {
                                const Vec3 edge = sample.bones[i] + offset;
                                const float edgeAngle = AngleBetween(look, edge - view.eye);
                                if (edgeAngle <= fov && edgeAngle < visibleAngle &&
                                    sink.visible(sink.context, view.eye, edge, sample.owner)) {
                                    point = edge;
                                    visible = true;
                                    visibleAngle = edgeAngle;
                                }
                            }
                        }
                        if (!visible)
                            continue;
                        const float exact = AngleBetween(look, point - view.eye);
                        if (exact > fov)
                            continue;
                        if (settings.onlyYaw) {
                            const float limit = std::atan2(std::max(.02f, radii[i] * .75f), std::max(1.f, distance)) *
                                                180.f / std::numbers::pi_v<float>;
                            const float pointPitch =
                                std::asin(std::clamp(
                                    (point.y - view.eye.y) / std::max(.05f, Length(point - view.eye)), -1.f, 1.f)) *
                                180.f / std::numbers::pi_v<float>;
                            if (std::abs(pointPitch - pitch) > limit)
                                continue;
                        }
                        if (count < points.size())
                            points[count++] = {
                                sample.bones[i], point, groups[i], sample.kind, i, radii[i], exact, visible};
                        available |= groups[i];
                    }
                }
                if (!count && sink.surface && sink.visible) {
                    const size_t slot = (sampleIndex + samples.size() - surfaceStart) % samples.size();
                    const unsigned budget =
                        static_cast<unsigned>(48u / samples.size()) + (slot < 48u % samples.size() ? 1u : 0u);
                    Placement contact{};
                    if (FindSurface(search, sample, view, look, range, fov, settings.onlyYaw, budget, sink, contact)) {
                        points[count++] = contact;
                        available = contact.group;
                    }
                }
                if (!available || !count)
                    continue;
#ifdef AIM_DEBUG
                std::printf("dbg avail=%u count=%u bones=%u chosen_mask=%u\n",
                            available,
                            count,
                            settings.bones,
                            available & settings.bones);
#endif
                const unsigned chosen = (available & preferredBones)
                                            ? aim_math::HumanizerGroup(available & preferredBones,
                                                                       Draw(groupSalt_, shotSerial_, sample.id),
                                                                       settings.boneWeights)
                                            : available;
#ifdef AIM_DEBUG
                std::printf("dbg chosen=%u\n", chosen);
#endif
                if (!chosen)
                    continue;
                Placement fallback{};
                for (unsigned n = 0; n < count; ++n) {
                    const auto& candidate = points[n];
                    if (!(candidate.group & chosen))
                        continue;
                    if (!fallback.group || (candidate.visible && !fallback.visible) ||
                        (candidate.visible == fallback.visible && candidate.angle < fallback.angle))
                        fallback = candidate;
                }
                Placement point = fallback;
                if (!point.group)
                    continue;
                if (anchor_.valid && anchor_.target == sample.id && (anchor_.group & chosen) && anchor_.bone < 15 &&
                    sample.valid[anchor_.bone]) {
                    const Vec3 moved = sample.bones[anchor_.bone] + anchor_.offset;
                    float angle{};
                    if (InFov(view, moved, radii[anchor_.bone], angle) && sink.visible &&
                        sink.visible(sink.context, view.eye, moved, sample.owner)) {
                        const Placement hold{sample.bones[anchor_.bone],
                                             moved,
                                             anchor_.group,
                                             sample.kind,
                                             anchor_.bone,
                                             radii[anchor_.bone],
                                             angle,
                                             true};
                        if (hold.angle <= point.angle + .25f)
                            point = hold;
                    }
                }
#ifdef AIM_DEBUG
                std::printf(
                    "dbg pre group=%u angle=%f fov=%f fallback=%u bone=(%.2f %.2f %.2f) eye=(%.2f %.2f %.2f) look=(%.2f %.2f %.2f)\\n",
                    point.group,
                    point.angle,
                    fov,
                    fallback.group,
                    point.point.x,
                    point.point.y,
                    point.point.z,
                    view.eye.x,
                    view.eye.y,
                    view.eye.z,
                    look.x,
                    look.y,
                    look.z);
#endif
                if (!point.group || point.angle > fov)
                    continue;
#ifdef AIM_DEBUG
                std::printf("dbg point group=%u angle=%f fov=%f\n", point.group, point.angle, fov);
#endif
                float score = point.angle;
                if (settings.selection == AimSelection::Distance)
                    score = distance;
                else if (settings.selection == AimSelection::Health)
                    score = sample.health >= 0.f ? sample.health : 1e6f;
                else if (settings.selection == AimSelection::HealthPercent)
                    score = sample.maxHealth > 0.f ? sample.health / sample.maxHealth : 1.f;
                const bool better =
                    bestTarget == 0 || score < bestScore || (score == bestScore && point.angle < best.angle);
                if (better) {
                    best = point;
                    bestTarget = sample.id;
                    bestScore = score;
                    bestOwner = sample.owner;
                }
                if (target_ == sample.id) {
                    held = point;
                    heldScore = score;
                    heldOwner = sample.owner;
                }
            }
            if (settings.lockTarget && bestTarget && target_ && target_ != bestTarget && held.group) {
                float margin = 1.5f;
                if (settings.selection == AimSelection::Distance)
                    margin = 8.f;
                else if (settings.selection == AimSelection::Health)
                    margin = 15.f;
                else if (settings.selection == AimSelection::HealthPercent)
                    margin = .1f;
                if (heldScore <= bestScore + margin) {
                    best = held;
                    bestTarget = target_;
                    bestScore = heldScore;
                    bestOwner = heldOwner;
                }
            }
            if (!bestTarget) {
                if (target_) {
                    const bool remember = settings.mode == AimMode::Humanizer && retainedEligible && now >= lastSeen_ &&
                                          now - lastSeen_ <= static_cast<std::uint64_t>(delayMs_);
                    visibilityLost_ = remember;
                    if (!remember) {
                        target_ = 0;
                        acquired_ = lastSeen_ = 0;
                    }
                    anchor_ = {};
                    smoothValid_ = corrected_ = false;
                }
                if (engaged && sink.write)
                    sink.write(sink.context, look, yaw, pitch);
                output.state = Result::NoCandidate;
                output.candidates = candidates;
                return output;
            }
            if (visibilityLost_ && target_ == bestTarget && now >= lastSeen_ &&
                now - lastSeen_ > static_cast<std::uint64_t>(delayMs_)) {
                target_ = 0;
            }
            visibilityLost_ = false;
            lastSeen_ = now;
            if (target_ != bestTarget) {
                target_ = bestTarget;
                ++targetChanges_;
                delayMs_ = 80.f + Unit(Draw(delaySalt_, shotSerial_, bestTarget)) * 140.f;
                jitterDeg_ = .05f + Unit(Draw(jitterSalt_ ^ 0x27d4eb2fu, shotSerial_, bestTarget)) * .10f;
                const std::uint64_t wait =
                    settings.mode == AimMode::Humanizer ? static_cast<std::uint64_t>(delayMs_) : 0;
                acquired_ = now + wait;
                smoothValid_ = corrected_ = false;
                anchor_ = {};
                overshootYaw_ = overshootPitch_ = 0.f;
                overshootAt_ = now;
                correctedAt_ = now;
                nextJitter_ = 0;
                jitterYaw_ = jitterPitch_ = jitterTargetYaw_ = jitterTargetPitch_ = 0.f;
            }
            output.targetId = bestTarget;
            output.candidates = candidates;
            output.group = best.group;
            output.source = best.point;
            output.owner = bestOwner;
            output.boneIndex = best.boneIndex;
            if (now < acquired_) {
                output.state = Result::Waiting;
                output.direction = look;
                output.yaw = yaw;
                output.pitch = pitch;
                return output;
            }
            const Vec3 desiredOffset = best.point - view.eye;
            const float distance = std::max(Length(desiredOffset), .05f);
            const float desiredYaw = std::atan2(desiredOffset.x, desiredOffset.z) * 180.f / std::numbers::pi_v<float>;
            const float desiredPitch =
                std::asin(std::clamp(desiredOffset.y / distance, -1.f, 1.f)) * 180.f / std::numbers::pi_v<float>;
            const float startYaw = smoothValid_ ? previousYaw_ : yaw;
            const float startPitch = smoothValid_ ? previousPitch_ : pitch;
            if (!corrected_) {
                const float fraction = settings.mode == AimMode::Humanizer
                                           ? .02f + Unit(Draw(overshootSalt_, shotSerial_, bestTarget)) * .03f
                                           : 0.f;
                overshootYaw_ = Wrap(desiredYaw - startYaw) * fraction;
                overshootPitch_ = (desiredPitch - startPitch) * fraction;
                overshootAt_ = now;
                correctedAt_ = now;
                corrected_ = true;
            }
            const float decay = std::exp(-static_cast<float>(now - overshootAt_) / 180.f);
            const float dt = std::clamp(view.dt, .001f, .05f);
            const float ramp = settings.mode == AimMode::Humanizer
                                   ? std::clamp(static_cast<float>(now - correctedAt_) / 120.f, .12f, 1.f)
                                   : 1.f;
            const float remainYaw = Wrap(desiredYaw - startYaw);
            const float remainPitch = desiredPitch - startPitch;
            float smoothYaw = aim_math::SmoothStep(remainYaw, settings.yaw, dt, settings.smooth) * ramp;
            float smoothPitch =
                settings.onlyYaw ? 0.f : aim_math::SmoothStep(remainPitch, settings.pitch, dt, settings.smooth) * ramp;
            if (std::abs(smoothYaw) > std::abs(remainYaw))
                smoothYaw = remainYaw;
            if (std::abs(smoothPitch) > std::abs(remainPitch))
                smoothPitch = remainPitch;
            float resultYaw = startYaw + smoothYaw;
            float resultPitch = settings.onlyYaw ? pitch : startPitch + smoothPitch;
            const float limit = aim_math::ResidualLimitDegrees(best.radius, distance);
            const float residualYaw = Wrap(resultYaw - desiredYaw);
            const float residualPitch = resultPitch - desiredPitch;
            const float residual = std::hypot(residualYaw, residualPitch);
            if (residual > limit && residual > 0.f) {
                const float scale = limit / residual;
                resultYaw = desiredYaw + residualYaw * scale;
                resultPitch = desiredPitch + residualPitch * scale;
            }
            if (residual > limit &&
                AngleBetween(Direction(resultYaw, resultPitch), desiredOffset * (1.f / distance)) >
                    std::atan2(std::max(.02f, best.radius * .75f), distance) * 180.f / std::numbers::pi_v<float>) {
                resultYaw = desiredYaw;
                resultPitch = desiredPitch;
            }
            resultYaw += overshootYaw_ * decay;
            resultPitch += overshootPitch_ * decay;
            if (settings.mode == AimMode::Humanizer) {
                if (now >= nextJitter_) {
                    const std::uint32_t draw = Draw(jitterSalt_ ^ Mix(++jitterSerial_), shotSerial_, bestTarget);
                    nextJitter_ = now + 20 + static_cast<std::uint64_t>(Unit(Mix(draw ^ 0x9e3779b9u)) * 40.f);
                    const float scale = Factor(distance, best.angle, fov) * jitterDeg_ * .7071f;
                    jitterTargetYaw_ = (Unit(draw) * 2.f - 1.f) * scale;
                    jitterTargetPitch_ = (Unit(Mix(draw)) * 2.f - 1.f) * scale;
                }
                const float blend = 1.f - std::exp(-dt / .03f);
                jitterYaw_ += (jitterTargetYaw_ - jitterYaw_) * blend;
                jitterPitch_ += (jitterTargetPitch_ - jitterPitch_) * blend;
                resultYaw += jitterYaw_;
                resultPitch += jitterPitch_;
            }
            if (settings.onlyYaw) {
                resultYaw = desiredYaw + std::clamp(Wrap(resultYaw - desiredYaw), -limit, limit);
                resultPitch = pitch;
            } else {
                const float finalYaw = Wrap(resultYaw - desiredYaw), finalPitch = resultPitch - desiredPitch;
                const float finalError = std::hypot(finalYaw, finalPitch);
                if (finalError > limit && finalError > 0.f) {
                    const float scale = limit / finalError;
                    resultYaw = desiredYaw + finalYaw * scale;
                    resultPitch = desiredPitch + finalPitch * scale;
                }
            }
            const float gapYaw = Wrap(resultYaw - yaw);
            const float gapPitch = resultPitch - pitch;
            if (std::abs(gapYaw) > 22.f)
                resultYaw = yaw + std::clamp(gapYaw, -22.f, 22.f);
            if (std::abs(gapPitch) > 22.f)
                resultPitch = pitch + std::clamp(gapPitch, -22.f, 22.f);
            resultYaw = std::remainder(resultYaw, 360.f);
            resultPitch = settings.onlyYaw ? pitch : std::clamp(resultPitch, -89.f, 89.f);
            Vec3 direction = Direction(resultYaw, resultPitch);
            Vec3 finalPoint = view.eye + direction * distance;
            if (!sink.visible || AngleBetween(look, direction) > fov ||
                !sink.visible(sink.context, view.eye, finalPoint, bestOwner)) {
                if (settings.onlyYaw || !sink.visible || AngleBetween(look, desiredOffset) > fov ||
                    !sink.visible(sink.context, view.eye, best.point, bestOwner)) {
                    output.state = Result::NoCandidate;
                    return output;
                }
                resultYaw = desiredYaw;
                resultPitch = desiredPitch;
                direction = desiredOffset * (1.f / distance);
                finalPoint = best.point;
            }
            previousYaw_ = resultYaw;
            previousPitch_ = resultPitch;
            smoothValid_ = true;
            output.direction = direction;
            output.yaw = resultYaw;
            output.pitch = resultPitch;
            output.error = AngleBetween(direction, desiredOffset * (1.f / distance));
            output.aimPoint = finalPoint;
            const std::uint32_t chance = Draw(chanceSalt_, shotSerial_, bestTarget);
            output.chancePercent = static_cast<double>(chance) / 4294967296.0 * 100.0;
            const auto selected = std::find_if(samples.begin(), samples.end(), [bestTarget](const Sample& sample) {
                return sample.id == bestTarget;
            });
            const float hitchance =
                selected != samples.end() && selected->inVehicle ? settings.vehicleHitchance : settings.hitchance;
            output.chancePassed = output.chancePercent < static_cast<double>(hitchance);
            anchor_ = {bestTarget, best.group, best.boneIndex, best.point - best.bone, true};
            output.state = Result::Selected;
            if (engaged && sink.write) {
                if (output.chancePassed)
                    sink.write(sink.context, direction, resultYaw, resultPitch);
                else
                    sink.write(sink.context, look, yaw, pitch);
            }
            const float tolerance = std::atan2(std::max(.02f, best.radius * .75f), std::max(1.f, distance)) * 180.f /
                                    std::numbers::pi_v<float>;
            if (sink.trigger && view.weaponReady && output.chancePassed && output.error <= std::max(tolerance, .05f) &&
                best.visible && (settings.autoFire & best.weaponGroup) != 0)
                sink.trigger(sink.context);
            return output;
        }
    };
}
