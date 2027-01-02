#pragma once

#include "qinmo/net/http/Types.h"
#include "service/StaticFileService.h"
#include "qinmo/net/http/Context.h"
#include "model/UserModel.h"
#include "model/UserSessionModel.h"

namespace my
{

class StaticFileController
{
public:
    using Context = qinmo::net::http::Context;
    using Result = StaticFileService::Result;
    using StateCode = qinmo::net::http::StateCode;

    explicit StaticFileController(std::string root, UserModel& users, UserSessionModel& sessions)
        : service_(std::move(root))
        , users_(users)
        , sessions_(sessions)
    { }

    void index(Context& context);
    void handle(Context& context);

private:
    void sendDefaultPage(Context& context, StateCode stateCode);
    void sendByPath(Context& context, qinmo::StringView path);

    StaticFileService service_;
    UserModel& users_;
    UserSessionModel& sessions_;

};
} // namespace my
