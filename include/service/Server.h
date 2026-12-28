#pragma once

#include "model/UserModel.h"
#include "model/UserSessionModel.h"
#include "json.hpp"
#include <qinmo/net.h>

namespace my
{

class Server
{
public:
    Server(qinmo::net::EventLoop* loop, const qinmo::net::InetAddr& listenAddr, unsigned int numSubThread);
    ~Server() = default;

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    Server(Server&&) = delete;
    Server& operator=(Server&&) = delete;

    void start();

private:
    enum class RouteType
    {
        None,
        Register,
        Login,
        Logout,
        Index
    };

    enum class ResultCode
    {
        Success = 0,                    // ok
        InvalidRequest = 1,             // invalid request
        FailedParseformat = 2,          // failed to parse format
        EmailRegistered = 3,            // email has been registered
        IncorrectEmailOrPassword = 4,   // incorrect email or password
        InternalError = 5               // system error
    };

    using json = nlohmann::json;
    using Context = qinmo::net::http::Context;
    using Error = Context::Error;
    template <typename T>
    using Contexts = qinmo::net::Contexts<T>;
    using Method = qinmo::net::http::Method;
    using StateCode = qinmo::net::http::StateCode;
    using HttpServer = qinmo::net::http::Server;
    using RouteRules = qinmo::net::http::RouteRules<RouteType>;
    using RouteResult = qinmo::net::http::RouteResult<RouteType>;
    using CRTcpConnPtr = qinmo::net::CRTcpConnPtr;

    const std::size_t tokenHashSize = 32;

private:
    void registerMessage(Context& context);
    void loginMessage(Context& context);
    void logoutMessage(Context& context);
    void indexMessage(Context& context);

    void sendNotFound(Context& context);
    void sendHtml(Context& context, StateCode stateCode, qinmo::StringView path);
    void sendJson(Context& context, StateCode stateCode, ResultCode code, qinmo::StringView message, const json& data);
    void sendJsonInternalError(Context& context);
    void sendJsonInvalid(Context& context);

    bool setCookie(Context& context, const std::string& base64url, uint64_t maxAgeSeconds = 86400);

    /// @return empty string on failed
    std::string getTokenHashByCookie(Context& context);
    /// @note auto send when failed
    bool parseJson(Context& context, json& json, const std::string& str, std::initializer_list<qinmo::StringView> fields = {});

    HttpServer server_;
    RouteRules routes_;

    Contexts<RouteResult> routeResults_;
    Contexts<std::string> bodys_;

    UserModel users_;
    UserSessionModel sessions_;
};
} // namespace my