#pragma once

#include "utils/JsonUtils.h"
#include "utils/ResultCode.h"
#include <qinmo/net/http/Context.h>
#include <fstream>


namespace my::context
{

using Context = qinmo::net::http::Context;
using StateCode = qinmo::net::http::StateCode;
using Json = my::json::Json;



inline bool setCookie(Context& context, const std::string& base64url, uint64_t maxAgeSeconds)
{
    return context.resSetHeader("Set-Cookie", "session=" + base64url + 
        "; Path=/; HttpOnly; SameSite=Lax; Max-Age=" + std::to_string(maxAgeSeconds));
}



inline void send(Context& context, StateCode stateCode, qinmo::StringView res)
{
    if (!context.resSetStateCode(stateCode) ||
        !context.resSetLength(res.size()) ||
        !context.resSend(res) )
    {
        QINMO_ERROR("failed to send in context, close connection. fd=", context.connection()->getfd());
        context.conClose();
    }
}


inline void sendContent(Context& context, StateCode stateCode, qinmo::StringView data, qinmo::StringView mimeType)
{
    if (!context.resSetHeader("Content-Type", mimeType))
    {
        QINMO_ERROR("failed to set type, close connection. fd=", context.connection()->getfd(),
            " type=", mimeType);

        return context.conClose();
    }
    send(context, stateCode, data);
}


inline void sendJson(Context& context, StateCode stateCode, ResultCode code, qinmo::StringView message, const Json& data)
{
    my::json::Json response;
    response["code"] = static_cast<int>(code);
    response["message"] = std::string(message.data(), message.size());
    response["data"] = data;
    std::string res = response.dump();
    sendContent(context, stateCode, { res.data(), res.size() }, "application/json");
}
inline void sendJsonByResult(Context& context, ResultCode code, const Json& data = nullptr)
{
    StateCode sc = StateCode::Unknown;
    std::string message;

    switch (code)
    {
        case ResultCode::Success: sc = StateCode::Code200; message = "success"; break;
        case ResultCode::InvalidRequest: sc = StateCode::Code400; message = "invalid request"; break;
        case ResultCode::InternalError: sc = StateCode::Code500; message = "system error"; break;
        case ResultCode::IncorrectEmailOrPassword: sc = StateCode::Code401; message = "invaild email or password"; break;
        case ResultCode::FailedParseformat: sc = StateCode::Code400; message = "failed to parse format"; break;
        case ResultCode::EmailRegistered: sc = StateCode::Code409; message = "email already exists"; break;
        default:
            QINMO_ERROR("unknown ResultCode");
            code = ResultCode::InternalError;
            sc = StateCode::Code500;
            message = "system error";
    }

    sendJson(context, sc, code, message, data);
}

} // namespace my::context
