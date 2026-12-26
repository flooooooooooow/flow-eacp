#include "Support.h"

#include <eacp/Network/Network.h>

#include <algorithm>
#include <cctype>

using namespace flow;

namespace
{
bool isPort(int32_t port, const char* function)
{
    if (port >= 0 && port <= 65535)
        return true;

    report(function, "a port runs from 0 to 65535");
    return false;
}

BindInterface interfaceFrom(bool all)
{
    return all ? BindInterface::any : BindInterface::loopback;
}

bool sameName(const std::string& a, const std::string& b)
{
    auto same = [](unsigned char x, unsigned char y)
    { return std::tolower(x) == std::tolower(y); };
    return std::ranges::equal(a, b, same);
}

std::string bytesFrom(const void* data, int64_t bytes)
{
    if (data == nullptr || bytes <= 0)
        return {};

    return {static_cast<const char*>(data), static_cast<size_t>(bytes)};
}

HTTP::ResponseCallback deliver(EacpResponseFn received)
{
    return [received](const HTTP::Response& response)
    {
        auto copy = response;
        auto lent = Lent {copy};
        call(received, lent.as<EacpResponse>());
    };
}

HTTP::RequestHandler route(EacpRouteFn handler)
{
    return [handler](const HTTP::Request& request)
    {
        auto asked = request;
        auto answer = HTTP::Response {};
        answer.statusCode = 200;

        auto lentRequest = Lent {asked};
        auto lentAnswer = Lent {answer};
        call(handler, lentRequest.as<EacpRequest>(), lentAnswer.as<EacpResponse>());
        return answer;
    };
}

struct SocketHandlers
{
    EacpAction opened;
    EacpMessageFn received;
    EacpCloseFn closed;
    EacpTextFn failed;
};

WebSocket::Callbacks callbacksFrom(const SocketHandlers& to)
{
    auto callbacks = WebSocket::Callbacks {};
    callbacks.onOpen = [to](const std::string&) { call(to.opened); };
    callbacks.onMessage = [to](const WebSocket::Message& message)
    {
        // std::string keeps a terminator past the end, so text reads as text.
        auto copy = message.data;
        call(to.received,
             static_cast<void*>(copy.data()),
             static_cast<int64_t>(copy.size()),
             message.type == WebSocket::MessageType::binary);
    };
    callbacks.onClose = [to](const WebSocket::CloseStatus& status)
    { call(to.closed, status.code, status.reason.c_str()); };
    callbacks.onError = [to](const std::string& error)
    { call(to.failed, error.c_str()); };
    return callbacks;
}
} // namespace

EacpRequest* eacp_request_new(const char* method, const char* url)
{
    auto request = std::make_unique<HTTP::Request>(text(url));
    request->type = text(method);
    return reinterpret_cast<EacpRequest*>(own(std::move(request)));
}

void eacp_request_free(EacpRequest* request)
{
    release<HTTP::Request>(request, __func__);
}

void eacp_request_set_header(EacpRequest* request, const char* name, const char* value)
{
    EACP_FIND(HTTP::Request, target, request);
    target->headers[text(name)] = text(value);
}

void eacp_request_set_body(EacpRequest* request, const char* body)
{
    EACP_FIND(HTTP::Request, target, request);
    target->body = text(body);
}

void eacp_request_set_body_bytes(EacpRequest* request, const void* data, int64_t bytes)
{
    EACP_FIND(HTTP::Request, target, request);
    target->body = bytesFrom(data, bytes);
}

void eacp_request_set_timeout(EacpRequest* request, int32_t milliseconds)
{
    EACP_FIND(HTTP::Request, target, request);
    target->timeout = Time::MS {milliseconds};
}

void eacp_request_add_form_field(EacpRequest* request,
                                 const char* name,
                                 const char* value)
{
    EACP_FIND(HTTP::Request, target, request);
    target->addFormField(text(name), text(value));
}

void eacp_request_add_form_file(EacpRequest* request,
                                const char* name,
                                const char* path)
{
    EACP_FIND(HTTP::Request, target, request);
    target->addFileField(text(name), text(path));
}

void eacp_request_send(EacpRequest* request, EacpResponseFn received)
{
    EACP_FIND(HTTP::Request, target, request);
    guarded(__func__, [&] { HTTP::asyncRequest(*target, deliver(received)); });
}

void eacp_request_download(EacpRequest* request,
                           const char* path,
                           EacpResponseFn received)
{
    EACP_FIND(HTTP::Request, target, request);
    guarded(__func__,
            [&]
            {
                auto download = HTTP::DownloadRequest {};
                static_cast<HTTP::Request&>(download) = *target;
                download.filePath = text(path);
                HTTP::asyncDownload(download, deliver(received));
            });
}

EacpResponse* eacp_request_perform(EacpRequest* request)
{
    EACP_FIND(HTTP::Request, target, request, nullptr);
    return guarded(__func__,
                   [&]
                   {
                       return reinterpret_cast<EacpResponse*>(own(
                           std::make_unique<HTTP::Response>(target->perform())));
                   });
}

const char* eacp_request_method(EacpRequest* request)
{
    EACP_FIND(HTTP::Request, target, request, copyOut(""));
    return copyOut(target->type);
}

const char* eacp_request_path(EacpRequest* request)
{
    EACP_FIND(HTTP::Request, target, request, copyOut(""));
    return copyOut(target->pathWithoutQuery());
}

const char* eacp_request_body(EacpRequest* request)
{
    EACP_FIND(HTTP::Request, target, request, copyOut(""));
    return copyOut(target->body);
}

const char* eacp_request_header(EacpRequest* request, const char* name)
{
    EACP_FIND(HTTP::Request, target, request, copyOut(""));
    return copyOut(target->getHeader(text(name)));
}

const char* eacp_request_param(EacpRequest* request, const char* name)
{
    EACP_FIND(HTTP::Request, target, request, copyOut(""));
    return copyOut(target->getParam(text(name)));
}

int32_t eacp_response_status(EacpResponse* response)
{
    EACP_FIND(HTTP::Response, target, response, 0);
    return target->statusCode;
}

const char* eacp_response_error(EacpResponse* response)
{
    EACP_FIND(HTTP::Response, target, response, copyOut(""));
    return copyOut(target->error);
}

const char* eacp_response_body(EacpResponse* response)
{
    EACP_FIND(HTTP::Response, target, response, copyOut(""));
    return copyOut(target->content);
}

int64_t eacp_response_size(EacpResponse* response)
{
    EACP_FIND(HTTP::Response, target, response, 0);
    return static_cast<int64_t>(target->content.size());
}

int64_t eacp_response_read(EacpResponse* response, void* destination, int64_t capacity)
{
    EACP_FIND(HTTP::Response, target, response, 0);

    if (destination == nullptr || capacity <= 0)
        return 0;

    auto size = static_cast<int64_t>(target->content.size());
    auto count = std::min(capacity, size);
    std::memcpy(destination, target->content.data(), static_cast<size_t>(count));
    return count;
}

const char* eacp_response_header(EacpResponse* response, const char* name)
{
    EACP_FIND(HTTP::Response, target, response, copyOut(""));
    auto wanted = text(name);

    for (const auto& [key, value]: target->headers)
        if (sameName(key, wanted))
            return copyOut(value);

    return copyOut("");
}

void eacp_response_free(EacpResponse* response)
{
    release<HTTP::Response>(response, __func__);
}

void eacp_response_set_status(EacpResponse* response, int32_t status)
{
    EACP_FIND(HTTP::Response, target, response);
    target->statusCode = status;
}

void eacp_response_set_header(EacpResponse* response,
                              const char* name,
                              const char* value)
{
    EACP_FIND(HTTP::Response, target, response);
    target->setHeader(text(name), text(value));
}

void eacp_response_set_body(EacpResponse* response,
                            const char* body,
                            const char* content_type)
{
    EACP_FIND(HTTP::Response, target, response);
    target->setContent(text(body), text(content_type));
}

EacpServer* eacp_server_new(bool all_interfaces)
{
    auto options = HTTP::ServerOptions {};
    options.bindTo = interfaceFrom(all_interfaces);
    return reinterpret_cast<EacpServer*>(
        own(std::make_unique<HTTP::Server>(options)));
}

void eacp_server_free(EacpServer* server)
{
    release<HTTP::Server>(server, __func__, When::whenIdle);
}

void eacp_server_route(EacpServer* server,
                       const char* method,
                       const char* path,
                       EacpRouteFn handler)
{
    EACP_FIND(HTTP::Server, target, server);
    target->addRoute(text(method), text(path), route(handler));
}

bool eacp_server_listen(EacpServer* server, int32_t port)
{
    EACP_FIND(HTTP::Server, target, server, false);

    if (!isPort(port, __func__))
        return false;

    return guarded(__func__, [&] { return target->listen(port); });
}

int32_t eacp_server_port(EacpServer* server)
{
    EACP_FIND(HTTP::Server, target, server, -1);
    return target->boundPort();
}

void eacp_server_stop(EacpServer* server)
{
    EACP_FIND(HTTP::Server, target, server);
    target->stop();
}

EacpSocket* eacp_socket_open(const char* url,
                             EacpAction opened,
                             EacpMessageFn received,
                             EacpCloseFn closed,
                             EacpTextFn failed)
{
    return guarded(__func__,
                   [&]
                   {
                       auto socket = std::make_unique<WebSocket::Connection>(
                           text(url),
                           callbacksFrom({opened, received, closed, failed}));
                       return reinterpret_cast<EacpSocket*>(own(std::move(socket)));
                   });
}

void eacp_socket_free(EacpSocket* socket)
{
    release<WebSocket::Connection>(socket, __func__, When::whenIdle);
}

void eacp_socket_send(EacpSocket* socket, const char* value)
{
    EACP_FIND(WebSocket::Connection, target, socket);
    target->send(text(value));
}

void eacp_socket_send_bytes(EacpSocket* socket, const void* data, int64_t bytes)
{
    EACP_FIND(WebSocket::Connection, target, socket);
    target->sendBinary(bytesFrom(data, bytes));
}

void eacp_socket_close(EacpSocket* socket)
{
    EACP_FIND(WebSocket::Connection, target, socket);
    target->close();
}

bool eacp_socket_is_open(EacpSocket* socket)
{
    EACP_FIND(WebSocket::Connection, target, socket, false);
    return target->state() == WebSocket::State::open;
}

EacpSocketServer* eacp_socket_server_new(bool all_interfaces,
                                         EacpClientFn connected,
                                         EacpClientMessageFn received,
                                         EacpClientFn disconnected)
{
    auto callbacks = WebSocket::ServerCallbacks {};
    callbacks.onConnect =
        [connected](WebSocket::ClientId client, const WebSocket::Handshake&)
    { call(connected, static_cast<int64_t>(client)); };
    callbacks.onMessage =
        [received](WebSocket::ClientId client, const WebSocket::Message& message)
    {
        auto copy = message.data;
        call(received,
             static_cast<int64_t>(client),
             static_cast<void*>(copy.data()),
             static_cast<int64_t>(copy.size()),
             message.type == WebSocket::MessageType::binary);
    };
    callbacks.onDisconnect =
        [disconnected](WebSocket::ClientId client, const WebSocket::CloseStatus&)
    { call(disconnected, static_cast<int64_t>(client)); };
    callbacks.onError = [](const std::string& error)
    { report("eacp_socket_server", error); };

    auto options = WebSocket::ServerOptions {};
    options.bindTo = interfaceFrom(all_interfaces);
    return reinterpret_cast<EacpSocketServer*>(own(
        std::make_unique<WebSocket::Server>(std::move(callbacks), options)));
}

void eacp_socket_server_free(EacpSocketServer* server)
{
    release<WebSocket::Server>(server, __func__, When::whenIdle);
}

bool eacp_socket_server_listen(EacpSocketServer* server, int32_t port)
{
    EACP_FIND(WebSocket::Server, target, server, false);

    if (!isPort(port, __func__))
        return false;

    return target->listen(static_cast<std::uint16_t>(port));
}

int32_t eacp_socket_server_port(EacpSocketServer* server)
{
    EACP_FIND(WebSocket::Server, target, server, 0);
    return target->boundPort();
}

int32_t eacp_socket_server_count(EacpSocketServer* server)
{
    EACP_FIND(WebSocket::Server, target, server, 0);
    return target->clientCount();
}

void eacp_socket_server_send(EacpSocketServer* server, int64_t client, const char* value)
{
    EACP_FIND(WebSocket::Server, target, server);
    target->send(static_cast<WebSocket::ClientId>(client), text(value));
}

void eacp_socket_server_send_bytes(EacpSocketServer* server,
                                   int64_t client,
                                   const void* data,
                                   int64_t bytes)
{
    EACP_FIND(WebSocket::Server, target, server);
    target->sendBinary(static_cast<WebSocket::ClientId>(client),
                       bytesFrom(data, bytes));
}

void eacp_socket_server_broadcast(EacpSocketServer* server, const char* value)
{
    EACP_FIND(WebSocket::Server, target, server);
    target->broadcast(text(value));
}

void eacp_socket_server_disconnect(EacpSocketServer* server, int64_t client)
{
    EACP_FIND(WebSocket::Server, target, server);
    target->close(static_cast<WebSocket::ClientId>(client));
}
