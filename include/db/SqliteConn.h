#pragma once

#include "sqlite3.h"
#include "qinmo/tool.h"
#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <cstddef>
#include <stdexcept>


namespace my
{

class SqliteConn
{
public:
    class Result
    {
    public:
        bool next()
        {
            int rc = sqlite3_step(stmt_);
            if (SQLITE_ROW == rc)
            {
                col_ = 0;
                rowValid_ = true;
                return true;
            }

            rowValid_ = false;
            return false;
        }

        qinmo::Optional<std::string> getString()
        {
            if (!rowValid_)
                throw std::runtime_error("SqliteConn::Result::getString: row does not exist");

            if (static_cast<std::size_t>(sqlite3_column_count(stmt_)) <= col_)
                throw std::runtime_error("SqliteConn::Result::getString: access number out of range");

            qinmo::Optional<std::string> op;
            const unsigned char* text = sqlite3_column_text(stmt_, static_cast<int>(col_));
            if (nullptr != text)
            {
                int len = sqlite3_column_bytes(stmt_, static_cast<int>(col_));
                op.emplace(reinterpret_cast<const char*>(text), static_cast<std::size_t>(len));
            }

            ++col_;
            return op;
        }

        Result(sqlite3_stmt* stmt, std::shared_ptr<bool> hasResult)
            : stmt_(stmt)
            , hasResult_(hasResult)
        { }

        ~Result()
        {
            if (stmt_)
            {
                sqlite3_finalize(stmt_);
                stmt_ = nullptr;
            }

            rowValid_ = false;
            *hasResult_ = false;
        }

    private:
        friend class SqliteConn;

        sqlite3_stmt* stmt_ = nullptr;
        std::size_t col_ = 0;
        bool rowValid_ = false;
        std::shared_ptr<bool> hasResult_;
    };

public:
    SqliteConn();
    ~SqliteConn();

    SqliteConn(const SqliteConn&) = delete;
    SqliteConn& operator=(const SqliteConn&) = delete;

    SqliteConn(SqliteConn&& conn) noexcept
    {
        conn_ = conn.conn_;
        conn.conn_ = nullptr;
        stmt_ = conn.stmt_;
        conn.stmt_ = nullptr;
        hasResult_ = conn.hasResult_;
        conn.hasResult_ = nullptr;
    }

    SqliteConn& operator=(SqliteConn&& conn) noexcept
    {
        if (this != &conn)
        {
            if (stmt_)
            {
                sqlite3_finalize(stmt_);
                stmt_ = nullptr;
            }
            if (conn_)
            {
                sqlite3_close(conn_);
                conn_ = nullptr;
            }

            conn_ = conn.conn_;
            conn.conn_ = nullptr;
            stmt_ = conn.stmt_;
            conn.stmt_ = nullptr;
            hasResult_ = conn.hasResult_;
            conn.hasResult_ = nullptr;
        }
        return *this;
    }

public:
/*
        init
*/
    /// @brief open a sqlite database
    /// @param path path of the database file (":memory:" for an in-memory database)
    bool open(const std::string& path);

    /// @brief close the database; safe to call multiple times
    void close();

/*
        function
*/
    /// @note must call `getResult()` after query(`select ...`)
    bool execute(const std::string& sql);
    /// @return a handle of result, return `nullptr` on failure
    /// @note cannot used after call the next `execute`
    /// @note the lifetime of the result must be shorter than `SqliteConn`
    std::unique_ptr<Result> getResult();

    /// @brief take the auto id that after last insert on current connect
    /// @return 0 if none exists
    unsigned long getInsertId();
    bool isValid();

/*
        transaction
*/

    bool transaction();
    bool commit();
    bool rollback();

private:
    sqlite3* conn_ = nullptr;
    sqlite3_stmt* stmt_ = nullptr;
    std::shared_ptr<bool> hasResult_ = std::make_shared<bool>(false);
};



inline SqliteConn::SqliteConn()
{
}

inline SqliteConn::~SqliteConn()
{
    close();
}

inline void SqliteConn::close()
{
    if (stmt_)
    {
        sqlite3_finalize(stmt_);
        stmt_ = nullptr;
    }

    if (conn_)
    {
        sqlite3_close(conn_);
        conn_ = nullptr;
    }
}

inline bool SqliteConn::open(const std::string& path)
{
    close();

    if (SQLITE_OK != sqlite3_open(path.c_str(), &conn_))
    {
        close();
        return false;
    }

    return true;
}

inline bool SqliteConn::execute(const std::string& sql)
{
    if (nullptr == conn_ || *hasResult_)
        return false;

    // drop any prepared statement left over from a previous query
    if (stmt_)
    {
        sqlite3_finalize(stmt_);
        stmt_ = nullptr;
    }

    sqlite3_stmt* stmt = nullptr;
    if (SQLITE_OK != sqlite3_prepare_v2(conn_, sql.c_str(), -1, &stmt, nullptr))
        return false;

    // statements that produce rows (e.g. SELECT) are handed out via getResult()
    if (sqlite3_column_count(stmt) > 0)
    {
        stmt_ = stmt;
        return true;
    }

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return SQLITE_DONE == rc;
}

inline std::unique_ptr<SqliteConn::Result> SqliteConn::getResult()
{
    if (nullptr == conn_ || *hasResult_ || nullptr == stmt_)
        return nullptr;

    sqlite3_stmt* stmt = stmt_;
    stmt_ = nullptr;
    *hasResult_ = true;
    return qinmo::make_unique<SqliteConn::Result>(stmt, hasResult_);
}

inline unsigned long SqliteConn::getInsertId()
{
    if (nullptr == conn_)
        return 0;

    return static_cast<unsigned long>(sqlite3_last_insert_rowid(conn_));
}

inline bool SqliteConn::isValid()
{
    return nullptr != conn_;
}

inline bool SqliteConn::transaction()
{
    return execute("BEGIN IMMEDIATE");
}

inline bool SqliteConn::commit()
{
    return execute("COMMIT");
}

inline bool SqliteConn::rollback()
{
    return execute("ROLLBACK");
}

} // namespace my