#pragma once
#include "robrun_aim_settings.h"
#include "shrimp_aim_icons.h"
#include "shrimp_locale.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <span>

namespace shrimp {
    class AimProfilePanel {
        using Settings = robrun::AimSettings;
        using Labels = std::span<const char* const>;

        struct Palette {
            ImVec4 text, muted, accent, surface;
        } theme;

        static constexpr const char* regions[]{"Head", "Body", "Arms", "Legs"};
        static constexpr const char* categories[]{"Civilian", "Robs", "Police"};
        static constexpr const char* exclusions[]{"Knock", "Invulnerable", "Clan Members", "Cars"};
        static constexpr const char* priorities[]{
            "Minimal FOV", "Minimal Distance", "Minimal Health", "Minimal Health %"};
        float scale = 1.f;
        bool binding{};
        double bindStarted{};
        int lastFrame = -1;
        std::string searchLabel;
        double searchUntil{};

        struct PopupMotion {
            float progress{};
            ImVec2 anchor{};
            ImGuiID window{};
            int frame{-1};
        };

        std::map<ImGuiID, PopupMotion> motion;

        ImVec2 Size(float x, float y) const {
            return {x * scale, y * scale};
        }

        ImVec2 At(ImVec2 p, float x, float y) const {
            return {p.x + x * scale, p.y + y * scale};
        }

        float Width() const {
            return ImGui::GetContentRegionAvail().x / scale;
        }

        void FontScale() const {
            ImGui::SetWindowFontScale(scale / ImGui::GetCurrentWindow()->FontWindowScaleParents);
        }

        static float Ease(float t) {
            t = std::clamp(t, 0.f, 1.f);
            return t * t * (3.f - 2.f * t);
        }

        static ImVec4 Blend(ImVec4 a, ImVec4 b, float t) {
            return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
        }

        static float Animate(ImGuiID id, float target, float speed = 18.f) {
            auto* storage = ImGui::GetStateStorage();
            float value = storage->GetFloat(id, target);
            value += (target - value) * (1.f - std::exp(-speed * std::min(ImGui::GetIO().DeltaTime, .05f)));
            storage->SetFloat(id, value);
            return value;
        }

        float TextY(const char* text, float center) const {
            auto* font = ImGui::GetFont();
            float top = FLT_MAX, bottom = -FLT_MAX;
            for (const char* c = text; *c;) {
                unsigned codepoint{};
                const int bytes = ImTextCharFromUtf8(&codepoint, c, nullptr);
                if (bytes <= 0)
                    break;
                c += bytes;
                if (const auto* glyph = font->FindGlyph(static_cast<ImWchar>(codepoint)); glyph && glyph->Visible) {
                    top = std::min(top, glyph->Y0);
                    bottom = std::max(bottom, glyph->Y1);
                }
            }
            return std::round(center - .5f * (top <= bottom ? (top + bottom) * ImGui::GetFontSize() / font->FontSize
                                                            : ImGui::GetFontSize()));
        }

        void FlowText(const char* text, ImVec2 left, float width, ImU32 color, bool hovered, ImGuiID id) const {
            if (width <= scale || !*text)
                return;
            const float overflow = std::max(0.f, ImGui::CalcTextSize(text).x - width);
            auto* store = ImGui::GetStateStorage();
            const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.f, .05f);
            float offset = store->GetFloat(id), target = store->GetFloat(id + 1), wait = store->GetFloat(id + 2);
            if (hovered && overflow > 0) {
                wait += dt;
                if (wait > .25f)
                    target = std::min(overflow, std::max(target, offset) + 38.f * scale * dt);
            } else {
                wait = 0;
                target = 0;
            }
            offset = std::clamp(offset + (target - offset) * (1.f - std::exp(-12.f * dt)), 0.f, overflow);
            if (offset < .02f * scale)
                offset = 0;
            store->SetFloat(id, offset);
            store->SetFloat(id + 1, target);
            store->SetFloat(id + 2, wait);
            const float right = left.x + width, fade = std::min(12.f * scale, width * .25f);
            auto* draw = ImGui::GetWindowDrawList();
            draw->PushClipRect({left.x, left.y - 2 * scale}, {right, left.y + ImGui::GetFontSize() + 3 * scale}, true);
            const int start = draw->VtxBuffer.Size;
            draw->AddText({left.x - offset, left.y}, color, text);
            if (overflow > 0)
                for (int i = start; i < draw->VtxBuffer.Size; ++i) {
                    auto& v = draw->VtxBuffer[i];
                    const float head = 1.f - std::min(1.f, offset / fade) * (1.f - Ease((v.pos.x - left.x) / fade));
                    const float tail =
                        1.f - std::min(1.f, (overflow - offset) / fade) * (1.f - Ease((right - v.pos.x) / fade));
                    const auto a = static_cast<float>((v.col >> IM_COL32_A_SHIFT) & 255u);
                    v.col = (v.col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(a * head * tail) << IM_COL32_A_SHIFT);
                }
            draw->PopClipRect();
        }

        void Image(int resource, ImVec2 pos, float side, ImVec4 tint) const {
            if (auto* texture = icons.Get(resource)) {
                pos = {std::round(pos.x), std::round(pos.y)};
                ImGui::GetWindowDrawList()->AddImage(reinterpret_cast<ImTextureID>(texture),
                                                     pos,
                                                     At(pos, side, side),
                                                     {0, 0},
                                                     {1, 1},
                                                     ImGui::GetColorU32(tint));
            }
        }

        void Label(const char* label, ImVec2 p, float center, float width, int icon, float enabled, ImU32 color) const {
            if (!searchLabel.empty() && searchLabel == label && ImGui::GetTime() <= searchUntil) {
                const auto window = ImGui::GetWindowPos();
                const float height = std::strncmp(label, "PSilent ", 8) == 0 ? 47.f : 2.f * center;
                ImGui::GetWindowDrawList()->AddRect(
                    {window.x + 5 * scale, p.y - 2 * scale},
                    {window.x + ImGui::GetWindowSize().x - 5 * scale, p.y + (height + 2.f) * scale},
                    ImGui::GetColorU32(theme.accent),
                    4 * scale,
                    0,
                    1.5f * scale);
            }
            const auto tint = Blend(theme.muted, theme.accent, enabled);
            if (icon > 0)
                Image(icon, At(p, 2, center - 9), 18, tint);
            if (icon == -1) {
                const auto glyph = At(p, 2, center - 9);
                for (int y = 0; y < 3; ++y)
                    for (int x = 0; x < 3; ++x)
                        ImGui::GetWindowDrawList()->AddCircleFilled(
                            At(glyph,
                               (3.f + 5.f * static_cast<float>(x)) * 18.f / 16.f,
                               (3.f + 5.f * static_cast<float>(y)) * 18.f / 16.f),
                            1.7f * 18.f / 16.f * scale,
                            ImGui::GetColorU32(tint));
            }
            const char* text = Tr(label);
            const float indent = icon ? 28.f : 0.f, baseline = TextY(text, p.y + center * scale);
            FlowText(
                text,
                {std::round(p.x + indent * scale), baseline + (std::strcmp(label, "Lock Target") == 0 ? scale : 0.f)},
                (width - indent) * scale,
                color,
                ImGui::IsMouseHoveringRect(p, At(p, width, center * 2)),
                ImGui::GetID(label) ^ 0x34293u);
        }

        bool Toggle(const char* label, bool& value, int icon = 0) const {
            const auto p = ImGui::GetCursorScreenPos();
            const float width = Width();
            const bool clicked = ImGui::InvisibleButton(label, Size(width, 29), ImGuiButtonFlags_EnableNav);
            if (clicked)
                value = !value;
            const float t = Animate(ImGui::GetItemID(), value ? 1.f : 0.f);
            Label(label, p, 14, width - 40, icon, t, ImGui::GetColorU32(ImGuiCol_Text));
            auto* draw = ImGui::GetWindowDrawList();
            draw->PathArcTo(At(p, width - 8, 14), 8 * scale, -IM_PI * .5f, IM_PI * .5f, 24);
            draw->PathArcTo(At(p, width - 22, 14), 8 * scale, IM_PI * .5f, IM_PI * 1.5f, 24);
            auto track = Blend({.16f, .15f, .14f, 1}, theme.accent, t);
            track.w = .6f;
            draw->PathFillConvex(ImGui::GetColorU32(track));
            draw->AddCircleFilled(At(p, width - 22 + 14 * t, 14),
                                  6.5f * scale,
                                  ImGui::GetColorU32(Blend({.48f, .47f, .46f, 1}, theme.accent, t)),
                                  48);
            return clicked;
        }

        bool Slider(const char* label,
                    float& value,
                    float lo,
                    float hi,
                    const char* format,
                    float width,
                    int icon = 0,
                    bool active = true) const {
            const auto p = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(At(p, 0, 27));
            ImGui::InvisibleButton(*label ? label : "##weight", Size(width, 20));
            const auto id = ImGui::GetItemID();
            const float before = value;
            if (ImGui::IsItemActive() && ImGui::IsMouseDown(0))
                value = lo + (hi - lo) * std::clamp((ImGui::GetIO().MousePos.x - p.x) / (width * scale), 0.f, 1.f);
            const float t = Animate(id, (value - lo) / (hi - lo), 25);
            char number[48]{};
            sprintf_s(number, format, static_cast<double>(value));
            const float numberWidth = ImGui::CalcTextSize(number).x;
            const ImU32 text = ImGui::GetColorU32(theme.muted);
            Label(
                label, p, 14, width - numberWidth / scale - 8, icon, Animate(id ^ 0x71089u, active ? 1.f : 0.f), text);
            auto* draw = ImGui::GetWindowDrawList();
            draw->AddText({p.x + width * scale - numberWidth, TextY(number, p.y + 14 * scale)}, text, number);
            draw->AddRectFilled(
                At(p, 0, 32), At(p, width, 37), ImGui::GetColorU32({.19f, .18f, .17f, 1}), 2.5f * scale);
            if (t > 0)
                draw->AddRectFilled(At(p, 0, 32), At(p, width * t, 37), ImGui::GetColorU32(theme.accent), 2.5f * scale);
            const float hover = Animate(id ^ 0x3a176u, (ImGui::IsItemHovered() || ImGui::IsItemActive()) ? 1.f : 0.f);
            draw->AddCircleFilled(
                At(p, width * t, 34.5f), (5.f + .6f * hover) * scale, ImGui::GetColorU32(theme.text), 40);
            return value != before;
        }

        bool Button(const char* id, const char* text, bool selected, ImVec2 size, bool choice) const {
            const auto p = ImGui::GetCursorScreenPos();
            const bool clicked = ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav);
            const auto item = ImGui::GetItemID();
            const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemFocused();
            const float t = Animate(item ^ 0x71ac93u, selected ? 1.f : 0.f),
                        h = Animate(item ^ 0x11f901u, hovered ? 1.f : 0.f) * (choice ? 1.f - t : 1.f);
            auto clear = theme.surface;
            clear.w = 0.f;
            ImVec4 bg = Blend(choice ? clear : ImVec4{.17f, .16f, .15f, 1}, choice ? theme.surface : theme.accent, t);
            bg = Blend(bg, choice ? Blend(theme.surface, theme.accent, .08f) : Blend(bg, theme.text, .1f), h);
            const auto fg = Blend(Blend(theme.muted, choice ? theme.accent : theme.text, t), theme.text, h);
            ImGui::GetWindowDrawList()->AddRectFilled(
                p, {p.x + size.x, p.y + size.y}, ImGui::GetColorU32(bg), 5 * scale);
            const float indent = std::max(6.f * scale, (size.x - ImGui::CalcTextSize(text).x) * .5f);
            FlowText(text,
                     {std::round(p.x + indent), TextY(text, p.y + size.y * .5f)},
                     size.x - indent - 6 * scale,
                     ImGui::GetColorU32(fg),
                     hovered,
                     item ^ 0x43ac2u);
            return clicked;
        }

        void Gear(const char* id, ImVec2 size, const char* popup) const {
            const auto pos = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav)) {
                if (ImGui::IsPopupOpen(popup))
                    ImGui::ClosePopupToLevel(ImGui::GetCurrentContext()->BeginPopupStack.Size, true);
                else
                    ImGui::OpenPopup(popup);
            }
            DrawGearIcon(ImGui::GetWindowDrawList(),
                         icons.Get(211),
                         {pos.x + size.x * .5f, pos.y + size.y * .5f},
                         18.f * scale,
                         theme.muted,
                         theme.accent,
                         ImGui::GetItemID(),
                         ImGui::IsPopupOpen(popup),
                         ImGui::IsItemHovered(),
                         ImGui::GetStyle().Alpha);
        }

        template <class Content> void Popup(const char* id, ImVec2 size, bool dropdown, Content body) {
            const auto key = ImGui::GetID(id);
            auto& m = motion[key];
            const int frame = ImGui::GetFrameCount();
            if (m.frame != frame - 1)
                m = {};
            const bool open = ImGui::IsPopupOpen(id);
            if (open && m.progress == 0) {
                const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax(),
                           display = ImGui::GetIO().DisplaySize;
                m.anchor.x = std::clamp(b.x - size.x, 8 * scale, std::max(8 * scale, display.x - size.x - 8 * scale));
                m.anchor.y = b.y + 4 * scale;
                if (m.anchor.y + size.y > display.y - 8 * scale)
                    m.anchor.y = std::max(8 * scale, a.y - 4 * scale - size.y);
            }
            m.frame = frame;
            m.progress = std::clamp(m.progress + (open ? 1.f : -1.f) * std::min(ImGui::GetIO().DeltaTime, .05f) /
                                                     (dropdown || open ? .18f : .14f),
                                    0.f,
                                    1.f);
            if (m.progress <= 0)
                return;
            const float reveal = Ease(m.progress);
            const float height = dropdown ? std::max(1.f, size.y * reveal) : size.y;
            const bool above = m.anchor.y < ImGui::GetItemRectMin().y;
            const float dy = dropdown ? (above ? size.y - height : 0.f) : (1.f - reveal) * 6 * scale;
            const auto prepare = [&] {
                ImGui::SetNextWindowPos({m.anchor.x, m.anchor.y + dy});
                ImGui::SetNextWindowSize({size.x, height});
                ImGui::SetNextWindowBgAlpha((dropdown ? .97f : .98f) * reveal * ImGui::GetStyle().Alpha);
            };
            constexpr auto flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                                   ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
            ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1, 1});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, dropdown ? Size(6, 6) : Size(12, 10));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, dropdown ? Size(0, 4) : Size(8, 4));
            prepare();
            const bool popup = ImGui::BeginPopup(id, flags);
            if (popup)
                m.window = ImGui::GetCurrentWindow()->ID;
            else {
                prepare();
                const auto name = "##ClosingAimOptions" + std::to_string(key);
                ImGui::Begin(name.c_str(),
                             nullptr,
                             flags | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                 ImGuiWindowFlags_NoFocusOnAppearing);
            }
            FontScale();
            ImGui::PushOverrideID(m.window);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * reveal);
            ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.f);
            ImGui::BeginDisabled(!popup || m.progress < (dropdown ? .35f : .20f));
            ImGui::PopStyleVar();
            body();
            ImGui::EndDisabled();
            ImGui::PopStyleVar();
            ImGui::PopID();
            if (popup)
                ImGui::EndPopup();
            else
                ImGui::End();
            ImGui::PopStyleVar(3);
        }

        static float Field(float width) {
            return std::min(120.f, std::max(64.f, width * .46f));
        }

        void GroupWeight(Settings& profile, unsigned i, ImVec2 row, float width) const {
            const bool selected = (profile.bones & (1u << i)) != 0;
            const bool single = robrun::AimBoneCount(profile.bones) == 1;
            const float opacity = Animate(ImGui::GetID("Weight opacity"), selected ? 1.f : .3f);
            ImGui::SetCursorScreenPos(At(row, 6, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * opacity);
            ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.f);
            ImGui::BeginDisabled(!selected || single);
            ImGui::PopStyleVar();
            float percent = selected ? static_cast<float>(profile.boneWeights[i]) : 0.f;
            const bool changed = Slider("", percent, 0.f, 100.f, "%.0f%%", width - 24);
            auto* store = ImGui::GetStateStorage();
            const auto drag = ImGui::GetID("Weight drag");
            if (ImGui::IsItemActivated())
                for (unsigned j = 0; j < 4; ++j)
                    store->SetInt(drag + j, static_cast<int>(profile.boneWeights[j]));
            if (changed) {
                for (unsigned j = 0; j < 4; ++j)
                    profile.boneWeights[j] =
                        static_cast<unsigned>(store->GetInt(drag + j, static_cast<int>(profile.boneWeights[j])));
                robrun::SetAimBoneWeight(profile, i, static_cast<unsigned>(std::lround(percent)));
            }
            ImGui::EndDisabled();
            ImGui::PopStyleVar();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip(
                    "%s",
                    Tr(!selected ? "Select this group to set its share."
                       : single
                           ? "One selected group always receives 100%."
                           : "Other selected groups adjust automatically. 0% excludes this group.\nUnavailable areas are skipped."));
        }

        void Choice(const char* title,
                    Labels labels,
                    unsigned& selection,
                    bool multiple,
                    int icon,
                    float accessory = 0.f,
                    Settings* profile = nullptr) {
            ImGui::PushID(title);
            const auto p = ImGui::GetCursorScreenPos();
            const float width = Width(), field = Field(width);
            std::string summary;
            if (multiple) {
                for (unsigned i = 0; i < labels.size(); ++i)
                    if (selection & (1u << i)) {
                        if (!summary.empty())
                            summary += ", ";
                        summary += Tr(labels[i]);
                    }
                if (summary.empty())
                    summary = Tr("None");
            } else
                summary = Tr(labels[selection < labels.size() ? selection : 0]);
            Label(title,
                  p,
                  17,
                  width - field - 20 - accessory,
                  icon,
                  Animate(ImGui::GetID("icon"), !multiple || selection ? 1.f : 0.f),
                  ImGui::GetColorU32(ImGuiCol_Text));
            const auto a = At(p, width - field, 5), b = At(p, width, 29);
            ImGui::SetCursorScreenPos(a);
            if (ImGui::InvisibleButton("Select", Size(field, 24), ImGuiButtonFlags_EnableNav)) {
                if (ImGui::IsPopupOpen("Options"))
                    ImGui::ClosePopupToLevel(ImGui::GetCurrentContext()->BeginPopupStack.Size, true);
                else
                    ImGui::OpenPopup("Options");
            }
            const auto id = ImGui::GetItemID();
            const bool hovered = ImGui::IsItemHovered(), open = ImGui::IsPopupOpen("Options");
            const float h = Animate(id ^ 0x8827u, (hovered || open) ? 1.f : 0.f, 14);
            const float angle = Ease(motion[ImGui::GetID("Options")].progress) * IM_PI;
            auto* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled(a, b, ImGui::GetColorU32(Blend(theme.surface, theme.accent, .10f * h)), 4 * scale);
            FlowText(summary.c_str(),
                     {a.x + 8 * scale, TextY(summary.c_str(), p.y + 17 * scale)},
                     (field - 36) * scale,
                     ImGui::GetColorU32(Blend(theme.muted, theme.text, h)),
                     hovered,
                     id ^ 0x31479u);
            const float c = std::cos(angle), s = std::sin(angle);
            ImVec2 arrow[]{{-5, -2.5f}, {0, 2.5f}, {5, -2.5f}};
            for (auto& point : arrow) {
                const float x = point.x, y = point.y;
                point = At(p, width - 15.5f + x * c - y * s, 17 + x * s + y * c);
            }
            draw->AddPolyline(arrow, 3, ImGui::GetColorU32(Blend(theme.muted, theme.text, h)), 0, 1.4f * scale);
            float popupWidth = field;
            if (!profile)
                for (const char* text : labels)
                    popupWidth = std::max(popupWidth, ImGui::CalcTextSize(Tr(text)).x / scale + 38);
            const bool ignore = std::strcmp(title, "Ignore") == 0;
            if (ignore)
                popupWidth += 24.f;
            popupWidth = std::min(popupWidth, 240.f);
            Popup("Options",
                  Size(popupWidth, 8 + static_cast<float>(labels.size()) * (profile ? 52.f : 32.f)),
                  true,
                  [&] {
                      for (unsigned i = 0; i < labels.size(); ++i) {
                          ImGui::PushID(static_cast<int>(i));
                          const auto row = ImGui::GetCursorScreenPos();
                          const bool selected = multiple ? (selection & (1u << i)) != 0 : selection == i;
                          const bool blocked = profile && selected && robrun::AimBoneCount(selection) == 1;
                          ImGui::BeginDisabled(blocked);
                          if (Button(labels[i],
                                     Tr(labels[i]),
                                     selected,
                                     Size(popupWidth - (profile ? 56.f : 12.f), profile ? 26.f : 28.f),
                                     true)) {
                              if (multiple)
                                  selection ^= 1u << i;
                              else {
                                  selection = i;
                                  ImGui::CloseCurrentPopup();
                              }
                              if (profile) {
                                  if ((selection & (1u << i)) && !profile->boneWeights[i])
                                      profile->boneWeights[i] = 25;
                                  robrun::NormalizeAimBones(*profile);
                              }
                          }
                          ImGui::EndDisabled();
                          if (ignore && std::strcmp(labels[i], "Cars") == 0) {
                              const bool warningHovered = ImGui::IsItemHovered();
                              Image(311,
                                    At(row, popupWidth - 34.f, 5.f),
                                    18.f,
                                    warningHovered || !selected ? theme.accent : theme.muted);
                              if (warningHovered) {
                                  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, Size(10, 8));
                                  ImGui::BeginTooltip();
                                  ImGui::PushTextWrapPos(ImGui::GetFontSize() * 22.f);
                                  ImGui::TextUnformatted("Warning: Disabling Cars carries a high risk of a ban.");
                                  ImGui::PopTextWrapPos();
                                  ImGui::EndTooltip();
                                  ImGui::PopStyleVar();
                              }
                          }
                          if (blocked && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                              ImGui::SetTooltip("%s", Tr("Keep at least one bone group selected."));
                          if (profile) {
                              GroupWeight(*profile, i, row, popupWidth);
                              ImGui::SetCursorScreenPos(At(row, 0, 52));
                          }
                          ImGui::PopID();
                      }
                  });
            ImGui::SetCursorScreenPos(At(p, 0, 39));
            ImGui::PopID();
        }

        static std::string KeyName(int bind) {
            switch (bind) {
                case 0:
                    return Tr("None");
                case VK_LBUTTON:
                    return "M1";
                case VK_RBUTTON:
                    return "M2";
                case VK_MBUTTON:
                    return "M3";
                case VK_XBUTTON1:
                    return "M4";
                case VK_XBUTTON2:
                    return "M5";
            }
            const auto scan = MapVirtualKeyW(static_cast<UINT>(bind), MAPVK_VK_TO_VSC_EX);
            const LONG bits = static_cast<LONG>((scan & 0xffu) << 16) | ((scan & 0xff00u) ? (1L << 24) : 0L);
            wchar_t wide[64]{};
            char utf8[256]{};
            if (GetKeyNameTextW(bits, wide, static_cast<int>(std::size(wide))) > 0 &&
                WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, static_cast<int>(sizeof(utf8)), nullptr, nullptr) > 0)
                return utf8;
            return "Key " + std::to_string(bind);
        }

        static int CapturedKey() {
            if (ImGui::IsKeyDown(ImGuiKey_Escape))
                return VK_ESCAPE;
            if (ImGui::IsKeyDown(ImGuiKey_Delete))
                return VK_DELETE;
            constexpr int mouse[]{VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
            for (int i = 0; i < 5; ++i)
                if (ImGui::IsMouseDown(i))
                    return mouse[i];

            struct KeyRange {
                ImGuiKey first, last;
                int vk;
            };

            constexpr KeyRange ranges[]{{ImGuiKey_0, ImGuiKey_9, '0'},
                                        {ImGuiKey_A, ImGuiKey_Z, 'A'},
                                        {ImGuiKey_F1, ImGuiKey_F24, VK_F1},
                                        {ImGuiKey_Keypad0, ImGuiKey_Keypad9, VK_NUMPAD0}};
            for (const auto& range : ranges)
                for (int key = range.first; key <= range.last; ++key)
                    if (key != ImGuiKey_F8 && ImGui::IsKeyDown(static_cast<ImGuiKey>(key)))
                        return range.vk + key - range.first;

            struct Key {
                ImGuiKey code;
                int vk;
            };

            constexpr Key special[]{{ImGuiKey_Tab, VK_TAB},
                                    {ImGuiKey_LeftArrow, VK_LEFT},
                                    {ImGuiKey_RightArrow, VK_RIGHT},
                                    {ImGuiKey_UpArrow, VK_UP},
                                    {ImGuiKey_DownArrow, VK_DOWN},
                                    {ImGuiKey_PageUp, VK_PRIOR},
                                    {ImGuiKey_PageDown, VK_NEXT},
                                    {ImGuiKey_Home, VK_HOME},
                                    {ImGuiKey_End, VK_END},
                                    {ImGuiKey_Backspace, VK_BACK},
                                    {ImGuiKey_Space, VK_SPACE},
                                    {ImGuiKey_Enter, VK_RETURN},
                                    {ImGuiKey_LeftCtrl, VK_CONTROL},
                                    {ImGuiKey_RightCtrl, VK_CONTROL},
                                    {ImGuiKey_LeftShift, VK_SHIFT},
                                    {ImGuiKey_RightShift, VK_SHIFT},
                                    {ImGuiKey_LeftAlt, VK_MENU},
                                    {ImGuiKey_RightAlt, VK_MENU},
                                    {ImGuiKey_LeftSuper, VK_LWIN},
                                    {ImGuiKey_RightSuper, VK_RWIN},
                                    {ImGuiKey_Menu, VK_APPS},
                                    {ImGuiKey_CapsLock, VK_CAPITAL},
                                    {ImGuiKey_ScrollLock, VK_SCROLL},
                                    {ImGuiKey_NumLock, VK_NUMLOCK},
                                    {ImGuiKey_PrintScreen, VK_SNAPSHOT},
                                    {ImGuiKey_Pause, VK_PAUSE},
                                    {ImGuiKey_KeypadDecimal, VK_DECIMAL},
                                    {ImGuiKey_KeypadDivide, VK_DIVIDE},
                                    {ImGuiKey_KeypadMultiply, VK_MULTIPLY},
                                    {ImGuiKey_KeypadSubtract, VK_SUBTRACT},
                                    {ImGuiKey_KeypadAdd, VK_ADD},
                                    {ImGuiKey_KeypadEnter, VK_RETURN},
                                    {ImGuiKey_AppBack, VK_BROWSER_BACK},
                                    {ImGuiKey_AppForward, VK_BROWSER_FORWARD}};
            for (const auto& key : special)
                if (ImGui::IsKeyDown(key.code))
                    return key.vk;
            if (const HWND foreground = GetForegroundWindow(); foreground) {
                DWORD process{};
                GetWindowThreadProcessId(foreground, &process);
                BYTE keys[256]{};
                if (process == GetCurrentProcessId() && GetKeyboardState(keys))
                    for (int key = 1; key < 256; ++key)
                        if (key != VK_INSERT && key != VK_F8 && (keys[key] & 0x80))
                            return key;
            }
            return 0;
        }

        void Bind(Settings& a) {
            const auto p = ImGui::GetCursorScreenPos();
            const float width = Width();
            const auto text = binding ? "..." : KeyName(a.bind);
            const float field = std::max(28.f, ImGui::CalcTextSize(text.c_str()).x / scale + 10);
            Label("Bind", p, 14, width - field - 4, 217, 1.f, ImGui::GetColorU32(ImGuiCol_Text));
            ImGui::SetCursorScreenPos(At(p, width - field, 4));
            if (Button("Bind key", text.c_str(), binding, Size(field, 22), false)) {
                binding = true;
                bindStarted = ImGui::GetTime();
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Tr("Hold to aim. Escape cancels; Delete removes the bind."));
            if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::GetIO().AppFocusLost)
                binding = false;
            if (binding && ImGui::GetTime() - bindStarted > .25)
                if (const int key = CapturedKey()) {
                    if (key != VK_ESCAPE)
                        a.bind = key == VK_DELETE ? 0 : key;
                    binding = false;
                }
            ImGui::SetCursorScreenPos(At(p, 0, 33));
        }

        void Fov(Settings& a) {
            const auto p = ImGui::GetCursorScreenPos();
            const float width = Width();
            Slider("PSilent FOV", a.fov, .1f, 30.f, "%.2f°", width, 218, a.renderFov);
            char number[32]{};
            sprintf_s(number, "%.2f°", static_cast<double>(a.fov));
            ImGui::SetCursorScreenPos(At(p, width - ImGui::CalcTextSize(number).x / scale - 23.5f, 2));
            Gear("FOV settings", Size(22, 24), "FOV options");
            Popup("FOV options", Size(268, 119), false, [&] {
                ImGui::TextUnformatted(Tr("FOV Settings"));
                ImGui::Separator();
                Toggle("Render FOV", a.renderFov);
                ImGui::Separator();
                const auto start = ImGui::GetCursorScreenPos();
                const float row = Width();
                Label("FOV Color", start, 17, row - 32, 0, 1.f, ImGui::GetColorU32(theme.muted));
                ImGui::SetCursorScreenPos(At(start, row - 28, 3));
                if (ImGui::InvisibleButton("Color", Size(28, 28), ImGuiButtonFlags_EnableNav))
                    ImGui::OpenPopup("Picker");
                const auto& v = a.fovColor;
                const auto center = At(start, row - 14, 17);
                const float h = Animate(ImGui::GetItemID() ^ 0x8235u,
                                        (ImGui::IsItemHovered() || ImGui::IsPopupOpen("Picker")) ? 1.f : 0.f);
                ImGui::GetWindowDrawList()->AddCircleFilled(
                    center, (9.f + h * .5f) * scale, ImGui::GetColorU32({v[0], v[1], v[2], v[3]}), 48);
                auto outline = theme.text;
                outline.w = h * .8f;
                ImGui::GetWindowDrawList()->AddCircle(center, 10.5f * scale, ImGui::GetColorU32(outline), 48, scale);
                Popup("Picker", Size(264, 256), false, [&] {
                    ImGui::SetNextItemWidth(232 * scale);
                    ImGui::ColorPicker3("##Color",
                                        a.fovColor.data(),
                                        ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_DisplayHex |
                                            ImGuiColorEditFlags_PickerHueBar);
                });
            });
            ImGui::SetCursorScreenPos(At(p, 0, 51));
        }

        void General(Settings& a) {
            ImGui::TextDisabled("%s", Tr("General"));
            ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - ImGui::CalcTextSize("PSilent").x);
            ImGui::TextColored(theme.accent, "PSilent");
            ImGui::Dummy(Size(0, 2));
            if (Toggle("Enabled", a.enabled, 214) && a.enabled)
                a.renderFov = true;
            ImGui::Separator();
            Bind(a);
            ImGui::Separator();
            bool humanizer = a.mode == robrun::AimMode::Humanizer;
            if (Toggle("Humanizer", humanizer, 216)) {
                a.mode = humanizer ? robrun::AimMode::Humanizer : robrun::AimMode::Default;
                robrun::NormalizeAimBones(a);
            }
            ImGui::Separator();
            Toggle("Only Yaw", a.onlyYaw, 222);
            ImGui::Separator();
            Fov(a);
            ImGui::Separator();
            Slider("PSilent Hitchance", a.hitchance, 0.f, 100.f, "%.0f%%", Width(), -1);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", Tr("Chance to apply PSilent to a shot; weapon spread still applies."));
            ImGui::Separator();
            Choice("Bones", regions, a.bones, true, 228, 0.f, &a);
        }

        void Targets(Settings& a) {
            ImGui::TextDisabled("%s", Tr("Targets"));
            ImGui::Dummy(Size(0, 2));
            Choice("Targets", categories, a.targets, true, 224);
            ImGui::Separator();
            Choice("Auto Fire", categories, a.autoFire, true, 219);
            ImGui::Separator();
            unsigned ignored = (a.ignoreKnock ? 1u : 0u) | (a.ignoreInvulnerable ? 2u : 0u) |
                               (a.ignoreClanMembers ? 4u : 0u) | (a.ignoreCars ? 8u : 0u);
            Choice("Ignore", exclusions, ignored, true, 220);
            a.ignoreKnock = (ignored & 1u) != 0;
            a.ignoreInvulnerable = (ignored & 2u) != 0;
            a.ignoreClanMembers = (ignored & 4u) != 0;
            a.ignoreCars = (ignored & 8u) != 0;
            ImGui::Separator();
            const bool vehicleChanceEnabled = a.enabled && !a.ignoreCars;
            ImGui::BeginDisabled(!vehicleChanceEnabled);
            Slider(
                "PSilent Cars Hitchance", a.vehicleHitchance, 0.f, 100.f, "%.0f%%", Width(), -1, vehicleChanceEnabled);
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip(
                    "%s",
                    Tr(vehicleChanceEnabled
                           ? "Chance to apply PSilent to players in vehicles.\nReplaces the general hitchance; weapon spread still applies."
                           : "Enable Silent Aim and uncheck Cars in Ignore to adjust."));
            ImGui::EndDisabled();
            ImGui::Separator();
            unsigned selection = static_cast<unsigned>(a.selection);
            Choice("Target Selection", priorities, selection, false, 225);
            a.selection = static_cast<robrun::AimSelection>(selection);
            ImGui::Separator();
            Toggle("Lock Target", a.lockTarget, 221);
        }

    public:
        AimIcons icons;

        static std::string BindName(int key) {
            return KeyName(key);
        }

        static int ReadBind() {
            return CapturedKey();
        }

        void RevealSetting(std::string_view label) {
            searchLabel = label;
            searchUntil = ImGui::GetTime() + 2.8;
        }

        void Draw(Settings& a, ImVec2 origin, float uiScale, float reveal, bool interactive) {
            scale = uiScale;
            if (!interactive || lastFrame != ImGui::GetFrameCount() - 1)
                binding = false;
            lastFrame = ImGui::GetFrameCount();
            const auto& colors = ImGui::GetStyle().Colors;
            theme = {colors[ImGuiCol_Text],
                     colors[ImGuiCol_TextDisabled],
                     colors[ImGuiCol_CheckMark],
                     colors[ImGuiCol_FrameBg]};
            ImGui::PushStyleColor(ImGuiCol_ChildBg, {.10f, .094f, .089f, .9f});
            ImGui::PushStyleColor(ImGuiCol_Separator, {.15f, .14f, .13f, .8f});
            ImGui::PushStyleColor(ImGuiCol_NavCursor, theme.accent);
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Blend(theme.surface, theme.accent, .10f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, Blend(theme.surface, theme.accent, .20f));
            ImGui::PushStyleColor(ImGuiCol_SliderGrab, theme.accent);
            ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, Blend(theme.accent, theme.text, .10f));
            ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, {theme.accent.x, theme.accent.y, theme.accent.z, .35f});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, Size(12, 10));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, Size(8, 4));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, Size(6, 4));
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 5 * scale);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * (.35f + .65f * reveal));
            ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.f);
            ImGui::BeginDisabled(!interactive);
            ImGui::PopStyleVar();
            const float shift = (1.f - reveal) * 6.f;
            for (int i = 0; i < 2; ++i) {
                ImGui::SetCursorScreenPos(At(origin, i ? 309.f : 0.f, shift));
                const bool visible = ImGui::BeginChild(i ? "Silent Targets" : "Silent General",
                                                       Size(297, 0),
                                                       ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY |
                                                           ImGuiChildFlags_AlwaysAutoResize,
                                                       ImGuiWindowFlags_NoSavedSettings);
                if (visible) {
                    FontScale();
                    if (i)
                        Targets(a);
                    else
                        General(a);
                }
                ImGui::EndChild();
            }
            ImGui::EndDisabled();
            ImGui::PopStyleVar(5);
            ImGui::PopStyleColor(8);
        }
    };
}
