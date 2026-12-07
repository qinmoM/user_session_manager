#pragma once

#include <qinmo/net.h>

namespace my
{

class Server
{
public:
    Server(qinmo::net::EventLoop* loop, const qinmo::net::InetAddr& listenAddr, unsigned int numSubThread);
    ~Server();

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
        Logout
    };

    using Context = qinmo::net::http::Context;
    template <typename T>
    using Contexts = qinmo::net::Contexts<T>;
    using Method = qinmo::net::http::Method;
    using HttpServer = qinmo::net::http::Server;
    using RouteRules = qinmo::net::http::RouteRules<RouteType>;
    using RouteResult = qinmo::net::http::RouteResult<RouteType>;
    using CRTcpConnPtr = qinmo::net::CRTcpConnPtr;

private:
    HttpServer server_;
    RouteRules routes_;

    Contexts<RouteResult> routeResults_;
    Contexts<std::string> bodys_;
};
} // namespace my