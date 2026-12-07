#include "service/Server.h"

namespace my
{

Server::Server(qinmo::net::EventLoop* loop, const qinmo::net::InetAddr& listenAddr, unsigned int numSubThread)
    : server_(loop, listenAddr, numSubThread, false)
    , routes_(RouteType::None)
{
    // set route
    routes_.add(Method::Post, "/api/auth/register", RouteType::Register);
    routes_.add(Method::Post, "/api/auth/login", RouteType::Login);
    routes_.add(Method::Post, "/api/auth/logout", RouteType::Logout);

    // add contexts
    server_.setConnectFunc(
        [this](Context& context)
        {
            CRTcpConnPtr ptr = context.conConnection();
            routeResults_.add(ptr);
            bodys_.add(ptr);
        });
    server_.setDisconnectFunc(
        [this](Context& context)
        {
            CRTcpConnPtr ptr = context.conConnection();
            routeResults_.release(ptr);
            bodys_.release(ptr);
        });

    // set callback
    server_.setHeadersFunc(
        [this](Context& context)
        {
            routeResults_.getContext(context.conConnection()) = routes_.match(context.reqMethod(), context.reqPath());
        });
    server_.setMessageFunc(
        [this](Context& context, qinmo::StringView sv)
        {
            bodys_.getContext(context.conConnection()).append(sv.data(), sv.size());
        });
    server_.setCompleteFunc(
        [this](Context& context)
        {
            context.resEnd();
        });
}


void Server::start()
{
    server_.start();
}
} // my