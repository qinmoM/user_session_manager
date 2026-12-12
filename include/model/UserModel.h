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
        isEmailRepeat = false;

        // obtain connection
        auto conn = SqlitePool::getInstance().borrow();
        if (!conn || !conn->transaction())
            return false;

        // insert a data
        const std::string sql = R"(INSERT INTO users (email, password_hash) VALUES (?, ?);)";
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
