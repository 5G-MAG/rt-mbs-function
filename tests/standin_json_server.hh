#ifndef _TEST_STANDIN_JSON_SERVER_HH_
#define _TEST_STANDIN_JSON_SERVER_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: a stand-in for a JSON service (the BSF, the AAnF) in the tests
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <microhttpd.h>

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

/* A server of the loopback interface that answers every request as it is told to, and keeps what it was asked. */
class StandInJsonServer {
public:
    struct Seen {
        std::string method, url, contentType, accept, body;
    };

    bool start()
    {
        sockaddr_in loopback{};
        loopback.sin_family = AF_INET;
        loopback.sin_port = 0;
        loopback.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        m_daemon = MHD_start_daemon(MHD_USE_INTERNAL_POLLING_THREAD, 0, nullptr, nullptr, &StandInJsonServer::handler, this, MHD_OPTION_SOCK_ADDR, &loopback, MHD_OPTION_END);
        if (!m_daemon) return false;
        const MHD_DaemonInfo *info = MHD_get_daemon_info(m_daemon, MHD_DAEMON_INFO_BIND_PORT);
        m_port = info ? info->port : 0;
        return m_port != 0;
    }
    ~StandInJsonServer()
    {
        if (m_daemon) MHD_stop_daemon(m_daemon);
    }
    std::string url() const { return "http://127.0.0.1:" + std::to_string(m_port); }
    std::uint16_t port() const { return m_port; }

    /* What the server answers to the next requests. */
    void answer(int status, const std::string &body, const std::string &location = std::string())
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = status;
        m_body = body;
        m_location = location;
    }
    std::vector<Seen> seen()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_seen;
    }
    void forget()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_seen.clear();
    }

private:
    static MHD_Result handler(void *cls, MHD_Connection *connection, const char *url, const char *method, const char *, const char *upload_data, size_t *upload_size,
                              void **con_cls)
    {
        auto *self = static_cast<StandInJsonServer *>(cls);
        if (!*con_cls) {
            *con_cls = new std::string();
            return MHD_YES;
        }
        auto *body = static_cast<std::string *>(*con_cls);
        if (*upload_size) {
            body->append(upload_data, *upload_size);
            *upload_size = 0;
            return MHD_YES;
        }
        Seen seen;
        seen.method = method;
        seen.url = url;
        seen.body = *body;
        if (const char *v = MHD_lookup_connection_value(connection, MHD_HEADER_KIND, "Content-Type")) seen.contentType = v;
        if (const char *v = MHD_lookup_connection_value(connection, MHD_HEADER_KIND, "Accept")) seen.accept = v;
        int status;
        std::string response_body, location;
        {
            std::lock_guard<std::mutex> lock(self->m_mutex);
            self->m_seen.push_back(seen);
            status = self->m_status;
            response_body = self->m_body;
            location = self->m_location;
        }
        delete body;
        *con_cls = nullptr;
        MHD_Response *response = MHD_create_response_from_buffer(response_body.size(), const_cast<char *>(response_body.data()), MHD_RESPMEM_MUST_COPY);
        MHD_add_response_header(response, "Content-Type", "application/json");
        if (!location.empty()) MHD_add_response_header(response, "Location", location.c_str());
        const MHD_Result result = MHD_queue_response(connection, static_cast<unsigned>(status), response);
        MHD_destroy_response(response);
        return result;
    }

    MHD_Daemon *m_daemon = nullptr;
    std::uint16_t m_port = 0;
    std::mutex m_mutex;
    int m_status = 500;
    std::string m_body, m_location;
    std::vector<Seen> m_seen;
};


#endif /* _TEST_STANDIN_JSON_SERVER_HH_ */
