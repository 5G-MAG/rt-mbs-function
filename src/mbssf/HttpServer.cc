/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the HTTP server of the MBS-10 reference point
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "HttpServer.hh"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <microhttpd.h>

MBSSF_NAMESPACE_START

struct HttpServerContext {
    Mbssf *mbssf;
    std::size_t maxBody;
};

namespace {

struct RequestState {
    HttpRequest request;
    std::vector<Delivery> deliveries;
    bool tooLarge = false;
    bool answered = false;
};

std::string lowerCase(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

MHD_Result collectHeader(void *cls, enum MHD_ValueKind, const char *key, const char *value)
{
    auto *request = static_cast<HttpRequest *>(cls);
    if (key && value) request->headers[lowerCase(key)] = value;
    return MHD_YES;
}

MHD_Result collectArgument(void *cls, enum MHD_ValueKind, const char *key, const char *value)
{
    auto *query = static_cast<std::string *>(cls);
    if (!query->empty()) *query += '&';
    *query += key ? key : "";
    if (value) *query += std::string("=") + value;
    return MHD_YES;
}

std::string peerOf(MHD_Connection *connection)
{
    const MHD_ConnectionInfo *info = MHD_get_connection_info(connection, MHD_CONNECTION_INFO_CLIENT_ADDRESS);
    if (!info || !info->client_addr) return std::string();
    char host[INET6_ADDRSTRLEN] = {0};
    const sockaddr *sa = info->client_addr;
    if (sa->sa_family == AF_INET) ::inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in *>(sa)->sin_addr, host, sizeof(host));
    else if (sa->sa_family == AF_INET6) {
        const in6_addr &a = reinterpret_cast<const sockaddr_in6 *>(sa)->sin6_addr;
        /* A client of an IPv4 address that reaches a dual stack socket is written as the IPv4 address. */
        if (IN6_IS_ADDR_V4MAPPED(&a)) ::inet_ntop(AF_INET, &a.s6_addr[12], host, sizeof(host));
        else ::inet_ntop(AF_INET6, &a, host, sizeof(host));
    }
    return host;
}

MHD_Result queue(MHD_Connection *connection, const HttpResponse &response)
{
    MHD_Response *r = MHD_create_response_from_buffer(response.body.size(), const_cast<char *>(response.body.data()), MHD_RESPMEM_MUST_COPY);
    if (!r) return MHD_NO;
    for (const auto &[name, value] : response.headers) MHD_add_response_header(r, name.c_str(), value.c_str());
    const MHD_Result result = MHD_queue_response(connection, static_cast<unsigned>(response.status), r);
    MHD_destroy_response(r);
    return result;
}

MHD_Result handler(void *cls, MHD_Connection *connection, const char *url, const char *method, const char *version, const char *upload_data,
                   size_t *upload_data_size, void **con_cls)
{
    auto *context = static_cast<HttpServerContext *>(cls);
    auto *state = static_cast<RequestState *>(*con_cls);
    if (!state) {
        state = new RequestState();
        state->request.method = method ? method : "";
        state->request.version = version ? version : "";
        state->request.peerAddress = peerOf(connection);
        MHD_get_connection_values(connection, MHD_HEADER_KIND, collectHeader, &state->request);
        std::string query;
        MHD_get_connection_values(connection, MHD_GET_ARGUMENT_KIND, collectArgument, &query);
        state->request.target = std::string(url ? url : "") + (query.empty() ? "" : "?" + query);
        *con_cls = state;
        return MHD_YES;
    }
    if (*upload_data_size > 0) {
        if (state->request.body.size() + *upload_data_size > context->maxBody) state->tooLarge = true;
        else state->request.body.append(upload_data, *upload_data_size);
        *upload_data_size = 0;
        return MHD_YES;
    }
    if (state->answered) return MHD_YES;
    state->answered = true;

    HttpResponse response;
    if (state->tooLarge) {
        response.status = 400;
        response.set("Server", context->mbssf->config().serverHeader);
    } else {
        HttpResult result = context->mbssf->handle(state->request, std::chrono::system_clock::now());
        response = std::move(result.response);
        state->deliveries = std::move(result.deliveries);
    }
    return queue(connection, response);
}

void completed(void *cls, MHD_Connection *, void **con_cls, enum MHD_RequestTerminationCode toe)
{
    auto *context = static_cast<HttpServerContext *>(cls);
    auto *state = static_cast<RequestState *>(*con_cls);
    if (!state) return;
    /* The MSK deliveries follow once the response has gone out, and not when the request was abandoned. */
    if (toe == MHD_REQUEST_TERMINATED_COMPLETED_OK) context->mbssf->deliver(state->deliveries);
    delete state;
    *con_cls = nullptr;
}

}  // namespace

HttpServer::HttpServer() = default;

HttpServer::~HttpServer() { stop(); }

bool HttpServer::start(Mbssf &mbssf, const Options &options)
{
    stop();
    if (options.tlsKeyPem.empty() != options.tlsCertPem.empty()) return false;
    m_key = options.tlsKeyPem;
    m_cert = options.tlsCertPem;
    m_tls = !m_key.empty();

    m_context = std::make_unique<HttpServerContext>(HttpServerContext{&mbssf, options.maxBody});
    HttpServerContext *raw = m_context.get();

    sockaddr_storage bind_addr{};
    bool have_addr = false;
    if (!options.address.empty()) {
        auto *v4 = reinterpret_cast<sockaddr_in *>(&bind_addr);
        auto *v6 = reinterpret_cast<sockaddr_in6 *>(&bind_addr);
        if (::inet_pton(AF_INET, options.address.c_str(), &v4->sin_addr) == 1) {
            v4->sin_family = AF_INET;
            v4->sin_port = htons(options.port);
            have_addr = true;
        } else if (::inet_pton(AF_INET6, options.address.c_str(), &v6->sin6_addr) == 1) {
            v6->sin6_family = AF_INET6;
            v6->sin6_port = htons(options.port);
            have_addr = true;
        } else {
            return false;
        }
    }

    unsigned flags = MHD_USE_INTERNAL_POLLING_THREAD;
    if (m_tls) flags |= MHD_USE_TLS;
    if (!have_addr) flags |= MHD_USE_DUAL_STACK;
    std::vector<MHD_OptionItem> opts;
    opts.push_back({MHD_OPTION_NOTIFY_COMPLETED, 0, nullptr});
    opts.back().value = reinterpret_cast<intptr_t>(&completed);
    opts.back().ptr_value = raw;
    opts.push_back({MHD_OPTION_THREAD_POOL_SIZE, static_cast<intptr_t>(std::max(1u, options.threads)), nullptr});
    opts.push_back({MHD_OPTION_CONNECTION_TIMEOUT, 30, nullptr});
    if (have_addr) opts.push_back({MHD_OPTION_SOCK_ADDR, 0, &bind_addr});
    if (m_tls) {
        opts.push_back({MHD_OPTION_HTTPS_MEM_KEY, 0, const_cast<char *>(m_key.c_str())});
        opts.push_back({MHD_OPTION_HTTPS_MEM_CERT, 0, const_cast<char *>(m_cert.c_str())});
    }
    opts.push_back({MHD_OPTION_END, 0, nullptr});

    m_daemon = MHD_start_daemon(flags, have_addr ? 0 : options.port, nullptr, nullptr, &handler, raw, MHD_OPTION_ARRAY, opts.data(), MHD_OPTION_END);
    if (!m_daemon) {
        m_tls = false;
        m_context.reset();
        return false;
    }
    const MHD_DaemonInfo *info = MHD_get_daemon_info(m_daemon, MHD_DAEMON_INFO_BIND_PORT);
    m_port = info ? info->port : options.port;
    return true;
}

void HttpServer::stop()
{
    if (m_daemon) {
        MHD_stop_daemon(m_daemon);
        m_daemon = nullptr;
    }
    m_context.reset();
}

MBSSF_NAMESPACE_STOP
