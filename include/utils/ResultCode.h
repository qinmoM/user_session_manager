#pragma once

namespace my
{

enum class ResultCode
{
    Success = 0,                    // ok
    InvalidRequest = 1,             // invalid request
    FailedParseformat = 2,          // failed to parse format
    EmailRegistered = 3,            // email has been registered
    IncorrectEmailOrPassword = 4,   // incorrect email or password
    InternalError = 5               // system error
};
} // namespace my