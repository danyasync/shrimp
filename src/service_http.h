#pragma once
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <array>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <functional>

namespace service {
    inline constexpr wchar_t origin[] = L"https://robrun-xt.trinketshop.net";

    struct Error : std::runtime_error {
        std::string code;
        DWORD windowsCode{};
        const char* operation{};

        Error(std::string c, DWORD value = 0, const char* step = "")
            : std::runtime_error(c), code(std::move(c)), windowsCode(value), operation(step) {}
    };

    inline Error SystemError(const char* code, const char* operation) {
        const DWORD value = GetLastError();
        return Error(code, value, operation);
    }

    inline std::wstring Wide(std::string_view s) {
        return {s.begin(), s.end()};
    }

    inline std::string Hex(const unsigned char* bytes, size_t n) {
        constexpr char hex[] = "0123456789abcdef";
        std::string s;
        for (size_t i = 0; i < n; ++i) {
            s += hex[bytes[i] >> 4];
            s += hex[bytes[i] & 15];
        }
        return s;
    }

    inline std::string Hash(std::string_view s) {
        BCRYPT_ALG_HANDLE p{};
        BCRYPT_HASH_HANDLE h{};
        if (BCryptOpenAlgorithmProvider(&p, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
            throw Error("crypto_unavailable");

        struct Cleanup {
            BCRYPT_ALG_HANDLE p;
            BCRYPT_HASH_HANDLE& h;

            ~Cleanup() {
                if (h)
                    BCryptDestroyHash(h);
                BCryptCloseAlgorithmProvider(p, 0);
            }
        } cleanup{p, h};

        unsigned char digest[32]{};
        if (BCryptCreateHash(p, &h, nullptr, 0, nullptr, 0, 0) < 0 ||
            BCryptHashData(h, reinterpret_cast<PUCHAR>(const_cast<char*>(s.data())), ULONG(s.size()), 0) < 0 ||
            BCryptFinishHash(h, digest, 32, 0) < 0)
            throw Error("crypto_unavailable");
        return Hex(digest, 32);
    }

    struct Handle {
        HINTERNET h{};

        explicit Handle(HINTERNET v) : h(v) {}

        ~Handle() {
            if (h)
                WinHttpCloseHandle(h);
        }

        operator HINTERNET() const {
            return h;
        }

        Handle(const Handle&) = delete;
    };

    struct Response {
        DWORD status{};
        std::vector<char> bytes;
    };

    inline Response Request(const wchar_t* method,
                            const std::wstring& path,
                            const std::string& token = {},
                            const std::string& device = {},
                            std::string_view body = {},
                            size_t limit = 16384,
                            const std::wstring& extraHeaders = {},
                            const std::function<void(size_t)>& progress = {}) {
        for (const auto* s : {&token, &device})
            if (!s->empty() && (s->size() != 64 || s->find_first_not_of("0123456789abcdef") != std::string::npos))
                throw Error("license_required");
        Handle http(WinHttpOpen(
            L"STELLAR/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!http.h)
            throw SystemError("network_unavailable", "WinHttpOpen");
        BOOL fastFallback = TRUE;
        if (!WinHttpSetOption(http, WINHTTP_OPTION_IPV6_FAST_FALLBACK, &fastFallback, sizeof(fastFallback))) {
            const DWORD error = GetLastError();
            if (error != ERROR_WINHTTP_INVALID_OPTION && error != ERROR_INVALID_PARAMETER &&
                error != ERROR_NOT_SUPPORTED)
                throw Error("network_unavailable", error, "EnableIpv6FastFallback");
        }
        if (!WinHttpSetTimeouts(http, 10000, 10000, 15000, 15000))
            throw SystemError("network_unavailable", "WinHttpSetTimeouts");
        Handle connection(WinHttpConnect(http, L"robrun-xt.trinketshop.net", INTERNET_DEFAULT_HTTPS_PORT, 0));
        if (!connection.h)
            throw SystemError("network_unavailable", "WinHttpConnect");
        Handle request(WinHttpOpenRequest(connection,
                                          method,
                                          path.c_str(),
                                          nullptr,
                                          WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES,
                                          WINHTTP_FLAG_SECURE));
        if (!request.h)
            throw SystemError("network_unavailable", "WinHttpOpenRequest");
        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        if (!WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy)))
            throw SystemError("network_unavailable", "WinHttpSetOption");
        std::wstring headers =
            L"Content-Type: application/x-www-form-urlencoded\r\nCache-Control: no-store\r\n" + extraHeaders;
        if (!token.empty())
            headers += L"Authorization: Bearer " + Wide(token) + L"\r\n";
        if (!device.empty())
            headers += L"X-Stellar-Device: " + Wide(device) + L"\r\n";
        if (body.size() > 67108864)
            throw Error("request_too_large");
        if (!WinHttpSendRequest(request,
                                headers.c_str(),
                                DWORD(headers.size()),
                                body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data()),
                                DWORD(body.size()),
                                DWORD(body.size()),
                                0))
            throw SystemError("network_unavailable", "WinHttpSendRequest");
        if (!WinHttpReceiveResponse(request, nullptr))
            throw SystemError("network_unavailable", "WinHttpReceiveResponse");
        Response result;
        DWORD size = sizeof(result.status);
        if (!WinHttpQueryHeaders(request,
                                 WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX,
                                 &result.status,
                                 &size,
                                 WINHTTP_NO_HEADER_INDEX))
            throw SystemError("invalid_response", "WinHttpQueryHeaders");
        std::array<char, 16384> buffer{};
        DWORD read{};
        const auto deadline = GetTickCount64() + 120000;
        do {
            if (GetTickCount64() > deadline)
                throw Error("network_unavailable", ERROR_WINHTTP_TIMEOUT, "ReadDeadline");
            if (!WinHttpReadData(request, buffer.data(), DWORD(buffer.size()), &read))
                throw SystemError("network_unavailable", "WinHttpReadData");
            if (result.bytes.size() + read > limit)
                throw Error("invalid_response");
            result.bytes.insert(result.bytes.end(), buffer.data(), buffer.data() + read);
            if (progress)
                progress(result.bytes.size());
        } while (read);
        return result;
    }

    inline std::map<std::string, std::string> Fields(const Response& r, size_t limit = 16384) {
        const std::string text(r.bytes.begin(), r.bytes.end());
        if (!text.starts_with("STELLAR-1\n") || text.size() > limit)
            throw Error("service_unavailable");
        std::map<std::string, std::string> fields;
        size_t at = 10;
        while (at < text.size()) {
            const auto end = text.find('\n', at);
            if (end == std::string::npos)
                throw Error("invalid_response");
            const auto line = text.substr(at, end - at);
            const auto eq = line.find('=');
            if (eq == std::string::npos || eq == 0 || !fields.emplace(line.substr(0, eq), line.substr(eq + 1)).second)
                throw Error("invalid_response");
            at = end + 1;
        }
        if (!fields.contains("code"))
            throw Error("invalid_response");
        if (r.status != 200)
            throw Error(fields.at("code"));
        return fields;
    }

    inline std::uint64_t Number(const std::map<std::string, std::string>& f, const char* key) {
        const auto it = f.find(key);
        if (it == f.end() || it->second.empty() || it->second.size() > 16 ||
            it->second.find_first_not_of("0123456789") != std::string::npos)
            throw Error("invalid_response");
        return std::stoull(it->second);
    }

    inline bool IsHex(const std::string& s) {
        return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string::npos;
    }
}
