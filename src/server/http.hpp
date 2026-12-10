#pragma once

#include <functional>
#include <map>
#include <string>

namespace http {

struct Request {
    std::string method;
    std::string path;
    std::string body;
};

struct Response {
    int status;
    std::string type;
    std::string body;
};

using Form = std::map<std::string, std::string>;
Form readForm(const std::string& body);
void serve(unsigned short port, bool spectators, const std::function<Response(const Request&)>& handler);

} // namespace http
