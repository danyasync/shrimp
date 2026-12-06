#include "admin/api.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

using namespace shrimp_tools;

std::string ReadCredential(const wchar_t* target) {
    PCREDENTIALW value{};
    if (!CredReadW(target, CRED_TYPE_GENERIC, 0, &value))
        return {};

    struct Free {
        PCREDENTIALW value;

        ~Free() {
            if (value->CredentialBlob)
                SecureZeroMemory(value->CredentialBlob, value->CredentialBlobSize);
            CredFree(value);
        }
    } free{value};

    if (value->CredentialBlobSize != 64 || !value->CredentialBlob)
        throw service::Error("Invalid stored administrator credential");
    return std::string(reinterpret_cast<const char*>(value->CredentialBlob), value->CredentialBlobSize);
}

void WriteCredential(const wchar_t* target, const std::string& secret) {
    CREDENTIALW value{};
    value.Type = CRED_TYPE_GENERIC;
    value.TargetName = const_cast<LPWSTR>(target);
    value.CredentialBlobSize = static_cast<DWORD>(secret.size());
    value.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(secret.data()));
    value.Persist = CRED_PERSIST_LOCAL_MACHINE;
    if (!CredWriteW(&value, 0))
        throw service::Error("storage_unavailable");
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc < 2)
            throw service::Error("usage: vault-secret | user LOGIN | import DIRECTORY | signin LOGIN");
        const std::wstring mode = argv[1];
        if (mode == L"vault-secret") {
            constexpr wchar_t target[] = L"SHRIMP_TOOLS/vault/robrun-xt.trinketshop.net";
            auto key = ReadCredential(target);
            if (key.empty()) {
                unsigned char bytes[32]{};
                if (BCryptGenRandom(nullptr, bytes, 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
                    throw service::Error("crypto_unavailable");
                key = service::Hex(bytes, 32);
                SecureZeroMemory(bytes, sizeof(bytes));
                WriteCredential(target, key);
            }
            if (!service::IsHex(key))
                throw service::Error("invalid_saved_secret");
            std::cout << key << '\n';
            Clear(key);
            return 0;
        }
        if (mode == L"signin" && argc == 3) {
            std::string pass;
            std::getline(std::cin, pass);
            auto result = Call(
                L"POST", L"/tools/login", {}, {{"username", Utf8(argv[2])}, {"password", pass}, {"remember", "1"}});
            Clear(pass);
            auto session = Get(result.fields, "token");
            SaveSession(session);
            Clear(session);
            std::cout << "Owner session saved in Windows Credential Manager.\n";
            return 0;
        }
        auto admin = ReadCredential(L"ROBRUN_XT/admin/robrun-xt.trinketshop.net");
        if (!service::IsHex(admin))
            throw service::Error("missing_admin_credential");
        if (mode == L"user" && argc == 3) {
            std::string pass;
            std::getline(std::cin, pass);
            Call(L"POST",
                 L"/admin/tools/users",
                 admin,
                 {{"username", Utf8(argv[2])}, {"password", pass}, {"role", "owner"}});
            Clear(pass);
            std::cout << "Owner account created.\n";
        } else if (mode == L"import" && argc == 3) {
            std::set<std::string> seen;
            size_t imported = 0, missing = 0;
            for (const auto& file : std::filesystem::recursive_directory_iterator(argv[2]))
                if (file.is_regular_file() && file.path().filename() == L"batch.txt") {
                    std::ifstream input(file.path());
                    std::string line;
                    while (std::getline(input, line))
                        if (line.starts_with("key")) {
                            const auto eq = line.find('=');
                            if (eq == std::string::npos)
                                continue;
                            std::istringstream fields(line.substr(eq + 1));
                            std::string id, key;
                            fields >> id >> key;
                            if (id.size() != 36 || key.empty() || !seen.insert(id).second)
                                continue;
                            try {
                                Call(L"POST", L"/admin/tools/import", admin, {{"id", id}, {"key", key}});
                                ++imported;
                            } catch (const service::Error& e) {
                                if (e.code == "not_found")
                                    ++missing;
                                else
                                    throw;
                            }
                            Clear(key);
                            Clear(line);
                        }
                }
            std::cout << "Archived " << imported << " existing keys; " << missing << " deleted records skipped.\n";
        } else
            throw service::Error("invalid_setup_arguments");
        Clear(admin);
        return 0;
    } catch (const service::Error& e) {
        std::cerr << "Setup: " << e.code << '\n';
        return 1;
    } catch (...) {
        std::cerr << "Setup failed.\n";
        return 1;
    }
}
