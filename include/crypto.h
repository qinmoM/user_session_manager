#pragma once

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <qinmo/tool/StringView.h>

namespace my
{
/// @brief calculate SHA-256
/// @return returns a 32-byte SHA-256 result on success; otherwise returns an empty string
inline std::string sha256(qinmo::StringView sv)
{
    std::string res(36, '\0');
    std::size_t digest_size = 0;
    int ret = EVP_Q_digest(NULL, "SHA256", NULL, sv.data(), sv.size(), reinterpret_cast<unsigned char*>(res.data()), &digest_size);
    if (1 != ret || 32 != digest_size)
        return std::string();

    return res;
}


/// @brief generate RFC4122 UUID v4 with lower case
/// @return returns a 36-byte UUID on success; otherwise returns an empty string
inline std::string uuid_v4()
{
    static const char hex[] = "0123456789abcdef";
    unsigned char bytes[16];

    if (RAND_bytes(bytes, static_cast<int>(sizeof(bytes))) != 1)
        return std::string();

    bytes[6] = (bytes[6] & 0x0f) | 0x40;    // Version 4
    bytes[8] = (bytes[8] & 0x3f) | 0x80;    // RFC UUID variant

    std::string res(36, '\0');
    size_t pos = 0;
    for (size_t i = 0; i < sizeof(bytes); ++i)
    {
        if (i == 4 || i == 6 || i == 8 || i == 10)
            res[pos++] = '-';

        res[pos++] = hex[bytes[i] >> 4];
        res[pos++] = hex[bytes[i] & 0x0f];
    }

    return res;
}
} // namespace my
