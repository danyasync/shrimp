#include "service_http.h"
#include "update_crypto.h"
#include "update_trust.h"
#include "admin_keys.h"
#include <wincred.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>

namespace {
    constexpr wchar_t adminCredential[] = L"ROBRUN_XT/admin/robrun-xt.trinketshop.net";
    constexpr wchar_t pepperCredential[] = L"ROBRUN_XT/pepper/robrun-xt.trinketshop.net";
    constexpr wchar_t signingCredential[] = L"STELLAR/signing/launcher-v1";

    void SigningKey(updates::Ecdsa& crypto, bool create = false) {
        PCREDENTIALW saved{};
        if (CredReadW(signingCredential, CRED_TYPE_GENERIC, 0, &saved)) {
            std::vector<unsigned char> bytes(saved->CredentialBlob, saved->CredentialBlob + saved->CredentialBlobSize);
            SecureZeroMemory(saved->CredentialBlob, saved->CredentialBlobSize);
            CredFree(saved);

            struct Wipe {
                std::vector<unsigned char>& v;

                ~Wipe() {
                    SecureZeroMemory(v.data(), v.size());
                }
            } wipe{bytes};

            crypto.Import(bytes, true);
            return;
        }
        if (!create || GetLastError() != ERROR_NOT_FOUND)
            throw service::Error("Signing key unavailable on this owner PC");
        if (BCryptGenerateKeyPair(crypto.algorithm, &crypto.key, 256, 0) < 0 ||
            BCryptFinalizeKeyPair(crypto.key, 0) < 0)
            throw service::Error("Key generation failed");
        auto bytes = crypto.Export(true);
        CREDENTIALW c{};
        c.Type = CRED_TYPE_GENERIC;
        c.TargetName = const_cast<wchar_t*>(signingCredential);
        c.Persist = CRED_PERSIST_LOCAL_MACHINE;
        c.CredentialBlob = bytes.data();
        c.CredentialBlobSize = DWORD(bytes.size());
        const auto okay = CredWriteW(&c, 0);
        SecureZeroMemory(bytes.data(), bytes.size());
        if (!okay)
            throw service::Error("Cannot save signing key");
    }

    std::string Sign(const updates::Manifest& manifest) {
        updates::Ecdsa c;
        SigningKey(c);
        auto pub = c.Export();
        if (service::Hex(pub.data(), pub.size()) != updates::publicKey)
            throw service::Error("Signing key does not match pinned public key");
        auto hash = updates::Unhex(service::Hash(updates::Payload(manifest)));
        unsigned char signature[64]{};
        DWORD n{};
        if (BCryptSignHash(c.key, nullptr, hash.data(), DWORD(hash.size()), signature, 64, &n, 0) < 0 || n != 64)
            throw service::Error("Signing failed");
        return service::Hex(signature, 64);
    }

    std::string Secret(const wchar_t* name, bool create = false) {
        PCREDENTIALW c{};
        if (CredReadW(name, CRED_TYPE_GENERIC, 0, &c)) {
            std::string result(reinterpret_cast<char*>(c->CredentialBlob), c->CredentialBlobSize);
            SecureZeroMemory(c->CredentialBlob, c->CredentialBlobSize);
            CredFree(c);
            if (!service::IsHex(result))
                throw service::Error("Invalid stored administrator credential");
            return result;
        }
        if (!create || GetLastError() != ERROR_NOT_FOUND)
            throw service::Error("Run stellar-admin init-secrets on the owner PC first");
        unsigned char random[32]{};
        if (BCryptGenRandom(nullptr, random, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
            throw service::Error("Random generator failed");
        const auto value = service::Hex(random, 32);
        CREDENTIALW next{};
        next.Type = CRED_TYPE_GENERIC;
        next.TargetName = const_cast<wchar_t*>(name);
        next.CredentialBlobSize = DWORD(value.size());
        next.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(value.data()));
        next.Persist = CRED_PERSIST_LOCAL_MACHINE;
        if (!CredWriteW(&next, 0))
            throw service::Error("Credential Manager write failed");
        return value;
    }

    std::string Narrow(const std::wstring& w) {
        std::string s;
        for (auto c : w) {
            if (c > 127)
                throw service::Error("Expected an ASCII option");
            s += char(c);
        }
        return s;
    }
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc == 1 || (argc == 2 && (std::wstring(argv[1]) == L"help" || std::wstring(argv[1]) == L"--help")) ||
            (argc == 3 && std::wstring(argv[1]) == L"keys" && std::wstring(argv[2]) == L"help")) {
            admin_keys::Help();
            return 0;
        }
        if (argc == 3 && std::wstring(argv[1]) == L"keys" && std::wstring(argv[2]) == L"folder") {
            std::wcout << admin_keys::KeyRoot().wstring() << L'\n';
            return 0;
        }
        if (argc == 2 && std::wstring(argv[1]) == L"init-secrets") {
            Secret(adminCredential, true);
            Secret(pepperCredential, true);
            std::cout << "Administrator credentials are stored in Windows Credential Manager.\n";
            return 0;
        }
        if (argc == 2 && std::wstring(argv[1]) == L"secrets-json") {
            std::cout << "{\"ADMIN_TOKEN\":\"" << Secret(adminCredential) << "\",\"KEY_PEPPER\":\""
                      << Secret(pepperCredential) << "\"}";
            return 0;
        }
        if (argc < 3)
            throw service::Error("Use stellar-admin help for commands and examples");
        std::map<std::wstring, std::wstring> args;
        for (int i = 3; i < argc; i += 2) {
            if (i + 1 >= argc || !std::wstring(argv[i]).starts_with(L"--") ||
                !args.emplace(argv[i], argv[i + 1]).second)
                throw service::Error("Invalid arguments");
        }
        const auto get = [&](const wchar_t* key) {
            const auto i = args.find(key);
            if (i == args.end())
                throw service::Error("Missing required option");
            return i->second;
        };
        if (std::wstring(argv[1]) == L"signing" && std::wstring(argv[2]) == L"init") {
            if (args.size() != 2)
                throw service::Error("Use signing init --header PATH --worker PATH");
            updates::Ecdsa crypto;
            SigningKey(crypto, true);
            const auto bytes = crypto.Export();
            const auto value = service::Hex(bytes.data(), bytes.size());
            if (std::string(updates::publicKey).size() && value != updates::publicKey)
                throw service::Error("Refusing to replace an existing signing identity");
            std::ofstream header(std::filesystem::path(get(L"--header"))),
                worker(std::filesystem::path(get(L"--worker")));
            header << "#pragma once\nnamespace updates { inline constexpr char publicKey[]=\"" << value << "\"; }\n";
            worker << "export const launcherPublicKey='04" << service::Hex(bytes.data() + 8, 64) << "';\n";
            if (!header || !worker)
                throw service::Error("Cannot write public verification files");
            std::cout
                << "Public verification files saved. Private signing key remains in Windows Credential Manager.\n";
            return 0;
        }
        const std::wstring group = argv[1], action = argv[2];
        const auto token = Secret(adminCredential);
        service::Response response;
        if (group == L"keys")
            return admin_keys::Run(action, args, token);
        else if (group == L"launcher" && action == L"publish") {
            const auto file = std::filesystem::path(get(L"--file"));
            const auto version = Narrow(get(L"--version"));
            updates::Version(version);
            if (args.size() != 2 || std::filesystem::file_size(file) > 67108864)
                throw service::Error("Invalid launcher arguments");
            DWORD unused{};
            const auto n = GetFileVersionInfoSizeW(file.c_str(), &unused);
            std::vector<unsigned char> metadata(n);
            VS_FIXEDFILEINFO* info{};
            UINT length{};
            if (!n || !GetFileVersionInfoW(file.c_str(), 0, n, metadata.data()) ||
                !VerQueryValueW(metadata.data(), L"\\", reinterpret_cast<void**>(&info), &length) ||
                length < sizeof(*info) || info->dwSignature != VS_FFI_SIGNATURE || info->dwFileType != VFT_APP)
                throw service::Error("Launcher version resource is missing");
            const auto compiled = std::to_string(HIWORD(info->dwProductVersionMS)) + "." +
                                  std::to_string(LOWORD(info->dwProductVersionMS)) + "." +
                                  std::to_string(HIWORD(info->dwProductVersionLS));
            if (compiled != version || LOWORD(info->dwProductVersionLS))
                throw service::Error("Requested version differs from the EXE version");
            std::ifstream input(file, std::ios::binary);
            if (!input)
                throw service::Error("Cannot open launcher");
            std::string bytes((std::istreambuf_iterator<char>(input)), {});
            if (input.bad() || bytes.empty())
                throw service::Error("Cannot read launcher");
            updates::Manifest m{version, service::Hash(bytes), {}, bytes.size()};
            m.signature = Sign(m);
            updates::Verify(m, updates::publicKey);
            const auto headers = L"X-Stellar-Version: " + service::Wide(m.version) + L"\r\nX-Stellar-Sha256: " +
                                 service::Wide(m.sha256) + L"\r\nX-Stellar-Signature: " + service::Wide(m.signature) +
                                 L"\r\n";
            response = service::Request(L"PUT", L"/admin/launcher", token, {}, bytes, 16384, headers);
        } else if (group == L"release" && action == L"publish") {
            const auto file = std::filesystem::path(get(L"--file"));
            const auto version = get(L"--version"), build = get(L"--game-build");
            if (args.size() != 3 || version.find_first_not_of(L"0123456789.") != std::wstring::npos ||
                build.find_first_not_of(L"0123456789") != std::wstring::npos ||
                std::filesystem::file_size(file) > 67108864)
                throw service::Error("Invalid release arguments");
            std::ifstream input(file, std::ios::binary);
            if (!input)
                throw service::Error("Cannot open release");
            std::string bytes((std::istreambuf_iterator<char>(input)), {});
            if (input.bad() || bytes.empty())
                throw service::Error("Cannot read release");
            const auto sha = service::Hash(bytes);
            const auto headers = L"X-Stellar-Version: " + version + L"\r\nX-Stellar-Game-Build: " + build +
                                 L"\r\nX-Stellar-Sha256: " + service::Wide(sha) + L"\r\n";
            response = service::Request(L"PUT", L"/admin/releases", token, {}, bytes, 16384, headers);
        } else
            throw service::Error("Unknown command");
        const auto fields = service::Fields(response);
        for (const auto& [k, v] : fields)
            std::cout << k << "=" << v << '\n';
        return 0;
    } catch (const service::Error& e) {
        const std::map<std::string, std::string> messages{
            {"not_found", "No matching license. Check the key or ID."},
            {"ambiguous_id", "More than one license matches this ID prefix. Use the complete ID."},
            {"invalid_reason", "Provide a single-line revocation reason, 1 to 160 characters."},
            {"invalid_request", "Invalid parameters. Run stellar-admin help for examples."},
            {"unauthorized", "The server rejected the owner credential on this PC."},
            {"rate_limited", "Too many requests. Wait a minute and retry."}};
        std::cerr << "STELLAR admin: " << (messages.contains(e.code) ? messages.at(e.code) : e.what()) << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "STELLAR admin: " << e.what() << '\n';
        return 1;
    }
}
