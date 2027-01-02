#pragma once

#include "utils/crypto.h"
#include <qinmo/tool/Optional.h>
#include <array>
#include <cstdint>
#include <string>

namespace my
{

struct User
{
    std::int64_t id{};
    std::string email;
    std::string password_hash;
    std::int64_t created_at{};
    std::int64_t update_at{};
};

struct UserSession
{
    std::int64_t id{};
    std::int64_t user_id{};
    std::array<std::uint8_t, crypto::Sha256Size> token_hash{};
    std::int64_t created_at{};
    std::int64_t last_active_at{};
    std::int64_t expires_at{};
    qinmo::Optional<std::int64_t> revoked_at;
};

} // namespace my
