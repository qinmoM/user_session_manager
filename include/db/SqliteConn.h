#pragma once

#include "sqlite3.h"
#include "qinmo/tool.h"
#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <cstddef>
#include <stdexcept>
#include <limits>


namespace my
{

class SqliteConn
{
public:
    enum class Error
    {
        None,
        InvalidState,
        PrepareFailed,
        Constraint,
        ExecuteFailed,
        Other,
        BindFailed
    };


    class Parameter
    {
    public:
        Parameter(const std::string& text) : value_(text) {}

        // Copies the bytes so the caller's buffer may be released before execute.
        static Parameter blob(const void* data, std::size_t size)
        {
            if (!data && size != 0)
                throw std::invalid_argument("SqliteConn::Parameter::blob: null data");

            Parameter parameter("");
            if (size != 0)
                parameter.value_.assign(static_cast<const char*>(data), size);

            parameter.isBlob_ = true;
            return parameter;
        }

    private:
        friend class SqliteConn;


        std::string value_;
        bool isBlob_ = false;
    };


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
        lastError_ = conn.lastError_;
        conn.lastError_ = Error::None;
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
            lastError_ = conn.lastError_;
            conn.lastError_ = Error::None;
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
    /// @brief execute SQL with text values bound to placeholders in index order
    /// @note use ? placeholders for values, e.g. execute("SELECT * FROM users WHERE name = ?", {name})
    /// @note SQL identifiers must be supplied by trusted application code
    /// @note SELECT results are retrieved with getResult(), as with execute(sql)
    bool execute(const std::string& sql, const std::vector<std::string>& parameters);
    /// @brief bind mixed text and binary values in placeholder index order
    bool execute(const std::string& sql, const std::vector<Parameter>& parameters);
    /// @return a handle of result, return `nullptr` on failure
    /// @note cannot used after call the next `execute`
    /// @note the lifetime of the result must be shorter than `SqliteConn`
    std::unique_ptr<Result> getResult();

    /// @brief take the auto id that after last insert on current connect
    /// @return 0 if none exists
    unsigned long getInsertId();
    bool isValid();
    Error getLastError() const;

/*
        transaction
*/

    bool transaction();
    bool commit();
    bool rollback();

private:
    bool executeImpl(const std::string& sql, const std::vector<Parameter>* parameters);
    void setErrorFromSqliteCode(int extCode);

    sqlite3* conn_ = nullptr;
    sqlite3_stmt* stmt_ = nullptr;
    std::shared_ptr<bool> hasResult_ = std::make_shared<bool>(false);
    Error lastError_ = Error::None;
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
    lastError_ = Error::None;
}

inline void SqliteConn::setErrorFromSqliteCode(int extCode)
{
    if (extCode == SQLITE_CONSTRAINT
        || extCode == SQLITE_CONSTRAINT_UNIQUE
        || extCode == SQLITE_CONSTRAINT_PRIMARYKEY
        || extCode == SQLITE_CONSTRAINT_FOREIGNKEY
        || extCode == SQLITE_CONSTRAINT_NOTNULL
    )
        lastError_ = Error::Constraint;
    else if (extCode == SQLITE_BUSY || extCode == SQLITE_LOCKED)
        lastError_ = Error::Other;
    else
        lastError_ = Error::ExecuteFailed;
}

inline bool SqliteConn::open(const std::string& path)
{
    lastError_ = Error::None;
    close();

    int rc = sqlite3_open(path.c_str(), &conn_);
    if (SQLITE_OK != rc)
    {
        close();
        lastError_ = Error::Other;
        return false;
    }
    sqlite3_extended_result_codes(conn_, 1);
    return true;
}

inline bool SqliteConn::execute(const std::string& sql)
{
    return executeImpl(sql, nullptr);
}

inline bool SqliteConn::execute(const std::string& sql, const std::vector<std::string>& parameters)
{
    std::vector<Parameter> values;
    values.reserve(parameters.size());
    for (const auto& parameter : parameters)
        values.emplace_back(parameter);
    return execute(sql, values);
}

inline bool SqliteConn::execute(const std::string& sql, const std::vector<Parameter>& parameters)
{
    return executeImpl(sql, &parameters);
}

inline bool SqliteConn::executeImpl(const std::string& sql, const std::vector<Parameter>* parameters)
{
    lastError_ = Error::None;

    if (nullptr == conn_ || !hasResult_ || *hasResult_)
    {
        lastError_ = Error::InvalidState;
        return false;
    }

    // drop any prepared statement left over from a previous query
    if (stmt_)
    {
        sqlite3_finalize(stmt_);
        stmt_ = nullptr;
    }

    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(conn_, sql.c_str(), -1, &stmt, nullptr);
    if (SQLITE_OK != rc)
    {
        sqlite3_finalize(stmt);
        lastError_ = Error::PrepareFailed;
        return false;
    }

    if (parameters)
    {
        if (parameters->size() != static_cast<std::size_t>(sqlite3_bind_parameter_count(stmt)))
        {
            sqlite3_finalize(stmt);
            lastError_ = Error::BindFailed;
            return false;
        }

        for (std::size_t i = 0; i < parameters->size(); ++i)
        {
            const Parameter& parameter = (*parameters)[i];
            const std::string& value = parameter.value_;
            if (value.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            {
                sqlite3_finalize(stmt);
                lastError_ = Error::BindFailed;
                return false;
            }

            if (parameter.isBlob_)
                rc = sqlite3_bind_blob(stmt, static_cast<int>(i + 1), value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT);
            else
                rc = sqlite3_bind_text(stmt, static_cast<int>(i + 1), value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT);

            if (rc != SQLITE_OK)
            {
                sqlite3_finalize(stmt);
                lastError_ = Error::BindFailed;
                return false;
            }
        }
    }

    // statements that produce rows (e.g. SELECT) are handed out via getResult()
    if (sqlite3_column_count(stmt) > 0)
    {
        stmt_ = stmt;
        return true;
    }

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE)
    {
        int ext = sqlite3_extended_errcode(conn_);
        setErrorFromSqliteCode(ext);
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

inline std::unique_ptr<SqliteConn::Result> SqliteConn::getResult()
{
    lastError_ = Error::None;
    if (nullptr == conn_ || *hasResult_ || nullptr == stmt_)
    {
        lastError_ = Error::InvalidState;
        return nullptr;
    }

    sqlite3_stmt* stmt = stmt_;
    stmt_ = nullptr;
    *hasResult_ = true;
    return qinmo::make_unique<SqliteConn::Result>(stmt, hasResult_);
}

inline unsigned long SqliteConn::getInsertId()
{
    if (nullptr == conn_)
    {
        lastError_ = Error::InvalidState;
        return 0;
    }

    return static_cast<unsigned long>(sqlite3_last_insert_rowid(conn_));
}

inline bool SqliteConn::isValid()
{
    return nullptr != conn_;
}

inline SqliteConn::Error SqliteConn::getLastError() const
{
    return lastError_;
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
