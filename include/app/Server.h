#pragma once

#include <qinmo/net.h>

#include "controller/AuthController.h"
#include "controller/StaticFileController.h"

namespace my
{

class Server
{
public:
    Server(const qinmo::net::InetAddr& listenAddr, unsigned int numSubThread);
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

    using Context = qinmo::net::http::Context;
    template <typename T>
    using Contexts = qinmo::net::Contexts<T>;
    using Method = qinmo::net::http::Method;
    using StateCode = qinmo::net::http::StateCode;
    using HttpServer = qinmo::net::http::Server;
    using RouteRules = qinmo::net::http::RouteRules<RouteType>;
    using RouteResult = qinmo::net::http::RouteResult<RouteType>;
    using CRTcpConnPtr = qinmo::net::CRTcpConnPtr;
    using Handle = std::function<void(Context&, qinmo::StringView)>;

private:
    struct ContextType
    {
        RouteResult routeResult;
        std::string body;
    };


    void handle(Context& context, const ContextType& ct);


    HttpServer server_;
    RouteRules routes_;

    AuthController authController_;
    StaticFileController staticFileController_;

    Contexts<ContextType> contexts_;

    UserModel users_;
    UserSessionModel sessions_;
};
} // namespace my