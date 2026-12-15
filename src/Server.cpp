#include "service/Server.h"
#include "json.hpp"
#include "qinmo/tool.h"

namespace my
{

Server::Server(qinmo::net::EventLoop* loop, const qinmo::net::InetAddr& listenAddr, unsigned int numSubThread)
    : server_(loop, listenAddr, numSubThread, false)
    , routes_(RouteType::None)
{
    QINMO_DEBUG("construct");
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
            QINMO_DEBUG("header");
            routeResults_.getContext(context.conConnection()) = routes_.match(context.reqMethod(), context.reqPath());
            QINMO_DEBUG("header end");
        });
    server_.setMessageFunc(
        [this](Context& context, qinmo::StringView sv)
        {
            QINMO_DEBUG("message");
            bodys_.getContext(context.conConnection()).append(sv.data(), sv.size());
            QINMO_DEBUG("message end");
        });
    server_.setCompleteFunc(
        [this](Context& context)
        {
            QINMO_DEBUG("complete");
            auto routeRes = routeResults_.getContext(context.conConnection());
            // invalid request
            if (!routeRes.isMatched() || RouteType::None == routeRes.getRoute())
            {
                context.resSetStateCode(StateCode::Code404);
                context.resSetStateMessage("invalid path");
                context.resSetLength(0);
                context.resEnd();
            }

            context.resSetKeepAlive();
            context.resSetStateCode(StateCode::Code200);
            context.resSetStateMessage("ok");
            // different route
            switch (routeRes.getRoute())
            {
                case RouteType::Register: registerMessage(context); break;
                case RouteType::Login: loginMessage(context); break;
                case RouteType::Logout: logoutMessage(context); break;
            }

            if (context.resEnd())
                QINMO_DEBUG("end complete");
            else
                QINMO_DEBUG("failed end");
        });
    QINMO_DEBUG("construct end");
}



void Server::registerMessage(Context& context)
{
    QINMO_DEBUG("register");
    using json = nlohmann::json;
    json js = json::parse(bodys_.getContext(context.conConnection()));

    // email to lower
    std::string email = js["email"];
    for (char& c : email)
        c = qinmo::toLower(c);

    // calculate password_hash using argon2id
    std::string password = js["password"];
    std::string password_hash = argon2id_encoded_t(std::string(password.data(), password.size()));

    User user;
    user.email = email;
    user.password_hash = password_hash;
    bool ret = false;

    // insert a user in database
    if (!users_.insert(user, ret))
    {
        if (ret)
            throw "Repeat email";
        else
            throw "Failed to insert";
    }
    QINMO_DEBUG("end");
};

void Server::loginMessage(Context& context)
{
    QINMO_DEBUG("in login");
    using json = nlohmann::json;

    // parse and check params
    json js;
    try { js = json::parse(bodys_.getContext(context.conConnection())); }
    catch (const json::exception&)
    {
        // 400 Bad Request
        context.conClose();
        throw std::runtime_error("json parse failed");
    }
    std::string email = js["email"];
    std::string password = js["password"];
    for (char& c : email)
        c = qinmo::toLower(c);

    // if (email.empty() || password.empty())

    // query user's id
    User user;
    if (!users_.queryByEmail(email, user))
    {
        QINMO_DEBUG("email false : ", email.size(), ", ", email);
        context.conClose();
        return;
    }

    // verify password
    if (!argon2id_verify_t(user.password_hash, password))
    {
        QINMO_DEBUG("password error : ", password);
        context.conClose();
        return;
    }

    // generate token and hash
    std::string token = get_rand_bytes(32);
    std::string tokenHash = sha256_t(token);

    // insert session
    UserSession session;
    int num;
    session.user_id = user.id;
    std::copy(token.begin(), token.end(), session.token_hash.begin());
    if (!sessions_.insert(session, num))
    {
        QINMO_DEBUG("insert error");
        context.conClose();
        return;
    }

    json response;
    response["token"] = base64url_encode_t(token);
    std::string str = response.dump();

    context.resSetLength(str.size());
    if (!context.resSend(str))
        QINMO_DEBUG("send failed. ", str);
}

void Server::logoutMessage(Context& context)
{
    ;
}



void Server::start()
{
    server_.start();
}
} // my
