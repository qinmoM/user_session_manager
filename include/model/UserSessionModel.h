#pragma once

#include "model/entity/Entity.h"
#include "crypto.h"

namespace my
{

class UserSessionModel
{
public:
    bool insert(const User& user, UserSession& session, std::string& tokenBase64URL)
    {
        // get session token
        std::string token = get_rand_bytes(32);
        if (token.empty())
            return false;

        tokenBase64URL = base64url_encode_t(token);

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn || !conn->transaction())
            return false;

        std::string sql = "select count(*) from user_sessions where user_id = " + std::to_string(user.id) + " and revoked_at is null and expires_at > current_timestamp;";
        conn->execute(sql);
        auto res = conn->getResult();
        while (res->next())
        {
            res->getString();
        }

        sql = "insert into user_sessions (user_id, token_hash, expires_at) values ("
            + std::to_string(user.id) + ", " + sha256_t(token) + ", datetime('now', '+2 hours'));";
        conn->execute(sql);
    }
};
} // namespace my
