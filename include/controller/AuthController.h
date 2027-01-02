#pragma once

#include "service/AuthService.h"
#include <qinmo/net/http/Context.h>

namespace my
{

class AuthController
{
public:
    using Context = qinmo::net::http::Context;

    explicit AuthController(UserModel& users, UserSessionModel& sessions)
        : service_(users, sessions)
    { }

    void registerUser(Context& context, qinmo::StringView body);
    void login(Context& context, qinmo::StringView body);
    void logout(Context& context, qinmo::StringView body);

private:
    AuthService service_;

};
} // namespace my
