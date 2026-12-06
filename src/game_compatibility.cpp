#include "game_compatibility.h"
#include "platform.h"
#include "layout.generated.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace game_compat {
    namespace {
        std::string ReadText(const fs::path& path) {
            std::ifstream file(path, std::ios::binary);
            if (!file)
                throw std::runtime_error("Local Steam metadata is not readable.");
            std::string text;
            std::array<char, 4096> buffer{};
            while (file) {
                file.read(buffer.data(), buffer.size());
                text.append(buffer.data(), static_cast<size_t>(file.gcount()));
                if (text.size() > 1024 * 1024)
                    throw std::runtime_error("Local Steam metadata exceeds the size limit.");
            }
            if (file.bad())
                throw std::runtime_error("Local Steam metadata could not be read completely.");
            return text;
        }

        struct Node {
            std::string name, value;
            std::vector<Node> children;
            bool object{};
        };

        class Vdf {
            const std::string& input;
            size_t at{};

            void Space() {
                for (;;) {
                    while (at < input.size() && static_cast<unsigned char>(input[at]) <= 32)
                        ++at;
                    if (at + 1 < input.size() && input[at] == '/' && input[at + 1] == '/') {
                        while (at < input.size() && input[at] != '\n')
                            ++at;
                    } else
                        break;
                }
            }

            std::string Token() {
                Space();
                if (at >= input.size())
                    throw std::runtime_error("Incomplete Steam metadata.");
                std::string result;
                if (input[at] == '"') {
                    ++at;
                    while (at < input.size()) {
                        char c = input[at++];
                        if (c == '"')
                            return result;
                        if (c == '\\' && at < input.size() && (input[at] == '\\' || input[at] == '"'))
                            c = input[at++];
                        result += c;
                    }
                    throw std::runtime_error("Unterminated Steam metadata string.");
                }
                while (at < input.size() && static_cast<unsigned char>(input[at]) > 32 && input[at] != '{' &&
                       input[at] != '}')
                    result += input[at++];
                if (result.empty())
                    throw std::runtime_error("Invalid Steam metadata token.");
                return result;
            }

            std::vector<Node> Object(unsigned depth) {
                if (depth > 16)
                    throw std::runtime_error("Steam metadata nesting exceeds the limit.");
                std::vector<Node> nodes;
                for (;;) {
                    Space();
                    if (at == input.size()) {
                        if (depth)
                            throw std::runtime_error("Incomplete Steam metadata object.");
                        return nodes;
                    }
                    if (input[at] == '}') {
                        if (!depth)
                            throw std::runtime_error("Unexpected Steam metadata terminator.");
                        ++at;
                        return nodes;
                    }
                    Node node;
                    node.name = Token();
                    Space();
                    if (at < input.size() && input[at] == '{') {
                        ++at;
                        node.object = true;
                        node.children = Object(depth + 1);
                    } else
                        node.value = Token();
                    nodes.push_back(std::move(node));
                }
            }

        public:
            explicit Vdf(const std::string& text) : input(text) {
                if (text.starts_with("\xef\xbb\xbf"))
                    at = 3;
            }

            std::vector<Node> Parse() {
                return Object(0);
            }
        };

        const Node* Find(const std::vector<Node>& nodes, const char* name) {
            const Node* found = nullptr;
            for (const auto& node : nodes)
                if (!_stricmp(node.name.c_str(), name)) {
                    if (found)
                        throw std::runtime_error("Duplicate critical field in Steam metadata.");
                    found = &node;
                }
            return found;
        }

        std::string Value(const std::vector<Node>& nodes, const char* name, bool required = false) {
            const auto* node = Find(nodes, name);
            if (!node) {
                if (required)
                    throw std::runtime_error(std::string("Steam metadata is missing ") + name + ".");
                return {};
            }
            if (node->object)
                throw std::runtime_error("Invalid Steam metadata value.");
            return node->value;
        }

        std::uint64_t Number(const std::vector<Node>& nodes, const char* name, bool required = false) {
            const auto text = Value(nodes, name, required);
            if (text.empty()) {
                if (required)
                    throw std::runtime_error("Steam build metadata is empty.");
                return 0;
            }
            std::uint64_t value{};
            const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
            if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
                throw std::runtime_error("Invalid numeric Steam metadata.");
            return value;
        }

        fs::path Utf8Path(const std::string& text) {
            const int length = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
            if (length <= 0)
                throw std::runtime_error("Invalid Steam installation path.");
            std::wstring wide(length, L'\0');
            MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), wide.data(), length);
            return wide;
        }

        void AddLibrary(std::vector<fs::path>& libraries, const fs::path& path) {
            if (!path.is_absolute())
                throw std::runtime_error("Steam library path is not absolute.");
            const auto normalized = path.lexically_normal();
            for (const auto& item : libraries)
                if (!_wcsicmp(item.c_str(), normalized.c_str()))
                    return;
            libraries.push_back(normalized);
        }

        fs::path FindManifest(const fs::path& root) {
            std::vector<fs::path> libraries;
            AddLibrary(libraries, root);
            const auto folders = root / L"steamapps" / L"libraryfolders.vdf";
            if (fs::exists(folders)) {
                const auto text = ReadText(folders);
                const auto nodes = Vdf(text).Parse();
                const auto* list = Find(nodes, "libraryfolders");
                if (!list || !list->object)
                    throw std::runtime_error("Steam library index is incomplete.");
                for (const auto& entry : list->children) {
                    if (entry.name.empty() || !std::all_of(entry.name.begin(), entry.name.end(), [](char c) {
                            return c >= '0' && c <= '9';
                        }))
                        continue;
                    const auto path = entry.object ? Value(entry.children, "path", true) : entry.value;
                    AddLibrary(libraries, Utf8Path(path));
                }
            }
            fs::path found;
            for (const auto& library : libraries) {
                const auto path = library / L"steamapps" / L"appmanifest_4262460.acf";
                if (fs::exists(path)) {
                    if (!found.empty())
                        throw std::runtime_error(
                            "Multiple ROB RUN installations found; compatibility is not confirmed.");
                    found = path;
                }
            }
            if (found.empty())
                throw std::runtime_error("ROB RUN installation was not found in the local Steam libraries.");
            return found;
        }

        fs::path RegistryPath(HKEY key, const wchar_t* value, DWORD extra = 0) {
            wchar_t path[32768]{};
            DWORD size = sizeof(path);
            if (RegGetValueW(key, L"Software\\Valve\\Steam", value, RRF_RT_REG_SZ | extra, nullptr, path, &size) ==
                    ERROR_SUCCESS &&
                path[0])
                return path;
            return {};
        }
    }

    Profile SupportedProfile() {
        return {layout::steam_build, layout::sha256};
    }

    fs::path SteamRoot() {
        if (auto path = RegistryPath(HKEY_CURRENT_USER, L"SteamPath"); !path.empty())
            return path;
        if (auto path = RegistryPath(HKEY_CURRENT_USER, L"SteamExe"); !path.empty())
            return path.parent_path();
        if (auto path = RegistryPath(HKEY_LOCAL_MACHINE, L"InstallPath", RRF_SUBKEY_WOW6432KEY); !path.empty())
            return path;
        throw std::runtime_error("Steam installation is unavailable. Open Steam once and retry.");
    }

    fs::path ClientDirectory() {
        const auto manifest = FindManifest(SteamRoot());
        const auto text = ReadText(manifest);
        const auto nodes = Vdf(text).Parse();
        const auto* app = Find(nodes, "AppState");
        if (!app || !app->object || Number(app->children, "appid", true) != 4262460)
            throw std::runtime_error("ROB RUN manifest is invalid.");
        const auto directory = Utf8Path(Value(app->children, "installdir", true));
        if (directory.has_root_path() || directory.has_parent_path() || directory == L"." || directory == L"..")
            throw std::runtime_error("ROB RUN installation directory is invalid.");
        return manifest.parent_path() / L"common" / directory;
    }

    Report Inspector::Inspect(const fs::path& steamRoot, const Profile& profile) {
        Report report;
        try {
            const auto manifest = FindManifest(steamRoot);
            const auto text = ReadText(manifest);
            const auto nodes = Vdf(text).Parse();
            const auto* app = Find(nodes, "AppState");
            if (!app || !app->object || Number(app->children, "appid", true) != 4262460)
                throw std::runtime_error("ROB RUN manifest is invalid.");
            const auto& fields = app->children;
            report.installedBuild = Number(fields, "buildid", true);
            report.targetBuild = Number(fields, "TargetBuildID");
            constexpr std::uint64_t updateFlags = 2 | 8 | 256 | 512 | 1024;
            const auto flags = Number(fields, "StateFlags", true);
            if (flags & (1 | 2048))
                throw std::runtime_error("ROB RUN is not fully installed.");
            const bool pending = (flags & updateFlags) ||
                                 (report.targetBuild && report.targetBuild != report.installedBuild) ||
                                 Number(fields, "BytesToDownload") > Number(fields, "BytesDownloaded") ||
                                 Number(fields, "BytesToStage") > Number(fields, "BytesStaged");
            if (pending) {
                report.state = State::Updating;
                report.detail = "Steam reports a pending ROB RUN update. Waiting for installation to finish.";
                return report;
            }
            if (!(flags & 4))
                throw std::runtime_error("Steam has not confirmed a completed ROB RUN installation.");
            if (!report.installedBuild)
                throw std::runtime_error("ROB RUN installation has no completed build.");
            if (report.installedBuild != profile.build) {
                report.state = State::Updating;
                report.detail = "Installed game build " + std::to_string(report.installedBuild) +
                                " requires a matching launcher release (supported: " + std::to_string(profile.build) +
                                ").";
                return report;
            }
            const auto directory = Utf8Path(Value(fields, "installdir", true));
            if (directory.has_root_path() || directory.has_parent_path() || directory == L"." || directory == L"..")
                throw std::runtime_error("ROB RUN installation directory is invalid.");
            const auto client = manifest.parent_path() / L"common" / directory / L"GameAssembly.dll";
            if (!fs::is_regular_file(client))
                throw std::runtime_error(
                    "Installed GameAssembly.dll is unavailable; waiting for Steam to finish installation.");
            const auto size = fs::file_size(client);
            const auto time = fs::last_write_time(client);
            if (client != cachedClient || size != cachedSize || time != cachedTime || cachedHash.empty()) {
                const auto hash = HashFile(client);
                if (fs::file_size(client) != size || fs::last_write_time(client) != time ||
                    ReadText(manifest) != text) {
                    report.detail = "Steam installation changed during verification; checking again...";
                    return report;
                }
                cachedClient = client;
                cachedSize = size;
                cachedTime = time;
                cachedHash = hash;
            }
            if (ReadText(manifest) != text) {
                report.detail = "Steam metadata changed during verification; checking again...";
                return report;
            }
            if (cachedHash != profile.clientSha256) {
                report.state = State::Updating;
                report.detail =
                    "Installed GameAssembly.dll differs from the supported release. Waiting for a compatible software update.";
                return report;
            }
            report.state = State::Active;
            report.detail = "Installed build " + std::to_string(report.installedBuild) +
                            " and GameAssembly.dll SHA-256 match the supported profile.";
        } catch (const std::exception& error) {
            report.state = State::Unavailable;
            report.detail = error.what();
        }
        return report;
    }

    struct Monitor::Impl {
        mutable std::mutex mutex;
        std::condition_variable_any wake;
        Report report;
        std::jthread worker;

        Impl()
            : worker([this](std::stop_token stop) {
                  Inspector inspector;
                  while (!stop.stop_requested()) {
                      Report next;
                      try {
                          next = inspector.Inspect(SteamRoot(), SupportedProfile());
                      } catch (const std::exception& error) {
                          next.state = State::Unavailable;
                          next.detail = error.what();
                      }
                      std::unique_lock lock(mutex);
                      report = std::move(next);
                      wake.wait_for(lock, stop, std::chrono::seconds(3), [] {
                          return false;
                      });
                  }
              }) {}
    };

    Monitor::Monitor() : impl(std::make_unique<Impl>()) {}

    Monitor::~Monitor() = default;

    Report Monitor::Read() const {
        std::lock_guard lock(impl->mutex);
        return impl->report;
    }
}
