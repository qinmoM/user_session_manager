#pragma once

#include "model/UserModel.h"
#include "model/UserSessionModel.h"


namespace my
{

class StaticFileService
{
public:
    enum class Result
    {
        Success,
        NotFound,
        Forbidden,
        ParameterError,
        InternalError
    };

    explicit StaticFileService(std::string root);

    Result readFile(qinmo::StringView path, std::string& content);
    ;

private:
    std::string root_;

};

} // namespace my
