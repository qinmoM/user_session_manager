#pragma once

#include <json.hpp>
#include <qinmo/tool/StringView.h>

namespace my::json
{

using Json = nlohmann::json;


/// @param str string to parse
/// @param json output parameter
/// @note to be check `is_object` later
/// @return return true if json is valid
inline bool parse(qinmo::StringView str, Json& js)
{
    js = nlohmann::json::parse(str, nullptr, false);
    if (js.is_discarded())
        return false;

    return true;
}

/// @brief check whether the JSON contains the `key` and its value is a string
inline bool hasString(const Json& js, const std::string& key)
{
    return js.contains(key) && js[key].is_string();
}
} // namespace my::json
