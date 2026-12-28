#pragma once

#include "SqliteConn.h"
#include "qinmo/tool/ObjectPool.h"

namespace my
{


class SqlitePool
{
public:
    using PoolType = qinmo::ObjectPool<SqliteConn>;

    static SqlitePool& getInstance()
    {
        static SqlitePool pool;
        return pool;
    }

    PoolType::UniquePtr borrow()
    {
        return pool_->acquire();
    }

private:
    SqlitePool()
    {
        pool_ = PoolType::Builder()
            .setMaxSize(4)
            .setInitSize(4)
            .setMaxIdle(4)
            .setValidateOnAcquire(true)
            .setFuncCreate(
                []()
                {
                    SqliteConn conn;
                    conn.open("../res/service.db");
                    return conn;
                })
            .setFuncValidate(
                [](SqliteConn& conn)
                {
                    return conn.isValid();
                }
            )
            .build();
    }

    std::shared_ptr<PoolType> pool_;
};
} // namespace my