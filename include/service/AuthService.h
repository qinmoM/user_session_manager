#pragma once

#include "model/UserModel.h"
#include "model/UserSessionModel.h"
#include "utils/ResultCode.h"


namespace my
{

class AuthService
{
public:
    AuthService(UserModel& users, UserSessionModel& sessions)
        : users_(users)
        , sessions_(sessions)
    { }

    ResultCode registerUser(qinmo::StringView email, qinmo::StringView password);
    /// @param base64urlToken output base64url token
    ResultCode login(qinmo::StringView email, qinmo::StringView password, std::string& base64urlToken);
    /// @param token base64url session token
    ResultCode logout(qinmo::StringView token);

    ResultCode authenticate(qinmo::StringView token);

private:
    void normalizeEmail(std::string& email);
    bool validateRegister(qinmo::StringView email, qinmo::StringView password);

    UserModel& users_;
    UserSessionModel& sessions_;

};

} // namespace my
