#include "api.h"
#include "window.h"
#include "imgui_internal.h"
#include <commdlg.h>
#include <filesystem>
#include <fstream>
#include <set>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace shrimp_tools {
    enum class Job {
        None,
        Login,
        Restore,
        Keys,
        History,
        Users,
        Details,
        Generate,
        Copy,
        Export,
        Mutation,
        Logout,
        Password
    };
    enum class Modal {
        None,
        Generate,
        Batch,
        Details,
        Extend,
        Revoke,
        Reset,
        NewUser,
        User,
        DeleteUser
    };

    struct Result {
        Reply data;
        Row stats;
    };

    struct Application {
        ToolsWindow ui;
        std::future<Result> pending;
        Job job = Job::None;
        bool authenticated{}, remember{}, refreshNeeded{}, popupNeeded{}, profileOpen{}, filterOpen{};
        int tab{}, targetTab{}, status{}, page = 1, historyPage = 1, days = 30, count = 1, extraDays = 7;
        float tabPosition{}, pageAlpha = 1, profileAlpha{}, filterAlpha{}, hintAlpha{}, hintDelay{}, selectionAmount{},
                             dialogAlpha{};
        size_t lastSelectionCount{};
        std::map<ImGuiID, float> hover;
        std::string requestedHint, visibleHint;
        ImVec2 hintPosition{};
        std::vector<std::string> actionIds;
        std::string token, username, role, notice, error, batchId, batchFingerprint, historyLicense, batchText;
        std::vector<Row> keys, history, users, batchKeys;
        Row stats, selectedKey, selectedUser;
        std::set<std::string> selected;
        std::uint64_t total{}, historyTotal{};
        Modal modal = Modal::None;
        char login[65]{}, passwordText[257]{}, search[641]{}, historySearch[641]{}, reason[641]{}, newLogin[65]{},
            newPassword[257]{}, oldPassword[257]{};

        ~Application() {
            Clear(token);
            SecureZeroMemory(passwordText, sizeof(passwordText));
            SecureZeroMemory(newPassword, sizeof(newPassword));
            SecureZeroMemory(oldPassword, sizeof(oldPassword));
        }

        bool Busy() const {
            return pending.valid();
        }

        bool Owner() const {
            return role == "owner" && username == "psycho";
        }

        void Start(Job kind, std::function<Result()> task) {
            if (Busy())
                return;
            error.clear();
            job = kind;
            pending = std::async(std::launch::async, std::move(task));
        }

        void Request(Job kind, const wchar_t* method, std::wstring path, Row fields = {}) {
            const auto saved = token;
            Start(kind, [saved, method, path = std::move(path), fields = std::move(fields)]() mutable {
                return Result{Call(method, path, saved, std::move(fields)), {}};
            });
        }

        void SetModal(Modal value) {
            modal = value;
            popupNeeded = value != Modal::None;
            error.clear();
            SecureZeroMemory(reason, sizeof(reason));
        }

        void SignedOut() {
            authenticated = false;
            ForgetSession();
            Clear(token);
            Clear(batchText);
            keys.clear();
            history.clear();
            users.clear();
            batchKeys.clear();
            selected.clear();
            modal = Modal::None;
            ui.Canvas(false);
            refreshNeeded = false;
        }

        void Load() {
            if (!authenticated || Busy())
                return;
            refreshNeeded = false;
            if (targetTab == 0) {
                const auto saved = token;
                const std::string query = search;
                const int requestedPage = page, filter = status;
                Start(Job::Keys, [saved, query, requestedPage, filter]() {
                    const char* states[] = {"all", "new", "active", "expired", "revoked"};
                    auto statistics = Call(L"GET", L"/tools/stats", saved).fields;
                    auto rows = Call(L"POST",
                                     L"/tools/keys/search",
                                     saved,
                                     {{"search", query},
                                      {"status", states[filter]},
                                      {"page", std::to_string(requestedPage)},
                                      {"limit", "25"}});
                    return Result{std::move(rows), std::move(statistics)};
                });
            } else if (targetTab == 1)
                Request(Job::History,
                        L"POST",
                        L"/tools/history",
                        {{"search", historySearch}, {"id", historyLicense}, {"page", std::to_string(historyPage)}});
            else if (targetTab == 2)
                Request(Job::Users, L"GET", L"/tools/users");
        }

        void Clipboard(const std::string& text) {
            const auto wide = Wide(text);
            const size_t size = (wide.size() + 1) * sizeof(wchar_t);
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
            if (!memory) {
                error = "The clipboard is unavailable.";
                return;
            }
            void* data = GlobalLock(memory);
            if (!data) {
                GlobalFree(memory);
                error = "The clipboard is unavailable.";
                return;
            }
            memcpy(data, wide.c_str(), size);
            GlobalUnlock(memory);
            if (!OpenClipboard(ui.window)) {
                GlobalFree(memory);
                error = "The clipboard is busy. Try again.";
                return;
            }
            EmptyClipboard();
            if (!SetClipboardData(CF_UNICODETEXT, memory)) {
                GlobalFree(memory);
                error = "The clipboard is unavailable.";
            }
            CloseClipboard();
        }

        std::string KeyLines(const std::vector<Row>& rows) {
            std::string result;
            for (const auto& row : rows) {
                if (!result.empty())
                    result += "\r\n";
                result += Get(row, "key");
            }
            return result;
        }

        void Export(const std::vector<Row>& rows) {
            wchar_t filename[MAX_PATH] = L"SHRIMP-keys.csv";
            OPENFILENAMEW dialog{};
            dialog.lStructSize = sizeof(dialog);
            dialog.hwndOwner = ui.window;
            dialog.lpstrFile = filename;
            dialog.nMaxFile = MAX_PATH;
            dialog.lpstrFilter = L"CSV files\0*.csv\0";
            dialog.lpstrDefExt = L"csv";
            dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (!GetSaveFileNameW(&dialog))
                return;
            std::ofstream file(std::filesystem::path(filename), std::ios::binary | std::ios::trunc);
            if (!file) {
                error = "Cannot save this file.";
                return;
            }
            file << "\xef\xbb\xbfID,Key\r\n";
            for (const auto& row : rows)
                file << Get(row, "id") << ',' << Get(row, "key") << "\r\n";
            if (!file) {
                error = "The export could not be completed.";
                return;
            }
            notice = std::to_string(rows.size()) + " keys exported.";
        }

        void Poll() {
            if (Busy() && pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                const auto finished = job;
                job = Job::None;
                try {
                    auto result = pending.get();
                    auto& reply = result.data;
                    if (finished == Job::Login || finished == Job::Restore) {
                        if (finished == Job::Login)
                            token = Get(reply.fields, "token");
                        username = Get(reply.fields, "username");
                        role = Get(reply.fields, "role");
                        if (username.empty() || !service::IsHex(token))
                            throw service::Error("invalid_response");
                        authenticated = true;
                        ui.Canvas(true);
                        if (finished == Job::Login) {
                            if (remember)
                                SaveSession(token);
                            else
                                ForgetSession();
                        } else
                            remember = true;
                        SecureZeroMemory(passwordText, sizeof(passwordText));
                        page = 1;
                        tab = targetTab = 0;
                        refreshNeeded = true;
                        notice.clear();
                    } else if (finished == Job::Keys) {
                        keys = std::move(reply.rows);
                        stats = std::move(result.stats);
                        total = Number(reply.fields, "total");
                        selected.clear();
                    } else if (finished == Job::History) {
                        history = std::move(reply.rows);
                        historyTotal = Number(reply.fields, "total");
                    } else if (finished == Job::Users)
                        users = std::move(reply.rows);
                    else if (finished == Job::Details) {
                        if (reply.rows.empty())
                            throw service::Error("not_found");
                        selectedKey = std::move(reply.rows.front());
                        actionIds.clear();
                        SetModal(Modal::Details);
                    } else if (finished == Job::Generate) {
                        batchKeys = std::move(reply.rows);
                        batchId = Get(reply.fields, "batch");
                        Clear(batchText);
                        for (const auto& row : batchKeys) {
                            if (!batchText.empty())
                                batchText += '\n';
                            batchText += Get(row, "key");
                        }
                        SetModal(Modal::Batch);
                        refreshNeeded = true;
                        notice = std::to_string(batchKeys.size()) + " keys created.";
                    } else if (finished == Job::Copy) {
                        auto text = KeyLines(reply.rows);
                        Clipboard(text);
                        Clear(text);
                        notice = std::to_string(reply.rows.size()) + " keys copied.";
                        if (targetTab == 1)
                            refreshNeeded = true;
                    } else if (finished == Job::Export)
                        Export(reply.rows);
                    else if (finished == Job::Mutation) {
                        SetModal(Modal::None);
                        refreshNeeded = true;
                        notice = "Changes saved.";
                        SecureZeroMemory(newPassword, sizeof(newPassword));
                    } else if (finished == Job::Logout || finished == Job::Password) {
                        SignedOut();
                        notice = finished == Job::Password ? "Password changed. Sign in again." : "Signed out.";
                    }
                } catch (const service::Error& e) {
                    if (e.code == "unauthorized" || finished == Job::Restore)
                        SignedOut();
                    error = Error(e.code);
                } catch (...) {
                    error = "The request could not be completed. Please try again.";
                }
            }
            if (refreshNeeded && !Busy())
                Load();
        }

        bool Button(const char* id,
                    const std::string& label,
                    float x,
                    float y,
                    float w,
                    float h = 42,
                    int icon = -1,
                    bool primary = false,
                    bool enabled = true,
                    ImVec4 tint = orange) {
            ImGui::SetCursorScreenPos(ui.P(x, y));
            ImGui::PushID(id);
            ImGui::BeginDisabled(!enabled);
            const bool clicked = ImGui::InvisibleButton("button", ui.P(w, h), ImGuiButtonFlags_EnableNav);
            const bool over = enabled && ImGui::IsItemHovered();
            const auto item = ImGui::GetItemID();
            hover[item] = Approach(hover[item], over ? 1.f : 0.f, ui.dt);
            const auto fill = primary ? Blend(tint, Blend(tint, ink, .15f), hover[item])
                                      : Blend(raised, {.17f, .15f, .135f, 1}, hover[item]);
            auto color = enabled ? fill : raised;
            ui.Rect(x, y, w, h, color, h * .5f);
            if (!primary)
                ui.Stroke(x + .5f, y + .5f, w - 1, h - 1, lineColor, h * .5f);
            const auto fg = enabled ? ink : dim;
            if (icon >= 0)
                ui.Icon(icon, x + (label.empty() ? (w - 20) * .5f : 15), y + (h - 20) * .5f, 20, fg);
            if (!label.empty()) {
                const float textWidth =
                    ui.semibold->CalcTextSizeA(15 * ui.scale, FLT_MAX, 0, label.c_str()).x / ui.scale;
                ui.Text(x + (icon >= 0 ? (w + 16 - textWidth) * .5f : (w - textWidth) * .5f),
                        y + (h - 15) * .5f,
                        label,
                        15,
                        fg,
                        true);
            }
            if (over)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (enabled && ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
                ui.Stroke(x - 2, y - 2, w + 4, h + 4, orange, h * .5f);
            ImGui::EndDisabled();
            ImGui::PopID();
            return clicked;
        }

        template <size_t N>
        bool Input(
            const char* id, float x, float y, float w, char (&buffer)[N], const char* hint = "", bool secret = false) {
            ImGui::SetCursorScreenPos(ui.P(x, y));
            ImGui::SetNextItemWidth(w * ui.scale);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, ui.scale);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ui.P(14, 12));
            const bool entered =
                ImGui::InputTextWithHint(id,
                                         hint,
                                         buffer,
                                         N,
                                         ImGuiInputTextFlags_EnterReturnsTrue |
                                             (secret ? ImGuiInputTextFlags_Password : ImGuiInputTextFlags_None));
            ImGui::PopStyleVar(2);
            return entered;
        }

        void Integer(const char* id, float x, float y, float w, int& value, int maximum) {
            ImGui::SetCursorScreenPos(ui.P(x, y));
            ImGui::SetNextItemWidth(w * ui.scale);
            ImGui::InputInt(id, &value, 1, 7);
            value = std::clamp(value, 1, maximum);
        }

        bool MenuRow(const char* label, int icon = -1, bool selectedRow = false) {
            const auto p = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x, h = 36 * ui.scale;
            const bool pressed = ImGui::InvisibleButton(label, {w, h}, ImGuiButtonFlags_EnableNav);
            const auto id = ImGui::GetItemID();
            const bool over = ImGui::IsItemHovered() || ImGui::IsItemFocused();
            hover[id] = Approach(hover[id], over ? 1.f : 0.f, ui.dt);
            const float x = p.x / ui.scale, y = p.y / ui.scale;
            ui.Rect(x,
                    y,
                    w / ui.scale,
                    36,
                    Blend(selectedRow ? ImVec4{.24f, .15f, .10f, 1} : raised, {.23f, .20f, .17f, 1}, hover[id]),
                    7);
            if (icon >= 0)
                ui.Icon(icon, x + 10, y + 9, 18, dim);
            ui.Text(x + (icon >= 0 ? 38 : 12), y + 10, label, 16, selectedRow ? orange : ink);
            if (selectedRow)
                ui.Icon(16, x + w / ui.scale - 28, y + 10, 16, orange);
            if (over)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            return pressed;
        }

        void Chevron(float x, float y, float amount) {
            ui.Arrow(x, y, 12, amount * 3.14159265f);
        }

        template <class Draw>
        void Dropdown(const char* name,
                      bool clicked,
                      bool& wanted,
                      float& amount,
                      float x,
                      float y,
                      float w,
                      float h,
                      Draw contents) {
            if (clicked && !Busy()) {
                wanted = !wanted;
                if (wanted)
                    ImGui::OpenPopup(name);
            }
            bool open = ImGui::IsPopupOpen(name);
            if (!open)
                wanted = false;
            if (open && !wanted) {
                ImGui::ClosePopupToLevel(ImGui::GetCurrentContext()->BeginPopupStack.Size, true);
                open = false;
            }
            amount = Approach(amount, wanted ? 1.f : 0.f, ui.dt, 22);
            if (std::abs(amount - (wanted ? 1.f : 0.f)) < .001f)
                amount = wanted ? 1.f : 0.f;
            if (amount == 0)
                return;
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ui.P(8, 8));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ui.P(0, 3));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {0, 0});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12 * ui.scale);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * amount);
            ImGui::SetNextWindowPos(ui.P(x, y));
            ImGui::SetNextWindowSize(ui.P(w, h * amount));
            constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                               ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
            if (open) {
                if (ImGui::BeginPopup(name, flags)) {
                    ImGui::SetScrollY(0);
                    contents(true);
                    ImGui::EndPopup();
                }
            } else {
                const auto closing = std::string(name) + "##closing";
                if (ImGui::Begin(closing.c_str(),
                                 nullptr,
                                 flags | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoInputs |
                                     ImGuiWindowFlags_NoFocusOnAppearing)) {
                    ImGui::SetScrollY(0);
                    contents(false);
                }
                ImGui::End();
            }
            ImGui::PopStyleVar(5);
        }

        void Profile() {
            const float nameWidth =
                ui.semibold->CalcTextSizeA(15 * ui.scale, FLT_MAX, 0, username.c_str()).x / ui.scale;
            const float w = std::clamp(nameWidth + 80, 142.f, 250.f), x = 992 - w;
            ImGui::SetCursorScreenPos(ui.P(x, 24));
            const bool pressed =
                ImGui::InvisibleButton("profile",
                                       ui.P(w, 42),
                                       static_cast<ImGuiButtonFlags>(ImGuiButtonFlags_EnableNav) |
                                           static_cast<ImGuiButtonFlags>(ImGuiButtonFlags_PressedOnClick));
            const auto id = ImGui::GetItemID();
            const bool over = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup);
            hover[id] = Approach(hover[id], over ? 1.f : 0.f, ui.dt);
            ui.Rect(x, 24, w, 42, Blend(raised, {.16f, .14f, .12f, 1}, hover[id]), 21);
            ui.Stroke(x + .5f, 24.5f, w - 1, 41, lineColor, 21);
            ui.Icon(13, x + 14, 36, 18, dim);
            const auto p = ui.P(x + 43, 37), end = ui.P(x + w - 32, 55);
            ImGui::PushFont(ui.semibold);
            ImGui::RenderTextEllipsis(
                ImGui::GetWindowDrawList(), p, end, end.x, end.x, username.c_str(), nullptr, nullptr);
            ImGui::PopFont();
            if (over)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            Dropdown("Profile menu",
                     pressed || (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)),
                     profileOpen,
                     profileAlpha,
                     x,
                     74,
                     w,
                     116,
                     [&](bool interactive) {
                         ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10 * ui.scale);
                         ImGui::TextDisabled("%s", Owner() ? "Owner account" : "Key issuer");
                         ImGui::Spacing();
                         if (MenuRow("Account", 17) && interactive) {
                             targetTab = 3;
                             pageAlpha = 0;
                             profileOpen = false;
                             ImGui::CloseCurrentPopup();
                         }
                         if (MenuRow("Sign out", 7) && interactive) {
                             Request(Job::Logout, L"POST", L"/tools/logout");
                             profileOpen = false;
                             ImGui::CloseCurrentPopup();
                         }
                     });
            Chevron(x + w - 20, 45, profileAlpha);
        }

        void CloseControl() {
            const float x = ui.logicalWidth - 48;
            ImGui::SetCursorScreenPos(ui.P(x, 24));
            const bool close = ImGui::InvisibleButton("window-close", ui.P(28, 28), ImGuiButtonFlags_EnableNav);
            const auto id = ImGui::GetItemID();
            const bool over = ImGui::IsItemHovered();
            hover[id] = Approach(hover[id], over ? 1.f : 0.f, ui.dt);
            ui.Rect(x, 24, 28, 28, {.20f, .18f, .16f, hover[id]}, 7);
            ui.Icon(15, x + 5, 29, 18, Blend(dim, ink, hover[id]));
            if (close)
                PostMessageW(ui.window, WM_CLOSE, 0, 0);
        }

        void StatusFilter() {
            const char* labels[] = {"All keys", "Unused", "Active", "Expired", "Revoked"};
            ImGui::SetCursorScreenPos(ui.P(361, 367));
            const bool pressed =
                ImGui::InvisibleButton("status-filter",
                                       ui.P(145, 40),
                                       static_cast<ImGuiButtonFlags>(ImGuiButtonFlags_EnableNav) |
                                           static_cast<ImGuiButtonFlags>(ImGuiButtonFlags_PressedOnClick));
            const auto id = ImGui::GetItemID();
            const bool over = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByPopup);
            hover[id] = Approach(hover[id], over ? 1.f : 0.f, ui.dt);
            ui.Rect(361, 367, 145, 40, Blend(raised, {.15f, .135f, .12f, 1}, hover[id]), 9);
            ui.Stroke(361.5f, 367.5f, 144, 39, lineColor, 9);
            ui.Text(375, 379, labels[status], 16);
            if (over)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            Dropdown("Key status",
                     pressed || (over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)),
                     filterOpen,
                     filterAlpha,
                     361,
                     415,
                     145,
                     208,
                     [&](bool interactive) {
                         for (int i = 0; i < 5; ++i)
                             if (MenuRow(labels[i], -1, status == i) && interactive) {
                                 status = i;
                                 page = 1;
                                 refreshNeeded = true;
                                 filterOpen = false;
                                 ImGui::CloseCurrentPopup();
                             }
                     });
            Chevron(486, 387, filterAlpha);
        }

        bool DataTable(const char* id, int columns, ImGuiTableFlags flags, float y = 425, float h = 232) {
            ui.Rect(32, y, 1016, h, surface, 12);
            ui.Stroke(32.5f, y + .5f, 1015, h - 1, lineColor, 12);
            ImGui::SetCursorScreenPos(ui.P(44, y + 8));
            return ImGui::BeginTable(id, columns, flags | ImGuiTableFlags_PadOuterX, ui.P(992, h - 16));
        }

        bool SelectionBox(const char* id, bool& value) {
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ui.P(1, 1));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4 * ui.scale);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, ui.scale);
            const bool changed = ImGui::Checkbox(id, &value);
            ImGui::PopStyleVar(3);
            return changed;
        }

        void Headers(const char* const* labels, int columns, bool selectPage = false) {
            ImGui::TableNextRow(ImGuiTableRowFlags_Headers, 38 * ui.scale);
            for (int i = 0; i < columns; ++i) {
                ImGui::TableSetColumnIndex(i);
                if (i == 0 && selectPage) {
                    bool all = !keys.empty() && selected.size() == keys.size();
                    if (SelectionBox("##all-keys", all)) {
                        selected.clear();
                        if (all)
                            for (const auto& row : keys)
                                selected.insert(Get(row, "id"));
                    }
                    continue;
                }
                const auto p = ImGui::GetCursorScreenPos();
                const float w = ImGui::GetContentRegionAvail().x;
                const auto id = ImGui::GetID(labels[i]);
                ImGui::Dummy({w, 18 * ui.scale});
                const bool over = ImGui::IsItemHovered();
                hover[id] = Approach(hover[id], over ? 1.f : 0.f, ui.dt, 22);
                ui.Rect(p.x / ui.scale - 5,
                        p.y / ui.scale - 2,
                        w / ui.scale + 10,
                        22,
                        {1, .45f, .18f, .085f * hover[id]},
                        6);
                ui.Text(p.x / ui.scale, p.y / ui.scale + 2, labels[i], 14, Blend(dim, ink, hover[id]), true);
            }
        }

        void PageLabel(int current, std::uint64_t records) {
            const auto label = "Page " + std::to_string(current) + " / " +
                               std::to_string(std::max<std::uint64_t>(1, (records + 24) / 25));
            const float w = ui.captionFont->CalcTextSizeA(13 * ui.scale, FLT_MAX, 0, label.c_str()).x / ui.scale;
            ui.Text(938 - w, 675, label, 13, dim);
        }

        void Tooltip() {
            if (!requestedHint.empty()) {
                if (requestedHint != visibleHint) {
                    visibleHint = requestedHint;
                    hintDelay = 0;
                    hintAlpha = 0;
                } else
                    hintDelay += ui.dt;
            } else
                hintDelay = 0;
            hintAlpha = Approach(hintAlpha, !requestedHint.empty() && hintDelay > .12f ? 1.f : 0.f, ui.dt, 28);
            if (hintAlpha < .01f)
                return;
            const auto textSize = ImGui::CalcTextSize(visibleHint.c_str(), nullptr, false, 400 * ui.scale);
            const float x =
                std::clamp(hintPosition.x,
                           8 * ui.scale,
                           std::max(8.f * ui.scale, static_cast<float>(ui.width) - textSize.x - 32 * ui.scale));
            const float y =
                std::clamp(hintPosition.y,
                           8 * ui.scale,
                           std::max(8.f * ui.scale, static_cast<float>(ui.height) - textSize.y - 28 * ui.scale));
            ImGui::SetNextWindowPos({x, y});
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, hintAlpha);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ui.P(12, 10));
            if (ImGui::BeginTooltip()) {
                ImGui::PushTextWrapPos(400 * ui.scale);
                ImGui::TextUnformatted(visibleHint.c_str());
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
            ImGui::PopStyleVar(2);
        }

        void KeyText(float x, float y, float w, float h) {
            ImGui::PushID(batchId.c_str());
            ImGui::SetCursorScreenPos(ui.P(x, y));
            const auto id = ImGui::GetID("##key-text");
            ImGui::PushFont(ui.keyFont);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ui.P(18, 16));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 12 * ui.scale);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, ui.scale);
            ImGui::PushStyleColor(ImGuiCol_FrameBg, {.09f, .085f, .08f, 1});
            ImGui::InputTextMultiline("##key-text",
                                      batchText.data(),
                                      batchText.size() + 1,
                                      ui.P(w, h),
                                      ImGuiInputTextFlags_ReadOnly | ImGuiInputTextFlags_NoHorizontalScroll);
            const auto* state = ImGui::GetInputTextState(id);
            if (state && state->HasSelection() && ImGui::IsItemActive()) {
                ImGuiWindow* child{};
                for (auto* candidate : ImGui::GetCurrentWindow()->DC.ChildWindows)
                    if (candidate->ChildId == id) {
                        child = candidate;
                        break;
                    }
                if (child) {
                    const size_t start = static_cast<size_t>(
                                     std::min(state->GetSelectionStart(), state->GetSelectionEnd())),
                                 finish = static_cast<size_t>(
                                     std::max(state->GetSelectionStart(), state->GetSelectionEnd()));
                    const float fontSize = ImGui::GetFontSize();
                    auto* font = ImGui::GetFont();
                    const auto origin = child->DC.CursorStartPos;
                    auto* draw = child->DrawList;
                    draw->PushClipRect(child->InnerClipRect.Min, child->InnerClipRect.Max, true);
                    size_t at = 0;
                    int row = 0;
                    while (at < batchText.size()) {
                        const auto newline = batchText.find('\n', at),
                                   end = newline == std::string::npos ? batchText.size() : newline;
                        const auto a = std::max(start, at), b = std::min(finish, end);
                        if (a < b) {
                            const char* begin = batchText.data();
                            const float offset = font->CalcTextSizeA(fontSize, FLT_MAX, 0, begin + at, begin + a).x,
                                        span = font->CalcTextSizeA(fontSize, FLT_MAX, 0, begin + a, begin + b).x;
                            const ImVec2 p{origin.x + 18 * ui.scale + offset - state->Scroll.x,
                                           origin.y + 16 * ui.scale + static_cast<float>(row) * fontSize};
                            draw->AddRectFilled(p, {p.x + span, p.y + fontSize}, ui.C({.25f, .15f, .095f, 1}));
                            draw->AddText(font, fontSize, p, ui.C(orange), begin + a, begin + b);
                        }
                        if (newline == std::string::npos)
                            break;
                        at = end + 1;
                        ++row;
                    }
                    draw->PopClipRect();
                }
            }
            ImGui::PopStyleColor();
            ImGui::PopStyleVar(3);
            ImGui::PopFont();
            ImGui::PopID();
        }

        void Login() {
            ui.Brand(36, 28);
            ui.Text(36, 101, "Welcome back.", 30, ink, true);
            ui.Text(36, 155, "Login", 14, dim);
            const bool enterLogin = Input("##login", 36, 178, 348, login, "Your login");
            ui.Text(36, 231, "Password", 14, dim);
            const bool enterPassword = Input("##password", 36, 254, 348, passwordText, "Enter your password", true);
            ImGui::SetCursorScreenPos(ui.P(36, 314));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ui.P(1, 1));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4 * ui.scale);
            ImGui::Checkbox("Remember this device", &remember);
            ImGui::PopStyleVar(2);
            const bool submit = Button("sign-in",
                                       Busy() ? "Signing in..." : "Sign in",
                                       36,
                                       354,
                                       348,
                                       44,
                                       18,
                                       true,
                                       !Busy() && login[0] && strlen(passwordText) >= 6);
            if ((submit || enterLogin || enterPassword) && !Busy() && login[0] && strlen(passwordText) >= 6) {
                const std::string name = login, pass = passwordText;
                const bool keep = remember;
                Start(Job::Login, [name, pass, keep]() {
                    return Result{Call(L"POST",
                                       L"/tools/login",
                                       {},
                                       {{"username", name}, {"password", pass}, {"remember", keep ? "1" : "0"}}),
                                  {}};
                });
                SecureZeroMemory(passwordText, sizeof(passwordText));
            }
            if (!error.empty())
                ui.Wrapped(36, 410, 348, error, 13, danger);
        }

        void Tab(int index, const char* title, int icon) {
            const float x = 36 + static_cast<float>(index == 3 && !Owner() ? 2 : index) * 140;
            ImGui::SetCursorScreenPos(ui.P(x, 304));
            ImGui::PushID(index);
            if (ImGui::InvisibleButton("tab", ui.P(140, 42)) && !Busy() && targetTab != index) {
                targetTab = index;
                pageAlpha = 0;
                refreshNeeded = true;
                modal = Modal::None;
                error.clear();
            }
            const auto id = ImGui::GetItemID();
            hover[id] = Approach(hover[id], ImGui::IsItemHovered() ? 1.f : 0.f, ui.dt, 22);
            if (targetTab != index)
                ui.Rect(x, 304, 140, 42, {1, 1, 1, .035f * hover[id]}, 21);
            const auto color = targetTab == index ? ink : Blend(dim, ink, hover[id]);
            ui.Icon(icon, x + 17, 315, 19, color);
            ui.Text(x + 47, 317, title, 15, color, targetTab == index);
            if (ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            ImGui::PopID();
        }

        void Workspace() {
            ui.Brand();
            Profile();
            ui.Text(32, 108, "License workspace", 32, ink, true);
            ui.Text(32, 153, "Manage keys, accounts, and system data.", 16, dim);
            if (targetTab == 0 && Button("new-keys", "Generate keys", 854, 115, 194, 44, 3, true, !Busy())) {
                batchId.clear();
                batchFingerprint.clear();
                SetModal(Modal::Generate);
            }
            if (targetTab == 2 && Owner() && Button("new-user", "Add member", 870, 115, 178, 44, 3, true, !Busy())) {
                SecureZeroMemory(newLogin, sizeof(newLogin));
                SecureZeroMemory(newPassword, sizeof(newPassword));
                SetModal(Modal::NewUser);
            }
            const char* labels[] = {"TOTAL KEYS", "ACTIVE", "UNUSED", "REVOKED"};
            const char* fields[] = {"total", "active", "fresh", "revoked"};
            for (int i = 0; i < 4; ++i) {
                const float x = 32 + static_cast<float>(i) * 260;
                ui.Rect(x, 196, 236, 82, raised, 12);
                ui.Stroke(x, 196, 236, 82, lineColor, 12);
                ui.Text(x + 18, 210, labels[i], 12, dim);
                ui.Text(x + 18,
                        235,
                        Get(stats, fields[i]).empty() ? "—" : Get(stats, fields[i]),
                        27,
                        i == 1   ? success
                        : i == 3 ? danger
                                 : ink,
                        true);
            }
            const float tabsWidth = Owner() ? 568.f : 428.f;
            ui.Rect(32, 300, tabsWidth, 50, raised, 25);
            ui.Stroke(32, 300, tabsWidth, 50, lineColor, 25);
            tabPosition =
                Approach(tabPosition, static_cast<float>(targetTab == 3 && !Owner() ? 2 : targetTab) * 140, ui.dt);
            ui.Rect(36 + tabPosition, 304, 140, 42, {.28f, .15f, .105f, 1}, 21);
            Tab(0, "Keys", 0);
            Tab(1, "Activity", 1);
            if (Owner())
                Tab(2, "Team", 2);
            Tab(3, "Account", 17);
            pageAlpha = Approach(pageAlpha, 1, ui.dt, 22);
            tab = targetTab;
            if (Busy())
                ui.Text(875, 319, "Syncing with server...", 13, orange);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, pageAlpha);
            if (tab == 0)
                Keys();
            else if (tab == 1)
                History();
            else if (tab == 2)
                Team();
            else
                Account();
            ImGui::PopStyleVar();
            ui.Text(32, 706, error.empty() ? notice : error, 13, error.empty() ? dim : danger);
        }

        void Status(const std::string& text) {
            const auto color = text == "active"    ? success
                               : text == "revoked" ? danger
                               : text == "expired" ? ImVec4{.92f, .70f, .34f, 1}
                                                   : dim;
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4 * ui.scale);
            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::TextUnformatted(text.c_str());
            ImGui::PopStyleColor();
        }

        void Cell(const std::string& text) {
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 4 * ui.scale);
            const auto p = ImGui::GetCursorScreenPos();
            const float width = std::max(1.f, ImGui::GetContentRegionAvail().x), height = ImGui::GetTextLineHeight();
            const ImVec2 end{p.x + width, p.y + height};
            ImGui::RenderTextEllipsis(
                ImGui::GetWindowDrawList(), p, end, end.x, end.x, text.empty() ? "—" : text.c_str(), nullptr, nullptr);
            ImGui::Dummy({width, height});
            if (ImGui::IsItemHovered() && ImGui::CalcTextSize(text.c_str()).x > width) {
                requestedHint = text;
                const auto mouse = ImGui::GetIO().MousePos;
                hintPosition = {mouse.x + 12 * ui.scale, mouse.y + 18 * ui.scale};
            }
        }

        void Copy(bool csv = false, bool allPage = false) {
            std::string ids;
            for (const auto& row : keys)
                if (allPage || selected.contains(Get(row, "id"))) {
                    if (Number(row, "archived") == 0)
                        continue;
                    if (!ids.empty())
                        ids += ',';
                    ids += Get(row, "id");
                }
            if (ids.empty()) {
                error = Error("key_not_archived");
                return;
            }
            Request(csv ? Job::Export : Job::Copy, L"POST", L"/tools/keys/copy", {{"ids", ids}});
        }

        void Keys() {
            const bool enter = Input("##search", 32, 367, 315, search, "Search key, ID or login");
            StatusFilter();
            if (Button("search", "", 519, 367, 42, 40, 4, false, !Busy()) || enter) {
                page = 1;
                refreshNeeded = true;
            }
            if (Button("refresh", "", 571, 367, 42, 40, 8, false, !Busy()))
                refreshNeeded = true;
            if (Button("copy-selection",
                       selected.empty() ? "Copy page" : "Copy " + std::to_string(selected.size()),
                       638,
                       367,
                       182,
                       40,
                       5,
                       false,
                       !Busy() && !keys.empty()))
                Copy(false, selected.empty());
            if (Button("export", "Export CSV", 834, 367, 214, 40, 6, false, !Busy() && !keys.empty()))
                Copy(true, selected.empty());
            const bool hasSelection = !selected.empty();
            if (hasSelection)
                lastSelectionCount = selected.size();
            selectionAmount = Approach(selectionAmount, hasSelection ? 1.f : 0.f, ui.dt, 20);
            if (std::abs(selectionAmount - (hasSelection ? 1.f : 0.f)) < .001f)
                selectionAmount = hasSelection ? 1.f : 0.f;
            if (selectionAmount > .001f) {
                const float barY = 419 - 18 * (1 - selectionAmount);
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * selectionAmount);
                ImGui::GetWindowDrawList()->PushClipRect(ui.P(32, 416), ui.P(1048, 425 + 52 * selectionAmount), true);
                ui.Rect(32, barY, 1016, 48, raised, 12);
                ui.Text(48, barY + 16, std::to_string(lastSelectionCount) + " selected", 15, ink, true);
                bool canChange = true;
                for (const auto& row : keys)
                    if (selected.contains(Get(row, "id")) && Get(row, "status") == "revoked")
                        canChange = false;
                if (Button("clear-selection", "Clear", 215, barY + 6, 86, 36, -1, false, hasSelection && !Busy()))
                    selected.clear();
                if (Button("selected-time",
                           "Add time",
                           668,
                           barY + 6,
                           172,
                           36,
                           11,
                           false,
                           hasSelection && !Busy() && canChange)) {
                    actionIds.assign(selected.begin(), selected.end());
                    extraDays = 7;
                    SetModal(Modal::Extend);
                }
                if (Button("selected-revoke",
                           "Revoke",
                           856,
                           barY + 6,
                           176,
                           36,
                           12,
                           true,
                           hasSelection && !Busy() && canChange,
                           danger)) {
                    actionIds.assign(selected.begin(), selected.end());
                    SetModal(Modal::Revoke);
                }
                ImGui::GetWindowDrawList()->PopClipRect();
                ImGui::PopStyleVar();
            }
            ImGui::SetCursorScreenPos(ui.P(32, 425));
            const auto flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY |
                               ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings;
            if (DataTable("keys", 8, flags, 425 + 52 * selectionAmount, 232 - 52 * selectionAmount)) {
                const char* columns[] = {"", "ID", "Key", "Status", "Created by", "Activated", "Expires", ""};
                const float widths[] = {20, 80, 170, 72, 1, 104, 104, 86};
                for (int i = 0; i < 8; ++i)
                    ImGui::TableSetupColumn(columns[i],
                                            i == 4 ? ImGuiTableColumnFlags_WidthStretch
                                                   : ImGuiTableColumnFlags_WidthFixed,
                                            i == 4 ? 1.f : widths[i] * ui.scale);
                ImGui::TableSetupScrollFreeze(0, 1);
                Headers(columns, 8, true);
                for (const auto& row : keys) {
                    const auto id = Get(row, "id");
                    ImGui::PushID(id.c_str());
                    ImGui::TableNextRow(ImGuiTableRowFlags_None, 44 * ui.scale);
                    ImGui::TableSetColumnIndex(0);
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 3 * ui.scale);
                    bool checked = selected.contains(id);
                    if (SelectionBox("##selected", checked)) {
                        if (checked)
                            selected.insert(id);
                        else
                            selected.erase(id);
                    }
                    ImGui::TableSetColumnIndex(1);
                    Cell(id.substr(0, 8));
                    ImGui::TableSetColumnIndex(2);
                    Cell(Get(row, "key_hint"));
                    ImGui::TableSetColumnIndex(3);
                    Status(Get(row, "status"));
                    ImGui::TableSetColumnIndex(4);
                    Cell(Get(row, "created_by"));
                    ImGui::TableSetColumnIndex(5);
                    Cell(Date(Number(row, "activated_at")));
                    ImGui::TableSetColumnIndex(6);
                    Cell(Date(Number(row, "expires_at")));
                    ImGui::TableSetColumnIndex(7);
                    const auto p = ImGui::GetCursorScreenPos();
                    if (Button("manage-key", "Manage", p.x / ui.scale, p.y / ui.scale, 82, 24, -1, false, !Busy()))
                        Request(Job::Details, L"GET", L"/tools/keys/" + Wide(id) + L"/info");
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            if (keys.empty() && !Busy())
                ui.Text(400, 527, "No keys match this view.", 16, dim);
            ui.Text(32, 674, std::to_string(total) + " keys", 13, dim);
            PageLabel(page, total);
            if (Button("previous", "", 958, 667, 40, 32, 9, false, !Busy() && page > 1)) {
                --page;
                refreshNeeded = true;
            }
            if (Button("next",
                       "",
                       1008,
                       667,
                       40,
                       32,
                       10,
                       false,
                       !Busy() && static_cast<std::uint64_t>(page) * 25 < total)) {
                ++page;
                refreshNeeded = true;
            }
        }

        void History() {
            const bool enter =
                Input("##history-search", 32, 367, 460, historySearch, "Search login, action, reason or license ID");
            if (Button("history-search", "Search", 508, 367, 120, 40, 4, false, !Busy()) || enter) {
                historyPage = 1;
                refreshNeeded = true;
            }
            if (!historyLicense.empty() &&
                Button("clear-key", "Clear key filter", 644, 367, 184, 40, 15, false, !Busy())) {
                historyLicense.clear();
                historyPage = 1;
                refreshNeeded = true;
            }
            if (Button("history-refresh", "", 1006, 367, 42, 40, 8, false, !Busy()))
                refreshNeeded = true;
            ImGui::SetCursorScreenPos(ui.P(32, 425));
            if (DataTable("activity",
                          6,
                          ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY |
                              ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings)) {
                const char* titles[] = {"Date", "Login", "Action", "Qty", "Key ID", "Reason / details"};
                const float widths[] = {145, 104, 132, 32, 80, 365};
                for (int i = 0; i < 6; ++i)
                    ImGui::TableSetupColumn(titles[i],
                                            i == 5 ? ImGuiTableColumnFlags_WidthStretch
                                                   : ImGuiTableColumnFlags_WidthFixed,
                                            i == 5 ? 1.f : widths[i] * ui.scale);
                ImGui::TableSetupScrollFreeze(0, 1);
                Headers(titles, 6);
                for (const auto& row : history) {
                    ImGui::TableNextRow(ImGuiTableRowFlags_None, 44 * ui.scale);
                    const std::string values[] = {Date(Number(row, "created_at"), true),
                                                  Get(row, "actor_name"),
                                                  Get(row, "event"),
                                                  Get(row, "count"),
                                                  Get(row, "license_id").substr(0, 8),
                                                  Get(row, "detail")};
                    for (int i = 0; i < 6; ++i) {
                        ImGui::TableSetColumnIndex(i);
                        Cell(values[i]);
                    }
                }
                ImGui::EndTable();
            }
            if (history.empty() && !Busy())
                ui.Text(420, 527, "No activity yet.", 16, dim);
            ui.Text(32, 674, std::to_string(historyTotal) + " events", 13, dim);
            PageLabel(historyPage, historyTotal);
            if (Button("history-prev", "", 958, 667, 40, 32, 9, false, !Busy() && historyPage > 1)) {
                --historyPage;
                refreshNeeded = true;
            }
            if (Button("history-next",
                       "",
                       1008,
                       667,
                       40,
                       32,
                       10,
                       false,
                       !Busy() && static_cast<std::uint64_t>(historyPage) * 25 < historyTotal)) {
                ++historyPage;
                refreshNeeded = true;
            }
        }

        void Team() {
            ui.Text(32, 377, "Team accounts", 16, dim);
            ImGui::SetCursorScreenPos(ui.P(32, 425));
            if (DataTable("team",
                          7,
                          ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY |
                              ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings)) {
                const char* titles[] = {
                    "Login / Manage", "Role", "Status", "Issued", "Copied", "Revoked", "Last sign-in"};
                const float widths[] = {1, 80, 80, 60, 60, 72, 160};
                for (int i = 0; i < 7; ++i)
                    ImGui::TableSetupColumn(titles[i],
                                            i == 0 ? ImGuiTableColumnFlags_WidthStretch
                                                   : ImGuiTableColumnFlags_WidthFixed,
                                            i == 0 ? 1.f : widths[i] * ui.scale);
                ImGui::TableSetupScrollFreeze(0, 1);
                Headers(titles, 7);
                for (const auto& row : users) {
                    ImGui::PushID(Get(row, "id").c_str());
                    ImGui::TableNextRow(ImGuiTableRowFlags_None, 44 * ui.scale);
                    ImGui::TableSetColumnIndex(0);
                    const auto p = ImGui::GetCursorScreenPos();
                    const float width = ImGui::GetContentRegionAvail().x;
                    if (ImGui::InvisibleButton("member", {width, 24 * ui.scale}) && !Busy()) {
                        selectedUser = row;
                        SecureZeroMemory(newPassword, sizeof(newPassword));
                        SetModal(Modal::User);
                    }
                    const auto item = ImGui::GetItemID();
                    hover[item] = Approach(hover[item], ImGui::IsItemHovered() ? 1.f : 0.f, ui.dt, 22);
                    ui.Rect(p.x / ui.scale - 5,
                            p.y / ui.scale,
                            width / ui.scale + 10,
                            24,
                            {1, .45f, .18f, .085f * hover[item]},
                            6);
                    ImGui::SetCursorScreenPos(p);
                    Cell(Get(row, "username"));
                    const std::string values[] = {Get(row, "role"),
                                                  Number(row, "disabled") ? "disabled" : "active",
                                                  Get(row, "issued"),
                                                  Get(row, "copied"),
                                                  Get(row, "revoked"),
                                                  Date(Number(row, "last_login"), true)};
                    for (int i = 0; i < 6; ++i) {
                        ImGui::TableSetColumnIndex(i + 1);
                        if (i == 1)
                            Status(values[i]);
                        else
                            Cell(values[i]);
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ui.Text(32, 674, std::to_string(users.size()) + (users.size() == 1 ? " member" : " members"), 13, dim);
        }

        void Account() {
            ui.Text(32, 378, "Account security", 24, ink, true);
            ui.Text(32, 415, "Signed in as " + username + " · " + role, 16, dim);
            ui.Text(32, 461, "Current password", 14, dim);
            Input("##old-password", 32, 484, 360, oldPassword, "Current password", true);
            ui.Text(420, 461, "New password", 14, dim);
            Input("##new-password", 420, 484, 360, newPassword, "At least 15 characters", true);
            if (Button("change-password",
                       "Change password",
                       32,
                       550,
                       220,
                       44,
                       14,
                       true,
                       !Busy() && strlen(oldPassword) >= 6 && strlen(newPassword) >= 15)) {
                Request(Job::Password,
                        L"POST",
                        L"/tools/password",
                        {{"old_password", oldPassword}, {"password", newPassword}});
                SecureZeroMemory(oldPassword, sizeof(oldPassword));
                SecureZeroMemory(newPassword, sizeof(newPassword));
            }
            ui.Text(32, 617, "Changing your password signs out all of your devices.", 14, dim);
            if (remember && Button("forget-session", "Forget saved sign-in", 32, 650, 230, 36, 7, false, !Busy())) {
                ForgetSession();
                remember = false;
                notice = "Saved sign-in removed from this PC.";
            }
        }

        void Pair(float x, float y, const std::string& title, const std::string& value) {
            ui.Text(x, y, title, 13, dim);
            const auto p = ui.P(x, y + 21), end = ui.P(x + 200, y + 39);
            ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(),
                                      p,
                                      end,
                                      end.x,
                                      end.x,
                                      value.empty() ? "—" : value.c_str(),
                                      nullptr,
                                      nullptr);
        }

        void Dialog() {
            if (modal == Modal::None) {
                if (ImGui::IsPopupOpen("Tools dialog") &&
                    ImGui::BeginPopupModal("Tools dialog", nullptr, ImGuiWindowFlags_NoDecoration)) {
                    ImGui::CloseCurrentPopup();
                    ImGui::EndPopup();
                }
                return;
            }
            if (popupNeeded) {
                ImGui::OpenPopup("Tools dialog");
                popupNeeded = false;
                dialogAlpha = 0;
            }
            dialogAlpha = Approach(dialogAlpha, 1, ui.dt, 26);
            const std::string issueText =
                Number(selectedKey, "archived")
                    ? "Issue reason: " + Get(selectedKey, "issue_reason")
                    : "Legacy key: the original text is not in the archive. Its status and history remain available.";
            const std::string revokeText = Get(selectedKey, "revocation_reason").empty()
                                               ? std::string{}
                                               : "Revoked: " + Get(selectedKey, "revocation_reason");
            const auto textHeight = [&](const std::string& text) {
                return ui.regular->CalcTextSizeA(14 * ui.scale, FLT_MAX, 436 * ui.scale, text.c_str()).y / ui.scale;
            };
            const float issueHeight = textHeight(issueText),
                        reasonHeight = issueHeight + (revokeText.empty() ? 0.f : 12 + textHeight(revokeText));
            const float keyBoxHeight = std::clamp(static_cast<float>(batchKeys.size()) * 18 + 34, 112.f, 252.f);
            float h = 530;
            switch (modal) {
                case Modal::Batch:
                    h = keyBoxHeight + 266;
                    break;
                case Modal::Revoke:
                case Modal::Reset:
                    h = 372;
                    break;
                case Modal::Extend:
                    h = 430;
                    break;
                case Modal::NewUser:
                    h = 456;
                    break;
                case Modal::User:
                    h = 530;
                    break;
                case Modal::DeleteUser:
                    h = 380;
                    break;
                case Modal::Details:
                    h = 518 + reasonHeight;
                    break;
                default:
                    break;
            }
            const float w = 500, x = (ui.logicalWidth - w) * .5f, y = (ui.logicalHeight - h) * .5f;
            ui.Rect(0, 0, ui.logicalWidth, ui.logicalHeight, {0, 0, 0, .72f * dialogAlpha}, 22);
            ImGui::SetNextWindowPos(ui.P(x, y));
            ImGui::SetNextWindowSize(ui.P(w, h));
            ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, {0, 0, 0, 0});
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, dialogAlpha);
            if (ImGui::BeginPopupModal("Tools dialog",
                                       nullptr,
                                       ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                           ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings)) {
                ImGui::GetWindowDrawList()->PushClipRect(ui.P(x, y), ui.P(x + w, y + h), false);
                ui.Rect(x, y, w, h, surface, 20);
                ui.Stroke(x + 1, y + 1, w - 2, h - 2, lineColor, 19);
                if (Button("close-dialog", "", x + w - 50, y + 17, 32, 32, 15, false, !Busy())) {
                    modal = Modal::None;
                    ImGui::CloseCurrentPopup();
                }
                const float left = x + 32, top = y + 32, inner = w - 64;
                const bool enabled = !Busy();
                if (modal == Modal::Generate) {
                    ui.Text(left, top, "Generate keys", 28, ink, true);
                    ui.Text(left, top + 45, "The term starts at the first activation.", 15, dim);
                    ui.Text(left, top + 88, "Duration", 14, dim);
                    const int terms[] = {1, 7, 30, 90};
                    for (int i = 0; i < 4; ++i)
                        if (Button(("term" + std::to_string(i)).c_str(),
                                   std::to_string(terms[i]) + (terms[i] == 1 ? " day" : " days"),
                                   left + static_cast<float>(i) * 109,
                                   top + 112,
                                   100,
                                   36,
                                   -1,
                                   days == terms[i],
                                   enabled))
                            days = terms[i];
                    ui.Text(left, top + 170, "Days", 14, dim);
                    Integer("##days", left, top + 195, 200, days, 36500);
                    ui.Text(left + 236, top + 170, "Number of keys", 14, dim);
                    Integer("##count", left + 236, top + 195, 200, count, 100);
                    ui.Text(left, top + 256, "Reason for issuing", 14, dim);
                    Input(
                        "##issue-reason", left, top + 280, inner, reason, "For example: order number or distribution");
                    ui.Wrapped(left,
                               top + 342,
                               inner,
                               "Every key is recorded under your login: " + username +
                                   ". You can copy or export the complete batch.",
                               15,
                               dim);
                    if (Button("generate-confirm",
                               Busy() ? "Generating..."
                                      : "Generate " + std::to_string(count) + (count == 1 ? " key" : " keys"),
                               left,
                               y + h - 84,
                               inner,
                               46,
                               0,
                               true,
                               enabled && reason[0])) {
                        const auto fingerprint = std::to_string(days) + "|" + std::to_string(count) + "|" + reason;
                        if (batchId.empty() || batchFingerprint != fingerprint) {
                            batchId = Uuid();
                            batchFingerprint = fingerprint;
                        }
                        Request(Job::Generate,
                                L"POST",
                                L"/tools/keys/create",
                                {{"days", std::to_string(days)},
                                 {"count", std::to_string(count)},
                                 {"reason", reason},
                                 {"batch", batchId}});
                    }
                } else if (modal == Modal::Batch) {
                    ui.Text(left, top, "Your keys are ready", 28, ink, true);
                    ui.Text(left,
                            top + 45,
                            std::to_string(batchKeys.size()) + " keys · Saved in your server archive",
                            15,
                            dim);
                    KeyText(left, top + 90, inner, keyBoxHeight);
                    if (Button("batch-copy", "Copy all keys", left, y + h - 120, 210, 44, 5, true, enabled))
                        Request(Job::Copy, L"POST", L"/tools/keys/copy", {{"batch", batchId}});
                    if (Button("batch-export", "Export CSV", left + 226, y + h - 120, 210, 44, 6, false, enabled))
                        Request(Job::Export, L"POST", L"/tools/keys/copy", {{"batch", batchId}});
                    ui.Text(left, y + h - 56, "Select with your mouse. Ctrl+C to copy.", 14, dim);
                } else if (modal == Modal::Details) {
                    ui.Text(left, top, "Key details", 28, ink, true);
                    ui.Text(left, top + 48, Get(selectedKey, "key_hint"), 20, ink, true);
                    ui.Text(left, top + 79, Get(selectedKey, "id"), 12, dim);
                    Pair(left, top + 123, "STATUS", Get(selectedKey, "status"));
                    Pair(left + 236, top + 123, "CREATED BY", Get(selectedKey, "created_by"));
                    Pair(left, top + 185, "ACTIVATED", Date(Number(selectedKey, "activated_at"), true));
                    Pair(left + 236, top + 185, "EXPIRES", Date(Number(selectedKey, "expires_at"), true));
                    Pair(left, top + 247, "TERM", Get(selectedKey, "duration_days") + " days");
                    Pair(left + 236, top + 247, "DEVICE", Get(selectedKey, "device"));
                    ui.Wrapped(left, top + 310, inner, issueText, 14, dim);
                    if (!revokeText.empty())
                        ui.Wrapped(left, top + 322 + issueHeight, inner, revokeText, 14, danger);
                    if (Button("detail-copy",
                               "Copy key",
                               left,
                               y + h - 152,
                               210,
                               40,
                               5,
                               true,
                               enabled && Number(selectedKey, "archived") != 0))
                        Request(Job::Copy, L"POST", L"/tools/keys/copy", {{"ids", Get(selectedKey, "id")}});
                    if (Button("key-history", "Activity", left + 226, y + h - 152, 210, 40, 1, false, enabled)) {
                        historyLicense = Get(selectedKey, "id");
                        historyPage = 1;
                        targetTab = 1;
                        refreshNeeded = true;
                        modal = Modal::None;
                        ImGui::CloseCurrentPopup();
                    }
                    if (Button("extend",
                               "Add time",
                               left,
                               y + h - 96,
                               138,
                               40,
                               11,
                               false,
                               enabled && Get(selectedKey, "status") != "revoked")) {
                        extraDays = 7;
                        modal = Modal::Extend;
                    }
                    if (Button("revoke",
                               "Revoke",
                               left + 149,
                               y + h - 96,
                               138,
                               40,
                               12,
                               false,
                               enabled && Get(selectedKey, "status") != "revoked"))
                        modal = Modal::Revoke;
                    if (Button("reset",
                               "Reset HWID",
                               left + 298,
                               y + h - 96,
                               138,
                               40,
                               -1,
                               false,
                               enabled && Get(selectedKey, "status") != "revoked"))
                        modal = Modal::Reset;
                } else if (modal == Modal::Extend || modal == Modal::Revoke || modal == Modal::Reset) {
                    const bool extend = modal == Modal::Extend, revoke = modal == Modal::Revoke;
                    ui.Text(left,
                            top,
                            extend   ? "Add subscription time"
                            : revoke ? "Revoke keys"
                                     : "Reset device binding",
                            27,
                            ink,
                            true);
                    ui.Text(left,
                            top + 51,
                            actionIds.empty() ? Get(selectedKey, "key_hint")
                                              : std::to_string(actionIds.size()) +
                                                    (actionIds.size() == 1 ? " selected key" : " selected keys"),
                            18,
                            dim);
                    ui.Wrapped(
                        left,
                        top + 104,
                        inner,
                        extend ? "Unused keys gain a longer term. For an expired key, added time starts now."
                        : revoke
                            ? "This key will stop working and its active sessions will end."
                            : "The holder can activate this key on another device. The subscription expiry stays the same.",
                        16,
                        dim);
                    if (extend) {
                        ui.Text(left, top + 156, "Custom duration (days)", 14, dim);
                        Integer("##extra-days", left, top + 180, 200, extraDays, 36500);
                    }
                    ui.Text(left, top + (extend ? 224.f : 168.f), "Reason", 14, dim);
                    Input("##action-reason",
                          left,
                          top + (extend ? 248.f : 192.f),
                          inner,
                          reason,
                          "Required — visible in the activity history");
                    if (Button("confirm-action",
                               extend   ? "Add " + std::to_string(extraDays) + (extraDays == 1 ? " day" : " days")
                               : revoke ? "Revoke keys"
                                        : "Reset HWID",
                               left,
                               y + h - 84,
                               inner,
                               46,
                               extend   ? 11
                               : revoke ? 12
                                        : 8,
                               true,
                               enabled && reason[0],
                               revoke ? danger : orange)) {
                        const std::wstring action = extend ? L"extend" : revoke ? L"revoke" : L"reset";
                        Row fields{{"reason", reason}};
                        if (extend)
                            fields["days"] = std::to_string(extraDays);
                        if (actionIds.empty())
                            Request(Job::Mutation,
                                    L"POST",
                                    L"/tools/keys/" + Wide(Get(selectedKey, "id")) + L"/" + action,
                                    std::move(fields));
                        else {
                            std::string ids;
                            for (const auto& id : actionIds) {
                                if (!ids.empty())
                                    ids += ',';
                                ids += id;
                            }
                            fields["ids"] = ids;
                            fields["action"] = extend ? "extend" : "revoke";
                            Request(Job::Mutation, L"POST", L"/tools/keys/bulk", std::move(fields));
                        }
                    }
                } else if (modal == Modal::NewUser) {
                    ui.Text(left, top, "Add team member", 28, ink, true);
                    ui.Wrapped(
                        left,
                        top + 54,
                        inner,
                        "Create a private login for a trusted key issuer. Their actions are recorded under this name.",
                        16,
                        dim);
                    ui.Text(left, top + 112, "Login", 14, dim);
                    Input("##member-login", left, top + 136, inner, newLogin, "Letters, digits, dots or underscores");
                    ui.Text(left, top + 194, "Password", 14, dim);
                    Input("##member-password", left, top + 218, inner, newPassword, "At least 15 characters", true);
                    ui.Wrapped(left,
                               top + 282,
                               inner,
                               "Members manage their own keys. Account management is available only to psycho.",
                               15,
                               dim);
                    if (Button("create-user",
                               "Create account",
                               left,
                               y + h - 84,
                               inner,
                               46,
                               2,
                               true,
                               enabled && Owner() && strlen(newLogin) >= 3 && strlen(newPassword) >= 15))
                        Request(Job::Mutation,
                                L"POST",
                                L"/tools/users",
                                {{"username", newLogin}, {"password", newPassword}, {"role", "manager"}});
                } else if (modal == Modal::User) {
                    ImGui::PushFont(ui.heading);
                    const auto nameStart = ui.P(left, top), nameEnd = ui.P(left + inner - 28, top + 32);
                    ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(),
                                              nameStart,
                                              nameEnd,
                                              nameEnd.x,
                                              nameEnd.x,
                                              Get(selectedUser, "username").c_str(),
                                              nullptr,
                                              nullptr);
                    ImGui::PopFont();
                    ui.Text(left,
                            top + 48,
                            Get(selectedUser, "role") + " · " +
                                (Number(selectedUser, "disabled") ? "Disabled" : "Active"),
                            16,
                            dim);
                    Pair(left, top + 100, "KEYS ISSUED", Get(selectedUser, "issued"));
                    Pair(left + 236, top + 100, "KEYS COPIED", Get(selectedUser, "copied"));
                    Pair(left, top + 162, "KEYS REVOKED", Get(selectedUser, "revoked"));
                    Pair(left + 236, top + 162, "LAST SIGN-IN", Date(Number(selectedUser, "last_login"), true));
                    const bool other = Get(selectedUser, "username") != username;
                    ui.Text(left, top + 244, "Set a new password", 14, dim);
                    Input(
                        "##reset-member-password", left, top + 268, inner, newPassword, "At least 15 characters", true);
                    if (Button("member-password",
                               "Reset password",
                               left,
                               top + 332,
                               inner,
                               42,
                               14,
                               false,
                               enabled && other && strlen(newPassword) >= 15))
                        Request(Job::Mutation,
                                L"POST",
                                L"/tools/users/" + Wide(Get(selectedUser, "id")) + L"/password",
                                {{"password", newPassword}});
                    if (Button("member-disable",
                               Number(selectedUser, "disabled") ? "Enable account" : "Disable account",
                               left,
                               y + h - 84,
                               210,
                               44,
                               -1,
                               false,
                               enabled && Owner() && other))
                        Request(Job::Mutation,
                                L"POST",
                                L"/tools/users/" + Wide(Get(selectedUser, "id")) +
                                    (Number(selectedUser, "disabled") ? L"/enable" : L"/disable"));
                    if (Button("member-delete",
                               "Delete account",
                               left + 226,
                               y + h - 84,
                               210,
                               44,
                               -1,
                               true,
                               enabled && Owner() && other,
                               danger))
                        modal = Modal::DeleteUser;
                    if (!other)
                        ui.Text(left, top + 214, "Manage your own password in Account.", 14, dim);
                } else if (modal == Modal::DeleteUser) {
                    ui.Text(left, top, "Delete this account?", 27, ink, true);
                    ui.Text(left, top + 52, Get(selectedUser, "username"), 18, ink, true);
                    ui.Wrapped(
                        left,
                        top + 100,
                        inner,
                        "This member will lose access immediately and disappear from your team. All their sessions will end.",
                        16,
                        dim);
                    ui.Wrapped(
                        left,
                        top + 178,
                        inner,
                        "Their issued keys and activity history stay available to you. This login stays reserved for its history.",
                        16,
                        dim);
                    if (Button("delete-cancel", "Cancel", left, y + h - 84, 210, 44, -1, false, enabled))
                        modal = Modal::User;
                    if (Button("delete-confirm",
                               "Delete account",
                               left + 226,
                               y + h - 84,
                               210,
                               44,
                               -1,
                               true,
                               enabled && Owner() && Get(selectedUser, "username") != username,
                               danger))
                        Request(Job::Mutation, L"POST", L"/tools/users/" + Wide(Get(selectedUser, "id")) + L"/delete");
                }
                if (!error.empty())
                    ui.Wrapped(left, y + h - 30, inner, error, 12, danger);
                ImGui::GetWindowDrawList()->PopClipRect();
                ImGui::EndPopup();
            }
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
        }

        void Draw() {
            Poll();
            ui.Begin();
            requestedHint.clear();
            if (authenticated)
                Workspace();
            else
                Login();
            CloseControl();
            if (authenticated)
                Dialog();
            Tooltip();
            ui.End();
        }
    };

    Application* app{};

    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
        if (app && app->ui.initialized && ImGui_ImplWin32_WndProcHandler(window, message, wp, lp))
            return 1;
        if (message == WM_CLOSE) {
            DestroyWindow(window);
            return 0;
        }
        if (message == WM_DESTROY) {
            PostQuitMessage(0);
            return 0;
        }
        if (message == WM_NCHITTEST && app && app->modal == Modal::None) {
            POINT p{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
            ScreenToClient(window, &p);
            if (p.y >= 0 && p.y < 84 * app->ui.scale &&
                p.x < (app->ui.logicalWidth - (app->authenticated ? 350 : 64)) * app->ui.scale)
                return HTCAPTION;
        }
        if (message == WM_DPICHANGED) {
            const auto* rect = reinterpret_cast<const RECT*>(lp);
            SetWindowPos(window,
                         nullptr,
                         rect->left,
                         rect->top,
                         rect->right - rect->left,
                         rect->bottom - rect->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        return DefWindowProcW(window, message, wp, lp);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    using namespace shrimp_tools;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(apartment))
        return 1;

    struct Apartment {
        ~Apartment() {
            CoUninitialize();
        }
    } lifetime;

    try {
        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = WindowProc;
        wc.hInstance = instance;
        wc.lpszClassName = L"ShrimpTools";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
        wc.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
        RegisterClassExW(&wc);
        const float dpi = static_cast<float>(GetDpiForSystem()) / 96.f;
        const int initialWidth = static_cast<int>(std::lround(420 * .95f * dpi)),
                  initialHeight = static_cast<int>(std::lround(450 * .95f * dpi));
        RECT work{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        HWND window = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP,
                                      wc.lpszClassName,
                                      L"SHRIMP TOOLS",
                                      WS_POPUP,
                                      (work.left + work.right - initialWidth) / 2,
                                      (work.top + work.bottom - initialHeight) / 2,
                                      initialWidth,
                                      initialHeight,
                                      nullptr,
                                      nullptr,
                                      instance,
                                      nullptr);
        if (!window)
            throw std::runtime_error("Unable to create SHRIMP TOOLS");
        Application application;
        app = &application;
        application.ui.Initialize(window);
        ShowWindow(window, SW_SHOW);
        application.token = SavedSession();
        if (!application.token.empty())
            application.Request(Job::Restore, L"GET", L"/tools/me");
        bool running = true;
        MSG message{};
        while (running) {
            while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                if (message.message == WM_QUIT) {
                    running = false;
                    break;
                }
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            if (!running)
                break;
            if (IsIconic(window)) {
                Sleep(50);
                continue;
            }
            application.Draw();
        }
        app = nullptr;
        return 0;
    } catch (const std::exception&) {
        MessageBoxW(nullptr,
                    L"SHRIMP TOOLS could not start. Please use the complete, current application package.",
                    L"SHRIMP TOOLS",
                    MB_OK | MB_ICONERROR);
        app = nullptr;
        return 1;
    }
}
