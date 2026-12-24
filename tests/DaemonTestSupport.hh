#ifndef _MBS_F_TEST_DAEMON_SUPPORT_HH_
#define _MBS_F_TEST_DAEMON_SUPPORT_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: tests: the daemon and HTTP/2 requests to it
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

/* What the tests that start the real open5gs-mbsfd share: the daemon in a process of its own, its configuration, and a request over HTTP/2 without TLS (the SBI of Open5GS). */

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <netinet/in.h>

#include <curl/curl.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

inline int g_pass = 0;
inline int g_fail = 0;

inline void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

inline std::string g_dir;

inline std::string writeFile(const std::string &name, const std::string &text)
{
    const std::string path = g_dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

inline std::string readFile(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

inline unsigned freePort()
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a{};
    a.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    bind(fd, reinterpret_cast<struct sockaddr *>(&a), sizeof(a));
    socklen_t len = sizeof(a);
    getsockname(fd, reinterpret_cast<struct sockaddr *>(&a), &len);
    close(fd);
    return ntohs(a.sin_port);
}

inline bool listening(unsigned port)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    const bool up = connect(fd, reinterpret_cast<struct sockaddr *>(&a), sizeof(a)) == 0;
    close(fd);
    return up;
}

struct Daemon {
    pid_t pid = -1;
    std::string log_path;
    Daemon() = default;
    Daemon(const Daemon &) = delete;
    Daemon &operator=(const Daemon &) = delete;
    ~Daemon() { stop(); }
    void stop()
    {
        if (pid <= 0) return;
        int status = 0;
        kill(pid, SIGTERM);
        for (int i = 0; i < 100 && waitpid(pid, &status, WNOHANG) != pid; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (waitpid(pid, &status, WNOHANG) == 0) { kill(pid, SIGKILL); waitpid(pid, &status, 0); }
        pid = -1;
    }
    std::string log() const { return readFile(log_path); }
};

/* The configuration of an MBSF with its Nmbsf servers on \p port; \p mbsf_extra is text for the mbsf section (indented by 2). */
inline std::string configuration(unsigned port, const std::string &mbsf_extra)
{
    return "logger:\n  level: info\n"
           "global:\n  max:\n    ue: 128\n"
           "mbsf:\n" + mbsf_extra +
           "  sbi:\n    server:\n      - address: 127.0.0.1\n        port: " + std::to_string(port) + "\n"
           "    client:\n      nrf:\n        - uri: http://127.0.0.1:" + std::to_string(freePort()) + "\n"
           "  mbsUserServices:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
           "  mbsUserDataIngestSession:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
           "  userServiceAnnouncement:\n    docRoot: " + g_dir + "/docroot\n"
           "mbsaf:\n  server:\n    - addr: 127.0.0.1\n      port: " + std::to_string(freePort()) + "\n";
}

inline bool start(Daemon &d, const std::string &daemon_path, const std::string &config_text, unsigned port, int seconds)
{
    const std::string config = writeFile("mbsf.yaml", config_text);
    d.log_path = g_dir + "/mbsf-" + std::to_string(port) + ".log";
    d.pid = fork();
    if (d.pid == 0) {
        const int fd = open(d.log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        dup2(fd, 1);
        dup2(fd, 2);
        execl(daemon_path.c_str(), daemon_path.c_str(), "-c", config.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }
    const auto begin = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - begin < std::chrono::seconds(seconds)) {
        int status = 0;
        if (waitpid(d.pid, &status, WNOHANG) == d.pid) { d.pid = -1; return false; }
        if (listening(port)) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

struct Reply {
    long status = 0;
    std::map<std::string, std::string> headers;
    std::string body;
    bool failed = true;
};

inline size_t onBody(char *data, size_t size, size_t n, void *out) { static_cast<std::string *>(out)->append(data, size * n); return size * n; }
inline size_t onHeader(char *data, size_t size, size_t n, void *out)
{
    const std::string line(data, size * n);
    const auto colon = line.find(':');
    if (colon != std::string::npos && colon > 0) {
        std::string name = line.substr(0, colon), value = line.substr(colon + 1);
        for (auto &c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.erase(value.begin());
        while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) value.pop_back();
        (*static_cast<std::map<std::string, std::string> *>(out))[name] = value;
    }
    return size * n;
}

/* One request over HTTP/2 without TLS (the SBI of Open5GS) with the header fields of \p extra, each as "Name: value". */
inline Reply send(unsigned port, const std::string &method, const std::string &path, const std::vector<std::string> &extra)
{
    Reply reply;
    CURL *h = curl_easy_init();
    struct curl_slist *headers = nullptr;
    for (const auto &line : extra) headers = curl_slist_append(headers, line.c_str());
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + path;
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_2_PRIOR_KNOWLEDGE));
    curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, method.c_str());
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &reply.body);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, onHeader);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &reply.headers);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 20L);
    reply.failed = curl_easy_perform(h) != CURLE_OK;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &reply.status);
    curl_slist_free_all(headers);
    curl_easy_cleanup(h);
    return reply;
}

inline bool contains(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }

/* The answer of the clause: the status, the problem document and the cause in it. */
inline bool problemWith(const Reply &r, long status, const std::string &cause)
{
    const auto type = r.headers.find("content-type");
    const bool ok = !r.failed && r.status == status && type != r.headers.end() && contains(type->second, "application/problem+json") &&
                    contains(r.body, "\"cause\":\"" + cause + "\"") && contains(r.body, "\"status\":" + std::to_string(status));
    if (!ok) std::printf("      status %ld%s, body %s\n", r.status, r.failed ? " (transfer failed)" : "", r.body.c_str());
    return ok;
}

inline bool forbiddenWith(const Reply &r, const std::string &cause) { return problemWith(r, 403, cause); }

/* A request that the API handler itself answered (the resource does not exist, the 404 of the handler), not refused before it. */
inline bool reachedTheHandler(const Reply &r)
{
    const bool ok = !r.failed && r.status != 0 && r.status != 401 && r.status != 403 && !contains(r.body, "CCA") && !contains(r.body, "FAILOVER");
    if (!ok) std::printf("      status %ld%s, body %s\n", r.status, r.failed ? " (transfer failed)" : "", r.body.c_str());
    return ok;
}

inline const char *const USER_SERVICE_PATH = "/nmbsf-mbs-us/v1/mbs-user-services/no-such-service";
inline const char *const INGEST_PATH = "/nmbsf-mbs-ud-ingest/v1/mbs-ud-ingest-sessions/no-such-session";
inline const char *const NOTIFY_PATH = "/notify/v1/no-such-session/no-such-key";


#endif /* _MBS_F_TEST_DAEMON_SUPPORT_HH_ */
