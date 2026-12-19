#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace koko::radio {
// Minimum WPA2 personal for the first radio slice; no open/WEP or persisted profiles.
inline bool validCredentials(const char* ssid, std::size_t ssidSize,
                             const char* pass, std::size_t passSize) noexcept {
    if (!ssid || !pass || !ssidSize || ssidSize > 32 || passSize < 8 || passSize > 63)
        return false;
    for (std::size_t i = 0; i < ssidSize; ++i)
        if (!ssid[i]) return false;
    for (std::size_t i = 0; i < passSize; ++i)
        if (static_cast<unsigned char>(pass[i]) < 32 || static_cast<unsigned char>(pass[i]) > 126)
            return false;
    return true;
}
}
