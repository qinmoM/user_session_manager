#include "app/Server.h"
#include "qinmo/tool.h"

namespace my
{

Server::Server(const qinmo::net::InetAddr& listenAddr, unsigned int numSubThread)
    : server_(listenAddr, numSubThread, false)
    , authController_(users_, sessions_)
    , staticFileController_("../res", users_, sessions_)
    , routes_(RouteType::None)
{
    // set route
    routes_.add(Method::Get, "/", RouteType::Index);
    routes_.add(Method::Post, "/api/auth/register", RouteType::Register);
    routes_.add(Method::Post, "/api/auth/login", RouteType::Login);
    routes_.add(Method::Post, "/api/auth/logout", RouteType::Logout);

    // add contexts
    server_.setConnectFunc([this](Context& context) { contexts_.add(context.connection()); });
    server_.setDisconnectFunc([this](Context& context) { contexts_.release(context.connection()); });

    // set callback
    server_.setHeadersFunc(
        [this](Context& context)
        {
            ContextType& contextTemp = contexts_.getContext(context.connection());
            contextTemp.body.clear();
            contextTemp.routeResult = routes_.match(context.reqMethod(), context.reqPath());
        });
    server_.setMessageFunc([this](Context& context, qinmo::StringView sv)
        {
            contexts_.getContext(context.connection()).body.append(sv.data(), sv.size());
        });
    server_.setCompleteFunc(
        [this](Context& context)
        {
            auto ct = contexts_.getContext(context.connection());

            if (!ct.routeResult.isMatched() || RouteType::None == ct.routeResult.getRoute())
                staticFileController_.handle(context);
            else
                handle(context, ct);

            if (!context.resEnd())
                context.conClose();
        });
}

void Server::handle(Context& context, const ContextType& ct)
{
    context.resSetKeepAlive();
    context.resSetHeader("Cache-Control", "no-store");

    switch (ct.routeResult.getRoute())
    {
        case RouteType::Register: authController_.registerUser(context, { ct.body.data(), ct.body.size() }); break;
        case RouteType::Login: authController_.login(context, { ct.body.data(), ct.body.size() }); break;
        case RouteType::Logout: authController_.logout(context, { ct.body.data(), ct.body.size() }); break;
        case RouteType::Index: staticFileController_.index(context); break;
    }
}



void Server::start()
{
    server_.start();
}

} // my
