#include "controller/StaticFileController.h"
#include "utils/ContextUtils.h"
#include "utils/HttpUtils.h"

namespace my
{

void StaticFileController::index(Context& context)
{
    // parse base64url token of cookie, and return login page if token is invalid
    qinmo::StringView sv = "Cookie";
    qinmo::StringView val;
    if (!context.reqSingleHeader(sv) || !http::extractInCookie(sv, "session", val))
        return sendByPath(context, "/index.html");

    std::string token;
    if (!crypto::base64url_decode(val, token) || crypto::Sha256Size != token.size())
    {
        if (!context::setCookie(context, "", 0))
            return sendDefaultPage(context, StateCode::Code500);

        return sendByPath(context, "/index.html");
    }

    std::string tokenHash = crypto::sha256(token);
    if (crypto::Sha256Size != tokenHash.size())
        return sendDefaultPage(context, StateCode::Code500);

    // find session in database
    UserSession session;
    bool isNonExists = false;
    if (!sessions_.findByTokenHash(qinmo::StringView(tokenHash.data(), tokenHash.size()), session, isNonExists) && !isNonExists)
    {
        context::setCookie(context, "", 0);
        return sendDefaultPage(context, StateCode::Code500);
    }

    // check validity, either manually revoked or expired
    if (isNonExists || session.revoked_at || session.expires_at <= qinmo::Timestamp::now().getSeconds())
    {
        if (!context::setCookie(context, "", 0))
            return sendDefaultPage(context, StateCode::Code500);

        return sendByPath(context, "/index.html");
    }

    // go to home page
    sendByPath(context, "/home.html");
}

void StaticFileController::handle(Context& context)
{
    sendByPath(context, context.reqPath());
}



void StaticFileController::sendDefaultPage(Context& context, StateCode stateCode)
{
    qinmo::StringView body;
    switch (stateCode)
    {
        case StateCode::Code200: body = "<h1>200 OK</h1>"; break;
        case StateCode::Code201: body = "<h1>201 Created</h1>"; break;
        case StateCode::Code400: body = "<h1>400 Bad Request</h1>"; break;
        case StateCode::Code401: body = "<h1>401 Unauthorized</h1>"; break;
        case StateCode::Code403: body = "<h1>403 Forbidden</h1>"; break;
        case StateCode::Code404: body = "<h1>404 Not Found</h1>"; break;
        case StateCode::Code409: body = "<h1>409 Conflict Resource State</h1>"; break;
        case StateCode::Code422: body = "<h1>422 Unprocessable Content</h1>"; break;
        case StateCode::Code500:
        default:
            body = "<h1>500 Internal Server Error</h1>";
    }
    context::sendContent(context, stateCode, body, "text/html; charset=utf-8");
}

void StaticFileController::sendByPath(Context& context, qinmo::StringView path)
{
    using MimeTypes = http::MimeTypes;

    std::string content;
    Result res = service_.readFile(path, content);
    if (Result::Success == res)
        return context::sendContent(context, StateCode::Code200, content, MimeTypes::getTypeByPath(path));

    StateCode stateCode = StateCode::Unknown;
    switch (res)
    {
        case Result::Forbidden: stateCode = StateCode::Code403; break;
        case Result::NotFound: stateCode = StateCode::Code404; break;
        case Result::ParameterError: stateCode = StateCode::Code400; break;
        case Result::InternalError:
        default:
            stateCode = StateCode::Code500;
    }
    sendDefaultPage(context, stateCode);
}
} // namespace my
