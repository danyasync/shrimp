#pragma once
#include "service_http.h"
#include "license_key.h"
#include <sddl.h>
#include <aclapi.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <set>

namespace admin_keys {
    namespace fs = std::filesystem;
    using Fields = std::map<std::string, std::string>;
    using Args = std::map<std::wstring, std::wstring>;
    constexpr size_t responseLimit = 131072;

    inline void Help() {
        std::cout << "STELLAR administrator\n\n"
                     "  keys create --days 30 --count 10\n"
                     "  keys list\n"
                     "  keys list --status activated\n"
                     "  keys list --status active --page 2 --limit 20\n"
                     "  keys list --search XXXX-XXXX-XXXX-XXXX\n"
                     "  keys info --key XXXX-XXXX-XXXX-XXXX\n"
                     "  keys info --id FIRST8\n"
                     "  keys revoke --id FIRST8 --reason \"Reason for revocation\"\n"
                     "  keys reset --id FIRST8\n\n"
                     "  keys folder\n\n"
                     "Statuses: all, new, active, activated, expired, revoked.\n"
                     "Search: full key, ID fragment, first/last group of a newly issued key.\n"
                     "Issued keys are saved in %LOCALAPPDATA%/SHRIMP-admin-keys/<batch>/.\n"
                     "  launcher publish --version X.Y.Z --file EXE\n"
                     "  release publish --version X.Y.Z --game-build N --file DLL\n";
    }

    inline std::string Utf8(std::wstring_view s) {
        if (s.empty())
            return {};
        const int n =
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
        if (!n)
            throw service::Error("Invalid Unicode text");
        std::string out(n, 0);
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), out.data(), n, nullptr, nullptr);
        return out;
    }

    inline std::wstring Wide(std::string_view s) {
        if (s.empty())
            return {};
        const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
        if (!n)
            throw service::Error("Invalid server text");
        std::wstring out(n, 0);
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), out.data(), n);
        return out;
    }

    inline std::string Escape(std::string_view s) {
        constexpr char hex[] = "0123456789ABCDEF";
        std::string out;
        for (unsigned char c : s) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                c == '.')
                out += char(c);
            else {
                out += '%';
                out += hex[c >> 4];
                out += hex[c & 15];
            }
        }
        return out;
    }

    inline std::string Unescape(std::string_view s) {
        std::string out;
        const auto hex = [](char c) {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'a' && c <= 'f')
                return c - 'a' + 10;
            if (c >= 'A' && c <= 'F')
                return c - 'A' + 10;
            throw service::Error("Invalid server encoding");
        };
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '%') {
                if (i + 2 >= s.size())
                    throw service::Error("Invalid server encoding");
                out += char(hex(s[i + 1]) * 16 + hex(s[i + 2]));
                i += 2;
            } else
                out += s[i];
        }
        Wide(out);
        return out;
    }

    inline bool Id(std::string_view s) {
        return s.size() == 36 && s[8] == '-' && s[13] == '-' && s[18] == '-' && s[23] == '-' &&
               s.find_first_not_of("0123456789abcdef-") == s.npos;
    }

    inline std::string Get(const Fields& f, const char* key) {
        const auto it = f.find(key);
        if (it == f.end())
            throw service::Error("Incomplete server response");
        return it->second;
    }

    inline std::wstring Date(std::uint64_t seconds, bool time = true) {
        if (!seconds)
            return L"-";
        if (seconds > 9999999999ULL)
            throw service::Error("Invalid server date");
        const auto ticks = (seconds + 11644473600ULL) * 10000000ULL;
        FILETIME utc{DWORD(ticks), DWORD(ticks >> 32)}, local{};
        SYSTEMTIME date{};
        if (!FileTimeToLocalFileTime(&utc, &local) || !FileTimeToSystemTime(&local, &date))
            throw service::Error("Invalid date");
        wchar_t text[32]{};
        if (time)
            swprintf_s(text, L"%02u.%02u.%04u %02u:%02u", date.wDay, date.wMonth, date.wYear, date.wHour, date.wMinute);
        else
            swprintf_s(text, L"%02u.%02u.%04u", date.wDay, date.wMonth, date.wYear);
        return text;
    }

    inline fs::path KeyRoot() {
        PWSTR path{};
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &path)))
            throw service::Error("Cannot locate private administrator storage");

        struct Free {
            PWSTR value;

            ~Free() {
                CoTaskMemFree(value);
            }
        } free{path};

        return fs::path(path) / L"SHRIMP-admin-keys";
    }

    inline void NoReparse(const fs::path& p) {
        for (auto at = p; at.has_relative_path(); at = at.parent_path()) {
            const auto a = GetFileAttributesW(at.c_str());
            if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT))
                throw service::Error("Key folder must not contain junctions or symbolic links");
        }
    }

    struct Handle {
        HANDLE h{};

        ~Handle() {
            if (h && h != INVALID_HANDLE_VALUE)
                CloseHandle(h);
        }

        Handle(const Handle&) = delete;

        explicit Handle(HANDLE v = nullptr) : h(v) {}
    };

    inline void PrivateRoot(const fs::path& root) {
        NoReparse(root);
        Handle token;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token.h))
            throw service::Error("Cannot protect key folder");
        DWORD n{};
        GetTokenInformation(token.h, TokenUser, nullptr, 0, &n);
        std::vector<unsigned char> user(n);
        if (!GetTokenInformation(token.h, TokenUser, user.data(), n, &n))
            throw service::Error("Cannot read Windows user");
        LPWSTR sid{};
        if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid, &sid))
            throw service::Error("Cannot read Windows user");
        const std::wstring sddl = L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;" + std::wstring(sid) + L")";
        LocalFree(sid);
        PSECURITY_DESCRIPTOR descriptor{};
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &descriptor, nullptr))
            throw service::Error("Cannot protect key folder");

        struct Free {
            PSECURITY_DESCRIPTOR p;

            ~Free() {
                LocalFree(p);
            }
        } free{descriptor};

        SECURITY_ATTRIBUTES attributes{sizeof(attributes), descriptor, FALSE};
        if (!CreateDirectoryW(root.c_str(), &attributes) && GetLastError() != ERROR_ALREADY_EXISTS)
            throw service::Error("Cannot create key folder");
        NoReparse(root);
        PACL acl{};
        BOOL present{}, defaulted{};
        if (!GetSecurityDescriptorDacl(descriptor, &present, &acl, &defaulted) || !present ||
            SetNamedSecurityInfoW(const_cast<LPWSTR>(root.c_str()),
                                  SE_FILE_OBJECT,
                                  DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                                  nullptr,
                                  nullptr,
                                  acl,
                                  nullptr) != ERROR_SUCCESS)
            throw service::Error("Cannot set private key folder permissions");
    }

    inline void Write(HANDLE h, std::string_view text) {
        DWORD n{};
        if (!WriteFile(h, text.data(), DWORD(text.size()), &n, nullptr) || n != text.size() || !FlushFileBuffers(h))
            throw service::Error("Cannot save issued keys; keep the batch receipt and terminal output");
    }

    inline void WriteNew(const fs::path& path, std::string_view text) {
        Handle file(CreateFileW(
            path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (file.h == INVALID_HANDLE_VALUE)
            throw service::Error("Cannot create key file");
        Write(file.h, text);
    }

    struct Batch {
        fs::path directory;
        Handle receipt;

        Batch() {
            const auto root = KeyRoot();
            PrivateRoot(root);
            unsigned char bytes[8]{};
            if (BCryptGenRandom(nullptr, bytes, 8, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
                throw service::Error("Random generator failed");
            SYSTEMTIME t{};
            GetLocalTime(&t);
            wchar_t stamp[40]{};
            swprintf_s(
                stamp, L"%04u-%02u-%02u_%02u-%02u-%02u_", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            directory = root / (std::wstring(stamp) + service::Wide(service::Hex(bytes, 8)));
            if (!CreateDirectoryW(directory.c_str(), nullptr))
                throw service::Error("Cannot create key batch directory");
            receipt.h = CreateFileW((directory / L"batch.txt").c_str(),
                                    GENERIC_WRITE,
                                    FILE_SHARE_READ,
                                    nullptr,
                                    CREATE_NEW,
                                    FILE_ATTRIBUTE_NORMAL,
                                    nullptr);
            if (receipt.h == INVALID_HANDLE_VALUE)
                throw service::Error("Cannot create batch receipt");
        }

        void Save(const service::Response& response) {
            Write(receipt.h, {response.bytes.data(), response.bytes.size()});
        }
    };

    inline std::map<std::string, std::string> LocalKeys() {
        std::map<std::string, std::string> result;
        const auto root = KeyRoot();
        if (!fs::exists(root))
            return result;
        NoReparse(root);
        size_t seen{};
        for (auto it = fs::recursive_directory_iterator(root); it != fs::recursive_directory_iterator(); ++it) {
            if (++seen > 200000)
                throw service::Error("Too many files in key archive");
            const auto a = GetFileAttributesW(it->path().c_str());
            if (a & FILE_ATTRIBUTE_REPARSE_POINT) {
                it.disable_recursion_pending();
                continue;
            }
            if (!it->is_regular_file() || it->path().extension() != L".txt" || it->file_size() > 16384)
                continue;
            if (it->path().filename() != L"batch.txt")
                continue;
            std::ifstream f(it->path(), std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(f)), {});
            if (!bytes.starts_with("STELLAR-1\ncode=created\n"))
                continue;
            const auto fields = service::Fields({200, {bytes.begin(), bytes.end()}});
            for (const auto& [name, value] : fields) {
                if (!name.starts_with("key") || name.size() == 3 ||
                    name.substr(3).find_first_not_of("0123456789") != name.npos)
                    continue;
                if (value.size() < 38 || value[36] != ' ' || !Id(value.substr(0, 36)))
                    throw service::Error("Invalid key archive receipt");
                result[value.substr(0, 36)] = licensing::NormalizeKey(value.substr(37));
            }
        }
        return result;
    }

    struct Console {
        HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode{};
        bool terminal{}, color{};
        UINT page{};
        int width = 120;

        Console() {
            terminal = GetConsoleMode(handle, &mode) != FALSE;
            if (terminal) {
                page = GetConsoleOutputCP();
                SetConsoleOutputCP(CP_UTF8);
                color = SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != FALSE;
                CONSOLE_SCREEN_BUFFER_INFO info{};
                if (GetConsoleScreenBufferInfo(handle, &info))
                    width = info.srWindow.Right - info.srWindow.Left + 1;
            }
        }

        ~Console() {
            std::cout.flush();
            if (terminal) {
                SetConsoleMode(handle, mode);
                SetConsoleOutputCP(page);
            }
        }

        void Print(std::wstring_view text) {
            std::cout << Utf8(text);
        }

        void Cell(std::wstring text, int n, const char* tint = "") {
            for (auto& c : text)
                if (c < 32 || c == 127)
                    c = L' ';
            if (text.size() > size_t(n)) {
                text.resize(size_t(n) - 3);
                if (!text.empty() && text.back() >= 0xd800 && text.back() <= 0xdbff)
                    text.pop_back();
                text += L"...";
            }
            if (color)
                std::cout << tint;
            Print(text);
            if (color && *tint)
                std::cout << "\033[0m";
            for (size_t i = text.size(); i < size_t(n); ++i)
                std::cout << ' ';
        }
    };

    inline std::string DisplayKey(const Fields& row, const std::map<std::string, std::string>& local) {
        const auto id = Get(row, "id");
        if (local.contains(id))
            return local.at(id);
        const auto hint = Get(row, "key_hint");
        return hint.empty() ? "(not saved)" : hint;
    }

    inline std::map<std::string, std::string> ReadArchive() {
        try {
            return LocalKeys();
        } catch (...) {
            std::cerr << "Local key archive could not be read; displaying server masks.\n";
            return {};
        }
    }

    inline void Table(const Fields& fields, Console& console) {
        const auto count = service::Number(fields, "count"), page = service::Number(fields, "page"),
                   limit = service::Number(fields, "limit"), total = service::Number(fields, "total");
        if (count > 50 || !limit || limit > 50)
            throw service::Error("Invalid result page");
        const auto local = ReadArchive();
        std::cout << "\nLicenses: " << total << " | Page " << page << " / "
                  << std::max<std::uint64_t>(1, (total + limit - 1) / limit) << " | Dates: local time\n\n";
        const bool full = console.width >= 117, medium = console.width >= 96;
        auto gap = []() {
            std::cout << "  ";
        };
        auto cell = [&](std::wstring text, int n, const char* tint = "") {
            console.Cell(std::move(text), n, tint);
            gap();
        };
        cell(L"ID", 8);
        cell(L"KEY", 19);
        cell(L"STATUS", 7);
        if (full) {
            cell(L"DAYS", 5);
            cell(L"CREATED", 10);
        }
        if (medium)
            cell(L"ACTIVATED", 16);
        cell(L"EXPIRES", 16);
        cell(L"REASON", full ? 20 : 16);
        std::cout << '\n' << std::string(full ? 117 : medium ? 100 : 82, '-') << '\n';
        for (size_t i = 0; i < count; ++i) {
            Fields row;
            const auto prefix = "row" + std::to_string(i) + ".";
            for (const auto& [k, v] : fields)
                if (k.starts_with(prefix))
                    row.emplace(k.substr(prefix.size()), v);
            const auto status = Get(row, "status");
            const char* tint = status == "active"    ? "\033[32m"
                               : status == "revoked" ? "\033[31m"
                               : status == "expired" ? "\033[33m"
                                                     : "\033[90m";
            cell(Wide(Get(row, "id").substr(0, 8)), 8);
            cell(Wide(DisplayKey(row, local)), 19);
            cell(Wide(status), 7, tint);
            if (full) {
                cell(Wide(Get(row, "duration_days")), 5);
                cell(Date(service::Number(row, "created_at"), false), 10);
            }
            if (medium)
                cell(Date(service::Number(row, "activated_at")), 16);
            cell(Date(service::Number(row, "expires_at")), 16);
            const auto reason = Unescape(Get(row, "reason"));
            cell(Wide(reason.empty() ? "-" : reason), full ? 20 : 16);
            std::cout << '\n';
        }
        if (!count)
            std::cout << "No matching licenses.\n";
        std::cout << "\nFull details/reason: keys info --id ID";
        if (page * limit < total)
            std::cout << "  |  Next page: --page " << (page + 1);
        std::cout << '\n';
    }

    inline void Info(const Fields& row, Console& console, const std::string& suppliedKey = {}) {
        const auto local = ReadArchive();
        auto line = [&](const wchar_t* label, std::wstring text) {
            console.Cell(label, 19);
            console.Print(text);
            std::cout << '\n';
        };
        std::cout << '\n';
        line(L"Key", Wide(suppliedKey.empty() ? DisplayKey(row, local) : suppliedKey));
        line(L"ID", Wide(Get(row, "id")));
        line(L"Status", Wide(Get(row, "status")));
        line(L"Duration (days)", Wide(Get(row, "duration_days")));
        for (const auto& [label, key] :
             std::initializer_list<std::pair<const wchar_t*, const char*>>{{L"Created", "created_at"},
                                                                           {L"First activated", "activated_at"},
                                                                           {L"Expires", "expires_at"},
                                                                           {L"Last verified", "last_seen_at"},
                                                                           {L"Revoked", "revoked_at"},
                                                                           {L"Next HWID reset", "reset_after"}})
            line(label, Date(service::Number(row, key)));
        const auto reason = Unescape(Get(row, "reason"));
        line(L"Revocation reason", Wide(reason.empty() ? "-" : reason));
        std::cout << "Dates are shown in this PC's local time.\n";
    }

    inline std::wstring Option(const Args& args, const wchar_t* key, std::wstring fallback = {}) {
        const auto i = args.find(key);
        return i == args.end() ? fallback : i->second;
    }

    inline void Allowed(const Args& args, std::initializer_list<const wchar_t*> names) {
        for (const auto& [key, value] : args) {
            bool okay = false;
            for (const auto* name : names)
                okay |= key == name;
            if (!okay || value.empty())
                throw service::Error("Unknown or empty key option");
        }
    }

    inline std::uint64_t Number(const std::wstring& value, std::uint64_t min, std::uint64_t max) {
        if (value.empty() || value.size() > 8 || value.find_first_not_of(L"0123456789") != value.npos)
            throw service::Error("Expected a positive integer");
        const auto n = std::stoull(value);
        if (n < min || n > max)
            throw service::Error("Numeric option is out of range");
        return n;
    }

    inline int Run(const std::wstring& action, const Args& args, const std::string& token) {
        Console console;
        if (action == L"create") {
            Allowed(args, {L"--days", L"--count"});
            const auto days = Number(Option(args, L"--days"), 1, 36500),
                       count = Number(Option(args, L"--count"), 1, 100);
            Batch batch;
            const auto response = service::Request(
                L"POST", L"/admin/keys", token, {}, "days=" + std::to_string(days) + "&count=" + std::to_string(count));
            const auto fields = service::Fields(response);
            if (Get(fields, "code") != "created" || service::Number(fields, "count") != count)
                throw service::Error("Invalid issuance response");
            try {
                batch.Save(response);
            } catch (...) {
                std::cerr << "SAVE FAILED. Copy issued keys from this response immediately:\n";
                std::cerr.write(response.bytes.data(), std::streamsize(response.bytes.size()));
                throw;
            }
            std::string all;
            for (std::uint64_t i = 1; i <= count; ++i) {
                const auto value = Get(fields, ("key" + std::to_string(i)).c_str());
                if (value.size() < 38 || value[36] != ' ' || !Id(value.substr(0, 36)))
                    throw service::Error("Invalid issued key record");
                const auto id = value.substr(0, 36), key = licensing::NormalizeKey(value.substr(37));
                const auto text =
                    key + "\r\n\r\nID: " + id + "\r\nDuration: " + std::to_string(days) +
                    " days from first activation\r\nCreated: " + Utf8(Date(service::Number(fields, "created_at"))) +
                    "\r\n";
                WriteNew(batch.directory / (service::Wide(id) + L".txt"), text);
                all += key + "\r\n";
                std::cout << std::setw(3) << i << "  " << key << "  " << id << '\n';
            }
            WriteNew(batch.directory / L"keys.txt", all);
            console.Print(L"\nSaved: " + batch.directory.wstring() +
                          L"\nEach ID.txt contains one key; keys.txt contains the whole batch.\n");
            return 0;
        }
        if (action == L"list" || action == L"search") {
            Allowed(args, {L"--status", L"--search", L"--page", L"--limit"});
            const auto page = Number(Option(args, L"--page", L"1"), 1, 1000000),
                       limit = Number(Option(args, L"--limit", L"20"), 1, 50);
            const auto status = Utf8(Option(args, L"--status", L"all"));
            const std::set<std::string> states{"all", "active", "new", "expired", "revoked", "activated"};
            if (!states.contains(status))
                throw service::Error("Status: all, active, new, expired, revoked, activated");
            const auto body = "status=" + status + "&page=" + std::to_string(page) + "&limit=" + std::to_string(limit) +
                              "&search=" + Escape(Utf8(Option(args, L"--search")));
            const auto fields = service::Fields(
                service::Request(L"POST", L"/admin/keys/search", token, {}, body, responseLimit), responseLimit);
            if (Get(fields, "code") != "licenses")
                throw service::Error("Invalid list response");
            Table(fields, console);
            return 0;
        }
        if (action == L"info" || action == L"revoke" || action == L"reset") {
            if (action == L"revoke")
                Allowed(args, {L"--id", L"--key", L"--reason"});
            else
                Allowed(args, {L"--id", L"--key"});
            const auto id = Utf8(Option(args, L"--id")), key = Utf8(Option(args, L"--key"));
            if (id.empty() == key.empty())
                throw service::Error("Specify exactly one of --id ID or --key KEY");
            std::string query, supplied;
            if (!key.empty()) {
                supplied = licensing::NormalizeKey(key);
                query = "key=" + Escape(supplied);
            } else {
                if (id.size() < 8 || id.size() > 36 || id.find_first_not_of("abcdef0123456789-") != id.npos)
                    throw service::Error("Use a license ID or its first 8+ characters");
                query = "id=" + id;
            }
            const auto reasonText = Option(args, L"--reason");
            const auto reason = Utf8(reasonText);
            if (action == L"revoke") {
                if (reasonText.empty() || reasonText.size() > 160 ||
                    reasonText.find_first_not_of(L" ") == reasonText.npos)
                    throw service::Error("Revocation requires --reason with 1 to 160 readable characters");
                for (const auto ch : reasonText)
                    if (ch < 32 || (ch >= 127 && ch <= 159) || (ch >= 0x200b && ch <= 0x200f) ||
                        (ch >= 0x2028 && ch <= 0x202e) || (ch >= 0x2060 && ch <= 0x206f) || ch == 0xfeff)
                        throw service::Error("Revocation reason must be a single readable line");
            }
            auto row = service::Fields(service::Request(L"POST", L"/admin/keys/lookup", token, {}, query));
            if (Get(row, "code") != "license" || !Id(Get(row, "id")))
                throw service::Error("Invalid license response");
            if (action != L"info") {
                service::Fields(service::Request(L"POST",
                                                 L"/admin/keys/" + service::Wide(Get(row, "id")) + L"/" + action,
                                                 token,
                                                 {},
                                                 action == L"revoke" ? "reason=" + Escape(reason) : ""));
                row = service::Fields(
                    service::Request(L"GET", L"/admin/keys/" + service::Wide(Get(row, "id")) + L"/info", token));
                std::cout << (action == L"revoke" ? "License revoked.\n"
                                                  : "Device binding reset; subscription dates preserved.\n");
            }
            Info(row, console, supplied);
            return 0;
        }
        throw service::Error(
            "Keys: create --days N --count N | list [--status active] [--search TEXT] | info --key KEY | revoke --id ID --reason TEXT | reset --id ID");
    }
}
