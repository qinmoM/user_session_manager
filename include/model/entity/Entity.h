#pragma once

#include "qinmo/tool/Optional.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>

struct User
{
    std::int64_t id{};
    std::string email;
    std::string password_hash;
    std::string created_at;
    std::string update_at;
};

struct UserSession
{
    std::int64_t id{};
    std::int64_t user_id{};
    std::array<std::uint8_t, 32> token_hash{};
    std::string created_at;
    std::string last_active_at;
    std::string expires_at;
    qinmo::Optional<std::string> revoked_at;
};
