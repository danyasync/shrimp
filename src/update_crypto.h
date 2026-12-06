#pragma once
#include "service_http.h"
#include <algorithm>
#include <charconv>

namespace updates {
    inline std::vector<unsigned char> Unhex(std::string_view s) {
        if (s.empty() || s.size() % 2 || s.find_first_not_of("0123456789abcdef") != s.npos)
            throw service::Error("invalid_update");
        std::vector<unsigned char> bytes;
        bytes.reserve(s.size() / 2);
        const auto digit = [](char c) {
            return c <= '9' ? c - '0' : c - 'a' + 10;
        };
        for (size_t i = 0; i < s.size(); i += 2)
            bytes.push_back(static_cast<unsigned char>(digit(s[i]) * 16 + digit(s[i + 1])));
        return bytes;
    }

    inline std::array<unsigned, 3> Version(std::string_view v) {
        std::array<unsigned, 3> result{};
        for (size_t i = 0; i < 3; ++i) {
            const auto end = i == 2 ? v.size() : v.find('.');
            if (end == v.npos || !end || end > 6 || (end > 1 && v[0] == '0'))
                throw service::Error("invalid_update");
            const auto part = v.substr(0, end);
            auto r = std::from_chars(part.data(), part.data() + part.size(), result[i]);
            if (r.ec != std::errc{} || r.ptr != part.data() + part.size())
                throw service::Error("invalid_update");
            v.remove_prefix(end + (i == 2 ? 0 : 1));
        }
        return result;
    }

    struct Manifest {
        std::string version, sha256, signature;
        std::uint64_t size{};
    };

    inline std::string Payload(const Manifest& m) {
        Version(m.version);
        if (!service::IsHex(m.sha256) || !m.size || m.size > 67108864)
            throw service::Error("invalid_update");
        return "STELLAR-LAUNCHER-1\n" + m.version + "\n" + std::to_string(m.size) + "\n" + m.sha256 + "\n";
    }

    struct Ecdsa {
        BCRYPT_ALG_HANDLE algorithm{};
        BCRYPT_KEY_HANDLE key{};

        Ecdsa() {
            if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) < 0)
                throw service::Error("crypto_unavailable");
        }

        ~Ecdsa() {
            if (key)
                BCryptDestroyKey(key);
            if (algorithm)
                BCryptCloseAlgorithmProvider(algorithm, 0);
        }

        Ecdsa(const Ecdsa&) = delete;

        void Import(std::vector<unsigned char>& bytes, bool secret = false) {
            if (BCryptImportKeyPair(algorithm,
                                    nullptr,
                                    secret ? BCRYPT_ECCPRIVATE_BLOB : BCRYPT_ECCPUBLIC_BLOB,
                                    &key,
                                    bytes.data(),
                                    ULONG(bytes.size()),
                                    0) < 0)
                throw service::Error("invalid_update");
        }

        std::vector<unsigned char> Export(bool secret = false) {
            DWORD n{};
            const auto type = secret ? BCRYPT_ECCPRIVATE_BLOB : BCRYPT_ECCPUBLIC_BLOB;
            if (BCryptExportKey(key, nullptr, type, nullptr, 0, &n, 0) < 0)
                throw service::Error("crypto_unavailable");
            std::vector<unsigned char> out(n);
            if (BCryptExportKey(key, nullptr, type, out.data(), n, &n, 0) < 0)
                throw service::Error("crypto_unavailable");
            return out;
        }
    };

    inline void Verify(const Manifest& m, std::string_view publicBlob) {
        auto bytes = Unhex(publicBlob), sig = Unhex(m.signature), hash = Unhex(service::Hash(Payload(m)));
        Ecdsa c;
        c.Import(bytes);
        if (sig.size() != 64 ||
            BCryptVerifySignature(c.key, nullptr, hash.data(), ULONG(hash.size()), sig.data(), ULONG(sig.size()), 0) <
                0)
            throw service::Error("invalid_update");
    }

    inline Manifest Decode(const service::Response& response, std::string_view publicBlob) {
        const auto f = service::Fields(response);
        if (f.at("code") != "launcher")
            throw service::Error("invalid_update");
        Manifest m{f.at("version"), f.at("sha256"), f.at("signature"), service::Number(f, "size")};
        Verify(m, publicBlob);
        return m;
    }

    inline std::string Encode(const Manifest& m) {
        return "STELLAR-1\ncode=launcher\nversion=" + m.version + "\nsha256=" + m.sha256 +
               "\nsize=" + std::to_string(m.size) + "\nsignature=" + m.signature + "\n";
    }
}
