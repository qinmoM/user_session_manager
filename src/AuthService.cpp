#include "service/AuthService.h"

namespace my
{

ResultCode AuthService::registerUser(qinmo::StringView email, qinmo::StringView password)
{
    std::string normalizedEmail(email.data(), email.size());
    normalizeEmail(normalizedEmail);
    if (!validateRegister({ normalizedEmail.data(), normalizedEmail.size() }, password))
        return ResultCode::InvalidRequest;

    std::string passwordHash = crypto::argon2id_encoded(password);
    if (passwordHash.empty())
        return ResultCode::InternalError;

    User user;
    user.email = normalizedEmail;
    user.password_hash = passwordHash;
    bool isEmailRepeat = false;
    if (!users_.insert(user, isEmailRepeat))
    {
        if (!isEmailRepeat)
            return ResultCode::InternalError;

        return ResultCode::EmailRegistered;
    }

    return ResultCode::Success;
}

ResultCode AuthService::login(qinmo::StringView email, qinmo::StringView password, std::string& base64urlToken)
{
    std::string normalizedEmail(email.data(), email.size());
    normalizeEmail(normalizedEmail);

    User user;
    if (!users_.queryByEmail(normalizedEmail, user))
        return ResultCode::IncorrectEmailOrPassword;

    if (!crypto::argon2id_verify(user.password_hash, password))
        return ResultCode::IncorrectEmailOrPassword;

    // Generate random token
    std::string token = crypto::get_rand_bytes(crypto::Sha256Size);
    std::string tokenHash = crypto::sha256(token);
    if (crypto::Sha256Size != token.size() || crypto::Sha256Size != tokenHash.size())
        return ResultCode::InternalError;

    UserSession session;
    session.user_id = user.id;
    std::copy(tokenHash.begin(), tokenHash.end(), session.token_hash.begin());

    if (!crypto::base64url_encode(token, base64urlToken) || !sessions_.insert(session))
    {
        base64urlToken.clear();
        return ResultCode::InternalError;
    }

    return ResultCode::Success;
}

ResultCode AuthService::logout(qinmo::StringView token)
{
    std::string val;
    if (!crypto::base64url_decode(token, val) || crypto::Sha256Size != val.size())
        return ResultCode::Success;

    std::string tokenHash = crypto::sha256(val);
    if (crypto::Sha256Size != tokenHash.size())
        return ResultCode::Success;

    if (!sessions_.revokeByTokenHash(tokenHash))
        return ResultCode::InternalError;

    return ResultCode::Success;
}



ResultCode AuthService::authenticate(qinmo::StringView token)
{
    return ResultCode::Success;
//     if (token.empty())
//         return AuthError::InvalidToken;
//
//     std::string tokenHash = Sha256::digest(token);
//
//     UserSession session;
//
//     if (!sessions_.findByTokenHash(tokenHash, session))
//         return AuthError::InvalidToken;
//
//     if (session.revoked_at != 0)
//         return AuthError::InvalidToken;
//
//     if (session.expires_at <= currentTime())
//         return AuthError::SessionExpired;
//
//     AuthResult result;
//     result.userId = session.user_id;
//
//     return result;
}



void AuthService::normalizeEmail(std::string& email)
{
    for (char& c : email)
        c = qinmo::toLower(c);
}

bool AuthService::validateRegister(qinmo::StringView email, qinmo::StringView password)
{
    return true;
}

} // namespace my