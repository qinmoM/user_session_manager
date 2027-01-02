#pragma once

#include <qinmo/tool/StringView.h>

namespace my::http
{

/// @brief parse file suffix to Content-Type
class MimeTypes
{
public:
    static qinmo::StringView getTypeByPath(qinmo::StringView path)
    {
        std::size_t pos = path.rfind('.');
        if (pos == qinmo::StringView::npos)
            return "application/octet-stream";

        std::size_t slash = path.rfind('/');
        if (slash != qinmo::StringView::npos && pos < slash)
            return "application/octet-stream";

        std::string ext(path.data() + pos, path.size() - pos);
        for (char& c : ext)
            c = qinmo::toLower(c);

        const auto& types = getMap();
        auto it = types.find(ext);
        if (it != types.end())
            return it->second;

        return "application/octet-stream";
    }

    static qinmo::StringView getType(qinmo::StringView name)
    {
        const auto& types = getMap();
        auto it = types.find({ name.data(), name.size() });

        if (it != types.end())
            return it->second;

        return "application/octet-stream";
    }

private:
    static const std::unordered_map<std::string, std::string>& getMap()
    {
        static const std::unordered_map<std::string, std::string> mimeTypes = {
            {".html", "text/html; charset=utf-8"},
            {".css",  "text/css; charset=utf-8"},
            {".js",   "text/javascript; charset=utf-8"},
            {".txt",  "text/plain; charset=utf-8"},
            {".xml",  "application/xml; charset=utf-8"},
            {".json", "application/json"},
            {".svg",  "image/svg+xml"},
            {".png",  "image/png"},
            {".jpg",  "image/jpeg"},
            {".pdf",  "application/pdf"},
            {".zip",  "application/zip"}
        };
        return mimeTypes;
    }
};



/// @brief space and tab
constexpr bool isOWS(char ch) noexcept
{
    return ch == ' ' || ch == '\t';
}



/// @brief extract the value of `name` key from the `cookie` string
/// @param cookie string to parse
/// @param name key name
/// @param value output parameter
inline bool extractInCookie(qinmo::StringView cookie, qinmo::StringView name, qinmo::StringView& value)
{
    value = {};
    if (name.empty())
        return false;

    std::size_t begin = 0;
    while (begin < cookie.size())
    {
        while (begin < cookie.size() && (cookie[begin] == ';' || isOWS(cookie[begin])))
            ++begin;

        if (begin == cookie.size())
            break;

        const std::size_t end = cookie.find(';', begin);
        const std::size_t pairEnd = end == qinmo::StringView::npos ? cookie.size() : end;
        const std::size_t equal = cookie.find('=', begin);

        if (equal != qinmo::StringView::npos && equal < pairEnd)
        {
            std::size_t nameBegin = begin;
            std::size_t nameEnd = equal;
            while (nameBegin < nameEnd && isOWS(cookie[nameBegin]))
                ++nameBegin;

            while (nameEnd > nameBegin && isOWS(cookie[nameEnd - 1]))
                --nameEnd;

            if (qinmo::StringView(cookie.data() + nameBegin, nameEnd - nameBegin) == name)
            {
                std::size_t valueBegin = equal + 1;
                std::size_t valueEnd = pairEnd;
                while (valueBegin < valueEnd && isOWS(cookie[valueBegin]))
                    ++valueBegin;

                while (valueEnd > valueBegin && isOWS(cookie[valueEnd - 1]))
                    --valueEnd;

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

} // namespace my::http
