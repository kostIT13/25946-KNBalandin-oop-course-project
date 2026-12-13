#include "http.hpp"
#include "connection_pool.hpp"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <iostream>
#include <sstream>
#include <stdexcept>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace http {
namespace {

#ifdef _WIN32
using Handle = SOCKET;
using SocketIoSize = int;
constexpr Handle invalid = INVALID_SOCKET;
void closeSocket(Handle socket) { closesocket(socket); }

class Network {
public:
    Network() {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("Cannot initialize Winsock");
    }
    ~Network() { WSACleanup(); }
};
#else
using Handle = int;
using SocketIoSize = ssize_t;
constexpr Handle invalid = -1;
void closeSocket(Handle socket) { close(socket); }
#endif

class Socket {
public:
    explicit Socket(Handle value) : value_(value) {}
    ~Socket() { if (value_ != invalid) closeSocket(value_); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Handle get() const { return value_; }

private:
    Handle value_;
};

Response plain(int status, const std::string& message) {
    return {status, "text/plain; charset=utf-8", message};
}

void reply(Handle socket, const Response& response) {
    const std::map<int, std::string> reasons = {
        {200, "OK"}, {400, "Bad Request"}, {403, "Forbidden"}, {404, "Not Found"},
        {405, "Method Not Allowed"}, {413, "Content Too Large"}, {415, "Unsupported Media Type"},
        {500, "Internal Server Error"}
    };
    const std::string output = "HTTP/1.1 " + std::to_string(response.status) + " " +
        reasons.at(response.status) + "\r\nContent-Type: " + response.type +
        "\r\nContent-Length: " + std::to_string(response.body.size()) +
        "\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff"
        "\r\nContent-Security-Policy: default-src 'self'; frame-ancestors 'none'; base-uri 'none'\r\n\r\n" +
        response.body;
    std::size_t sent = 0;
    while (sent < output.size()) {
#ifdef MSG_NOSIGNAL
        constexpr int sendFlags = MSG_NOSIGNAL;
#else
        constexpr int sendFlags = 0;
#endif
        const SocketIoSize count = send(socket, output.data() + sent,
            static_cast<int>(std::min<std::size_t>(8192, output.size() - sent)), sendFlags);
        if (count <= 0) return;
        sent += static_cast<std::size_t>(count);
    }
}

bool receive(Handle socket, std::string& data) {
    char buffer[4096];
    const SocketIoSize count = recv(socket, buffer, sizeof(buffer), 0);
    if (count <= 0) return false;
    data.append(buffer, static_cast<std::size_t>(count));
    return true;
}

Response process(Handle socket, unsigned short port, bool spectators, const std::function<Response(const Request&)>& handler) {
    std::string data;
    std::size_t end;
    while ((end = data.find("\r\n\r\n")) == std::string::npos) {
        if (data.size() > 16384) return plain(413, "Headers too large");
        if (!receive(socket, data)) return plain(400, "Incomplete request");
    }
    if (end > 16384) return plain(413, "Headers too large");
    std::istringstream headers(data.substr(0, end));
    std::string line, version, extra;
    std::getline(headers, line);
    std::istringstream requestLine(line);
    Request request;
    if (!(requestLine >> request.method >> request.path >> version) ||
        (version != "HTTP/1.1" && version != "HTTP/1.0") || requestLine >> extra)
        return plain(400, "Malformed request");
    std::map<std::string, std::string> fields;
    while (std::getline(headers, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::size_t colon = line.find(':');
        if (colon == 0 || colon == std::string::npos) return plain(400, "Malformed header");
        std::string key = line.substr(0, colon);
        std::transform(key.begin(), key.end(), key.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        const std::size_t begin = line.find_first_not_of(" \t", colon + 1);
        std::string value = begin == std::string::npos ? std::string{} :
            line.substr(begin, line.find_last_not_of(" \t") - begin + 1);
        if (!fields.emplace(std::move(key), std::move(value)).second)
            return plain(400, "Duplicate header");
    }
    const std::string suffix = ":" + std::to_string(port);
    const std::string host = fields["host"];
    in_addr address{};
    const bool hasPort = host.size() > suffix.size() && host.compare(host.size() - suffix.size(), suffix.size(), suffix) == 0;
    const std::string ip = hasPort ? host.substr(0, host.size() - suffix.size()) : "";
    if (host != "127.0.0.1" + suffix && host != "localhost" + suffix &&
        !(spectators && inet_pton(AF_INET, ip.c_str(), &address) == 1))
        return plain(403, "Use the local application address");
    if (fields.count("transfer-encoding")) return plain(400, "Unsupported body framing");
    std::size_t length = 0;
    if (const std::map<std::string, std::string>::const_iterator found = fields.find("content-length"); found != fields.end()) {
        const std::string& value = found->second;
        const std::from_chars_result result = std::from_chars(value.data(), value.data() + value.size(), length);
        if (result.ec != std::errc{} || result.ptr != value.data() + value.size())
            return plain(400, "Invalid content length");
    }
    if (length > 4096) return plain(413, "Body too large");
    const std::size_t offset = end + 4;
    while (data.size() < offset + length)
        if (!receive(socket, data)) return plain(400, "Incomplete body");
    if (request.method != "GET" && request.method != "POST")
        return plain(405, "Unsupported method");
    if (spectators && request.method != "GET") return plain(405, "Read-only spectator service");
    if (request.method == "POST" && fields["content-type"] != "application/x-tournament-form")
        return plain(415, "Unsupported content type");
    request.body = data.substr(offset, length);
    return handler(request);
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

std::string decode(const std::string& value) {
    std::string decoded;
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '+') decoded += ' ';
        else if (value[i] == '%') {
            if (i + 2 >= value.size()) throw std::invalid_argument("Некорректные данные формы.");
            const int hi = hexDigit(value[i + 1]), lo = hexDigit(value[i + 2]);
            if (hi < 0 || lo < 0) throw std::invalid_argument("Некорректные данные формы.");
            decoded += static_cast<char>(hi * 16 + lo);
            i += 2;
        } else decoded += value[i];
    }
    return decoded;
}

} 

Form readForm(const std::string& body) {
    Form fields;
    std::istringstream input(body);
    for (std::string pair; std::getline(input, pair, '&');) {
        const std::size_t equal = pair.find('=');
        if (equal == std::string::npos ||
            !fields.emplace(decode(pair.substr(0, equal)), decode(pair.substr(equal + 1))).second)
            throw std::invalid_argument("Некорректные данные формы.");
    }
    return fields;
}

void serve(unsigned short port, bool spectators, const std::function<Response(const Request&)>& handler) {
#ifdef _WIN32
    [[maybe_unused]] Network network;
#endif
    Socket listener(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (listener.get() == invalid) throw std::runtime_error("Cannot open server socket");
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(spectators ? INADDR_ANY : INADDR_LOOPBACK);
    if (bind(listener.get(), reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        listen(listener.get(), 16) != 0)
        throw std::runtime_error("Cannot listen on port " + std::to_string(port));
    std::cout << (spectators ? "Spectator view: " : "Tournament Board: ")
              << "http://127.0.0.1:" << port << "/\n" << std::flush;
    ConnectionPool<Handle> connections([&](Handle handle) {
        Socket client(handle);
#ifdef _WIN32
        const DWORD timeout = 3000;
        const char* setting = reinterpret_cast<const char*>(&timeout);
#else
        const timeval timeout{3, 0};
        const timeval* setting = &timeout;
#endif
        setsockopt(client.get(), SOL_SOCKET, SO_RCVTIMEO, setting, sizeof(timeout));
        setsockopt(client.get(), SOL_SOCKET, SO_SNDTIMEO, setting, sizeof(timeout));
        try {
            reply(client.get(), process(client.get(), port, spectators, handler));
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
            reply(client.get(), plain(500, "Не удалось выполнить запрос."));
        }
    });
    while (true) {
        const Handle client = accept(listener.get(), nullptr, nullptr);
        if (client == invalid) throw std::runtime_error("Cannot accept connection");
        if (!connections.enqueue(client)) closeSocket(client);
    }
}

} 
