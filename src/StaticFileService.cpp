#include "service/StaticFileService.h"

namespace my
{

StaticFileService::StaticFileService(std::string root)
    : root_(std::move(root))
{
    if (root_.empty() ||
        root_.find("//") != std::string::npos ||
        root_.find('\\') != std::string::npos ||
        root_.find('%') != std::string::npos ||
        root_.back() == '/')
    {
        throw std::invalid_argument("invalid root path");
    }

}

StaticFileService::Result StaticFileService::readFile(qinmo::StringView path, std::string& content)
{
    content.clear();
    if (path.empty())
        return Result::ParameterError;

    std::string pathTemp = ('/' != path[0] ? "/" : "") + path.to_string();
    if (pathTemp.find("//") != std::string::npos ||
        pathTemp.find('\\') != std::string::npos ||
        pathTemp.find('%') != std::string::npos ||
        pathTemp.back() == '/' ||
        pathTemp.find("/../") != std::string::npos ||
        pathTemp.find("/./") != std::string::npos ||
        qinmo::StringView(pathTemp.data(), pathTemp.size()).ends_with("/..") ||
        qinmo::StringView(pathTemp.data(), pathTemp.size()).ends_with("/."))
    {
        return Result::ParameterError;
    }

    std::ifstream fs(root_ + pathTemp, std::ios::in | std::ios::binary);
    if (!fs.is_open())
        return Result::NotFound;

    fs.seekg(0, std::ios::end);
    std::streampos end = fs.tellg();
    if (end < 0)
        return Result::InternalError;

    std::size_t len = static_cast<std::size_t>(end);
    fs.seekg(0, std::ios::beg);
    if (0 == len)
        return Result::Success;

    content.resize(len);
    fs.read(&(content[0]), content.size());
    if (!fs)
    {
        content.clear();
        return Result::InternalError;
    }

    return Result::Success;
}
} // namespace my
