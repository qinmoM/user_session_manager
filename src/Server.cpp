#include "service/Server.h"
#include "qinmo/tool.h"

namespace my
{

bool parseCookie(qinmo::StringView cookie, qinmo::StringView name, qinmo::StringView& value)
{
    value = {};

    if (name.empty())
        return false;

    std::size_t begin = 0;
    while (begin < cookie.size())
    {
        while (begin < cookie.size() &&
               (cookie[begin] == ';' || std::isspace(static_cast<unsigned char>(cookie[begin]))))
        {
            ++begin;
        }

        if (begin == cookie.size())
            break;

        const std::size_t end = cookie.find(';', begin);
        const std::size_t pairEnd = end == qinmo::StringView::npos ? cookie.size() : end;
        const std::size_t equal = cookie.find('=', begin);

        if (equal != qinmo::StringView::npos && equal < pairEnd)
        {
            std::size_t nameBegin = begin;
            std::size_t nameEnd = equal;
            while (nameBegin < nameEnd &&
                   std::isspace(static_cast<unsigned char>(cookie[nameBegin])))
            {
                ++nameBegin;
            }
            while (nameEnd > nameBegin &&
                   std::isspace(static_cast<unsigned char>(cookie[nameEnd - 1])))
            {
                --nameEnd;
            }

            if (qinmo::StringView(cookie.data() + nameBegin, nameEnd - nameBegin) == name)
            {
                std::size_t valueBegin = equal + 1;
                std::size_t valueEnd = pairEnd;
                while (valueBegin < valueEnd &&
                       std::isspace(static_cast<unsigned char>(cookie[valueBegin])))
                {
                    ++valueBegin;
                }
                while (valueEnd > valueBegin &&
                       std::isspace(static_cast<unsigned char>(cookie[valueEnd - 1])))
                {
                    --valueEnd;
                }

                value = qinmo::StringView(cookie.data() + valueBegin, valueEnd - valueBegin);
                return true;
            }
        }

        if (end == qinmo::StringView::npos)
            break;
        begin = end + 1;
    }

    return false;
}



Server::Server(qinmo::net::EventLoop* loop, const qinmo::net::InetAddr& listenAddr, unsigned int numSubThread)
    : server_(loop, listenAddr, numSubThread, false)
    , routes_(RouteType::None)
{
    QINMO_DEBUG("construct");

    // set route
    routes_.add(Method::Get, "/", RouteType::Index);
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
            auto connect = context.conConnection();
            QINMO_DEBUG("header fd=", connect->getfd());
            bodys_.getContext(connect).clear();
            routeResults_.getContext(connect) = routes_.match(context.reqMethod(), context.reqPath());

            QINMO_DEBUG(static_cast<int>(context.reqMethod()), " ", context.reqPath(), " - route:", static_cast<int>(routeResults_.getContext(connect).getRoute()));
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
                if (Method::Get == context.reqMethod())
                    sendHtml(context, StateCode::Code200, context.reqPath());
                else
                    sendJsonInvalid(context);

                QINMO_DEBUG(context.resEnd());
                return;
            }

            context.resSetKeepAlive();
            context.resSetHeader("Cache-Control", "no-store");

            // different route
            switch (routeRes.getRoute())
            {
                case RouteType::Register: registerMessage(context); break;
                case RouteType::Login: loginMessage(context); break;
                case RouteType::Logout: logoutMessage(context); break;
                case RouteType::Index: indexMessage(context); break;
            }

            if (!context.resEnd())
                context.conClose();
        });

    QINMO_DEBUG("construct end");
}



void Server::registerMessage(Context& context)
{
    auto body = bodys_.getContext(context.conConnection());
    QINMO_DEBUG("in register fd=", context.conConnection()->getfd(), " : ", body);

    // parse json
    json js;
    if (!parseJson(context, js, bodys_.getContext(context.conConnection()), { "email", "password" }))
        return;

    // email to lower
    std::string email = js["email"];
    for (char& c : email)
        c = qinmo::toLower(c);

    // calculate password_hash using argon2id
    std::string password = js["password"];
    std::string password_hash = argon2id_encoded(std::string(password.data(), password.size()));
    if (password_hash.empty())
        return sendJsonInternalError(context);

    User user;
    user.email = email;
    user.password_hash = password_hash;
    bool ret = false;

    // insert a user in database
    if (!users_.insert(user, ret))
    {
        if (!ret)
            return sendJsonInternalError(context);

        return sendJson(context, StateCode::Code409, ResultCode::EmailRegistered, "email already exists", nullptr);
    }

    // send json to client
    sendJson(context, StateCode::Code200, ResultCode::Success, "success", nullptr);
    QINMO_DEBUG("end register");
};

void Server::loginMessage(Context& context)
{
    QINMO_DEBUG("in login fd=", context.conConnection()->getfd());

    // parse json
    json js;
    if (!parseJson(context, js, bodys_.getContext(context.conConnection()), { "email", "password" }))
        return;

    std::string email = js["email"];
    std::string password = js["password"];
    for (char& c : email)
        c = qinmo::toLower(c);

    // if (email.empty() || password.empty())

    // query user's id
    User user;
    if (!users_.queryByEmail(email, user))
    {
        QINMO_DEBUG("email is non-exists, ", user.email);
        return sendJson(context, StateCode::Code401, ResultCode::IncorrectEmailOrPassword, "invaild email or password", nullptr);
    }

    // verify password
    if (!argon2id_verify(user.password_hash, password))
    {
        QINMO_DEBUG("incorrect password");
        return sendJson(context, StateCode::Code401, ResultCode::IncorrectEmailOrPassword, "invaild email or password", nullptr);
    }

    // generate token and hash
    std::string token = get_rand_bytes(tokenHashSize);
    std::string tokenHash = sha256(token);
    if (token.empty() || tokenHash.empty())
        return sendJsonInternalError(context);

    // insert session
    UserSession session;
    if (tokenHash.size() != session.token_hash.size())
        return sendJsonInternalError(context);

    int num;
    session.user_id = user.id;
    std::copy(tokenHash.begin(), tokenHash.end(), session.token_hash.begin());
    if (!sessions_.insert(session, num))
        return sendJsonInternalError(context);

    // set cookie in current context
    if (!setCookie(context, base64url_encode_t(token)))
        return sendJsonInternalError(context);

    // send json to client
    sendJson(context, StateCode::Code200, ResultCode::Success, "success", nullptr);
    QINMO_DEBUG("login successful");
}

void Server::logoutMessage(Context& context)
{
    QINMO_DEBUG("in logout fd=", context.conConnection()->getfd());

    qinmo::StringView sv;
    qinmo::StringView val;

    // clear cookie
    if (!setCookie(context, "", 0))
    {
        QINMO_DEBUG("failed to clear cookie, close connection");
        return context.conClose();
    }

    // get rew token of cookie
    sv = "Cookie";
    if (!context.reqSingleHeader(sv) || !parseCookie(sv, "session", val))
        return sendJson(context, StateCode::Code200, ResultCode::Success, "success", nullptr);

    // decode by base64url
    std::string token;
    try { token = base64url_decode_t(val); }
    catch (...) { token.clear(); }

    if (token.size() != tokenHashSize)
        return sendJson(context, StateCode::Code200, ResultCode::Success, "success", nullptr);

    // decode by sha256
    std::string token_hash = sha256(token);
    if (token_hash.size() != tokenHashSize)
        return sendJson(context, StateCode::Code200, ResultCode::Success, "success", nullptr);

    // update database
    if (!sessions_.revokeByTokenHash(qinmo::StringView(token_hash.data(), token_hash.size())))
        return sendJsonInternalError(context);

    sendJson(context, StateCode::Code200, ResultCode::Success, "success", nullptr);
    QINMO_DEBUG("logout successful");
}

void Server::indexMessage(Context& context)
{
    QINMO_DEBUG("in index fd=", context.conConnection()->getfd());

    // parse base64url token of cookie, and return login page if token is invalid
    UserSession session;
    std::string token_hash = getTokenHashByCookie(context);
    bool isNonExists = false;
    if (token_hash.size() != tokenHashSize)
        return sendHtml(context, StateCode::Code200, "/index.html");

    // find session in database
    if (!sessions_.findByTokenHash(qinmo::StringView(token_hash.data(), token_hash.size()), session, isNonExists) && !isNonExists)
    {
        if (!setCookie(context, "", 0))
            return sendJsonInternalError(context);

        return sendJsonInternalError(context);
    }

    // check validity, either manually revoked or expired
    if (isNonExists || session.revoked_at || session.expires_at <= qinmo::Timestamp::now().getSeconds())
    {
        if (!setCookie(context, "", 0))
            return sendJsonInternalError(context);

        return sendHtml(context, StateCode::Code200, "/index.html");
    }
    QINMO_DEBUG("valid token");

    // go to home page
    sendHtml(context, StateCode::Code200, "/home.html");
    QINMO_DEBUG("end of index");
}



void Server::sendNotFound(Context& context)
{
    std::string str("Not Found");

    if (!context.resSetStateCode(StateCode::Code404) ||
        !context.resSetHeader("Content-Type", "text/plain; charset=utf-8") ||
        !context.resSetLength(str.size()) ||
        !context.resSend(str))
    {
        QINMO_DEBUG("failed to send Not Found plain, close connection");
        context.conClose();
    }
}

void Server::sendHtml(Context& context, StateCode stateCode, qinmo::StringView path)
{
    std::string str;
    std::ifstream fs("../res" + path.to_string(), std::ios::in);
    if (!fs.is_open())
        return sendNotFound(context);

    fs.seekg(0, std::ios::end);
    std::size_t len = fs.tellg();
    fs.seekg(0, std::ios::beg);
    str.resize(len);
    fs.read(&(str[0]), str.size());
    if (!fs && !fs.eof())
        return sendJsonInternalError(context);

    if (!context.resSetStateCode(stateCode) ||
        !context.resSetHeader("Content-Type", "text/html; charset=utf-8") ||
        !context.resSetLength(str.size()) ||
        !context.resSend(str) )
    {
        QINMO_DEBUG("failed to send html, close connection");
        context.conClose();
    }
}

void Server::sendJson(Context& context, StateCode stateCode, ResultCode code, qinmo::StringView message, const json& data)
{
    json response;
    response["code"] = static_cast<int>(code);
    response["message"] = std::string(message.data(), message.size());
    response["data"] = data;
    std::string res = response.dump();

    if (!context.resSetStateCode(stateCode) ||
        !context.resSetHeader("Content-Type", "application/json; charset=utf-8") ||
        !context.resSetLength(res.size()) ||
        !context.resSend(res) )
    {
        QINMO_DEBUG("failed to send json, close connection");
        context.conClose();
    }
}

void Server::sendJsonInternalError(Context& context)
{
    QINMO_DEBUG("send internal error response");

    sendJson(context, StateCode::Code500, ResultCode::InternalError, "system error", nullptr);
}

void Server::sendJsonInvalid(Context& context)
{
    QINMO_DEBUG("send invalid response");

    return sendJson(context, StateCode::Code400, ResultCode::InvalidRequest, "invalid format or message", nullptr);
}

bool Server::setCookie(Context& context, const std::string& base64url, uint64_t maxAgeSeconds)
{
    return context.resSetHeader("Set-Cookie", "session=" + base64url + 
        "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" + std::to_string(maxAgeSeconds));
}

bool Server::parseJson(Context& context, json& json, const std::string& str, std::initializer_list<qinmo::StringView> fields)
{
    json = json::parse(str, nullptr, false);
    if (json.is_discarded())
    {
        sendJson(context, StateCode::Code400, ResultCode::FailedParseformat, "failed to parse format", nullptr);
        return false;
    }

    if (!json.is_object())
    {
        sendJsonInvalid(context);
        return false;
    }

    for (qinmo::StringView sv : fields)
    {
        if (!json.contains(sv.data()) || !json[sv.data()].is_string())
        {
            sendJsonInvalid(context);
            return false;
        }
    }

    return true;
}



std::string Server::getTokenHashByCookie(Context& context)
{
    qinmo::StringView val;
    qinmo::StringView sv = "Cookie";

    if (!context.reqSingleHeader(sv) || !parseCookie(sv, "session", val))
        return std::string();

    std::string token;
    try { token = base64url_decode_t(val); }
    catch (...)
    {
        QINMO_DEBUG("invalid token=", val);
        setCookie(context, "", 0);
        token.clear();
    }

    if (token.size() != tokenHashSize)
        return std::string();

    std::string token_hash = sha256(token);
    if (token_hash.size() != tokenHashSize)
        return std::string();

    return token_hash;
}



void Server::start()
{
    server_.start();
}
} // my
