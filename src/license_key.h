#pragma once
#include <string>
#include <string_view>
#include "service_http.h"

namespace licensing {
    inline constexpr std::string_view keyAlphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

    inline std::string NormalizeKey(std::string_view input) {
        if (input.size() == 72 && input.starts_with("STELLAR-") && service::IsHex(std::string(input.substr(8))))
            return std::string(input);
        std::string raw;
        for (char c : input) {
            if (c == '-' || c == ' ' || c == '\t' || c == '\r' || c == '\n')
                continue;
            if (c >= 'a' && c <= 'z')
                c = char(c - 'a' + 'A');
            if (keyAlphabet.find(c) == std::string_view::npos)
                throw service::Error("invalid_key");
            raw += c;
        }
        if (raw.size() != 16)
            throw service::Error("invalid_key");
        return raw.substr(0, 4) + "-" + raw.substr(4, 4) + "-" + raw.substr(8, 4) + "-" + raw.substr(12, 4);
    }
}
