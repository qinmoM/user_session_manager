#pragma once

#include "model/entity/Entity.h"
#include "db/SqlitePool.h"

namespace my
{

class UserModel
{
public:
    /// @note need email, password; return id
    int insert(User& user, bool& isEmailRepeat)
    {
        auto conn = SqlitePool::getInstance().borrow();
        if (!conn || !conn->transaction())
            return false;

        // std::string sql = "select count(*) from user_sessions where user_id = ? and revoked_at is null and expires_at > current_timestamp;";
        std::string sql = "insert into users (email, password_hash) values ('" + user.email + "', '" + user.password_hash + "');";
        if (!conn->execute(sql))
        {
            if (SqliteConn::Error::Constraint == conn->getLastError())
                isEmailRepeat = true;

            if (!conn->rollback())
                conn->close();

            return false;
        }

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
