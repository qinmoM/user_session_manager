#pragma once

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <argon2.h>
#include <qinmo/tool/StringView.h>
#include <limits>

namespace my::crypto
{

/// @brief get `byte`-byte crypto rand string
/// @return return empty string on failed
inline std::string get_rand_bytes(std::size_t byte)
{
    if (0 == byte)
        return std::string();

    std::string out(byte, '\0');
    if (1 != RAND_bytes(reinterpret_cast<unsigned char*>(&out[0]), out.size()))
        return std::string();

    return out;
}



constexpr uint32_t Sha256Size = 32;

/// @brief calculate SHA-256
/// @return returns a 32-byte SHA-256 result on success; otherwise returns an empty string
inline std::string sha256(qinmo::StringView sv)
{
    std::string res(Sha256Size, '\0');
    std::size_t digest_size = 0;
    int ret = EVP_Q_digest(NULL, "SHA256", NULL, sv.data(), sv.size(), reinterpret_cast<unsigned char*>(&res[0]), &digest_size);
    if (1 != ret || Sha256Size != digest_size)
        return std::string();

    return res;
}
/// @brief calculate SHA-256
/// @throw throw runtime on failed
inline std::string sha256_t(qinmo::StringView sv)
{
    std::string res = sha256(sv);
    if (res.empty())
        throw std::runtime_error("sha256 failed");

    return res;
}



/// @brief generate RFC4122 UUID v4 with lower case
/// @return returns a 36-byte UUID on success; otherwise returns an empty string
inline std::string uuid_v4()
{
    static const char hex[] = "0123456789abcdef";
    unsigned char bytes[16];

    if (1 != RAND_bytes(bytes, static_cast<int>(sizeof(bytes))))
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
/// @brief generate RFC4122 UUID v4 with lower case
/// @throw throw runtime_error on failed
inline std::string uuid_v4_t()
{
    std::string res = uuid_v4();
    if (res.empty())
        throw std::runtime_error("uuid_v4 failed");

    return res;
}



/// @brief encode PHC use Argon2id hash
/// @return returns a 32-byte argon2id hash string on success; otherwise returns an empty string
inline std::string argon2id_encoded(qinmo::StringView password)
{
    constexpr uint32_t memory = 65536;  // 64MiB
    constexpr uint32_t turn = 3;        // 3 turn
    constexpr uint32_t parallel = 4;    // 4 parallel
    constexpr uint32_t salt_len = 16;   // salt = 16-byte
    constexpr uint32_t hash_len = 32;   // output 32-byte

    char buf[256];
    unsigned char salt[salt_len];

    if (1 != RAND_bytes(salt, static_cast<int>(sizeof(salt))) || ARGON2_OK != argon2id_hash_encoded(
            turn, memory, parallel,
            password.data(), password.size(),
            salt, salt_len, hash_len, buf, sizeof(buf)
        ))
        return std::string();

    return std::string(buf);
}
/// @brief encode PHC use Argon2id hash
/// @throw throw runtime_error on failed
inline std::string argon2id_encoded_t(qinmo::StringView password)
{
    std::string res = argon2id_encoded(password);
    if (res.empty())
        throw std::runtime_error("argon2id_encoded failed");

    return res;
}

/// @brief verify `password`'s Argon2id hash and `encoded_hash`
/// @return returns true on success; otherwise returns false
inline bool argon2id_verify(const std::string& encoded_hash, qinmo::StringView password)
{
    return ARGON2_OK == ::argon2id_verify(encoded_hash.c_str(), password.data(), password.size());
}
/// @brief verify `password`'s Argon2id hash and `encoded_hash`
/// @throw throw runtime_error on failed
inline bool argon2id_verify_t(const std::string& encoded_hash, qinmo::StringView password)
{
    int ret = ::argon2id_verify(encoded_hash.c_str(), password.data(), password.size());
    if (ARGON2_OK == ret)
        return true;

    if (ARGON2_VERIFY_MISMATCH == ret)
        return false;

    throw std::runtime_error("argon2id_verify failed");
}




inline bool base64url_encode(qinmo::StringView bytes, std::string& output)
{
    if (bytes.empty())
    {
        output.clear();
        return true;
    }

    // EVP_EncodeBlock takes an int and returns the encoded length as an int.
    constexpr std::size_t max_input = (std::numeric_limits<int>::max() / 4) * 3;
    if (bytes.size() > max_input)
        return false;

    const std::size_t encoded_size = 4 * ((bytes.size() + 2) / 3);
    std::string encoded(encoded_size + 1, '\0'); // OpenSSL writes a trailing NUL.

    const int written = EVP_EncodeBlock(
        reinterpret_cast<unsigned char*>(&encoded[0]),
        reinterpret_cast<const unsigned char*>(bytes.data()),
        static_cast<int>(bytes.size())
    );
    if (written != static_cast<int>(encoded_size))
        return false;

    encoded.resize(encoded_size);

    while (encoded.back() == '=')
        encoded.pop_back();

    for (char& c : encoded)
    {
        if (c == '+')
            c = '-';
        else if (c == '/')
            c = '_';
    }

    output = std::move(encoded);
    return true;
}
/// @brief convert to base64URL
/// @throw throw length_error and runtime_error
inline std::string base64url_encode_t(qinmo::StringView bytes)
{
    if (bytes.empty())
        return {};

    // EVP_EncodeBlock takes an int and returns the encoded length as an int.
    constexpr std::size_t max_input = (std::numeric_limits<int>::max() / 4) * 3;
    if (bytes.size() > max_input)
        throw std::length_error("Base64url input is too large");

    const std::size_t encoded_size = 4 * ((bytes.size() + 2) / 3);
    std::string encoded(encoded_size + 1, '\0'); // OpenSSL writes a trailing NUL.

    const int written = EVP_EncodeBlock(
        reinterpret_cast<unsigned char*>(&encoded[0]),
        reinterpret_cast<const unsigned char*>(bytes.data()),
        static_cast<int>(bytes.size())
    );
    if (written != static_cast<int>(encoded_size))
        throw std::runtime_error("Base64url encoding failed");

    encoded.resize(encoded_size);

    while (encoded.back() == '=')
        encoded.pop_back();

    for (char& c : encoded)
    {
        if (c == '+')
            c = '-';
        else if (c == '/')
            c = '_';
    }

    return encoded;
}

inline bool base64url_decode(qinmo::StringView encoded, std::string& output, bool autoCheck = true)
{
    if (encoded.empty())
    {
        output.clear();
        return true;
    }

    const std::size_t remainder = encoded.size() % 4;
    if (remainder == 1)
        return false;

    const std::size_t padding = (4 - remainder) % 4;
    constexpr std::size_t max_input = std::numeric_limits<int>::max();
    if (encoded.size() > max_input - padding)
        return false;

    std::string base64(encoded.data(), encoded.size());
    for (char& c : base64)
    {
        if (c == '-')
            c = '+';
        else if (c == '_')
            c = '/';
        else if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
            return false;
    }
    base64.append(padding, '=');

    // EVP_DecodeBlock counts the bytes corresponding to padding.
    std::string bytes(3 * (base64.size() / 4), '\0');
    const int written = EVP_DecodeBlock(
        reinterpret_cast<unsigned char*>(&bytes[0]),
        reinterpret_cast<const unsigned char*>(base64.data()),
        static_cast<int>(base64.size())
    );
    if (written < 0 || static_cast<std::size_t>(written) != bytes.size())
        return false;

    bytes.resize(bytes.size() - padding);

    // Reject alternate spellings with nonzero unused bits.
    if (autoCheck && base64url_encode_t(bytes) != encoded)
        return false;

    output = std::move(bytes);
    return true;
}
/// @brief decode base64URL string
/// @throw throw invalid_argument and length_error
inline std::string base64url_decode_t(qinmo::StringView encoded)
{
    if (encoded.empty())
        return {};

    const std::size_t remainder = encoded.size() % 4;
    if (remainder == 1)
        throw std::invalid_argument("Invalid Base64url length");

    const std::size_t padding = (4 - remainder) % 4;
    constexpr std::size_t max_input = std::numeric_limits<int>::max();
    if (encoded.size() > max_input - padding)
        throw std::length_error("Base64url input is too large");

    std::string base64(encoded.data(), encoded.size());
    for (char& c : base64)
    {
        if (c == '-')
            c = '+';
        else if (c == '_')
            c = '/';
        else if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
            throw std::invalid_argument("Invalid Base64url character");
    }
    base64.append(padding, '=');

    // EVP_DecodeBlock counts the bytes corresponding to padding.
    std::string bytes(3 * (base64.size() / 4), '\0');
    const int written = EVP_DecodeBlock(
        reinterpret_cast<unsigned char*>(&bytes[0]),
        reinterpret_cast<const unsigned char*>(base64.data()),
        static_cast<int>(base64.size())
    );
    if (written < 0 || static_cast<std::size_t>(written) != bytes.size())
        throw std::invalid_argument("Invalid Base64url encoding");

    bytes.resize(bytes.size() - padding);

    // Reject alternate spellings with nonzero unused bits.
    if (base64url_encode_t(bytes) != encoded)
        throw std::invalid_argument("Non-canonical Base64url encoding");

    return bytes;
}

} // namespace my::crypto
