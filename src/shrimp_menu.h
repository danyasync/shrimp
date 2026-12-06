#pragma once
#include "robrun_scene.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <array>
#include <cstdio>
#include <map>
#include "shrimp_preview.h"
#include "shrimp_icons.h"
#include "shrimp_locale.h"
#include "brand_logo.h"
#include "shrimp_aim_menu.h"
#include "shrimp_settings.h"

namespace shrimp {
    inline constexpr ImVec4 ink{.965f, .942f, .922f, 1.f}, muted{.64f, .61f, .59f, 1.f}, orange{1.f, .357f, .122f, 1.f};
    inline constexpr ImVec4 background{.078f, .074f, .074f, 1.f}, surface{.106f, .10f, .096f, 1.f},
        border{.22f, .207f, .196f, 1.f};

    inline ImVec4 Mix(ImVec4 a, ImVec4 b, float t) {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    }

    inline ImU32 Color(const float* value) {
        return ImGui::ColorConvertFloat4ToU32({value[0], value[1], value[2], value[3]});
    }

    inline ImU32 Shadow(ImU32 color, unsigned opacity) {
        return IM_COL32(0, 0, 0, ((color >> IM_COL32_A_SHIFT) & 255u) * opacity / 255u);
    }

    inline float LabelFontSize(float value) {
        return std::isfinite(value) ? std::clamp(value, 10.f, 28.f) : 13.f;
    }

    inline void Text(ImDrawList* draw, ImVec2 point, ImU32 color, const char* text, float size = 14.f) {
        draw->AddText(ImGui::GetFont(), size, {point.x + 1, point.y + 1}, Shadow(color, 210), text);
        draw->AddText(ImGui::GetFont(), size, point, color, text);
    }

    inline void CenterText(ImDrawList* draw, float x, float y, ImU32 color, const char* text, float size = 14.f) {
        const float width = ImGui::GetFont()->CalcTextSizeA(size, 10000.f, 0.f, text).x;
        Text(draw, {x - width * .5f, y}, color, text, size);
    }

    inline void Box(ImDrawList* draw, ImVec2 a, ImVec2 b, ImU32 color, int style, float scale = 1.f) {
        if (style == 0)
            return;
        if (style == 1) {
            draw->AddRect(
                {a.x - scale, a.y - scale}, {b.x + scale, b.y + scale}, Shadow(color, 170), 0.f, 0, 3.f * scale);
            draw->AddRect(a, b, color, 0.f, 0, 1.25f * scale);
            return;
        }
        const float dx = (b.x - a.x) * .24f, dy = std::min((b.y - a.y) * .15f, dx);
        for (int i = 0; i < 4; ++i) {
            const bool right = (i & 1) != 0, bottom = (i & 2) != 0;
            const ImVec2 p{right ? b.x : a.x, bottom ? b.y : a.y};
            const ImVec2 h{p.x + (right ? -dx : dx), p.y}, v{p.x, p.y + (bottom ? -dy : dy)};
            draw->AddLine(p, h, Shadow(color, 190), 3.5f * scale);
            draw->AddLine(p, v, Shadow(color, 190), 3.5f * scale);
            draw->AddLine(p, h, color, 1.5f * scale);
            draw->AddLine(p, v, color, 1.5f * scale);
        }
    }

    inline std::string Equipment(const robrun::Player& player) {
        return player.equipment;
    }

    struct PlayerIcons {
        struct Icon {
            Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture;
            float aspect = 1.f;
        };

        std::array<Icon, 5> roles;
        Icon vehicle;

        bool Load(size_t index, const BYTE* bytes, UINT length, ID3D11Device* device, IWICImagingFactory* factory) {
            if (index >= roles.size())
                return false;
            auto mask = brand_logo::Load(bytes, length, factory, 256);
            if (!mask.width || !mask.height)
                return false;
            UINT left = mask.width, top = mask.height, right{}, bottom{};
            for (UINT y = 0; y < mask.height; ++y)
                for (UINT x = 0; x < mask.width; ++x) {
                    auto* p = mask.pixels.data() + (static_cast<size_t>(y) * mask.width + x) * 4;
                    const unsigned brightness = (static_cast<unsigned>(p[0]) + p[1] + p[2]) / 3u;
                    p[3] = static_cast<BYTE>(static_cast<unsigned>(p[3]) * (255u - brightness) / 255u);
                    p[0] = p[1] = p[2] = 255;
                    if (p[3] >= 8) {
                        left = std::min(left, x);
                        top = std::min(top, y);
                        right = std::max(right, x + 1);
                        bottom = std::max(bottom, y + 1);
                    }
                }
            if (right <= left || bottom <= top)
                return false;
            brand_logo::Mask cropped;
            cropped.width = right - left;
            cropped.height = bottom - top;
            cropped.pixels.resize(static_cast<size_t>(cropped.width) * cropped.height * 4);
            for (UINT y = 0; y < cropped.height; ++y)
                std::memcpy(cropped.pixels.data() + static_cast<size_t>(y) * cropped.width * 4,
                            mask.pixels.data() + (static_cast<size_t>(y + top) * mask.width + left) * 4,
                            static_cast<size_t>(cropped.width) * 4);
            roles[index].texture = brand_logo::Texture(device, cropped);
            roles[index].aspect = static_cast<float>(cropped.width) / static_cast<float>(cropped.height);
            return roles[index].texture != nullptr;
        }

        bool LoadVehicle(const BYTE* bytes, UINT length, ID3D11Device* device, IWICImagingFactory* factory) {
            PlayerIcons source;
            if (!source.Load(0, bytes, length, device, factory))
                return false;
            vehicle = std::move(source.roles[0]);
            return true;
        }

        static std::array<ImVec2, 4> VehicleQuad(ImVec2 center, robrun::Point direction, float side, float aspect) {
            float length = std::hypot(direction.x, direction.y);
            if (!std::isfinite(length) || length < .001f) {
                direction = {0.f, -1.f, 0.f};
                length = 1.f;
            }
            const ImVec2 front{direction.x / length, direction.y / length}, right{-front.y, front.x};
            const float width = side * std::min(1.f, aspect), height = side / std::max(1.f, aspect);
            const auto corner = [&](float x, float y) {
                return ImVec2{center.x + right.x * x - front.x * y, center.y + right.y * x - front.y * y};
            };
            return {corner(-width * .5f, -height * .5f),
                    corner(width * .5f, -height * .5f),
                    corner(width * .5f, height * .5f),
                    corner(-width * .5f, height * .5f)};
        }

        ImVec2 DrawVehicle(ImDrawList* draw, ImVec2 center, robrun::Point direction, float side, ImU32 color) const {
            const auto quad = VehicleQuad(center, direction, side, vehicle.aspect);
            ImVec2 extent{};
            for (const auto point : quad) {
                extent.x = std::max(extent.x, std::abs(point.x - center.x));
                extent.y = std::max(extent.y, std::abs(point.y - center.y));
            }
            if (!vehicle.texture)
                return extent;
            const auto texture = reinterpret_cast<ImTextureID>(vehicle.texture.Get());
            for (const ImVec2 offset : {ImVec2{-1, 0}, ImVec2{1, 0}, ImVec2{0, -1}, ImVec2{0, 1}}) {
                auto shadow = quad;
                for (auto& point : shadow) {
                    point.x += offset.x;
                    point.y += offset.y;
                }
                draw->AddImageQuad(texture,
                                   shadow[0],
                                   shadow[1],
                                   shadow[2],
                                   shadow[3],
                                   {0, 0},
                                   {1, 0},
                                   {1, 1},
                                   {0, 1},
                                   Shadow(color, 210));
            }
            draw->AddImageQuad(texture, quad[0], quad[1], quad[2], quad[3], {0, 0}, {1, 0}, {1, 1}, {0, 1}, color);
            return extent;
        }

        void Draw(ImDrawList* draw,
                  robrun::PlayerRole role,
                  ImVec2 center,
                  float side,
                  unsigned opacity,
                  const robrun::OverlayAppearance& appearance = {}) const {
            const size_t index = static_cast<size_t>(role);
            if (index >= roles.size() || !roles[index].texture)
                return;
            const auto& icon = roles[index];
            const float width = side * std::min(1.f, icon.aspect), height = side / std::max(1.f, icon.aspect);
            const ImVec2 a{center.x - width * .5f, center.y - height * .5f},
                b{center.x + width * .5f, center.y + height * .5f};
            const auto* tint = appearance.iconColors[index];
            const auto color = ImGui::ColorConvertFloat4ToU32(
                {tint[0], tint[1], tint[2], tint[3] * static_cast<float>(opacity) / 255.f});
            opacity = (color >> IM_COL32_A_SHIFT) & 255u;
            const auto texture = reinterpret_cast<ImTextureID>(icon.texture.Get());
            for (const ImVec2 offset : {ImVec2{-1, 0}, ImVec2{1, 0}, ImVec2{0, -1}, ImVec2{0, 1}})
                draw->AddImage(texture,
                               {a.x + offset.x, a.y + offset.y},
                               {b.x + offset.x, b.y + offset.y},
                               {0, 0},
                               {1, 1},
                               IM_COL32(0, 0, 0, opacity * 3u / 4u));
            draw->AddImage(texture, a, b, {0, 0}, {1, 1}, color);
        }
    };

    inline ImU32 RarityColor(int rarity, const robrun::OverlayAppearance& appearance = {});

    inline float PlayerLabelScale(float distance) {
        return std::isfinite(distance)
                   ? std::clamp(1.2f / std::sqrt(1.f + std::max(0.f, distance) * .018f), .85f, 1.18f)
                   : .85f;
    }

    inline bool DrawItemIcon(ImDrawList* draw, const robrun::PlayerItem& item, ImVec2 a, ImVec2 b, ImU32 tint) {
        if (!item.icon || !item.icon->texture || item.icon->vertices.empty() || item.icon->indices.empty())
            return false;
        const auto& icon = *item.icon;
        if (!std::isfinite(icon.aspect) || icon.aspect <= 0.f)
            return false;
        const float width = std::min(b.x - a.x, (b.y - a.y) * icon.aspect), height = width / icon.aspect;
        const ImVec2 origin{(a.x + b.x - width) * .5f, (a.y + b.y - height) * .5f};
        draw->PushTextureID(reinterpret_cast<ImTextureID>(icon.texture.Get()));
        draw->PrimReserve(static_cast<int>(icon.indices.size()), static_cast<int>(icon.vertices.size()));
        const auto base = draw->_VtxCurrentIdx;
        for (const auto index : icon.indices)
            draw->PrimWriteIdx(static_cast<ImDrawIdx>(base + index));
        for (const auto& vertex : icon.vertices)
            draw->PrimWriteVtx({origin.x + vertex.x * width, origin.y + vertex.y * height}, {vertex.u, vertex.v}, tint);
        draw->PopTextureID();
        return true;
    }

    inline void EquipmentCard(ImDrawList* draw,
                              const robrun::PlayerItem& item,
                              const char* fallback,
                              ImVec2 a,
                              float width,
                              float scale,
                              ImU32 text,
                              float textSize = 11.f,
                              const robrun::OverlayAppearance& appearance = {}) {
        const float height = 35.f * scale;
        const ImVec2 b{a.x + width, a.y + height};
        const unsigned opacity = (text >> IM_COL32_A_SHIFT) & 255u;
        draw->AddRectFilled(a, b, IM_COL32(14, 16, 20, opacity * 180u / 255u), 2.f * scale);
        const auto rarity = RarityColor(item.rarity, appearance);
        const auto strip = (rarity & ~IM_COL32_A_MASK) |
                           ((((rarity >> IM_COL32_A_SHIFT) & 255u) * opacity / 255u) << IM_COL32_A_SHIFT);
        draw->AddRectFilled(a, {b.x, a.y + 2.f * scale}, strip);
        if (!DrawItemIcon(draw,
                          item,
                          {a.x + 5.f * scale, a.y + 6.f * scale},
                          {b.x - 5.f * scale, b.y - 4.f * scale},
                          IM_COL32(255, 255, 255, opacity))) {
            draw->PushClipRect({a.x + 2.f * scale, a.y + 3.f * scale}, {b.x - 2.f * scale, b.y}, true);
            const float font = std::min(
                textSize * scale,
                (width - 6.f * scale) / std::max(1.f, ImGui::GetFont()->CalcTextSizeA(1.f, 10000.f, 0.f, fallback).x));
            CenterText(draw, (a.x + b.x) * .5f, a.y + (height - font) * .5f, text, fallback, font);
            draw->PopClipRect();
        }
    }

    inline std::string CarriedValueLabel(std::int64_t value) {
        if (value < 0)
            return "$ —";
        const auto digits = std::to_string(value);
        std::string label = "$ ";
        for (size_t i = 0; i < digits.size(); ++i) {
            if (i && (digits.size() - i) % 3 == 0)
                label += ' ';
            label += digits[i];
        }
        return label;
    }

    inline void PlayerLabels(ImDrawList* draw,
                             ImVec2 a,
                             ImVec2 b,
                             const robrun::Player& player,
                             const robrun::PlayerStyle& settings,
                             float scale = 1.f,
                             const PlayerIcons* icons = nullptr,
                             const robrun::OverlayAppearance& appearance = {}) {
        if (settings.boxes)
            Box(draw, a, b, Color(settings.boxColor), settings.boxStyle, scale);
        const float center = (a.x + b.x) * .5f, size = LabelFontSize(settings.textSize) * scale,
                    iconSize = std::clamp(appearance.iconSize, 16.f, 36.f) * scale;
        const auto text = Color(settings.textColor);
        const bool hasName = settings.names && !player.name.empty();
        if (hasName)
            CenterText(draw, center, a.y - size - 7.f * scale, text, player.name.c_str(), size);
        float roleY = a.y - (hasName ? size + 13.f * scale : 6.f * scale) - iconSize * .5f;
        if (settings.playerValue) {
            const float font =
                (std::isfinite(settings.playerValueSize) ? std::clamp(settings.playerValueSize, 10.f, 28.f) : 14.f) *
                scale;
            const float top = a.y - (hasName ? size + 7.f * scale : 2.f * scale) - font - 5.f * scale;
            const auto label = CarriedValueLabel(player.carriedValue);
            CenterText(draw, center, top, Color(settings.playerValueColor), label.c_str(), font);
            roleY = top - 3.f * scale - iconSize * .5f;
        }
        if (icons)
            icons->Draw(draw,
                        robrun::DisplayRole(player.role, player.inParty, player.clanMember),
                        {center, roleY},
                        iconSize,
                        255,
                        appearance);
        float below = b.y + 6.f * scale;
        if (settings.distances) {
            char value[32]{};
            sprintf_s(value, Tr("%.0f m"), static_cast<double>(player.distance));
            CenterText(draw, center, below, text, value, size);
            below += size + 4.f * scale;
        }
        const bool weapon = settings.weapons &&
                            (!player.weaponItem.id.empty() || (!player.weapon.empty() && player.weapon != "Unarmed"));
        if (weapon) {
            EquipmentCard(draw,
                          player.weaponItem,
                          Tr(player.weapon.c_str()),
                          {center - 32.f * scale, below},
                          64.f * scale,
                          scale,
                          text,
                          size / scale,
                          appearance);
            below += 39.f * scale;
        } else if (settings.weapons && player.weapon == "Unarmed") {
            CenterText(draw, center, below, text, Tr("Unarmed"), size);
            below += size + 4.f * scale;
        }
        if (settings.cargoArmor && !player.equipment.empty())
            CenterText(draw, center, below, text, Tr(player.equipment.c_str()), size);
        if (player.health >= 0.f && player.maxHealth > 0.f) {
            const float ratio = std::clamp(player.healthRatio, 0.f, 1.f), y = b.y - (b.y - a.y) * ratio;
            if (settings.healthBars) {
                draw->AddRectFilled({a.x - 9.f * scale, a.y - scale},
                                    {a.x - 4.f * scale, b.y + scale},
                                    Shadow(Color(settings.healthColor), 190),
                                    scale);
                draw->AddRectFilled(
                    {a.x - 8.f * scale, y}, {a.x - 5.f * scale, b.y}, Color(settings.healthColor), scale);
            }
            if (settings.health) {
                char value[24]{};
                sprintf_s(value, "%.0f", static_cast<double>(player.health));
                const float w = ImGui::GetFont()->CalcTextSizeA(size, 1000.f, 0.f, value).x;
                Text(draw,
                     {a.x - 14.f * scale - w, std::clamp(y - size * .5f, a.y, std::max(a.y, b.y - size))},
                     text,
                     value,
                     size);
            }
        }
    }

    inline void BoneLine(ImDrawList* draw, ImVec2 a, ImVec2 b, ImU32 color, float scale = 1.f) {
        draw->AddLine(a, b, Shadow(color, 220), 3.2f * scale);
        draw->AddLine(a, b, color, 1.3f * scale);
    }

    inline ImU32 RarityColor(int rarity, const robrun::OverlayAppearance& appearance) {
        return Color(appearance.rarityColors[rarity == 3 ? 0 : std::clamp(rarity, 0, 6)]);
    }

    struct LabelLayout {
        struct Rect {
            ImVec2 a, b;
        };

        std::vector<Rect> used;

        bool Place(ImVec2 point, const std::string& text, float fontSize = 12.f) {
            const auto size = ImGui::GetFont()->CalcTextSizeA(fontSize, 10000, 0, text.c_str());
            Rect box{{point.x - 2, point.y - 2}, {point.x + size.x + 3, point.y + size.y + 3}};
            for (const auto& other : used)
                if (box.a.x < other.b.x && box.b.x > other.a.x && box.a.y < other.b.y && box.b.y > other.a.y)
                    return false;
            used.push_back(box);
            return true;
        }
    };

    inline void LootLabels(ImDrawList* draw,
                           const std::vector<robrun::WorldItem>& items,
                           const robrun::LootSettings& settings,
                           ImVec2 size,
                           LabelLayout& layout,
                           bool map = false,
                           const robrun::OverlayAppearance& appearance = {}) {
        if (!settings.enabled)
            return;
        std::vector<const robrun::WorldItem*> sorted;
        for (const auto& item : items)
            sorted.push_back(&item);
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto* a, const auto* b) {
            return a->distance < b->distance;
        });
        for (const auto* source : sorted) {
            const auto& item = *source;
            const int kind = static_cast<int>(item.kind);
            const bool knownRarity = item.rarity >= 0 && item.rarity <= 6 && item.rarity != 3;
            if (kind < 0 || kind >= 6 || !settings.kinds[kind] ||
                (item.kind == robrun::LootKind::Item && knownRarity && settings.minimumRarity > 0 &&
                 item.rarity < settings.minimumRarity))
                continue;
            const auto& style = appearance.loot[static_cast<size_t>(kind)];
            const float fontSize = LabelFontSize(style.size);
            const ImVec2 point{item.point.x * size.x, (1 - item.point.y) * size.y};
            const ImU32 color =
                style.rarityColors && knownRarity ? RarityColor(item.rarity, appearance) : Color(style.color);
            const float radius = map ? 3.f : 3.5f;
            draw->AddQuadFilled({point.x, point.y - radius},
                                {point.x + radius, point.y},
                                {point.x, point.y + radius},
                                {point.x - radius, point.y},
                                color);
            std::string text = settings.names ? Tr(item.name.c_str()) : "";
            const auto append = [&](const std::string& value) {
                if (value.empty())
                    return;
                if (!text.empty())
                    text += " · ";
                text += Tr(value.c_str());
            };
            if (settings.types)
                append(item.type);
            if (settings.rarity && knownRarity && item.rarity > 0) {
                const char* names[]{"", "Common", "Uncommon", "", "Epic", "Legendary", "Exotic"};
                append(names[item.rarity]);
            }
            if (settings.values && item.value >= 0) {
                char value[40]{};
                sprintf_s(value, "$%.0f", static_cast<double>(item.value));
                append(value);
            }
            if (settings.states)
                append(item.state);
            if (settings.distances && !map) {
                char value[32]{};
                sprintf_s(value, Tr("%.0f m"), static_cast<double>(item.distance));
                append(value);
            }
            const ImVec2 label{point.x + 8, point.y - fontSize * .5f};
            if (!text.empty() && layout.Place(label, text, fontSize))
                Text(draw, label, color, text.c_str(), fontSize);
        }
    }

    inline void BaseLabels(ImDrawList* draw,
                           const std::vector<robrun::BaseItem>& items,
                           const robrun::BaseSettings& settings,
                           ImVec2 size,
                           LabelLayout& layout,
                           bool map = false,
                           const robrun::OverlayAppearance& appearance = {}) {
        std::vector<const robrun::BaseItem*> sorted;
        for (const auto& item : items)
            sorted.push_back(&item);
        std::stable_sort(sorted.begin(), sorted.end(), [](const auto* a, const auto* b) {
            return a->distance < b->distance;
        });
        for (const auto* source : sorted) {
            const auto& item = *source;
            const int kind = static_cast<int>(item.kind);
            if (kind < 0 || kind >= 4 || !settings.kinds[kind])
                continue;
            const auto& style = appearance.bases[static_cast<size_t>(kind)];
            const auto color = Color(style.color);
            const float fontSize = LabelFontSize(style.size);
            const ImVec2 point{item.point.x * size.x, (1 - item.point.y) * size.y};
            draw->AddRectFilled({point.x - 3, point.y - 3}, {point.x + 3, point.y + 3}, color, 1);
            std::string label = Tr(item.name.c_str());
            if (label.starts_with("Plot #"))
                label = std::string(Tr("Plot")) + label.substr(4);
            if (item.ownerId > 0)
                label += std::string(" · ") + Tr("Owner") + ": " +
                         (item.owner.empty() ? std::to_string(item.ownerId) : item.owner);
            if (!item.state.empty())
                label += std::string(" · ") + Tr(item.state.c_str());
            if (item.dirty >= 0.f) {
                char value[96]{};
                sprintf_s(value, " · %s $%.0f", Tr("Dirty"), static_cast<double>(item.dirty));
                label += value;
            }
            if (item.clean >= 0.f) {
                char value[96]{};
                sprintf_s(value, " · %s $%.0f", Tr("Clean"), static_cast<double>(item.clean));
                label += value;
            }
            if (!map) {
                char value[32]{};
                sprintf_s(value, Tr(" · %.0f m"), static_cast<double>(item.distance));
                label += value;
            }
            const ImVec2 at{point.x + 8, point.y - fontSize * .5f};
            if (layout.Place(at, label, fontSize))
                Text(draw, at, color, label.c_str(), fontSize);
        }
    }

    inline void MapPlayerArrow(ImDrawList* draw, ImVec2 point, robrun::Point direction, ImU32 color) {
        const float length = std::hypot(direction.x, direction.y);
        if (!std::isfinite(length) || length < .001f)
            return;
        const ImVec2 forward{direction.x / length, direction.y / length}, right{-forward.y, forward.x};
        const ImVec2 tip{point.x + forward.x * 14.f, point.y + forward.y * 14.f};
        for (const float sign : {-1.f, 1.f}) {
            const ImVec2 wing{point.x + forward.x * 8.f + right.x * 4.5f * sign,
                              point.y + forward.y * 8.f + right.y * 4.5f * sign};
            draw->AddLine(wing, tip, Shadow(color, 235), 4.f);
            draw->AddLine(wing, tip, color, 2.f);
        }
    }

    inline void
    Map(const robrun::Frame& frame, const robrun::Settings& settings, ImVec2 size, const PlayerIcons* icons = nullptr) {
        auto* draw = ImGui::GetBackgroundDrawList();
        const auto& map = frame.map;
        const auto& options = map.mini ? settings.minimap : settings.map;
        LabelLayout layout;
        const ImVec2 clipLow{std::max(0.f, map.clipMinimum.x * size.x),
                             std::max(0.f, (1 - map.clipMaximum.y) * size.y)},
            clipHigh{std::min(size.x, map.clipMaximum.x * size.x), std::min(size.y, (1 - map.clipMinimum.y) * size.y)};
        draw->PushClipRect(clipLow, clipHigh, true);
        for (const auto& player : map.players) {
            const ImVec2 point{player.feet.x * size.x, (1 - player.feet.y) * size.y};
            const auto color = Color(settings.Options(player.ally).color);
            draw->AddCircleFilled(point, 4, color, 16);
            draw->AddCircle(point, 5.5f, Shadow(color, 240), 16, 1.5f);
            MapPlayerArrow(draw, point, player.mapDirection, color);
            std::string label = options.names ? player.name : "";
            if (options.weapons && !player.weapon.empty()) {
                if (!label.empty())
                    label += '\n';
                label += Tr(player.weapon.c_str());
            }
            if (options.cargoArmor) {
                const auto equipment = Equipment(player);
                if (!equipment.empty()) {
                    if (!label.empty())
                        label += " · ";
                    label += equipment;
                }
            }
            const auto& style = settings.Options(player.ally);
            const float fontSize = LabelFontSize(style.textSize);
            const ImVec2 pos{point.x + 18, point.y - fontSize * .5f};
            if (!label.empty() && layout.Place(pos, label, fontSize))
                Text(draw, pos, Color(style.textColor), label.c_str(), fontSize);
        }
        for (const auto& car : map.vehicles) {
            const ImVec2 point{car.minimum.x * size.x, (1 - car.minimum.y) * size.y};
            const auto color = Color(settings.appearance.mapVehicleIconColor);
            const float side = std::isfinite(settings.appearance.mapVehicleIconSize)
                                   ? std::clamp(settings.appearance.mapVehicleIconSize, 24.f, 64.f)
                                   : 36.f;
            ImVec2 extent{side * .5f, side * .5f};
            if (icons)
                extent = icons->DrawVehicle(draw, point, car.mapDirection, side, color);
            const std::string count = car.occupants < 0 ? "—" : std::to_string(car.occupants);
            constexpr float countFont = 13.f, badgeHeight = 19.f;
            const float badgeWidth = 19.f + ImGui::GetFont()->CalcTextSizeA(countFont, 100.f, 0.f, count.c_str()).x;
            ImVec2 badge{point.x + extent.x + 3.f, point.y - badgeHeight * .5f};
            if (badge.x + badgeWidth > clipHigh.x - 2.f)
                badge.x = point.x - extent.x - badgeWidth - 3.f;
            badge.x = std::clamp(badge.x, clipLow.x + 2.f, std::max(clipLow.x + 2.f, clipHigh.x - badgeWidth - 2.f));
            badge.y = std::clamp(badge.y, clipLow.y + 2.f, std::max(clipLow.y + 2.f, clipHigh.y - badgeHeight - 2.f));
            const unsigned opacity = (color >> IM_COL32_A_SHIFT) & 255u;
            draw->AddRectFilled(
                badge, {badge.x + badgeWidth, badge.y + badgeHeight}, IM_COL32(12, 13, 15, opacity * 235u / 255u), 4.f);
            draw->AddRect(badge, {badge.x + badgeWidth, badge.y + badgeHeight}, color, 4.f);
            const auto white = IM_COL32(248, 246, 242, opacity);
            draw->AddCircleFilled({badge.x + 7.f, badge.y + 6.f}, 2.1f, white, 16);
            draw->AddRectFilled({badge.x + 3.5f, badge.y + 9.f}, {badge.x + 10.5f, badge.y + 14.5f}, white, 2.f);
            Text(draw, {badge.x + 14.f, badge.y + 2.5f}, white, count.c_str(), countFont);
            layout.used.push_back({{point.x - extent.x - 2.f, point.y - extent.y - 2.f},
                                   {point.x + extent.x + 2.f, point.y + extent.y + 2.f}});
            layout.used.push_back({badge, {badge.x + badgeWidth, badge.y + badgeHeight}});
            std::string label = options.vehicleNames ? Tr(car.name.c_str()) : "";
            if (options.vehicleSpeed && car.speed >= 0) {
                char value[32]{};
                sprintf_s(value, Tr("%.0f km/h"), static_cast<double>(car.speed));
                if (!label.empty())
                    label += " · ";
                label += value;
            }
            const auto& style = settings.appearance.vehicles;
            const float fontSize = LabelFontSize(style.size);
            const ImVec2 pos{std::max(point.x + extent.x + 5.f, badge.x + badgeWidth + 5.f), point.y - fontSize * .5f};
            if (!label.empty() && layout.Place(pos, label, fontSize))
                Text(draw, pos, Color(style.color), label.c_str(), fontSize);
        }
        BaseLabels(draw, map.bases, options.bases, size, layout, true, settings.appearance);
        LootLabels(draw, map.loot, options.loot, size, layout, true, settings.appearance);
        draw->PopClipRect();
    }

    inline void World(const robrun::Frame& frame,
                      const robrun::Settings& settings,
                      ImVec2 size,
                      const PlayerIcons* icons = nullptr) {
        russian = settings.language == 1;
        if (!settings.enabled)
            return;
        auto* draw = ImGui::GetBackgroundDrawList();
        if (settings.inventoryValues)
            for (const auto& item : frame.inventoryValues) {
                const ImVec2 low{item.minimum.x * size.x, item.minimum.y * size.y},
                    high{item.maximum.x * size.x, item.maximum.y * size.y};
                const ImVec2 clipLow{std::max(low.x, item.clipMinimum.x * size.x),
                                     std::max(low.y, item.clipMinimum.y * size.y)},
                    clipHigh{std::min(high.x, item.clipMaximum.x * size.x),
                             std::min(high.y, item.clipMaximum.y * size.y)};
                if (clipHigh.x <= clipLow.x || clipHigh.y <= clipLow.y)
                    continue;
                const auto text = "$" + std::to_string(item.value);
                float font = std::clamp((high.y - low.y) * .12f, 10.f, 16.f);
                const float width = ImGui::GetFont()->CalcTextSizeA(font, 10000.f, 0.f, text.c_str()).x;
                if (width > high.x - low.x - 8.f)
                    font *= std::max(0.f, high.x - low.x - 8.f) / width;
                if (font < 7.f)
                    continue;
                const auto extent = ImGui::GetFont()->CalcTextSizeA(font, 10000.f, 0.f, text.c_str());
                const ImVec2 at{high.x - 4.f - extent.x, low.y + 3.f};
                draw->PushClipRect(clipLow, clipHigh, true);
                draw->AddRectFilled({at.x - 2.f, at.y - 1.f},
                                    {at.x + extent.x + 2.f, at.y + extent.y + 1.f},
                                    IM_COL32(0, 0, 0, 145),
                                    2.f);
                Text(draw, at, IM_COL32(255, 255, 255, 255), text.c_str(), font);
                draw->PopClipRect();
            }
        if (frame.map.open && !frame.map.mini) {
            Map(frame, settings, size, icons);
            return;
        }
        if (settings.aim.enabled && settings.aim.renderFov) {
            const float radius = robrun::aim_math::FovRadiusPixels(frame.verticalFocalScale, size.y, settings.aim.fov);
            if (radius >= .5f && radius <= size.x * 2.f) {
                const ImVec2 center{size.x * .5f, size.y * .5f};
                draw->AddCircle(center, radius, IM_COL32(0, 0, 0, 110), 144, 2.5f);
                draw->AddCircle(center, radius, Color(settings.aim.fovColor.data()), 144, 1.25f);
            }
        }
        for (const auto& label : frame.hiddenNames) {
            const auto& style = settings.Options(label.ally);
            if (!style.active || !style.names || !style.lockerNames || label.name.empty())
                continue;
            const float font = LabelFontSize(style.textSize) * PlayerLabelScale(label.distance);
            CenterText(draw,
                       label.point.x * size.x,
                       (1.f - label.point.y) * size.y - font,
                       Color(style.textColor),
                       label.name.c_str(),
                       font);
        }
        for (const auto& player : frame.players) {
            const float x = player.head.x * size.x, top = (1.f - player.head.y) * size.y,
                        bottom = (1.f - player.feet.y) * size.y, h = bottom - top, w = h * .42f;
            if (!std::isfinite(x) || !std::isfinite(h) || h < 2.f || h > size.y * 2.f || x + w < 0.f ||
                x - w > size.x || bottom < 0.f || top > size.y)
                continue;
            const auto& style = settings.Options(player.ally);
            if (style.skeleton)
                for (const auto& [a, b] : player.bones)
                    BoneLine(draw,
                             {a.x * size.x, (1 - a.y) * size.y},
                             {b.x * size.x, (1 - b.y) * size.y},
                             Color(style.skeletonColor));
            const ImVec2 a = player.boundsValid ? ImVec2{player.minimum.x * size.x, (1 - player.maximum.y) * size.y}
                                                : ImVec2{x - w * .5f, top},
                         b = player.boundsValid ? ImVec2{player.maximum.x * size.x, (1 - player.minimum.y) * size.y}
                                                : ImVec2{x + w * .5f, bottom};
            PlayerLabels(draw,
                         a,
                         b,
                         player,
                         settings.Options(player.ally),
                         PlayerLabelScale(player.distance),
                         icons,
                         settings.appearance);
        }
        if (settings.vehicles)
            for (const auto& vehicle : frame.vehicles) {
                const ImVec2 a{vehicle.minimum.x * size.x, (1.f - vehicle.maximum.y) * size.y},
                    b{vehicle.maximum.x * size.x, (1.f - vehicle.minimum.y) * size.y};
                if (!std::isfinite(a.x) || !std::isfinite(a.y) || !std::isfinite(b.x) || !std::isfinite(b.y) ||
                    b.x < a.x || b.y < a.y || b.x < 0.f || a.x > size.x || b.y < 0.f || a.y > size.y)
                    continue;
                const float center = (a.x + b.x) * .5f;
                Box(draw, a, b, Color(settings.vehicleColor), 2);
                const auto& style = settings.appearance.vehicles;
                const float fontSize = LabelFontSize(style.size);
                if (settings.vehicleNames)
                    CenterText(
                        draw, center, a.y - fontSize - 7.f, Color(style.color), Tr(vehicle.name.c_str()), fontSize);
                if (settings.vehicleDistances) {
                    char distance[32]{};
                    sprintf_s(distance, Tr("%.0f m"), static_cast<double>(vehicle.distance));
                    CenterText(draw, center, b.y + 6.f, Color(style.color), distance, fontSize);
                }
            }
        LabelLayout layout;
        BaseLabels(draw, frame.bases, settings.bases, size, layout, false, settings.appearance);
        LootLabels(draw, frame.loot, settings.world, size, layout, false, settings.appearance);
        if (frame.map.open && frame.map.mini)
            Map(frame, settings, size, icons);
    }

    struct Motion {
        float value{}, from{}, target{};
        double started{};
        bool initialized{};

        float Step(float next, float duration = .3f, bool snapFirst = true) {
            if (!initialized) {
                initialized = true;
                value = from = target = snapFirst ? next : 0.f;
                started = ImGui::GetTime();
            }
            const float elapsed = std::clamp(static_cast<float>(ImGui::GetTime() - started) / duration, 0.f, 1.f);
            if (elapsed >= 1.f)
                value = target;
            else {
                float low = 0.f, high = 1.f;
                for (int i = 0; i < 12; ++i) {
                    const float u = (low + high) * .5f, v = 1.f - u,
                                x = 3.f * .19f * v * v * u + 3.f * .22f * v * u * u + u * u * u;
                    if (x < elapsed)
                        low = u;
                    else
                        high = u;
                }
                const float inverse = 1.f - (low + high) * .5f;
                value = from + (target - from) * (1.f - inverse * inverse * inverse);
            }
            if (next != target) {
                from = value;
                target = next;
                started = ImGui::GetTime();
            }
            return value;
        }
    };

    class Menu {
        using Glyph = icons::Glyph;
        std::map<ImGuiID, float> motions, dropdowns;
        Motion visibility;
        ImDrawList* draw{};
        ImVec2 origin{}, position{}, dragOffset{};
        float scale = 1.f, alpha = 1.f, dock{}, settingsProgress{}, pageReveal = 1.f, sampleHealth = 74.f,
              sampleDisplayed = 74.f, yaw{}, yawSpeed{};
        int page = 1, subject{}, worldTab{}, mapTab{}, previewSubject{}, searchSelection{};
        bool positioned{}, dragging{}, settingsOpen{};
        char search[96]{};
        std::string lastSearch;
        int appearanceTab{}, appearanceReveal = -1;
        std::array<char, SettingsStore::configLimit + 1> configText{};
        const char* configMessage = "Copy your settings or paste a shared config.";
        bool configError{}, configSuccess{};
        float configMessageAge{};
        static constexpr const char* textCategories[]{"Player labels",
                                                      "Ally labels",
                                                      "Player carried value",
                                                      "Ally carried value",
                                                      "Vehicles",
                                                      "Ground items",
                                                      "Cargo",
                                                      "Loot spots",
                                                      "Loot containers",
                                                      "Cash",
                                                      "Dropped bags",
                                                      "Owner and buildings",
                                                      "Defenses and doors",
                                                      "Money laundering",
                                                      "Base containers"};
        std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, static_cast<size_t>(Glyph::Count)> icons;
        ModelPreview modelPreview;
        AimProfilePanel aimPanel;

        ImVec2 At(float x, float y) const {
            return {origin.x + x * scale, origin.y + y * scale};
        }

        ImU32 C(ImVec4 color) const {
            color.w *= alpha;
            return ImGui::ColorConvertFloat4ToU32(color);
        }

        float Animate(const char* id, float target, float speed = 18.f) {
            auto [it, added] = motions.try_emplace(ImGui::GetID(id), target);
            static_cast<void>(added);
            it->second += (target - it->second) * (1 - std::exp(-speed * std::min(ImGui::GetIO().DeltaTime, .05f)));
            return it->second;
        }

        void Rect(float x, float y, float w, float h, ImVec4 color, float radius = 5.f) {
            draw->AddRectFilled(At(x, y), At(x + w, y + h), C(color), radius * scale);
        }

        float Width(const char* text, float size = 18.f) const {
            return ImGui::GetFont()->CalcTextSizeA(size, 10000, 0, Tr(text)).x;
        }

        float TextY(const char* text, float center, float size = 18.f) const {
            float top = 1e10f, bottom = -1e10f;
            auto* font = ImGui::GetFont();
            for (const char* c = Tr(text); *c;) {
                unsigned codepoint{};
                const int bytes = ImTextCharFromUtf8(&codepoint, c, nullptr);
                if (bytes <= 0)
                    break;
                c += bytes;
                if (const auto* g = font->FindGlyph(static_cast<ImWchar>(codepoint)); g && g->Visible) {
                    top = std::min(top, g->Y0);
                    bottom = std::max(bottom, g->Y1);
                }
            }
            return std::round(center - (top <= bottom ? (top + bottom) * .5f * size / font->FontSize : size * .5f));
        }

        void Label(float x, float y, const char* text, ImVec4 color = ink, float size = 18.f) {
            draw->AddText(ImGui::GetFont(), size * scale, At(x, y), C(color), Tr(text));
        }

        void Caption(float x, float center, const char* text, ImVec4 color = ink, float size = 18.f) {
            Label(x, TextY(text, center, size), text, color, size);
        }

        bool Hit(const char* id, float x, float y, float w, float h) {
            ImGui::SetCursorScreenPos(At(x, y));
            return ImGui::InvisibleButton(id, {w * scale, h * scale});
        }

        bool CloseButton(const char* id, float x, float y, float size = 14.f) {
            const bool pressed = Hit(id, x, y, 24, 24);
            const auto key = ImGui::GetItemID();
            auto [it, added] = motions.try_emplace(key, 0.f);
            static_cast<void>(added);
            const float target = ImGui::IsItemHovered() ? 1.f : 0.f;
            it->second += (target - it->second) * (1.f - std::exp(-16.f * std::min(ImGui::GetIO().DeltaTime, .05f)));
            Icon(Glyph::Close, x + (24.f - size) * .5f, y + (24.f - size) * .5f, Mix(muted, orange, it->second), size);
            return pressed;
        }

        static void FinishGearPopup() {
            auto* window = ImGui::GetCurrentWindow();
            const auto key = ImGui::GetID("##gear_reveal");
            const float progress = std::min(1.f,
                                            (window->Appearing ? 0.f : window->StateStorage.GetFloat(key)) +
                                                std::min(ImGui::GetIO().DeltaTime, .05f) / .22f);
            window->StateStorage.SetFloat(key, progress);
            const float fade = 1.f - std::pow(1.f - progress, 3.f);
            for (auto& vertex : window->DrawList->VtxBuffer) {
                const auto a =
                    static_cast<unsigned>(static_cast<float>((vertex.col >> IM_COL32_A_SHIFT) & 255u) * fade);
                vertex.col = (vertex.col & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
            }
            ImGui::EndPopup();
        }

        void Tip(const char* value) {
            if (value && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{10 * scale, 7 * scale});
                ImGui::SetTooltip("%s", Tr(value));
                ImGui::PopStyleVar();
            }
        }

        void Line(float x, float y, float width) {
            draw->AddLine(At(x, y), At(x + width, y), C({.15f, .14f, .13f, .8f}), scale);
        }

        void Icon(Glyph glyph, float x, float y, ImVec4 tint = muted, float size = 18.f) {
            auto* texture = glyph == Glyph::Map        ? aimPanel.icons.Get(307)
                            : glyph == Glyph::Settings ? aimPanel.icons.Get(211)
                                                       : nullptr;
            if (!texture)
                texture = icons[static_cast<size_t>(glyph)].Get();
            if (texture)
                draw->AddImage(
                    reinterpret_cast<ImTextureID>(texture), At(x, y), At(x + size, y + size), {0, 0}, {1, 1}, C(tint));
        }

        static int RowIcon(const char* label) {
            constexpr std::pair<const char*, int> items[]{{"Instant loot", 300},
                                                          {"Through walls", 301},
                                                          {"Health fill", 302},
                                                          {"Box", 303},
                                                          {"Omni Sprint", 304},
                                                          {"Visibility colors", 305},
                                                          {"Carried value", 306},
                                                          {"Auto Loot", 308},
                                                          {"Cargo", 309},
                                                          {"Skeleton", 310},
                                                          {"Names in lockers", 312},
                                                          {"NoFlash", 315},
                                                          {"NoSmoke", 316},
                                                          {"Inventory Values", 306}};
            for (const auto& [name, resource] : items)
                if (!std::strcmp(name, label))
                    return resource;
            return 0;
        }

        void ResourceIcon(int resource, float x, float y, ImVec4 tint, float size = 18.f) {
            if (auto* texture = aimPanel.icons.Get(resource))
                draw->AddImage(
                    reinterpret_cast<ImTextureID>(texture), At(x, y), At(x + size, y + size), {0, 0}, {1, 1}, C(tint));
        }

        void GearButton(const char* id, const char* popup, float x, float y) {
            if (Hit(id, x, y, 26, 29)) {
                if (ImGui::IsPopupOpen(popup))
                    ImGui::ClosePopupToLevel(ImGui::GetCurrentContext()->BeginPopupStack.Size, true);
                else
                    ImGui::OpenPopup(popup);
            }
            DrawGearIcon(draw,
                         aimPanel.icons.Get(211),
                         At(x + 13, y + 14.5f),
                         18.f * scale,
                         muted,
                         orange,
                         ImGui::GetItemID(),
                         ImGui::IsPopupOpen(popup),
                         ImGui::IsItemHovered(),
                         alpha);
        }

        bool Button(const char* id,
                    const char* label,
                    bool selected,
                    float x,
                    float y,
                    float width,
                    float height = 32.f,
                    bool tab = true) {
            ImGui::PushID(id);
            const bool pressed = Hit("button", x, y, width, height);
            const float h = Animate("hover", ImGui::IsItemHovered() ? 1.f : 0.f, 13.f),
                        s = Animate("selected", selected ? 1.f : 0.f);
            const float hover = h * (tab ? 1 - s : 1);
            ImVec4 bg = Mix(tab ? ImVec4{surface.x, surface.y, surface.z, 0} : ImVec4{.17f, .16f, .15f, 1},
                            tab ? surface : orange,
                            s);
            bg = Mix(bg, tab ? Mix(surface, orange, .08f) : Mix(bg, ink, .10f), hover);
            Rect(x, y, width, height, bg);
            Caption(x + std::max(6.f, (width - Width(label)) * .5f),
                    y + height * .5f,
                    label,
                    Mix(Mix(muted, tab ? orange : ink, s), ink, hover));
            ImGui::PopID();
            return pressed;
        }

        void Select(int next) {
            if (page == next)
                return;
            page = next;
            pageReveal = 0;
            search[0] = 0;
            dropdowns.clear();
            ImGui::ClosePopupsOverWindow(nullptr, false);
        }

        void Sidebar(const char* label, Glyph icon, int index, float y) {
            ImGui::PushID(index);
            if (Hit("navigation", 7, y, 156, 32))
                Select(index);
            const float h = Animate("hover", ImGui::IsItemHovered() ? 1.f : 0.f, 13),
                        s = Animate("selected", page == index ? 1.f : 0.f);
            Rect(7, y, 156, 32, Mix({surface.x, surface.y, surface.z, s}, Mix(surface, orange, .07f), h));
            const auto fg = Mix(Mix(muted, orange, s), ink, h);
            Icon(icon, 15.5f, y + 7, fg);
            Caption(41, y + 16, label, fg, std::min(18.f, 116.f / std::max(1.f, Width(label, 1.f))));
            ImGui::PopID();
        }

        void Row(const char* label,
                 bool& value,
                 float x,
                 float y,
                 float width,
                 Glyph glyph = Glyph::Count,
                 float* color = nullptr,
                 bool options = false) {
            ImGui::PushID(label);
            const bool pressed = Hit("toggle", x, y, width - (color || options ? 62.f : 0.f), 29);
            if (pressed)
                value = !value;
            if (color || options) {
                if (Hit("switch", x + width - 30, y, 30, 29))
                    value = !value;
            }
            const float t = Animate("state", value ? 1.f : 0.f);
            const int resource = page == 2 && !std::strcmp(label, "Cargo") ? 0 : RowIcon(label);
            if (resource)
                ResourceIcon(resource, x + 2, y + 5, Mix(muted, orange, t));
            else if (glyph != Glyph::Count)
                Icon(glyph, x + 2, y + 5, Mix(muted, ink, t));
            Caption(x + (resource || glyph != Glyph::Count ? 28 : 0), y + 14, label);
            const float left = x + width - 30, top = y + 6;
            auto track = Mix({.16f, .15f, .14f, .6f}, {orange.x, orange.y, orange.z, .6f}, t);
            draw->PathArcTo(
                At(left + 22, top + 8), 8 * scale, -3.14159265358979323846f * .5f, 3.14159265358979323846f * .5f, 24);
            draw->PathArcTo(
                At(left + 8, top + 8), 8 * scale, 3.14159265358979323846f * .5f, 3.14159265358979323846f * 1.5f, 24);
            draw->PathFillConvex(C(track));
            draw->AddCircleFilled(
                At(left + 8 + 14 * t, top + 8), 6.5f * scale, C(Mix({.48f, .47f, .46f, 1}, orange, t)), 48);
            if (color)
                Swatch("color", color, x + width - 60, y);
            ImGui::PopID();
        }

        void Swatch(const char* id, float* color, float x, float y) {
            ImGui::PushID(id);
            if (Hit("value", x, y, 24, 28))
                ImGui::OpenPopup("picker");
            Tip("Color");
            draw->AddCircleFilled(At(x + 12, y + 14), 6.5f * scale, C({color[0], color[1], color[2], 1}), 32);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{10 * scale, 10 * scale});
            if (ImGui::BeginPopup("picker")) {
                ImGui::SetNextItemWidth(210 * scale);
                ImGui::ColorPicker4("##color",
                                    color,
                                    ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoSidePreview |
                                        ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoLabel);
                ImGui::EndPopup();
            }
            ImGui::PopStyleVar();
            ImGui::PopID();
        }

        void Slider(const char* id,
                    const char* label,
                    float& value,
                    float low,
                    float high,
                    float x,
                    float y,
                    float width,
                    const char* format,
                    Glyph glyph = Glyph::Count) {
            ImGui::PushID(id);
            Hit("slider", x, y + 27, width, 20);
            if (ImGui::IsItemActive() && ImGui::IsMouseDown(0))
                value = low +
                        (high - low) * std::clamp((ImGui::GetIO().MousePos.x - At(x, 0).x) / (width * scale), 0.f, 1.f);
            const float t = Animate("position", (value - low) / (high - low), 25),
                        h = Animate("hover", ImGui::IsItemActive() || ImGui::IsItemHovered() ? 1.f : 0.f);
            char number[48]{};
            sprintf_s(number, Tr(format), static_cast<double>(value));
            if (glyph != Glyph::Count)
                Icon(glyph, x + 2, y + 5, muted);
            Caption(x + (glyph != Glyph::Count ? 28 : 0), y + 14, label, muted);
            Caption(x + width - Width(number), y + 14, number, muted);
            Rect(x, y + 32, width, 5, {.19f, .18f, .17f, 1}, 2.5f);
            Rect(x, y + 32, width * t, 5, orange, 2.5f);
            draw->AddCircleFilled(At(x + width * t, y + 34.5f), (5 + .6f * h) * scale, C(ink), 40);
            ImGui::PopID();
        }

        void Card(const char* title, float x, float y, float width, float height) {
            Rect(x, y, width, height, {.10f, .094f, .089f, .9f});
            draw->AddRect(At(x, y), At(x + width, y + height), C({.19f, .175f, .16f, .7f}), 5 * scale, 0, scale);
            Label(x + 12, y + 10, title, muted);
        }

        void Choice(const char* id,
                    const char* label,
                    int& value,
                    const char* const* labels,
                    int count,
                    float x,
                    float y,
                    float width) {
            ImGui::PushID(id);
            const float textSize = russian ? 16.f : 18.f;
            const int resource = RowIcon(label);
            if (resource)
                ResourceIcon(resource, x + 2, y + 8, value ? orange : muted);
            Caption(x + (resource ? 28.f : 0.f), y + 17, label, ink, textSize);
            const float field =
                            std::min(width * .52f,
                                     std::max(120.f, Width(labels[std::clamp(value, 0, count - 1)], textSize) + 36)),
                        left = x + width - field;
            const auto key = ImGui::GetID("select");
            if (Hit("select", left, y + 5, field, 24)) {
                if (ImGui::IsPopupOpen("choices"))
                    ImGui::ClosePopupToLevel(ImGui::GetCurrentContext()->BeginPopupStack.Size, true);
                else
                    ImGui::OpenPopup("choices");
            }
            const bool open = ImGui::IsPopupOpen("choices");
            float& progress = dropdowns[key];
            progress =
                std::clamp(progress + (open ? 1.f : -1.f) * std::min(ImGui::GetIO().DeltaTime, .05f) / .18f, 0.f, 1.f);
            const float reveal = progress * progress * (3 - 2 * progress);
            const float h = Animate("hover", ImGui::IsItemHovered() || open ? 1.f : 0.f, 14);
            Rect(left, y + 5, field, 24, Mix(surface, Mix(surface, orange, .10f), h), 4);
            draw->PushClipRect(At(left + 8, y + 5), At(left + field - 28, y + 29), true);
            Caption(left + 8, y + 17, labels[std::clamp(value, 0, count - 1)], Mix(muted, ink, h), textSize);
            draw->PopClipRect();
            const float turn = reveal * 3.14159265358979323846f, c = std::cos(turn), s = std::sin(turn);
            ImVec2 arrow[]{{-5, -2.5f}, {0, 2.5f}, {5, -2.5f}};
            for (auto& p : arrow) {
                const float px = p.x, py = p.y;
                p = At(x + width - 15.5f + px * c - py * s, y + 17 + px * s + py * c);
            }
            draw->AddPolyline(arrow, 3, C(Mix(muted, ink, h)), 0, 1.4f * scale);
            if (progress > 0) {
                float popupWidth = field;
                for (int i = 0; i < count; ++i)
                    popupWidth = std::max(popupWidth, Width(labels[i]) + 38);
                popupWidth = std::min(popupWidth, 240.f);
                const float fullHeight = 8 + static_cast<float>(count) * 32,
                            height = std::max(1.f, fullHeight * reveal);
                const auto a = At(left, y + 5), b = At(x + width, y + 29);
                const bool upward = b.y + (4 + fullHeight) * scale > ImGui::GetIO().DisplaySize.y - 8;
                const ImVec2 start{b.x - popupWidth * scale, upward ? a.y - (4 + height) * scale : b.y + 4 * scale};
                const auto prepare = [&] {
                    ImGui::SetNextWindowPos(start);
                    ImGui::SetNextWindowSize({popupWidth * scale, height * scale});
                    ImGui::SetNextWindowBgAlpha(.97f * reveal);
                };
                ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2{1, 1});
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{6 * scale, 6 * scale});
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{0, 4 * scale});
                const ImGuiWindowFlags flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                               ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
                                               ImGuiWindowFlags_NoSavedSettings;
                prepare();
                const bool popup = ImGui::BeginPopup("choices", flags);
                if (!popup) {
                    prepare();
                    const auto name = "##ClosingDropdown" + std::to_string(key);
                    ImGui::Begin(name.c_str(),
                                 nullptr,
                                 flags | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                     ImGuiWindowFlags_NoFocusOnAppearing);
                }
                auto* parentDraw = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.f);
                ImGui::BeginDisabled(!popup || progress < .35f);
                ImGui::PopStyleVar();
                for (int i = 0; i < count; ++i)
                    if (Button(
                            labels[i], labels[i], value == i, 6, 6 + static_cast<float>(i) * 32, popupWidth - 12, 28)) {
                        value = i;
                        ImGui::CloseCurrentPopup();
                    }
                ImGui::EndDisabled();
                for (auto& vertex : draw->VtxBuffer) {
                    const auto opacity = (vertex.col >> IM_COL32_A_SHIFT) & 255u;
                    vertex.col = (vertex.col & ~IM_COL32_A_MASK) |
                                 (static_cast<ImU32>(static_cast<float>(opacity) * reveal) << IM_COL32_A_SHIFT);
                }
                draw = parentDraw;
                origin = parentOrigin;
                if (popup)
                    ImGui::EndPopup();
                else
                    ImGui::End();
                ImGui::PopStyleVar(3);
            }
            ImGui::PopID();
        }

        void Rarity(int& value, float x, float y, float width) {
            const char* names[]{"All", "Common", "Uncommon", "Epic", "Legendary", "Exotic"};
            const int tiers[]{0, 1, 2, 4, 5, 6};
            int selected = std::clamp(value >= 3 ? value - 1 : value, 0, 5);
            if (value == 3)
                selected = 3;
            Choice("rarity", "Min. rarity", selected, names, 6, x, y, width);
            value = tiers[selected];
        }

        void Chip(const char* id, const char* label, bool& value, float x, float y) {
            if (Button(id, label, value, x, y, Width(label) + 16, 24, false))
                value = !value;
        }

        void VisibilityOptions(robrun::PlayerStyle& value, float x, float y) {
            GearButton("visibility_settings", "visibility_colors", x, y);
            Tip("Settings");
            const auto anchor = At(x + 26, y + 34);
            const auto display = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos({std::clamp(anchor.x - 270 * scale, 8.f, std::max(8.f, display.x - 278 * scale)),
                                     std::clamp(anchor.y, 8.f, std::max(8.f, display.y - 132 * scale))},
                                    ImGuiCond_Appearing);
            ImGui::SetNextWindowSize({270 * scale, 124 * scale});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            if (ImGui::BeginPopup("visibility_colors",
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoSavedSettings)) {
                auto* parentDraw = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                Caption(12, 20, "Visibility colors", ink, 17);
                if (CloseButton("close_visibility", 238, 7))
                    ImGui::CloseCurrentPopup();
                Line(12, 36, 246);
                Caption(12, 60, "Visible", muted, 16);
                Swatch("visible_color", value.visibleColor, 234, 46);
                Line(12, 82, 246);
                Caption(12, 102, "Hidden", muted, 16);
                Swatch("hidden_color", value.hiddenColor, 234, 88);
                draw = parentDraw;
                origin = parentOrigin;
                FinishGearPopup();
            }
            ImGui::PopStyleVar();
        }

        void PlayerValueOptions(robrun::PlayerStyle& value, float x, float y) {
            GearButton("value_settings", "carried_value_options", x, y);
            Tip("Settings");
            const auto anchor = At(x + 26, y + 34), display = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos({std::clamp(anchor.x - 300 * scale, 8.f, std::max(8.f, display.x - 308 * scale)),
                                     std::clamp(anchor.y, 8.f, std::max(8.f, display.y - 180 * scale))},
                                    ImGuiCond_Appearing);
            ImGui::SetNextWindowSize({300 * scale, 172 * scale});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            if (ImGui::BeginPopup("carried_value_options",
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoSavedSettings)) {
                auto* parentDraw = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                Caption(12, 20, "Carried value", ink, 17);
                if (CloseButton("close_value", 268, 7))
                    ImGui::CloseCurrentPopup();
                Line(12, 36, 276);
                Caption(12, 60, "Color", muted, 16);
                Swatch("value_color", value.playerValueColor, 264, 46);
                Line(12, 82, 276);
                Slider("value_size", "Text size", value.playerValueSize, 10.f, 28.f, 12, 88, 276, "%.0f px");
                Line(12, 140, 276);
                Caption(12, 156, "— = inventory unavailable", muted, 12);
                draw = parentDraw;
                origin = parentOrigin;
                FinishGearPopup();
            }
            ImGui::PopStyleVar();
        }

        void OmniSprintOptions(robrun::Settings& settings, float x, float y) {
            ImGui::PushID("omni_sprint_settings");
            GearButton("gear", "options", x, y);
            Tip("Settings");
            AppearancePopupPosition(x, y, 86);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            if (ImGui::BeginPopup("options",
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoSavedSettings)) {
                auto* parent = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                Caption(12, 21, "Omni Sprint", ink, 17);
                if (CloseButton("close", 286, 7))
                    ImGui::CloseCurrentPopup();
                Line(12, 37, 296);
                Row("Auto Sprint", settings.omniAutoSprint, 12, 45, 296);
                Tip("Automatically sprint while moving.\nWhen disabled, use the game's sprint control.");
                draw = parent;
                origin = parentOrigin;
                FinishGearPopup();
            }
            ImGui::PopStyleVar();
            ImGui::PopID();
        }

        void AutoLootGear(robrun::Settings& settings, float x, float y) {
            ImGui::PushID("auto_loot_filter");
            GearButton("gear", "filters", x, y);
            Tip("Choose rarities and cash. Reopen the container to start a new collection.");
            AppearancePopupPosition(x, y, 322);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            if (ImGui::BeginPopup("filters",
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoSavedSettings)) {
                auto* parent = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                Caption(12, 21, "Auto Loot", ink, 17);
                if (CloseButton("close", 286, 7))
                    ImGui::CloseCurrentPopup();
                Line(12, 37, 296);
                Caption(12, 57, "Item rarities", muted, 14);
                const char* names[]{"Common", "Uncommon", "Epic", "Legendary", "Exotic", "No rarity"};
                const int tiers[]{1, 2, 4, 5, 6, 0};
                for (int row = 0; row < 6; ++row) {
                    const int tier = tiers[row];
                    const float top = 72.f + 32.f * static_cast<float>(row);
                    Rect(12, top, 296, 29, {.12f, .113f, .107f, .65f}, 4);
                    draw->AddCircleFilled(At(22, top + 14),
                                          4.f * scale,
                                          C(ImGui::ColorConvertU32ToFloat4(RarityColor(tier, settings.appearance))),
                                          24);
                    Row(names[row], settings.autoLootRarities[tier], 36, top, 264);
                }
                Line(12, 271, 296);
                Row("Cash", settings.autoLootCash, 12, 281, 288);
                Tip("Cash is collected independently of item rarity.");
                draw = parent;
                origin = parentOrigin;
                FinishGearPopup();
            }
            ImGui::PopStyleVar();
            ImGui::PopID();
        }

        void AppearanceShortcut(int category, float x, float y) {
            ImGui::PushID(category);
            const bool pressed = Hit("appearance_shortcut", x, y, 26, 29);
            if (pressed) {
                Select(3);
                appearanceTab = 1;
                appearanceReveal = category;
            }
            DrawGearIcon(draw,
                         aimPanel.icons.Get(211),
                         At(x + 13, y + 14.5f),
                         18.f * scale,
                         muted,
                         orange,
                         ImGui::GetItemID(),
                         pressed,
                         ImGui::IsItemHovered(),
                         alpha);
            Tip("Miscellaneous > Overlay appearance");
            ImGui::PopID();
        }

        void AppearanceGear(float x, float y) {
            GearButton("appearance_gear", "appearance_options", x, y);
            Tip("Settings");
        }

        void AppearancePopupPosition(float x, float y, float height) {
            const auto anchor = At(x + 26, y + 32), display = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos({std::clamp(anchor.x - 320 * scale, 8.f, std::max(8.f, display.x - 328 * scale)),
                                     std::clamp(anchor.y, 8.f, std::max(8.f, display.y - (height + 8) * scale))},
                                    ImGuiCond_Appearing);
            ImGui::SetNextWindowSize({320 * scale, height * scale});
        }

        void TextAppearanceRow(robrun::Settings& settings, int index, float x, float y) {
            float* color{};
            float* font{};
            bool* rarity{};
            robrun::LabelStyle defaults;
            if (index < 4) {
                auto& player = settings.Options((index & 1) != 0);
                robrun::PlayerStyle initial;
                color = index < 2 ? player.textColor : player.playerValueColor;
                font = index < 2 ? &player.textSize : &player.playerValueSize;
                std::copy_n(index < 2 ? initial.textColor : initial.playerValueColor, 4, defaults.color);
                defaults.size = index < 2 ? initial.textSize : initial.playerValueSize;
            } else {
                robrun::OverlayAppearance initial;
                auto& item = index == 4   ? settings.appearance.vehicles
                             : index < 11 ? settings.appearance.loot[static_cast<size_t>(index - 5)]
                                          : settings.appearance.bases[static_cast<size_t>(index - 11)];
                defaults = index == 4   ? initial.vehicles
                           : index < 11 ? initial.loot[static_cast<size_t>(index - 5)]
                                        : initial.bases[static_cast<size_t>(index - 11)];
                color = item.color;
                font = &item.size;
                if (index >= 5 && index < 11)
                    rarity = &item.rarityColors;
            }
            ImGui::PushID(index + 1000);
            Rect(x, y, 282, 30, {.12f, .113f, .107f, .65f}, 4);
            Caption(x + 9,
                    y + 15,
                    textCategories[index],
                    ink,
                    std::min(15.f, 204.f / std::max(1.f, Width(textCategories[index], 1.f))));
            const auto indicator = At(x + 238, y + 15);
            if (rarity && *rarity) {
                for (int sector = 0; sector < 6; ++sector) {
                    const float start = static_cast<float>(sector) * IM_PI / 3.f - IM_PI * .5f;
                    auto tint = ImGui::ColorConvertU32ToFloat4(RarityColor(sector + 1, settings.appearance));
                    draw->PathLineTo(indicator);
                    draw->PathArcTo(indicator, 4.5f * scale, start, start + IM_PI / 3.f, 8);
                    draw->PathFillConvex(C(tint));
                }
            } else
                draw->AddCircleFilled(indicator, 4.f * scale, C({color[0], color[1], color[2], color[3]}), 24);
            AppearanceGear(x + 252, y + 1);
            if (appearanceReveal == index) {
                ImGui::OpenPopup("appearance_options");
                appearanceReveal = -1;
            }
            AppearancePopupPosition(x + 252, y + 1, rarity ? 287.f : 250.f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            if (ImGui::BeginPopup("appearance_options",
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoSavedSettings)) {
                auto* parent = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                Caption(12,
                        21,
                        textCategories[index],
                        ink,
                        std::min(17.f, 270.f / std::max(1.f, Width(textCategories[index], 1.f))));
                if (CloseButton("close", 286, 7))
                    ImGui::CloseCurrentPopup();
                Line(12, 37, 296);
                Rect(12, 47, 296, 65, {.065f, .062f, .060f, 1.f}, 5);
                const char* samples[]{"Alex Mercer",
                                      "Teammate",
                                      "$ 128 450",
                                      "$ 128 450",
                                      "Sedan",
                                      "Rifle",
                                      "Cargo",
                                      "Loot",
                                      "Container",
                                      "$ 2 400",
                                      "Bag",
                                      "Building",
                                      "Door · Locked",
                                      "$ 5 000",
                                      "Storage"};
                ImVec4 tint{color[0], color[1], color[2], color[3]};
                if (rarity && *rarity)
                    tint = ImGui::ColorConvertU32ToFloat4(RarityColor(3, settings.appearance));
                const float fontSize = LabelFontSize(*font);
                draw->PushClipRect(At(18, 49), At(302, 110), true);
                Caption(160.f - Width(samples[index], fontSize) * .5f, 79, samples[index], tint, fontSize);
                draw->PopClipRect();
                Caption(12, 132, "Color", muted, 16);
                const auto previous = Color(color);
                Swatch("label_color", color, 282, 118);
                if (rarity && previous != Color(color))
                    *rarity = false;
                Line(12, 148, 296);
                Slider("label_size", "Text size", *font, 10.f, 28.f, 12, 154, 296, "%.0f px");
                if (rarity) {
                    Row("Rarity colors", *rarity, 12, 209, 296);
                    Tip("Choose a color to use a custom tint.");
                }
                if (Button("reset", "Reset this style", false, 12, rarity ? 247.f : 210.f, 296, 28, false)) {
                    std::copy_n(defaults.color, 4, color);
                    *font = defaults.size;
                    if (rarity)
                        *rarity = defaults.rarityColors;
                }
                draw = parent;
                origin = parentOrigin;
                FinishGearPopup();
            }
            ImGui::PopStyleVar();
            ImGui::PopID();
        }

        void RarityAppearanceRow(robrun::Settings& settings, float x, float y) {
            ImGui::PushID("rarity_palette");
            Rect(x, y, 282, 30, {.12f, .113f, .107f, .65f}, 4);
            Caption(x + 9, y + 15, "Rarity colors", ink, 15);
            for (int i = 1; i <= 6; ++i)
                if (i != 3)
                    draw->AddCircleFilled(At(x + 193.f + 10.f * static_cast<float>(i > 3 ? i - 1 : i), y + 15),
                                          3.f * scale,
                                          C(ImGui::ColorConvertU32ToFloat4(RarityColor(i, settings.appearance))),
                                          16);
            AppearanceGear(x + 252, y + 1);
            if (appearanceReveal == 15) {
                ImGui::OpenPopup("appearance_options");
                appearanceReveal = -1;
            }
            AppearancePopupPosition(x + 252, y + 1, 292.f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            if (ImGui::BeginPopup("appearance_options",
                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                      ImGuiWindowFlags_NoSavedSettings)) {
                auto* parent = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                Caption(12, 21, "Rarity colors", ink, 17);
                if (CloseButton("close", 286, 7))
                    ImGui::CloseCurrentPopup();
                Line(12, 37, 296);
                const char* names[]{"Common", "Uncommon", "Epic", "Legendary", "Exotic", "No rarity"};
                const int tiers[]{1, 2, 4, 5, 6, 0};
                for (int row = 0; row < 6; ++row) {
                    const int tier = tiers[row];
                    const float top = 48.f + 32.f * static_cast<float>(row);
                    auto* color = settings.appearance.rarityColors[tier];
                    ImGui::PushID(tier);
                    Rect(12, top, 296, 28, {.065f, .062f, .060f, 1.f}, 4);
                    Caption(22, top + 14, names[row], {color[0], color[1], color[2], 1.f}, 16);
                    Swatch("tier_color", color, 282, top);
                    ImGui::PopID();
                }
                if (Button("reset", "Reset this style", false, 12, 252, 296, 28, false)) {
                    robrun::OverlayAppearance defaults;
                    for (size_t i = 0; i < std::size(defaults.rarityColors); ++i)
                        std::copy_n(defaults.rarityColors[i], 4, settings.appearance.rarityColors[i]);
                }
                draw = parent;
                origin = parentOrigin;
                FinishGearPopup();
            }
            ImGui::PopStyleVar();
            ImGui::PopID();
        }

        void AppearanceControls(robrun::Settings& settings, float shift) {
            Card("Overlay appearance", 182, 159 + shift, 606, appearanceTab == 0 ? 382.f : 333.f);
            if (Button("appearance_icons", "Icons", appearanceTab == 0, 568, 166 + shift, 100, 30))
                appearanceTab = 0;
            if (Button("appearance_text", "Text", appearanceTab == 1, 676, 166 + shift, 100, 30))
                appearanceTab = 1;
            Line(194, 204 + shift, 582);
            if (appearanceTab == 0) {
                const char* names[]{"Civilian", "Robs", "Police", "Group", "Clan Members", "Vehicles"};
                robrun::OverlayAppearance defaults;
                for (size_t i = 0; i < std::size(names); ++i) {
                    const bool car = i == playerIcons.roles.size();
                    ImGui::PushID(static_cast<int>(i) + 2000);
                    const float x = 194 + 198.f * static_cast<float>(i % 3),
                                y = 218 + 122.f * static_cast<float>(i / 3) + shift;
                    auto* color = car ? settings.appearance.mapVehicleIconColor : settings.appearance.iconColors[i];
                    Rect(x, y, 186, 110, {.12f, .113f, .107f, .8f}, 5);
                    draw->AddCircleFilled(
                        At(x + 93, y + 38), 28.f * scale, C({color[0], color[1], color[2], .10f}), 48);
                    if (car)
                        playerIcons.DrawVehicle(draw,
                                                At(x + 93, y + 38),
                                                {0, -1, 0},
                                                settings.appearance.mapVehicleIconSize * scale,
                                                C({color[0], color[1], color[2], color[3]}));
                    else
                        playerIcons.Draw(draw,
                                         static_cast<robrun::PlayerRole>(i),
                                         At(x + 93, y + 38),
                                         settings.appearance.iconSize * 1.4f * scale,
                                         static_cast<unsigned>(255.f * alpha),
                                         settings.appearance);
                    const float textSize = std::min(15.f, 132.f / std::max(1.f, Width(names[i], 1.f)));
                    Caption(x + 12, y + 89, names[i], ink, textSize);
                    AppearanceGear(x + 152, y + 75);
                    AppearancePopupPosition(x + 152, y + 75, car ? 278.f : 214.f);
                    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
                    if (ImGui::BeginPopup("appearance_options",
                                          ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings)) {
                        auto* parent = draw;
                        const auto parentOrigin = origin;
                        draw = ImGui::GetWindowDrawList();
                        origin = ImGui::GetWindowPos();
                        Caption(12, 21, names[i], ink, 17);
                        if (CloseButton("close", 286, 7))
                            ImGui::CloseCurrentPopup();
                        Line(12, 37, 296);
                        if (car) {
                            Caption(12, 55, "Minimap · Big map", muted, 13);
                            playerIcons.DrawVehicle(draw,
                                                    At(160, 101),
                                                    {0, -1, 0},
                                                    settings.appearance.mapVehicleIconSize * scale,
                                                    C({color[0], color[1], color[2], color[3]}));
                        } else
                            playerIcons.Draw(draw,
                                             static_cast<robrun::PlayerRole>(i),
                                             At(160, 81),
                                             42.f * scale,
                                             static_cast<unsigned>(255.f * alpha),
                                             settings.appearance);
                        Caption(12, car ? 155.f : 136.f, "Color", muted, 16);
                        Swatch("icon_color", color, 282, car ? 141.f : 122.f);
                        if (car)
                            Slider("vehicle_icon_size",
                                   "Icon size",
                                   settings.appearance.mapVehicleIconSize,
                                   24.f,
                                   64.f,
                                   12,
                                   181,
                                   296,
                                   "%.0f px");
                        if (Button("reset", "Reset this style", false, 12, car ? 237.f : 173.f, 296, 28, false)) {
                            std::copy_n(car ? defaults.mapVehicleIconColor : defaults.iconColors[i], 4, color);
                            if (car)
                                settings.appearance.mapVehicleIconSize = defaults.mapVehicleIconSize;
                        }
                        draw = parent;
                        origin = parentOrigin;
                        FinishGearPopup();
                    }
                    ImGui::PopStyleVar();
                    ImGui::PopID();
                }
                Slider("icon_size",
                       "Player icon size",
                       settings.appearance.iconSize,
                       16.f,
                       36.f,
                       194,
                       477 + shift,
                       582,
                       "%.0f px");
            } else {
                for (int i = 0; i < static_cast<int>(std::size(textCategories)); ++i)
                    TextAppearanceRow(
                        settings, i, i < 8 ? 194.f : 494.f, 218 + shift + 34.f * static_cast<float>(i % 8));
                RarityAppearanceRow(settings, 494, 456 + shift);
            }
        }

        void Players(robrun::Settings& settings, float shift) {
            auto& value = settings.Options(subject == 1);
            Card("General", 182, 106 + shift, 297, 285);
            Card("More", 491, 106 + shift, 297, 273);
            const float x = 194, y = 144 + shift, w = 273;
            ImGui::PushID(subject);
            Row("Enabled", value.active, x, y, w, Glyph::Users);
            Line(x, y + 33, w);
            Slider("range", "Max Distance", value.distance, 5, 600, x, y + 38, w, "%.0f m", Glyph::Distance);
            Line(x, y + 89, w);
            Row("Chams", value.chams, x, y + 94, w, Glyph::Glow, value.color);
            Line(x, y + 127, w);
            Row("Through walls", value.throughWalls, x, y + 132, w, Glyph::Visuals);
            Line(x, y + 165, w);
            Row("Visibility colors", value.visibilityColors, x, y + 170, w, Glyph::Visuals, nullptr, true);
            VisibilityOptions(value, x + w - 62, y + 170);
            Line(x, y + 203, w);
            Row("Health fill", value.healthFill, x, y + 208, w);
            const float more = 503;
            int box = value.boxes ? value.boxStyle : 0;
            const char* boxes[]{"Off", "Full", "Corners"};
            Choice("box", "Box", box, boxes, 3, more, y, w);
            value.boxes = box != 0;
            if (box)
                value.boxStyle = box;
            Swatch("box_color", value.boxColor, more + w - 150, y + 3);
            Line(more, y + 39, w);
            Row("Skeleton", value.skeleton, more, y + 42, w, Glyph::Count, value.skeletonColor);
            Line(more, y + 75, w);
            Row("Carried value", value.playerValue, more, y + 80, w, Glyph::Count, nullptr, true);
            Tip("Cash, inventory and equipment. Unavailable totals are shown as —.");
            AppearanceShortcut(subject == 1 ? 3 : 2, more + w - 62, y + 80);
            Line(more, y + 113, w);
            ResourceIcon(313, more + 2, y + 123, orange);
            Caption(more + 28, y + 132, "Labels", ink);
            AppearanceShortcut(subject == 1 ? 1 : 0, more + w - 62, y + 118);
            Swatch("health_color", value.healthColor, more + w - 30, y + 118);
            Line(more, y + 151, w);
            Row("Cargo", value.cargoArmor, more, y + 156, w);
            Line(more, y + 189, w);
            Row("Names in lockers", value.lockerNames, more, y + 194, w);
            Tip("Keeps the name after an observed locker entry. Clears on exit.");
            ImGui::PopID();
        }

        void Vehicles(robrun::Settings& settings, float shift) {
            Card("Main", 182, 106 + shift, 606, 285);
            const float x = 194, y = 144 + shift, w = 582;
            Row("Enabled", settings.vehicles, x, y, w, Glyph::World);
            Line(x, y + 33, w);
            Slider("vehicle_range",
                   "Max Distance",
                   settings.vehicleDistance,
                   5,
                   600,
                   x,
                   y + 38,
                   w,
                   "%.0f m",
                   Glyph::Distance);
            Line(x, y + 89, w);
            Row("Chams", settings.vehicleChams, x, y + 94, w, Glyph::Glow, settings.vehicleColor);
            Line(x, y + 127, w);
            Row("Through walls", settings.vehicleThroughWalls, x, y + 132, w, Glyph::Visuals);
            Line(x, y + 165, w);
            Row("Name", settings.vehicleNames, x, y + 170, w);
            Line(x, y + 203, w);
            Row("Distance", settings.vehicleDistances, x, y + 208, w);
        }

        void LootControls(robrun::LootSettings& value, float shift) {
            Card("Loot data", 182, 106 + shift, 297, 311);
            Card("Loot types", 491, 106 + shift, 297, 311);
            const float y = 144 + shift;
            ImGui::PushID("worldloot");
            const char* labels[]{"Name", "Type", "Rarity", "Value", "State", "Distance"};
            bool* fields[]{&value.names, &value.types, &value.rarity, &value.values, &value.states, &value.distances};
            const char* kinds[]{"Ground items", "Cargo", "Loot spots", "Containers", "Cash", "Dropped bags"};
            for (int i = 0; i < 6; ++i) {
                const float row = y + 38.f * static_cast<float>(i);
                Row(labels[i], *fields[i], 194, row, 273);
                Row(kinds[i], value.kinds[i], 503, row, 273);
                Line(194, row + 33, 273);
                Line(503, row + 33, 273);
            }
            Rarity(value.minimumRarity, 194, y + 228, 273);
            Row("Enabled", value.enabled, 503, y + 228, 273);
            Slider(
                "loot_range", "Max Distance", value.distance, 5, 600, 194, 429 + shift, 582, "%.0f m", Glyph::Distance);
            ImGui::PopID();
        }

        void BaseControls(robrun::BaseSettings& value, float y, bool range) {
            Card("Base information", 182, y, 606, range ? 251.f : 191.f);
            const char* labels[]{"Owner and buildings", "Defenses and doors", "Money laundering", "Containers"};
            ImGui::PushID("bases");
            for (int i = 0; i < 4; ++i) {
                const float top = y + 38 + 38.f * static_cast<float>(i);
                Row(labels[i], value.kinds[i], 194, top, 582);
                if (i < 3)
                    Line(194, top + 33, 582);
            }
            if (range)
                Slider(
                    "base_range", "Max Distance", value.distance, 5, 600, 194, y + 196, 582, "%.0f m", Glyph::Distance);
            ImGui::PopID();
        }

        void MapControls(robrun::MapSettings& value, float shift) {
            ImGui::SetCursorScreenPos(At(182, 106));
            ImGui::SetNextWindowContentSize({0, 639 * scale});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            ImGui::BeginChild(mapTab == 0 ? "Minimap data" : "Big map data",
                              {610 * scale, 420 * scale},
                              0,
                              ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
            auto* parent = draw;
            draw = ImGui::GetWindowDrawList();
            shift -= ImGui::GetScrollY() / scale;
            const float y = 106 + shift;
            Card("Players", 182, y, 297, 191);
            Card("Vehicles", 182, y + 203, 297, 153);
            Card("Loot data", 491, y, 297, 356);
            ImGui::PushID("mapplayers");
            Row("Enabled", value.players, 194, y + 38, 273);
            Row("Name", value.names, 194, y + 76, 273);
            Row("Weapon", value.weapons, 194, y + 114, 273);
            Row("Cargo", value.cargoArmor, 194, y + 152, 273);
            for (int i = 0; i < 3; ++i)
                Line(194, y + 71 + 38.f * static_cast<float>(i), 273);
            ImGui::PopID();
            ImGui::PushID("mapvehicles");
            Row("Enabled", value.vehicles, 194, y + 241, 273);
            Row("Name", value.vehicleNames, 194, y + 279, 273);
            Row("Speed", value.vehicleSpeed, 194, y + 317, 273);
            Line(194, y + 274, 273);
            Line(194, y + 312, 273);
            ImGui::PopID();
            ImGui::PushID("maploot");
            Row("Enabled", value.loot.enabled, 503, y + 38, 273);
            const char* labels[]{"Name", "Type", "Rarity", "Value", "State"};
            bool* fields[]{
                &value.loot.names, &value.loot.types, &value.loot.rarity, &value.loot.values, &value.loot.states};
            for (int i = 0; i < 5; ++i)
                Row(labels[i], *fields[i], 503, y + 76 + 38.f * static_cast<float>(i), 273);
            for (int i = 0; i < 6; ++i)
                Line(503, y + 71 + 38.f * static_cast<float>(i), 273);
            Rarity(value.loot.minimumRarity, 503, y + 266, 273);
            ImGui::PopID();
            const char* kinds[]{"Ground items", "Cargo", "Loot spots", "Containers", "Cash", "Dropped bags"};
            float x = 194, top = 478 + shift;
            for (int i = 0; i < 6; ++i) {
                const float w = Width(kinds[i]) + 16;
                if (x + w > 777) {
                    x = 194;
                    top += 28;
                }
                Chip(kinds[i], kinds[i], value.loot.kinds[i], x, top);
                x += w + 8;
            }
            BaseControls(value.bases, 550 + shift, false);
            draw = parent;
            ImGui::EndChild();
            ImGui::PopStyleVar();
        }

        void Preview(robrun::Settings& settings, const robrun::Frame& frame) {
            const bool vehicle = previewSubject == 2;
            auto& style = settings.Options(previewSubject == 1);
            const char* title = vehicle ? "Vehicle" : previewSubject == 1 ? "Ally" : "Enemy";
            Label(12, 10, "Preview", muted);
            Label(323 - Width(title), 10, title, orange);
            Line(12, 34, 311);
            if (!vehicle)
                Slider("preview_hp", "Preview HP", sampleHealth, 0, 100, 12, 383, 311, "%.0f / 100");
            const float dt = std::clamp(ImGui::GetIO().DeltaTime, .001f, .05f);
            sampleDisplayed += (sampleHealth - sampleDisplayed) * (1 - std::exp(-48 * dt));
            constexpr float imageX = 27.5f, imageY = 68, side = 280;
            Hit("rotate_model", imageX, imageY, side, side);
            if (ImGui::IsItemActive()) {
                const float delta = ImGui::GetIO().MouseDelta.x;
                yaw -= delta * .012f;
                yawSpeed = -delta * .012f / dt;
            } else {
                yaw += yawSpeed * dt;
                yawSpeed *= std::exp(-12 * dt);
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
                if (ImGui::IsMouseDoubleClicked(0))
                    yaw = yawSpeed = 0;
            }
            const auto& model = vehicle ? frame.vehiclePreview : frame.playerPreview;
            auto* texture = modelPreview.Render(model,
                                                vehicle                  ? settings.vehicleColor
                                                : style.visibilityColors ? style.visibleColor
                                                                         : style.color,
                                                vehicle ? settings.vehicleChams : style.chams,
                                                !vehicle && style.healthFill,
                                                sampleDisplayed / 100,
                                                yaw + (vehicle ? .75f : 0.f),
                                                vehicle ? .12f : 0.f,
                                                vehicle ? 1.2f : 1.f);
            if (texture) {
                draw->AddImage(reinterpret_cast<ImTextureID>(texture),
                               At(imageX, imageY),
                               At(imageX + side, imageY + side),
                               {0, 0},
                               {1, 1},
                               C(ink));
                const auto lo = modelPreview.minimum, hi = modelPreview.maximum;
                const ImVec2 a = At(imageX + lo.x * side - 3, imageY + lo.y * side - 3),
                             b = At(imageX + hi.x * side + 3, imageY + hi.y * side + 3);
                if (vehicle) {
                    Box(draw,
                        a,
                        b,
                        C({settings.vehicleColor[0], settings.vehicleColor[1], settings.vehicleColor[2], 1}),
                        2,
                        scale);
                    if (settings.vehicleNames)
                        CenterText(draw, (a.x + b.x) * .5f, a.y - 20 * scale, C(ink), model->name.c_str(), 16 * scale);
                } else {
                    if (style.skeleton)
                        for (const auto& [first, second] : modelPreview.bones)
                            BoneLine(draw,
                                     At(imageX + first.x * side, imageY + first.y * side),
                                     At(imageX + second.x * side, imageY + second.y * side),
                                     C({style.skeletonColor[0],
                                        style.skeletonColor[1],
                                        style.skeletonColor[2],
                                        style.skeletonColor[3]}),
                                     scale);
                    robrun::Player player;
                    player.name = Tr("Player");
                    player.weapon = model->weapon;
                    player.health = sampleHealth;
                    player.maxHealth = 100;
                    player.healthRatio = sampleDisplayed / 100;
                    player.distance = 22;
                    player.carriedValue = 128450;
                    auto options = style;
                    for (float* color : {options.color,
                                         options.boxColor,
                                         options.textColor,
                                         options.healthColor,
                                         options.playerValueColor})
                        color[3] *= alpha;
                    PlayerLabels(draw, a, b, player, options, scale);
                }
            } else {
                const auto& status = modelPreview.Status().empty() ? frame.previewStatus : modelPreview.Status();
                ImGui::SetCursorScreenPos(At(18, 220));
                ImGui::PushTextWrapPos(At(317, 0).x);
                ImGui::TextDisabled("%s", Tr(status.empty() ? "Waiting for game model" : status.c_str()));
                ImGui::PopTextWrapPos();
            }
            Line(12, 375, 311);
            if (!vehicle) {
                float x = 12;
                const char* labels[]{"Skeleton", "Box", "Distance", "Name", "Weapon", "Health", "Health Bar"};
                bool* fields[]{&style.skeleton,
                               &style.boxes,
                               &style.distances,
                               &style.names,
                               &style.weapons,
                               &style.health,
                               &style.healthBars};
                float y = 438;
                for (int i = 0; i < 7; ++i) {
                    const float w = Width(labels[i]) + 16;
                    if (x + w > 323) {
                        x = 12;
                        y += 32;
                    }
                    Chip(labels[i], labels[i], *fields[i], x, y);
                    x += w + 8;
                }
            } else {
                Chip("name", "Name", settings.vehicleNames, 12, 391);
                Chip("distance", "Distance", settings.vehicleDistances, 87, 391);
            }
        }

        void Search(bool accept) {
            struct Entry {
                std::string title, keywords;
                int page, subject, world;
            };

            std::vector<Entry> entries;
            const auto aliases = [](std::string_view label) {
                return label == "Max Distance" || label == "Distance"                         ? "range meters"
                       : label == "Chams"                                                     ? "color glow"
                       : label == "Skeleton"                                                  ? "bones color"
                       : label == "Health" || label == "Health Bar" || label == "Health fill" ? "hp"
                       : label == "Name"                                                      ? "nickname"
                       : label == "Weapon"                                                    ? "gun"
                       : label == "Carried value" ? "money cash inventory worth wealth деньги стоимость инвентарь"
                                                  : "";
            };
            for (int group = 0; group < 2; ++group)
                for (const char* label : {"Enabled",
                                          "Max Distance",
                                          "Chams",
                                          "Through walls",
                                          "Visibility colors",
                                          "Visible",
                                          "Hidden",
                                          "Health fill",
                                          "Box",
                                          "Skeleton",
                                          "Carried value",
                                          "Name",
                                          "Weapon",
                                          "Health",
                                          "Health Bar",
                                          "Cargo",
                                          "Names in lockers"})
                    entries.push_back({std::string(group ? "Ally · " : "Enemy · ") + label,
                                       std::string("visuals player esp locker шкафчик ") + aliases(label),
                                       1,
                                       group,
                                       0});
            for (const char* label : {"Name",
                                      "Type",
                                      "Rarity",
                                      "Value",
                                      "State",
                                      "Distance",
                                      "Ground items",
                                      "Cargo",
                                      "Loot spots",
                                      "Containers",
                                      "Cash",
                                      "Dropped bags"})
                entries.push_back({std::string("World · Loot · ") + label, "items world loot", 1, 2, 0});
            for (const char* label : {"Enabled", "Max Distance", "Chams", "Through walls", "Name", "Distance"})
                entries.push_back({std::string("World · Vehicles · ") + label,
                                   std::string("visuals car vehicle ") + aliases(label),
                                   1,
                                   2,
                                   1});
            for (const char* label : {"Owner and buildings", "Defenses and doors", "Money laundering", "Containers"})
                entries.push_back(
                    {std::string("World · Bases · ") + label, "base plot building door defense owner", 1, 2, 2});
            for (int mode = 0; mode < 2; ++mode)
                for (const char* label : {"Players",
                                          "Weapon",
                                          "Cargo",
                                          "Vehicles",
                                          "Speed",
                                          "Loot",
                                          "Rarity",
                                          "Containers",
                                          "Dropped bags",
                                          "Owner and buildings",
                                          "Defenses and doors",
                                          "Money laundering"})
                    entries.push_back(
                        {std::string(mode ? "Map · Big map · " : "Map · Minimap · ") + label, "map radar", 2, 0, mode});
            entries.push_back({"Miscellaneous · Instant loot", "bag inventory reveal search обыск сумка", 3, 0, 0});
            entries.push_back(
                {"Miscellaneous · Auto Loot",
                 "take all transfer open bag container inventory rarity cash автолут забрать перенос сумка контейнер редкость деньги",
                 3,
                 0,
                 0});
            entries.push_back({"Miscellaneous · NoFlash", "flash blind ослепление вспышка", 3, 0, 0});
            entries.push_back({"Miscellaneous · NoSmoke", "smoke дым завеса", 3, 0, 0});
            entries.push_back(
                {"Miscellaneous · Inventory Values", "inventory price cost value инвентарь цена стоимость", 3, 0, 0});
            entries.push_back(
                {"Miscellaneous · Omni Sprint",
                 "run movement sideways backwards sprint auto autosprint бег спринт движение автоспринт автобег",
                 3,
                 0,
                 0});
            entries.push_back({"Miscellaneous · Overlay appearance · Icons",
                               "color clan police civilian rob group цвет иконки клан полиция",
                               3,
                               0,
                               0});
            entries.push_back(
                {"Miscellaneous · Overlay appearance · Icons · Vehicles",
                 "car map minimap icon size color passenger машина транспорт иконка размер цвет пассажиры миникарта",
                 3,
                 0,
                 0});
            for (int i = 0; i < static_cast<int>(std::size(textCategories)); ++i)
                entries.push_back({std::string("Miscellaneous · Overlay appearance · ") + textCategories[i],
                                   "text font size color name door loot текст размер цвет имя двери лут",
                                   3,
                                   i,
                                   1});
            entries.push_back({"Miscellaneous · Overlay appearance · Rarity colors",
                               "loot tier common uncommon epic legendary exotic palette редкость палитра добыча",
                               3,
                               15,
                               1});
            constexpr std::pair<const char*, const char*> aimRows[]{
                {"Enabled", "silent psilent aim"},
                {"Bind", "silent key mouse"},
                {"Only Yaw", "silent horizontal"},
                {"PSilent FOV", "silent radius angle render color"},
                {"PSilent Hitchance", "silent chance"},
                {"Bones", "silent aim head body arms legs"},
                {"Targets", "silent civilian robs police гражданские грабители полиция"},
                {"PSilent Cars Hitchance", "silent chance cars vehicles passengers хит шанс машины пассажиры"},
                {"Auto Fire", "silent fire civilian robs police"},
                {"Ignore",
                 "silent knock invulnerable clan members cars vehicle passenger соклановцы клан нокаут неуязвимость машины пассажиры"},
                {"Target Selection", "silent distance health fov"},
                {"Lock Target", "silent"},
                {"Humanizer", "silent head body"}};
            for (const auto& [label, keywords] : aimRows)
                entries.push_back({std::string("Aim · ") + label, keywords, 0, 0, 0});
            entries.push_back({"Settings · Menu Opacity", "appearance transparency", 4, 0, 0});
            entries.push_back({"Settings · Language", "english russian eng ru язык русский английский", 4, 0, 0});
            entries.push_back({"Aim · Silent Aim", "aim", 0, 0, 0});
            const auto query = FoldSearch(search);
            std::vector<size_t> results;
            for (size_t i = 0; i < entries.size(); ++i) {
                const bool savedLanguage = russian;
                russian = true;
                const auto translated = LocalizedPath(entries[i].title);
                russian = savedLanguage;
                const auto text = FoldSearch(entries[i].title + " " + translated + " " + entries[i].keywords);
                bool match = true;
                size_t from = 0;
                while (from < query.size()) {
                    const auto end = query.find(' ', from);
                    const auto token = query.substr(from, end == std::string::npos ? end : end - from);
                    if (!token.empty() && text.find(token) == std::string::npos) {
                        match = false;
                        break;
                    }
                    if (end == std::string::npos)
                        break;
                    from = end + 1;
                }
                if (match)
                    results.push_back(i);
            }
            if (lastSearch != search) {
                lastSearch = search;
                searchSelection = 0;
            }
            const bool up = ImGui::IsKeyPressed(ImGuiKey_UpArrow), down = ImGui::IsKeyPressed(ImGuiKey_DownArrow);
            if (up)
                --searchSelection;
            if (down)
                ++searchSelection;
            searchSelection = std::clamp(searchSelection, 0, std::max(0, static_cast<int>(results.size()) - 1));
            ImGui::SetCursorScreenPos(At(182, 64));
            ImGui::SetNextWindowContentSize({0, std::max(1.f, static_cast<float>(results.size()) * 42 + 12) * scale});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{6 * scale, 6 * scale});
            ImGui::BeginChild("Search results",
                              {606 * scale, 458 * scale},
                              ImGuiChildFlags_Borders,
                              ImGuiWindowFlags_NoSavedSettings);
            auto* parent = draw;
            draw = ImGui::GetWindowDrawList();
            if (up || down) {
                const float top = static_cast<float>(searchSelection) * 42 * scale, scroll = ImGui::GetScrollY();
                if (top < scroll)
                    ImGui::SetScrollY(top);
                else if (top + 42 * scale > scroll + 446 * scale)
                    ImGui::SetScrollY(top - 404 * scale);
            }
            const float scroll = ImGui::GetScrollY() / scale;
            if (results.empty())
                Label(194, 82, "No results", muted);
            bool chosen = false;
            Entry selected;
            for (size_t i = 0; i < results.size(); ++i) {
                const auto& entry = entries[results[i]];
                const auto title = LocalizedPath(entry.title);
                const bool current = static_cast<int>(i) == searchSelection;
                const float y = 70 + static_cast<float>(i) * 42 - scroll;
                if (Button(entry.title.c_str(), title.c_str(), current, 188, y, 594, 36) || (accept && current)) {
                    selected = entry;
                    chosen = true;
                    break;
                }
            }
            draw = parent;
            ImGui::EndChild();
            ImGui::PopStyleVar();
            if (chosen) {
                if (selected.page == 4)
                    settingsOpen = true;
                else {
                    Select(selected.page);
                    subject = selected.subject;
                    worldTab = selected.world;
                    if (selected.page == 2)
                        mapTab = selected.world;
                    if (selected.page == 0 && selected.title.starts_with("Aim · "))
                        aimPanel.RevealSetting(
                            std::string_view(selected.title).substr(std::string_view("Aim · ").size()));
                    if (selected.page == 3 && selected.title.starts_with("Miscellaneous · Overlay appearance")) {
                        appearanceTab = selected.world;
                        appearanceReveal = appearanceTab ? selected.subject : -1;
                    }
                    settingsOpen = false;
                }
                search[0] = 0;
                lastSearch.clear();
                ImGui::ClearActiveID();
            }
        }

        void Config(robrun::Settings& settings, bool open) {
            if (Hit("config", 46.5f, 522, 28, 28)) {
                if (ImGui::IsPopupOpen("config_panel"))
                    ImGui::ClosePopupToLevel(ImGui::GetCurrentContext()->BeginPopupStack.Size, true);
                else {
                    settingsOpen = false;
                    configMessage = "Copy your settings or paste a shared config.";
                    configError = configSuccess = false;
                    configMessageAge = 0.f;
                    ImGui::OpenPopup("config_panel");
                }
            }
            const float glow =
                Animate("config_glow", ImGui::IsItemHovered() || ImGui::IsPopupOpen("config_panel") ? 1.f : 0.f);
            ResourceIcon(314, 51.5f, 527, Mix(muted, orange, glow));
            Tip("Config");
            ImGui::SetNextWindowPos(At(400, 280), ImGuiCond_Appearing, {.5f, .5f});
            ImGui::SetNextWindowSize({520 * scale, 398 * scale});
            if (ImGui::BeginPopup("config_panel", ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings)) {
                auto* parent = draw;
                const auto parentOrigin = origin;
                draw = ImGui::GetWindowDrawList();
                origin = ImGui::GetWindowPos();
                ImGui::SetWindowFontScale(.8f * scale);
                if (!open)
                    ImGui::CloseCurrentPopup();
                ResourceIcon(314, 18, 13, orange, 20);
                Caption(48, 23, "Config", ink, 18);
                if (CloseButton("close_config", 480, 9))
                    ImGui::CloseCurrentPopup();
                Line(18, 42, 484);
                ImGui::SetCursorScreenPos(At(18, 53));
                ImGui::PushTextWrapPos(502 * scale);
                ImGui::TextColored(muted, "%s", Tr("Share all settings. Paste a config, then click Import."));
                ImGui::PopTextWrapPos();
                if (Button("copy_config", "Copy config", false, 18, 88, 232, 30, false)) {
                    const auto text = SettingsStore::ExportConfig(settings);
                    if (text.size() <= SettingsStore::configLimit)
                        strcpy_s(configText.data(), configText.size(), text.c_str());
                    configError = !SettingsStore::CopyConfig(
                        settings, static_cast<HWND>(ImGui::GetMainViewport()->PlatformHandleRaw));
                    configMessage =
                        configError ? "Could not copy. Please try again." : "Copied. Send this text to your friend.";
                    configSuccess = false;
                    configMessageAge = 0.f;
                }
                const bool pasteShortcut = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
                                           ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V, false);
                if (Button("paste_config", "Paste config", false, 270, 88, 232, 30, false) || pasteShortcut) {
                    std::string text;
                    configError = !SettingsStore::PasteConfig(text, configMessage);
                    configSuccess = false;
                    configMessageAge = 0.f;
                    if (!configError)
                        strcpy_s(configText.data(), configText.size(), text.c_str());
                }
                ImGui::SetCursorScreenPos(At(18, 130));
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{9 * scale, 8 * scale});
                ImGui::InputTextMultiline("##config_text",
                                          configText.data(),
                                          configText.size(),
                                          {484 * scale, 170 * scale},
                                          ImGuiInputTextFlags_ReadOnly);
                ImGui::PopStyleVar();
                configMessageAge = std::min(configMessageAge + ImGui::GetIO().DeltaTime, .28f);
                const float messageProgress = configMessageAge / .28f;
                const float messageFade = messageProgress * messageProgress * (3.f - 2.f * messageProgress);
                ImVec4 messageColor = configError     ? ImVec4{1.f, .45f, .35f, 1.f}
                                      : configSuccess ? ImVec4{.38f, .82f, .50f, 1.f}
                                                      : muted;
                messageColor.w *= messageFade;
                ImGui::SetCursorScreenPos(At(18, 310 + 3.f * (1.f - messageFade)));
                ImGui::PushTextWrapPos(502 * scale);
                ImGui::TextColored(messageColor, "%s", Tr(configMessage));
                ImGui::PopTextWrapPos();
                ImGui::BeginDisabled(configText[0] == '\0');
                if (Button("import_config", "Import", false, 18, 350, 484, 30, false)) {
                    configSuccess = SettingsStore::ImportConfig(configText.data(), settings, configMessage);
                    configError = !configSuccess;
                    configMessageAge = 0.f;
                }
                ImGui::EndDisabled();
                ImGui::SetWindowFontScale(1.f);
                draw = parent;
                origin = parentOrigin;
                ImGui::EndPopup();
            }
        }

        bool LanguageButton(const char* id, const char* code, bool selected, bool ru, float x, float y) {
            const bool pressed = Button(id, "", selected, x, y, 82, 30);
            const float left = x + 8, top = y + 8;
            if (ru) {
                Rect(left, top, 20, 5, {.95f, .95f, .95f, 1}, 0);
                Rect(left, top + 5, 20, 4, {.12f, .31f, .75f, 1}, 0);
                Rect(left, top + 9, 20, 5, {.85f, .18f, .22f, 1}, 0);
            } else {
                Rect(left, top, 20, 14, {.12f, .19f, .40f, 1}, 0);
                draw->PushClipRect(At(left, top), At(left + 20, top + 14), true);
                draw->AddLine(At(left, top), At(left + 20, top + 14), C(ink), 4 * scale);
                draw->AddLine(At(left + 20, top), At(left, top + 14), C(ink), 4 * scale);
                draw->AddLine(At(left, top), At(left + 20, top + 14), C({.82f, .16f, .22f, 1}), 1.5f * scale);
                draw->AddLine(At(left + 20, top), At(left, top + 14), C({.82f, .16f, .22f, 1}), 1.5f * scale);
                Rect(left + 7, top, 6, 14, ink, 0);
                Rect(left, top + 4, 20, 6, ink, 0);
                Rect(left + 8.5f, top, 3, 14, {.82f, .16f, .22f, 1}, 0);
                Rect(left, top + 5.5f, 20, 3, {.82f, .16f, .22f, 1}, 0);
                draw->PopClipRect();
            }
            Caption(x + 37, y + 15, code, selected ? orange : muted, 16);
            return pressed;
        }

    public:
        ImFont* semibold{};
        PlayerIcons playerIcons;

        bool
        LoadAimIcon(int resource, const BYTE* bytes, UINT length, ID3D11Device* device, IWICImagingFactory* factory) {
            if (!aimPanel.icons.Load(resource, bytes, length, device, factory))
                return false;
            if (resource == 213)
                icons[static_cast<size_t>(Glyph::Aim)] = aimPanel.icons.Get(resource);
            return true;
        }

        void InitializeGraphics(ID3D11Device* device, ID3D11DeviceContext* context, IWICImagingFactory* factory) {
            for (size_t i = 0; i < icons.size(); ++i) {
                const auto bytes = icons::Data(static_cast<Glyph>(i));
                auto mask = brand_logo::Load(bytes.data(), static_cast<UINT>(bytes.size()), factory, 64);
                if (!mask.width || !mask.height)
                    continue;
                for (size_t p = 0; p + 3 < mask.pixels.size(); p += 4)
                    mask.pixels[p] = mask.pixels[p + 1] = mask.pixels[p + 2] = 255;
                constexpr float extents[]{17, 17, 18, 16, 17, 17, 15, 17, 18, 17, 17};
                const float fit = extents[i] / static_cast<float>(std::max(mask.width, mask.height));
                const UINT w = std::max(1u, static_cast<UINT>(std::lround(static_cast<float>(mask.width) * fit))),
                           h = std::max(1u, static_cast<UINT>(std::lround(static_cast<float>(mask.height) * fit)));
                Microsoft::WRL::ComPtr<IWICBitmap> bitmap;
                Microsoft::WRL::ComPtr<IWICBitmapScaler> resized;
                if (FAILED(factory->CreateBitmapFromMemory(mask.width,
                                                           mask.height,
                                                           GUID_WICPixelFormat32bppRGBA,
                                                           mask.width * 4,
                                                           static_cast<UINT>(mask.pixels.size()),
                                                           mask.pixels.data(),
                                                           &bitmap)) ||
                    FAILED(factory->CreateBitmapScaler(&resized)) ||
                    FAILED(resized->Initialize(bitmap.Get(), w, h, WICBitmapInterpolationModeFant)))
                    continue;
                std::vector<BYTE> pixels(static_cast<size_t>(w) * h * 4);
                if (FAILED(resized->CopyPixels(nullptr, w * 4, static_cast<UINT>(pixels.size()), pixels.data())))
                    continue;
                brand_logo::Mask canvas;
                canvas.width = canvas.height = 20;
                canvas.pixels.resize(20 * 20 * 4);
                const UINT left = (20 - w) / 2, top = (20 - h) / 2;
                for (UINT row = 0; row < h; ++row)
                    std::memcpy(
                        canvas.pixels.data() + ((row + top) * 20 + left) * 4, pixels.data() + row * w * 4, w * 4);
                for (size_t p = 0; p + 3 < canvas.pixels.size(); p += 4)
                    canvas.pixels[p] = canvas.pixels[p + 1] = canvas.pixels[p + 2] = 255;
                icons[i] = brand_logo::Texture(device, canvas);
            }
            modelPreview.Initialize(device, context);
        }

        bool LoadNavigationIcon(
            icons::Glyph glyph, const BYTE* bytes, UINT length, ID3D11Device* device, IWICImagingFactory* factory) {
            if (glyph != Glyph::Map && glyph != Glyph::Misc)
                return false;
            PlayerIcons source;
            if (!source.Load(0, bytes, length, device, factory))
                return false;
            icons[static_cast<size_t>(glyph)] = source.roles[0].texture;
            return true;
        }

        static void Style() {
            auto& style = ImGui::GetStyle();
            style.WindowRounding = 5;
            style.ChildRounding = 5;
            style.FrameRounding = 5;
            style.PopupRounding = 5;
            style.WindowPadding = {12, 10};
            style.FramePadding = {6, 4};
            style.ItemSpacing = {8, 4};
            style.WindowBorderSize = 1;
            style.PopupBorderSize = 1;
            style.ScrollbarSize = 2;
            style.CircleTessellationMaxError = .1f;
            style.Colors[ImGuiCol_Text] = ink;
            style.Colors[ImGuiCol_TextDisabled] = muted;
            style.Colors[ImGuiCol_WindowBg] = background;
            style.Colors[ImGuiCol_ChildBg] = surface;
            style.Colors[ImGuiCol_FrameBg] = surface;
            style.Colors[ImGuiCol_PopupBg] = surface;
            style.Colors[ImGuiCol_Border] = {.19f, .175f, .16f, .7f};
            style.Colors[ImGuiCol_CheckMark] = orange;
            style.Colors[ImGuiCol_TextSelectedBg] = {orange.x, orange.y, orange.z, .42f};
            style.Colors[ImGuiCol_Button] = orange;
            style.Colors[ImGuiCol_ButtonHovered] = Mix(orange, ink, .1f);
            style.Colors[ImGuiCol_ButtonActive] = Mix(orange, background, .15f);
            style.Colors[ImGuiCol_Header] = Mix(surface, orange, .2f);
            style.Colors[ImGuiCol_HeaderHovered] = Mix(surface, orange, .3f);
            style.Colors[ImGuiCol_HeaderActive] = orange;
        }

        int
        Draw(bool open, robrun::Settings& settings, const robrun::Frame& frame, ImTextureID logo, float logoAspect) {
            russian = settings.language == 1;
            const float visible = visibility.Step(open ? 1.f : 0.f, .2f, false),
                        dt = std::min(ImGui::GetIO().DeltaTime, .05f);
            if (visible < .002f) {
                settings.previewOpen = false;
                return 0;
            }
            settings.previewOpen = open && page == 1 && (subject < 2 || worldTab == 1) && !search[0];
            if (settings.previewOpen)
                previewSubject = subject;
            settings.previewSubject = previewSubject;
            dock = std::clamp(dock + (settings.previewOpen ? dt / .28f : -dt / .20f), 0.f, 1.f);
            settingsProgress = std::clamp(settingsProgress + (settingsOpen ? dt / .20f : -dt / .16f), 0.f, 1.f);
            const auto ease = [](float value) {
                value = std::clamp(value, 0.f, 1.f);
                return value * value * (3 - 2 * value);
            };
            const float slide = ease(dock / .4f), expand = ease((dock - .4f) / .6f);
            pageReveal += (1 - pageReveal) * (1 - std::exp(-18 * dt));
            const float settingsReveal = ease(settingsProgress);
            const auto display = ImGui::GetIO().DisplaySize;
            scale = std::min({1.f, (display.x - 24) / (1145 + 290 * settingsReveal), (display.y - 24) / 560.f});
            if (scale <= 0)
                return 0;
            if (!positioned) {
                position = {(display.x - 1145 * scale) * .5f, (display.y - 560 * scale) * .5f};
                positioned = true;
            }
            position.x = std::clamp(position.x,
                                    290 * settingsReveal * scale,
                                    std::max(290 * settingsReveal * scale, display.x - (800 + 345 * slide) * scale));
            position.y = std::clamp(position.y, 0.f, std::max(0.f, display.y - 560 * scale));
            origin = position;
            alpha = visible;
            int action = 0;
            ImGui::SetNextWindowPos(origin);
            ImGui::SetNextWindowSize({800 * scale, 560 * scale});
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, visible);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0, 0});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.f * scale);
            ImGui::Begin("SHRIMP",
                         nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoBackground | (open ? 0 : ImGuiWindowFlags_NoInputs));
            draw = ImGui::GetWindowDrawList();
            Rect(0, 0, 800, 560, {background.x, background.y, background.z, settings.menuOpacity}, 8);
            draw->AddRectFilled(At(0, 0),
                                At(172, 560),
                                C({.13f, .12f, .11f, settings.menuOpacity * .45f}),
                                8.f * scale,
                                ImDrawFlags_RoundCornersLeft);
            draw->AddLine(At(172, 0), At(172, 560), C({.15f, .14f, .13f, .8f}), scale);
            draw->AddRect(At(0, 0), At(800, 560), C({.19f, .175f, .16f, .7f}), 8 * scale, 0, scale);
            Hit("title_drag", 0, 0, 560, 52);
            if (ImGui::IsItemActivated()) {
                dragging = true;
                dragOffset = {ImGui::GetIO().MousePos.x - position.x, ImGui::GetIO().MousePos.y - position.y};
            }
            if (dragging) {
                if (ImGui::IsMouseDown(0))
                    position = {ImGui::GetIO().MousePos.x - dragOffset.x, ImGui::GetIO().MousePos.y - dragOffset.y};
                else
                    dragging = false;
            }
            if (logo)
                draw->AddImage(logo, At(16, 20), At(16 + 28 * logoAspect, 48), {0, 0}, {1, 1}, C(ink));
            Caption(57, 34, "SHRIMP");
            Sidebar("Silent Aim", Glyph::Aim, 0, 60);
            Sidebar("Visuals", Glyph::Visuals, 1, 102);
            Sidebar("Map", Glyph::Map, 2, 144);
            Sidebar("Miscellaneous", Glyph::Misc, 3, 186);
            Icon(page == 0   ? Glyph::Aim
                 : page == 2 ? Glyph::Map
                 : page == 3 ? Glyph::Misc
                             : Glyph::Visuals,
                 182,
                 25,
                 orange);
            Caption(210,
                    34,
                    page == 0   ? "Silent Aim"
                    : page == 2 ? "Map"
                    : page == 3 ? "Miscellaneous"
                                : "Visuals",
                    orange);
            ImGui::SetCursorScreenPos(At(574, 21));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{28 * scale, 5 * scale});
            ImGui::SetNextItemWidth(214 * scale);
            const bool acceptSearch = ImGui::InputTextWithHint(
                "##search", Tr("Search"), search, sizeof(search), ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::PopStyleVar();
            draw->AddCircle(At(587.5f, 32), 5.5f * scale, C(muted), 32, 1.4f * scale);
            draw->AddLine(At(591.5f, 36.5f), At(596.5f, 41), C(muted), 1.4f * scale);
            if (Hit("settings", 10.5f, 522, 28, 28)) {
                settingsOpen = !settingsOpen;
                ImGui::ClosePopupsOverWindow(nullptr, false);
            }
            DrawGearIcon(draw,
                         aimPanel.icons.Get(211),
                         At(24.5f, 536),
                         18.f * scale,
                         muted,
                         orange,
                         ImGui::GetItemID(),
                         settingsOpen,
                         ImGui::IsItemHovered(),
                         alpha);
            Tip("Settings");
            if (search[0])
                Search(acceptSearch);
            else if (page == 1) {
                const char* groups[]{"Enemy", "Ally", "World"};
                float x = 182;
                for (int i = 0; i < 3; ++i) {
                    const float w = std::ceil(Width(groups[i])) + 24;
                    if (Button(groups[i], groups[i], subject == i, x, 60, w) && subject != i) {
                        subject = i;
                        pageReveal = 0;
                    }
                    x += w + 8;
                }
                const float shift = (1 - pageReveal) * 6;
                if (subject < 2)
                    Players(settings, shift);
                else {
                    const char* tabs[]{"Loot", "Vehicles", "Bases"};
                    float tabX = 788;
                    for (int i = 2; i >= 0; --i) {
                        const float w = Width(tabs[i]) + 24;
                        tabX -= w;
                        if (Button(tabs[i], tabs[i], worldTab == i, tabX, 60, w))
                            worldTab = i;
                        tabX -= 8;
                    }
                    if (worldTab == 0)
                        LootControls(settings.world, shift);
                    else if (worldTab == 1)
                        Vehicles(settings, shift);
                    else
                        BaseControls(settings.bases, 106 + shift, true);
                }
            } else if (page == 2) {
                auto& options = mapTab == 0 ? settings.minimap : settings.map;
                Row("Enabled", options.enabled, 194, 64, 230, Glyph::Map);
                if (Button("minimap", "Minimap", mapTab == 0, 512, 60, 126))
                    mapTab = 0;
                if (Button("big_map", "Big map", mapTab == 1, 646, 60, 142))
                    mapTab = 1;
                MapControls(mapTab == 0 ? settings.minimap : settings.map, (1 - pageReveal) * 6);
            } else if (page == 3) {
                const float shift = (1 - pageReveal) * 6;
                const auto parentOrigin = origin;
                auto* parentDraw = draw;
                ImGui::SetCursorScreenPos(At(182, 64));
                ImGui::BeginChild(
                    "misc_content", {610 * scale, 458 * scale}, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
                draw = ImGui::GetWindowDrawList();
                origin.y -= ImGui::GetScrollY();
                Card("Main", 182, 64 + shift, 606, 151);
                Row("Instant loot", settings.instantLoot, 194, 102 + shift, 282, Glyph::Misc);
                Line(194, 134 + shift, 282);
                Row("Auto Loot", settings.autoLoot, 494, 102 + shift, 282, Glyph::Misc, nullptr, true);
                Tip("Collects items once per opened container. Keeps it open and leaves returned items in place.");
                AutoLootGear(settings, 716, 102 + shift);
                Line(494, 134 + shift, 282);
                Row("Omni Sprint", settings.omniSprint, 194, 138 + shift, 282, Glyph::Misc, nullptr, true);
                OmniSprintOptions(settings, 416, 138 + shift);
                Line(194, 170 + shift, 282);
                Row("NoFlash", settings.noFlash, 494, 138 + shift, 282);
                Tip("Hides the flashbang visual effect.");
                Line(494, 170 + shift, 282);
                Row("Inventory Values", settings.inventoryValues, 194, 174 + shift, 282);
                Tip("Shows the sell value at the top right of revealed inventory items.");
                Row("NoSmoke", settings.noSmoke, 494, 174 + shift, 282);
                Tip("Hides smoke clouds and the smoke screen effect.");
                AppearanceControls(settings, shift + 68);
                ImGui::SetCursorScreenPos(At(182, (appearanceTab == 0 ? 611.f : 562.f) + shift));
                ImGui::Dummy({1, 1});
                ImGui::EndChild();
                draw = parentDraw;
                origin = parentOrigin;
            } else {
                aimPanel.Draw(settings.aim, At(182, 64), scale, pageReveal, open);
            }
            Config(settings, open);
            ImGui::End();
            if (dock > .001f) {
                const float height = 335 + 224 * expand, width = 335 * slide;
                const ImVec2 start{position.x + 810 * scale, position.y + (560 - height) * .5f * scale};
                origin = {start.x - (335 - width) * scale, start.y};
                alpha = visible * slide;
                ImGui::SetNextWindowPos(origin);
                ImGui::SetNextWindowSize({335 * scale, height * scale});
                ImGui::Begin("SHRIMP Preview",
                             nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                                 ((open && expand > .98f) ? 0 : ImGuiWindowFlags_NoInputs));
                draw = ImGui::GetWindowDrawList();
                draw->PushClipRect(start, {start.x + width * scale, start.y + height * scale}, true);
                Rect(0, 0, 335, height, {background.x, background.y, background.z, settings.menuOpacity}, 8);
                draw->AddRect(At(0, 0), At(335, height), C({.19f, .175f, .16f, .7f}), 8 * scale, 0, scale);
                ImGui::BeginDisabled(!open || expand < .98f);
                Preview(settings, frame);
                ImGui::EndDisabled();
                draw->PopClipRect();
                ImGui::End();
            }
            if (settingsProgress > .001f) {
                const ImVec2 edge{position.x - 10 * scale, position.y + 322 * scale};
                origin = {edge.x - 280 * settingsReveal * scale, edge.y};
                alpha = visible * settingsReveal;
                ImGui::SetNextWindowPos(origin);
                ImGui::SetNextWindowSize({280 * scale, 190 * scale});
                ImGui::Begin("Appearance Settings",
                             nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                                 ((open && settingsOpen && settingsProgress > .98f) ? 0 : ImGuiWindowFlags_NoInputs));
                draw = ImGui::GetWindowDrawList();
                draw->PushClipRect(origin, {edge.x, edge.y + 190 * scale}, true);
                Rect(0, 0, 280, 190, {background.x, background.y, background.z, settings.menuOpacity}, 8);
                draw->AddRect(At(0, 0), At(280, 190), C({.19f, .175f, .16f, .7f}), 8 * scale, 0, scale);
                ImGui::BeginDisabled(!open || !settingsOpen || settingsProgress < .98f);
                Icon(Glyph::Settings, 12, 11, orange, 16);
                Label(36, 10, "Settings", orange);
                if (CloseButton("close_settings", 248, 8, 16))
                    settingsOpen = false;
                Line(12, 36, 256);
                Slider("opacity", "Menu Opacity", settings.menuOpacity, .75f, 1, 12, 43, 256, "%.2f");
                Caption(12, 118, "Language", muted, 16);
                if (LanguageButton("english", "ENG", settings.language == 0, false, 94, 103))
                    settings.language = 0;
                if (LanguageButton("russian", "RU", settings.language == 1, true, 186, 103))
                    settings.language = 1;
                if (Button("stop", "Stop visuals", false, 12, 145, 256, 28))
                    action = -1;
                ImGui::EndDisabled();
                draw->PopClipRect();
                ImGui::End();
            }
            ImGui::PopStyleVar(4);
            return action;
        }
    };
}
