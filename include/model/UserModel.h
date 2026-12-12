#pragma once

#include "model/entity/Entity.h"
#include "db/SqlitePool.h"

namespace my
{

class UserModel
{
public:
    bool queryByEmail(const std::string& email, User& user)
    {
        // obtain connection
        auto conn = SqlitePool::getInstance().borrow();
        if (!conn)
            return false;

        // query the data
        const std::string sql = R"(select id, email, password_hash, created_at, update_at from users where email = ? limit 1;)";
        if (!conn->execute(sql, { email }))
            return false;

        // obtain result
        auto res = conn->getResult();
        if (!res || !res->next())
            return false;

        // obtain result
        auto id = res->getString();
        auto rowEmail = res->getString();
        auto passwordHash = res->getString();
        auto createdAt = res->getString();
        auto updateAt = res->getString();
        if (!id || !rowEmail || !passwordHash || !createdAt || !updateAt)
            return false;

        // assignment
        try { user.id = std::stoll(*id); } catch (const std::exception&) { return false; }
        user.email = *rowEmail;
        user.password_hash = *passwordHash;
        user.created_at = *createdAt;
        user.update_at = *updateAt;

        return true;
    }

    /// @note need email, password; return id
    int insert(User& user, bool& isEmailRepeat)
    {
        isEmailRepeat = false;

        // obtain connection
        auto conn = SqlitePool::getInstance().borrow();
        if (!conn || !conn->transaction())
            return false;

        // insert a data
        const std::string sql = R"(insert into users (email, password_hash) values (?, ?);)";
        if (!conn->execute(sql, { user.email, user.password_hash }))
        {
            if (SqliteConn::Error::Constraint == conn->getLastError())
                isEmailRepeat = true;

            if (!conn->rollback())
                conn->close();

            return false;
        }

        // obtain inserted id
        user.id = conn->getInsertId();
        if (!user.id || !conn->commit())
        {
            if (!conn->rollback())
                conn->close();

            return false;
        }

        return true;
    }
};
} // namespace my
