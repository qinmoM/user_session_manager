#pragma once

#include "model/entity/Entity.h"
#include "db/SqlitePool.h"
#include <qinmo/base/Timestamp.h>

namespace my
{

class UserModel
{
public:
    bool queryByEmail(const std::string& email, User& user)
    {
        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const std::string sql =
            "SELECT id, email, password_hash, created_at, update_at "
            "FROM users WHERE email = ? LIMIT 1;";
        if (!conn->execute(sql, { email }))
            return false;

        auto result = conn->getResult();
        if (!result || !result->next())
            return false;

        User found;
        if (!readUser(*result, found))
            return false;

        user = std::move(found);
        return true;
    }

    bool queryById(std::int64_t id, User& user)
    {
        if (id <= 0)
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        const std::string sql =
            "SELECT id, email, password_hash, created_at, update_at "
            "FROM users WHERE id = ? LIMIT 1;";
        if (!conn->execute(sql, { std::to_string(id) }))
            return false;

        auto result = conn->getResult();
        if (!result || !result->next())
            return false;

        User found;
        if (!readUser(*result, found))
            return false;

        user = std::move(found);
        return true;
    }

    /// @note Requires email and password_hash. On success, fills id and timestamps.
    bool insert(User& user, bool& isEmailRepeat)
    {
        isEmailRepeat = false;
        if (user.email.empty() || user.password_hash.empty())
            return false;

        auto conn = SqlitePool::getInstance().borrow();
        if (!conn || !conn->transaction())
            return false;

        const auto now = qinmo::Timestamp::now().getSeconds();
        const std::string sql =
            "INSERT INTO users (email, password_hash, created_at, update_at) "
            "VALUES (?, ?, ?, ?);";
        if (!conn->execute(sql, {
                user.email,
                user.password_hash,
                std::to_string(now),
                std::to_string(now)
            }))
        {
            if (SqliteConn::Error::Constraint == conn->getLastError())
                isEmailRepeat = true;

            rollback(*conn);
            return false;
        }

        const auto id = conn->getInsertId();
        if (id <= 0 || !conn->commit())
        {
            rollback(*conn);
            return false;
        }

        user.id = id;
        user.created_at = now;
        user.update_at = now;
        return true;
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

    static bool readUser(SqliteConn::Result& result, User& user)
    {
        const auto id = result.getString();
        const auto email = result.getString();
        const auto passwordHash = result.getString();
        const auto createdAt = result.getString();
        const auto updateAt = result.getString();
        if (!id || !email || !passwordHash || !createdAt || !updateAt)
            return false;

        User found;
        if (!parseInt64(*id, found.id) || found.id <= 0 ||
            !parseInt64(*createdAt, found.created_at) ||
            !parseInt64(*updateAt, found.update_at))
        {
            return false;
        }

        found.email = *email;
        found.password_hash = *passwordHash;
        user = std::move(found);
        return true;
    }

    static void rollback(SqliteConn& conn)
    {
        if (!conn.rollback())
            conn.close();
    }
};

} // namespace my
