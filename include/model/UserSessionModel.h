#pragma once

#include "model/entity/Entity.h"
#include "crypto.h"

namespace my
{

class UserSessionModel
{
public:
    /// @note need user_id, token_hash
    bool insert(UserSession& session, int& activeSessionNum)
    {
        if (session.token_hash.empty())
            return false;

        // obtain connection
        auto conn = SqlitePool::getInstance().borrow();
        if (!conn || !conn->transaction())
            return false;

        auto rollback = [&]()
        {
            if (!conn->rollback())
                conn->close();

            return false;
        };

        // obtain user's infomation
        const std::string countSql = "select count(*) from user_sessions where user_id = ? "
            "and revoked_at is null and expires_at > current_timestamp;";

        if (!conn->execute(countSql, { std::to_string(session.user_id) }))
            return rollback();

        auto res = conn->getResult();
        if (!res || !res->next())
            return rollback();

        // Apply any active-session count limit here, if required.
        const auto activeSessionCount = res->getString();
        res.reset();

        if (!activeSessionCount)
            return rollback();

        // insert data
        const std::string tokenHash(reinterpret_cast<const char*>(session.token_hash.data()), session.token_hash.size());
        const std::string insertSql = "INSERT INTO user_sessions (user_id, token_hash, expires_at) "
            "VALUES (?, CAST(? AS BLOB), datetime('now', '+2 hours'));";

        if (!conn->execute(insertSql, { std::to_string(session.user_id), tokenHash }))
            return rollback();

        if (!conn->commit())
            return rollback();

        activeSessionNum = std::stoi(*activeSessionCount);
        return true;
    }
};
} // namespace my
