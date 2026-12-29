#ifndef _MBS_F_TEST_FAKE_SBI_PEERS_HH_
#define _MBS_F_TEST_FAKE_SBI_PEERS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: a server over HTTP/2 without TLS that stands in for the peers of the MBSF in the tests that start the real open5gs-mbsfd
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the “License”).  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an “AS IS” BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

/* The MBSF reaches the NRF, the MB-SMF and the MBSTF over the SBI of Open5GS, which is HTTP/2 without TLS. FakeSbiPeers is one such server on the loopback
 * interface: every request it receives is given to a function of the test, which says what the peer answers, and is kept so that the test can say what the
 * MBSF asked. One server can be all the peers at once, because what a peer is shows in the path of the request (nnrf-nfm, nnrf-disc, nmbsmf-mbssession,
 * nmbstf-distsession) and the NF profiles that the fake NRF returns name the same port. */

#include <netinet/in.h>
#include <nghttp2/nghttp2.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace daemonharness {

struct PeerRequest {
    std::string method;
    std::string path;                                  /* with the query, as the request line has it */
    std::string body;
    std::map<std::string, std::string> headers;        /* names in lower case */

    std::string header(const std::string &name) const
    {
        const auto found = headers.find(name);
        return found == headers.end() ? std::string() : found->second;
    }
    /* The path without the query. */
    std::string route() const { return path.substr(0, path.find('?')); }
};

struct PeerReply {
    int status = 200;
    std::string body;
    std::map<std::string, std::string> headers;        /* Content-Type is application/json unless it is given */
};

class FakeSbiPeers {
public:
    using Handler = std::function<PeerReply(const PeerRequest &)>;

    FakeSbiPeers() = default;
    FakeSbiPeers(const FakeSbiPeers &) = delete;
    FakeSbiPeers &operator=(const FakeSbiPeers &) = delete;
    ~FakeSbiPeers() { stop(); }

    /* Listens on a port of the loopback interface that the system chooses; false if it could not. */
    bool start(Handler handler)
    {
        m_handler = std::move(handler);
        m_listen = socket(AF_INET, SOCK_STREAM, 0);
        if (m_listen < 0) return false;
        int one = 1;
        setsockopt(m_listen, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        if (bind(m_listen, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 || listen(m_listen, 16) != 0) return false;
        socklen_t length = sizeof(address);
        getsockname(m_listen, reinterpret_cast<sockaddr *>(&address), &length);
        m_port = ntohs(address.sin_port);
        m_running = true;
        m_acceptor = std::thread([this] { acceptLoop(); });
        return true;
    }

    void stop()
    {
        if (!m_running.exchange(false)) return;
        if (m_acceptor.joinable()) m_acceptor.join();
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto &thread : m_connections) if (thread.joinable()) thread.join();
            m_connections.clear();
        }
        if (m_listen >= 0) close(m_listen);
        m_listen = -1;
    }

    unsigned port() const { return m_port; }
    std::string apiRoot() const { return "http://127.0.0.1:" + std::to_string(m_port); }

    /* What the server has been asked so far. */
    std::vector<PeerRequest> seen() const
    {
        std::lock_guard<std::mutex> lock(m_seenMutex);
        return m_seen;
    }
    /* The requests so far with the method \p method and a path that starts with \p prefix. */
    std::vector<PeerRequest> seen(const std::string &method, const std::string &prefix) const
    {
        std::vector<PeerRequest> found;
        for (const auto &request : seen()) if (request.method == method && request.path.compare(0, prefix.size(), prefix) == 0) found.push_back(request);
        return found;
    }

private:
    struct Stream {
        PeerRequest request;
        PeerReply reply;
        std::size_t sent = 0;
    };
    struct Connection {
        FakeSbiPeers *peers;
        int fd;
        std::map<std::int32_t, std::unique_ptr<Stream>> streams;
    };

    void acceptLoop()
    {
        while (m_running) {
            pollfd p{m_listen, POLLIN, 0};
            if (poll(&p, 1, 100) <= 0) continue;
            const int fd = accept(m_listen, nullptr, nullptr);
            if (fd < 0) continue;
            std::lock_guard<std::mutex> lock(m_mutex);
            m_connections.emplace_back([this, fd] { serve(fd); });
        }
    }

    static ssize_t onSend(nghttp2_session *, const std::uint8_t *data, std::size_t length, int, void *user)
    {
        auto *c = static_cast<Connection *>(user);
        const ssize_t n = send(c->fd, data, length, MSG_NOSIGNAL);
        return n < 0 ? static_cast<ssize_t>(NGHTTP2_ERR_CALLBACK_FAILURE) : n;
    }
    static int onBeginHeaders(nghttp2_session *, const nghttp2_frame *frame, void *user)
    {
        auto *c = static_cast<Connection *>(user);
        if (frame->hd.type == NGHTTP2_HEADERS && frame->headers.cat == NGHTTP2_HCAT_REQUEST) c->streams[frame->hd.stream_id].reset(new Stream());
        return 0;
    }
    static int onHeader(nghttp2_session *, const nghttp2_frame *frame, const std::uint8_t *name, std::size_t namelen, const std::uint8_t *value, std::size_t valuelen,
                        std::uint8_t, void *user)
    {
        auto *c = static_cast<Connection *>(user);
        const auto found = c->streams.find(frame->hd.stream_id);
        if (found == c->streams.end()) return 0;
        const std::string n(reinterpret_cast<const char *>(name), namelen), v(reinterpret_cast<const char *>(value), valuelen);
        PeerRequest &r = found->second->request;
        if (n == ":method") r.method = v;
        else if (n == ":path") r.path = v;
        else r.headers[n] = v;
        return 0;
    }
    static int onData(nghttp2_session *, std::uint8_t, std::int32_t stream_id, const std::uint8_t *data, std::size_t length, void *user)
    {
        auto *c = static_cast<Connection *>(user);
        const auto found = c->streams.find(stream_id);
        if (found != c->streams.end()) found->second->request.body.append(reinterpret_cast<const char *>(data), length);
        return 0;
    }
    static ssize_t readBody(nghttp2_session *, std::int32_t, std::uint8_t *buffer, std::size_t length, std::uint32_t *flags, nghttp2_data_source *source, void *)
    {
        auto *stream = static_cast<Stream *>(source->ptr);
        const std::size_t left = stream->reply.body.size() - stream->sent;
        const std::size_t n = left < length ? left : length;
        std::memcpy(buffer, stream->reply.body.data() + stream->sent, n);
        stream->sent += n;
        if (stream->sent == stream->reply.body.size()) *flags |= NGHTTP2_DATA_FLAG_EOF;
        return static_cast<ssize_t>(n);
    }
    static int onFrame(nghttp2_session *session, const nghttp2_frame *frame, void *user)
    {
        auto *c = static_cast<Connection *>(user);
        if ((frame->hd.type != NGHTTP2_HEADERS && frame->hd.type != NGHTTP2_DATA) || !(frame->hd.flags & NGHTTP2_FLAG_END_STREAM)) return 0;
        const auto found = c->streams.find(frame->hd.stream_id);
        if (found == c->streams.end()) return 0;
        Stream *stream = found->second.get();
        {
            std::lock_guard<std::mutex> lock(c->peers->m_seenMutex);
            c->peers->m_seen.push_back(stream->request);
        }
        stream->reply = c->peers->m_handler(stream->request);
        if (!stream->reply.headers.count("content-type") && !stream->reply.body.empty()) stream->reply.headers["content-type"] = "application/json";
        /* The names and the values stay in this list until the response is submitted, which copies them. */
        std::vector<std::pair<std::string, std::string>> fields;
        fields.emplace_back(":status", std::to_string(stream->reply.status));
        fields.emplace_back("content-length", std::to_string(stream->reply.body.size()));
        for (const auto &h : stream->reply.headers) fields.emplace_back(h.first, h.second);
        std::vector<nghttp2_nv> nv;
        for (const auto &field : fields) {
            nghttp2_nv entry;
            entry.name = reinterpret_cast<std::uint8_t *>(const_cast<char *>(field.first.data()));
            entry.namelen = field.first.size();
            entry.value = reinterpret_cast<std::uint8_t *>(const_cast<char *>(field.second.data()));
            entry.valuelen = field.second.size();
            entry.flags = NGHTTP2_NV_FLAG_NONE;
            nv.push_back(entry);
        }
        nghttp2_data_provider provider;
        provider.source.ptr = stream;
        provider.read_callback = &FakeSbiPeers::readBody;
        nghttp2_submit_response(session, frame->hd.stream_id, nv.data(), nv.size(), stream->reply.body.empty() ? nullptr : &provider);
        return 0;
    }
    static int onClose(nghttp2_session *, std::int32_t stream_id, std::uint32_t, void *user)
    {
        auto *c = static_cast<Connection *>(user);
        c->streams.erase(stream_id);
        return 0;
    }

    void serve(int fd)
    {
        Connection connection{this, fd, {}};
        nghttp2_session_callbacks *callbacks = nullptr;
        nghttp2_session_callbacks_new(&callbacks);
        nghttp2_session_callbacks_set_send_callback(callbacks, &FakeSbiPeers::onSend);
        nghttp2_session_callbacks_set_on_begin_headers_callback(callbacks, &FakeSbiPeers::onBeginHeaders);
        nghttp2_session_callbacks_set_on_header_callback(callbacks, &FakeSbiPeers::onHeader);
        nghttp2_session_callbacks_set_on_data_chunk_recv_callback(callbacks, &FakeSbiPeers::onData);
        nghttp2_session_callbacks_set_on_frame_recv_callback(callbacks, &FakeSbiPeers::onFrame);
        nghttp2_session_callbacks_set_on_stream_close_callback(callbacks, &FakeSbiPeers::onClose);
        nghttp2_session *session = nullptr;
        nghttp2_session_server_new(&session, callbacks, &connection);
        nghttp2_session_callbacks_del(callbacks);
        nghttp2_settings_entry settings[1] = {{NGHTTP2_SETTINGS_MAX_CONCURRENT_STREAMS, 100}};
        nghttp2_submit_settings(session, NGHTTP2_FLAG_NONE, settings, 1);
        std::uint8_t buffer[16384];
        while (m_running) {
            if (nghttp2_session_send(session) != 0) break;
            if (!nghttp2_session_want_read(session) && !nghttp2_session_want_write(session)) break;
            pollfd p{fd, POLLIN, 0};
            if (poll(&p, 1, 50) <= 0) continue;
            const ssize_t n = recv(fd, buffer, sizeof(buffer), 0);
            if (n <= 0) break;
            if (nghttp2_session_mem_recv(session, buffer, static_cast<std::size_t>(n)) < 0) break;
        }
        nghttp2_session_del(session);
        close(fd);
    }

    Handler m_handler;
    int m_listen = -1;
    unsigned m_port = 0;
    std::atomic<bool> m_running{false};
    std::thread m_acceptor;
    std::mutex m_mutex;
    std::vector<std::thread> m_connections;
    mutable std::mutex m_seenMutex;
    std::vector<PeerRequest> m_seen;
};

} /* namespace daemonharness */

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_TEST_FAKE_SBI_PEERS_HH_ */
