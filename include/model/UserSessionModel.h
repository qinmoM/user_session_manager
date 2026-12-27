#pragma once

#include "model/entity/Entity.h"
#include "crypto.h"

namespace my
{

class UserSessionModel
{
public:
    bool findById(std::uint64_t id, UserSession& session)
    {
        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const std::string sql =
            "select id, user_id, token_hash, created_at, last_active_at, expires_at, revoked_at "
            "from user_sessions where id = ? limit 1;";

        if (!conn->execute(sql, { std::to_string(id) }))
            return false;

        auto result = conn->getResult();
        if (!result || !result->next())
            return false;

        UserSession found;
        if (!readSession(*result, found))
            return false;

        session = std::move(found);
        return true;
    }

    /// @param tokenHash the raw 32-byte SHA-256 value, not its hexadecimal text
    bool findByTokenHash(qinmo::StringView tokenHash, UserSession& session, bool& isNonExists)
    {
        if (tokenHash.size() != session.token_hash.size())
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const std::string sql =
            "SELECT id, user_id, token_hash, created_at, last_active_at, expires_at, revoked_at "
            "FROM user_sessions WHERE token_hash = CAST(? AS BLOB) LIMIT 1;";

        if (!conn->execute(sql, { SqliteConn::Parameter::blob(tokenHash.data(), tokenHash.size()) }))
            return false;

        auto result = conn->getResult();
        if (!result)
            return false;

        if (!result->next())
        {
            isNonExists = true;
            return false;
        }

        UserSession found;
        if (!readSession(*result, found))
            return false;

        session = std::move(found);
        return true;
    }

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

    /// @param tokenHash raw 32-byte SHA-256 value
    /// @return true if the update succeeds, including an absent or already revoked session
    bool revokeByTokenHash(qinmo::StringView tokenHash)
    {
        if (tokenHash.size() != 32)
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const std::string sql =
            "UPDATE user_sessions SET revoked_at = CURRENT_TIMESTAMP "
            "WHERE token_hash = CAST(? AS BLOB) AND revoked_at IS NULL;";

        return conn->execute(sql, { SqliteConn::Parameter::blob(tokenHash.data(), tokenHash.size()) });
    }

private:
    static bool parseId(const std::string& text, std::int64_t& id)
    {
        if (text.empty())
            return false;

        const std::uint64_t maxValue = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
        std::uint64_t parsed = 0;

        for (const char ch : text)
        {
            if (ch < '0' || ch > '9')
                return false;

            const std::uint64_t digit = static_cast<std::uint64_t>(ch - '0');
            if (parsed > (maxValue - digit) / 10)
                return false;

            parsed = parsed * 10 + digit;
        }

        id = static_cast<std::int64_t>(parsed);
        return true;
    }

    static bool readSession(SqliteConn::Result& result, UserSession& session)
    {
        const auto id = result.getString();
        const auto userId = result.getString();
        const auto tokenHash = result.getString();
        const auto createdAt = result.getString();
        const auto lastActiveAt = result.getString();
        const auto expiresAt = result.getString();
        const auto revokedAt = result.getString();

        if (!id || !userId || !tokenHash || !createdAt || !lastActiveAt || !expiresAt ||
            tokenHash->size() != session.token_hash.size())
        {
            return false;
        }

        UserSession found;
        if (!parseId(*id, found.id) || !parseId(*userId, found.user_id))
            return false;

        std::copy(tokenHash->begin(), tokenHash->end(), found.token_hash.begin());
        found.created_at = *createdAt;
        found.last_active_at = *lastActiveAt;
        found.expires_at = *expiresAt;
        found.revoked_at = revokedAt;
        session = std::move(found);
        return true;
    }
};
} // namespace my
