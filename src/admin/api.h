#pragma once
#include "service_http.h"
#include <wincred.h>
#include <objbase.h>
#include <charconv>
#include <chrono>
#include <future>
#include <sstream>

namespace shrimp_tools {
    using Row = std::map<std::string, std::string>;

    struct Reply {
        Row fields;
        std::vector<Row> rows;
    };

    inline std::string Get(const Row& row, const std::string& key) {
        const auto found = row.find(key);
        return found == row.end() ? std::string{} : found->second;
    }

    inline std::uint64_t Number(const Row& row, const std::string& key) {
        const auto text = Get(row, key);
        std::uint64_t value{};
        const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
        return result.ec == std::errc{} && result.ptr == text.data() + text.size() ? value : 0;
    }

    inline std::string Utf8(std::wstring_view text) {
        if (text.empty())
            return {};
        const int size = WideCharToMultiByte(
            CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        if (!size)
            throw service::Error("invalid_text");
        std::string result(static_cast<size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8,
                            WC_ERR_INVALID_CHARS,
                            text.data(),
                            static_cast<int>(text.size()),
                            result.data(),
                            size,
                            nullptr,
                            nullptr);
        return result;
    }

    inline std::wstring Wide(std::string_view text) {
        if (text.empty())
            return {};
        const int size =
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
        if (!size)
            throw service::Error("invalid_response");
        std::wstring result(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(
            CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), size);
        return result;
    }

    inline std::string Encode(std::string_view text) {
        constexpr char hex[] = "0123456789ABCDEF";
        std::string result;
        for (const unsigned char c : text) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                c == '.')
                result += static_cast<char>(c);
            else {
                result += '%';
                result += hex[c >> 4];
                result += hex[c & 15];
            }
        }
        return result;
    }

    inline std::string Decode(std::string_view text) {
        const auto digit = [](char c) {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'A' && c <= 'F')
                return c - 'A' + 10;
            if (c >= 'a' && c <= 'f')
                return c - 'a' + 10;
            throw service::Error("invalid_response");
        };
        std::string result;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '%') {
                if (i + 2 >= text.size())
                    throw service::Error("invalid_response");
                result += static_cast<char>(digit(text[i + 1]) * 16 + digit(text[i + 2]));
                i += 2;
            } else
                result += text[i];
        }
        Wide(result);
        return result;
    }

    inline std::string Form(const Row& fields) {
        std::string result;
        for (const auto& [key, value] : fields) {
            if (!result.empty())
                result += '&';
            result += Encode(key) + '=' + Encode(value);
        }
        return result;
    }

    inline void Clear(std::string& value) {
        if (!value.empty())
            SecureZeroMemory(value.data(), value.size());
        value.clear();
    }

    inline Reply Call(const wchar_t* method, const std::wstring& path, const std::string& token = {}, Row fields = {}) {
        auto body = Form(fields);

        struct Wipe {
            std::string& body;
            Row& fields;

            ~Wipe() {
                Clear(body);
                for (auto& [k, v] : fields) {
                    static_cast<void>(k);
                    Clear(v);
                }
            }
        } wipe{body, fields};

        constexpr size_t limit = 2 * 1024 * 1024;
        const auto response = service::Request(method, path, token, {}, body, limit);
        Reply reply;
        reply.fields = service::Fields(response, limit);
        for (auto& [key, value] : reply.fields) {
            static_cast<void>(key);
            value = Decode(value);
        }
        const auto count = Number(reply.fields, "count");
        if (count > 10000)
            throw service::Error("invalid_response");
        reply.rows.resize(static_cast<size_t>(count));
        for (size_t i = 0; i < reply.rows.size(); ++i) {
            const auto prefix = "row" + std::to_string(i) + ".";
            for (const auto& [key, value] : reply.fields)
                if (key.starts_with(prefix))
                    reply.rows[i].emplace(key.substr(prefix.size()), value);
        }
        return reply;
    }

    inline std::string Uuid() {
        GUID value{};
        if (FAILED(CoCreateGuid(&value)))
            throw service::Error("crypto_unavailable");
        wchar_t text[40]{};
        if (!StringFromGUID2(value, text, 40))
            throw service::Error("crypto_unavailable");
        std::string result = Utf8(std::wstring_view(text + 1, 36));
        for (char& c : result)
            if (c >= 'A' && c <= 'F')
                c = static_cast<char>(c - 'A' + 'a');
        return result;
    }

    inline std::string Date(std::uint64_t seconds, bool detailed = false) {
        if (!seconds)
            return "—";
        if (seconds > 9999999999ULL)
            return "—";
        const auto ticks = (seconds + 11644473600ULL) * 10000000ULL;
        FILETIME utc{static_cast<DWORD>(ticks), static_cast<DWORD>(ticks >> 32)}, local{};
        SYSTEMTIME date{};
        if (!FileTimeToLocalFileTime(&utc, &local) || !FileTimeToSystemTime(&local, &date))
            return "—";
        char text[32]{};
        if (detailed)
            sprintf_s(text, "%02u.%02u.%04u %02u:%02u", date.wDay, date.wMonth, date.wYear, date.wHour, date.wMinute);
        else
            sprintf_s(text, "%02u.%02u.%04u", date.wDay, date.wMonth, date.wYear);
        return text;
    }

    inline constexpr wchar_t credential[] = L"SHRIMP_TOOLS/session/robrun-xt.trinketshop.net";

    inline std::string SavedSession() {
        PCREDENTIALW stored{};
        if (!CredReadW(credential, CRED_TYPE_GENERIC, 0, &stored))
            return {};

        struct Free {
            PCREDENTIALW value;

            ~Free() {
                if (value->CredentialBlob)
                    SecureZeroMemory(value->CredentialBlob, value->CredentialBlobSize);
                CredFree(value);
            }
        } free{stored};

        if (stored->CredentialBlobSize != 64 || !stored->CredentialBlob) {
            CredDeleteW(credential, CRED_TYPE_GENERIC, 0);
            return {};
        }
        std::string token(reinterpret_cast<const char*>(stored->CredentialBlob), stored->CredentialBlobSize);
        if (!service::IsHex(token)) {
            Clear(token);
            CredDeleteW(credential, CRED_TYPE_GENERIC, 0);
        }
        return token;
    }

    inline void ForgetSession() {
        CredDeleteW(credential, CRED_TYPE_GENERIC, 0);
    }

    inline void SaveSession(const std::string& token) {
        if (!service::IsHex(token))
            throw service::Error("invalid_response");
        CREDENTIALW value{};
        value.Type = CRED_TYPE_GENERIC;
        value.TargetName = const_cast<LPWSTR>(credential);
        value.CredentialBlobSize = static_cast<DWORD>(token.size());
        value.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(token.data()));
        value.Persist = CRED_PERSIST_LOCAL_MACHINE;
        if (!CredWriteW(&value, 0))
            throw service::Error("storage_unavailable");
    }

    inline std::string Error(const std::string& code) {
        static const Row messages{
            {"invalid_credentials", "Incorrect login or password."},
            {"unauthorized", "Your session has ended. Please sign in again."},
            {"login_limited", "Too many sign-in attempts. Try again in 15 minutes."},
            {"rate_limited", "Please wait a moment and try again."},
            {"network_unavailable", "Cannot reach the service. Check your connection."},
            {"tools_unavailable", "The service is temporarily unavailable."},
            {"service_unavailable", "The service is temporarily unavailable."},
            {"forbidden", "Only the owner can perform this action."},
            {"invalid_password", "Use a password between 15 and 128 characters."},
            {"invalid_username", "Login: 3–32 letters, digits, dots, hyphens or underscores."},
            {"username_exists", "This login already exists."},
            {"invalid_text", "Enter a short, single-line description."},
            {"invalid_status", "This operation is unavailable for the selected key."},
            {"not_found", "The record was not found. Refresh the list."},
            {"key_not_archived", "The original key is not in the archive. It cannot be recovered from its hash."},
            {"use_account_settings", "Use Account to change your own password. You cannot disable yourself."},
            {"storage_unavailable", "Windows could not save this session."},
            {"invalid_request", "Check the entered values and try again."}};
        const auto found = messages.find(code);
        return found == messages.end() ? "The request could not be completed. Please try again." : found->second;
    }
}
