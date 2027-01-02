#pragma once

#include "model/entity/Entity.h"
#include "db/SqlitePool.h"
#include <qinmo/base/Timestamp.h>

namespace my
{

class UserSessionModel
{
public:
    bool findById(std::int64_t id, UserSession& session)
    {
        if (id <= 0)
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const std::string sql =
            "SELECT id, user_id, token_hash, created_at, last_active_at, expires_at, revoked_at "
            "FROM user_sessions WHERE id = ? LIMIT 1;";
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

    /// @param tokenHash the raw 32-byte SHA-256 value, not its encoded text
    bool findByTokenHash(qinmo::StringView tokenHash, UserSession& session, bool& isNonExists)
    {
        isNonExists = false;
        if (tokenHash.size() != crypto::Sha256Size)
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const std::string sql =
            "SELECT id, user_id, token_hash, created_at, last_active_at, expires_at, revoked_at "
            "FROM user_sessions WHERE token_hash = ? LIMIT 1;";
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

    /// @note Requires user_id and token_hash. Allows at most three active sessions per user.
    /// @return true when inserted. activeSessionNum receives the count before insertion.
    bool insert(UserSession& session)
    // bool insert(UserSession& session, int& activeSessionNum)
    {
        // activeSessionNum = 0;
        if (session.user_id <= 0)
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn || !conn->transaction())
            return false;

        auto rollback = [&]()
        {
            if (!conn->rollback())
                conn->close();

            return false;
        };

        const auto now = qinmo::Timestamp::now();
        const auto nowSeconds = now.getSeconds();
        const auto expiresAt = (now + 12ll * 60ll * 60ll * qinmo::Timestamp::MicToSec).getSeconds();
        const std::string countSql =
            "SELECT COUNT(*) FROM user_sessions "
            "WHERE user_id = ? AND revoked_at IS NULL AND expires_at > ?;";
        if (!conn->execute(countSql, { std::to_string(session.user_id), std::to_string(nowSeconds) }))
            return rollback();

        auto result = conn->getResult();
        if (!result || !result->next())
            return rollback();

        const auto countText = result->getString();
        result.reset();
        std::int64_t count = 0;
        if (!countText || !parseInt64(*countText, count) || count < 0 || count > std::numeric_limits<int>::max())
            return rollback();

        // activeSessionNum = static_cast<int>(count);
        if (count >= 3)
            return rollback();

        const std::string tokenHash(reinterpret_cast<const char*>(session.token_hash.data()), session.token_hash.size());
        const std::string insertSql =
            "INSERT INTO user_sessions "
            "(user_id, token_hash, created_at, last_active_at, expires_at) "
            "VALUES (?, ?, ?, ?, ?);";
        if (!conn->execute(insertSql, { std::to_string(session.user_id),
                SqliteConn::Parameter::blob(tokenHash.data(), tokenHash.size()),
                std::to_string(nowSeconds),
                std::to_string(nowSeconds),
                std::to_string(expiresAt)
            }))
        {
            return rollback();
        }

        const auto id = conn->getInsertId();
        if (id <= 0 || !conn->commit())
            return rollback();

        session.id = id;
        session.created_at = nowSeconds;
        session.last_active_at = nowSeconds;
        session.expires_at = expiresAt;
        session.revoked_at = qinmo::Optional<std::int64_t>{};
        return true;
    }

    /// @param tokenHash raw 32-byte SHA-256 value
    /// @return true if the update succeeds, including an absent or already revoked session
    bool revokeByTokenHash(qinmo::StringView tokenHash)
    {
        if (tokenHash.size() != crypto::Sha256Size)
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const auto revokedAt = qinmo::Timestamp::now().getSeconds();
        const std::string sql =
            "UPDATE user_sessions SET revoked_at = ? "
            "WHERE token_hash = ? AND revoked_at IS NULL;";
        return conn->execute(sql, {
            std::to_string(revokedAt),
            SqliteConn::Parameter::blob(tokenHash.data(), tokenHash.size())
        });
    }

private:
    static bool parseInt64(const std::string& text, std::int64_t& value)
    {
        if (text.empty())
            return false;

        try
        {
            std::size_t parsedLength = 0;
            const auto parsed = std::stoll(text, &parsedLength);
            if (parsedLength != text.size())
                return false;

            value = static_cast<std::int64_t>(parsed);
        }
        catch (const std::exception&)
        {
            return false;
        }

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
        if (!parseInt64(*id, found.id) || found.id <= 0 ||
            !parseInt64(*userId, found.user_id) || found.user_id <= 0 ||
            !parseInt64(*createdAt, found.created_at) ||
            !parseInt64(*lastActiveAt, found.last_active_at) ||
            !parseInt64(*expiresAt, found.expires_at))
        {
            return false;
        }

        std::copy(tokenHash->begin(), tokenHash->end(), found.token_hash.begin());
        if (revokedAt)
        {
            std::int64_t parsedRevokedAt{};
            if (!parseInt64(*revokedAt, parsedRevokedAt))
                return false;
            found.revoked_at = parsedRevokedAt;
        }

        session = std::move(found);
        return true;
    }
};

} // namespace my
