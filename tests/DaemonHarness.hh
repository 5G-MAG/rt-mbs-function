#ifndef _MBS_F_TEST_DAEMON_HARNESS_HH_
#define _MBS_F_TEST_DAEMON_HARNESS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: what the tests share that start the real open5gs-mbsfd and talk to it over HTTP/2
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

/* The handlers of the Nmbsf APIs take an Open5GS SBI stream of the HTTP server of the process and answer on it, so what they do with a request is proved by the
 * daemon that owns the server: start() runs the real open5gs-mbsfd (its path is the first argument of the test) on a configuration of its own and request()
 * sends one HTTP/2 request, without TLS as the SBI of Open5GS has it, and returns the status, the headers and the body of the answer. No other function takes
 * part: unless the test sets g_nrfUri to a FakeSbiPeers (FakeSbiPeers.hh), there is no NRF, MB-SMF or MBSTF, so what needs one of them is not proved. */

#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <arpa/inet.h>
#include <netinet/in.h>

#include <curl/curl.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>
#include <thread>
#include <vector>

namespace daemonharness {

inline int g_pass = 0;
inline int g_fail = 0;
inline std::string g_dir;
/* The URI of the NRF that the daemon is configured with; a port that nothing listens on when it is empty. */
inline std::string g_nrfUri;
/* The port of the MBS AF server of the daemon (the User Service Description retrieval API of MBS-5); a port that nothing listens on at the time when it is 0. */
inline unsigned g_mbsafPort = 0;
/* The mbsf.nrParameters of the daemon (lines under mbsf:, indented by two spaces): the radio frequency that a Broadcast Distribution Session is announced with. A Broadcast session
 * that the MBSF has no frequency for is refused (case 7bfb92f39cec), so the default is one frequency, the default entry that names no FSA identifier; a test that needs
 * another one sets this before it starts the daemon. */
inline std::string g_nrParameters = "  nrParameters:\n    - freqBandIndicator: 78\n      aRFCNValue: 633334\n";

inline void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

inline std::string writeFile(const std::string &name, const std::string &text)
{
    const std::string path = g_dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

/* A port that nothing listens on at the moment. */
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

/* The daemon, started on a configuration and stopped at the end. */
struct Daemon {
    pid_t pid = -1;
    Daemon() = default;
    Daemon(const Daemon &) = delete;
    Daemon &operator=(const Daemon &) = delete;
    ~Daemon()
    {
        if (pid <= 0) return;
        int status = 0;
        kill(pid, SIGTERM);
        for (int i = 0; i < 100 && waitpid(pid, &status, WNOHANG) != pid; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (waitpid(pid, &status, WNOHANG) == 0) { kill(pid, SIGKILL); waitpid(pid, &status, 0); }
    }
};

/* The configuration of an MBSF with its Nmbsf servers on \p port, \p extra being further lines under mbsf: (indented by two spaces). */
inline std::string configuration(unsigned port, const std::string &extra = std::string())
{
    return "logger:\n  level: info\n"
           "global:\n  max:\n    ue: 128\n"
           "mbsf:\n"
           "  sbi:\n    server:\n      - address: 127.0.0.1\n        port: " + std::to_string(port) + "\n"
           "    client:\n      nrf:\n        - uri: " + (g_nrfUri.empty() ? "http://127.0.0.1:" + std::to_string(freePort()) : g_nrfUri) + "\n"
           "  mbsUserServices:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
           "  mbsUserDataIngestSession:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
           "  userServiceAnnouncement:\n    docRoot: " + g_dir + "/docroot\n" + g_nrParameters + extra +
           "mbsaf:\n  server:\n    - addr: 127.0.0.1\n      port: " + std::to_string(g_mbsafPort ? g_mbsafPort : freePort()) + "\n";
}

/* Starts the daemon; false when it has not opened its port within \p seconds (it may have stopped). */
inline bool start(Daemon &d, const std::string &daemon_path, unsigned port, int seconds, const std::string &extra = std::string())
{
    const std::string config = writeFile("mbsf.yaml", configuration(port, extra));
    const std::string log = g_dir + "/mbsf.log";
    d.pid = fork();
    if (d.pid == 0) {
        const int fd = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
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
    bool answered = false;
    long status = 0;
    std::string body;
    std::map<std::string, std::string> headers;   /* names in lower case, as HTTP/2 has them */

    std::string header(const std::string &name) const
    {
        const auto found = headers.find(name);
        return found == headers.end() ? std::string() : found->second;
    }
    bool has(const std::string &name) const { return headers.count(name) != 0; }
    /* The body has the member \p name with the value \p value (a string or a literal such as 5 or true), whatever the white space. */
    bool member(const std::string &name, const std::string &value) const
    {
        return std::regex_search(body, std::regex("\"" + name + "\"\\s*:\\s*" + value));
    }
};

inline size_t onBody(char *data, size_t size, size_t n, void *out) { static_cast<std::string *>(out)->append(data, size * n); return size * n; }

inline size_t onHeader(char *data, size_t size, size_t n, void *out)
{
    const std::string line(data, size * n);
    const auto colon = line.find(':');
    if (colon != std::string::npos && colon > 0) {
        std::string name = line.substr(0, colon), value = line.substr(colon + 1);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.erase(value.begin());
        while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) value.pop_back();
        (*static_cast<std::map<std::string, std::string> *>(out))[name] = value;
    }
    return size * n;
}

/* One request over HTTP/2 without TLS (HTTP/1.1 when \p http11, the version of the MBS AF server). \p content_type is the Content-Type of \p body when there is one;
 * \p headers are further header lines. */
inline Reply request(unsigned port, const std::string &method, const std::string &path, const std::string &body = std::string(),
                     const std::string &content_type = "application/json", const std::vector<std::string> &headers = std::vector<std::string>(),
                     bool http11 = false)
{
    Reply reply;
    CURL *h = curl_easy_init();
    if (!h) return reply;
    struct curl_slist *list = nullptr;
    if (!body.empty()) list = curl_slist_append(list, ("Content-Type: " + content_type).c_str());
    for (const auto &line : headers) list = curl_slist_append(list, line.c_str());
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + path;
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTP_VERSION, static_cast<long>(http11 ? CURL_HTTP_VERSION_1_1 : CURL_HTTP_VERSION_2_PRIOR_KNOWLEDGE));
    if (method == "GET") {
        curl_easy_setopt(h, CURLOPT_HTTPGET, 1L);
    } else {
        curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, method.c_str());
        if (!body.empty()) {
            curl_easy_setopt(h, CURLOPT_POSTFIELDS, body.c_str());
            curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
        }
    }
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, list);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &reply.body);
    curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, onHeader);
    curl_easy_setopt(h, CURLOPT_HEADERDATA, &reply.headers);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 60L);
    if (curl_easy_perform(h) == CURLE_OK) {
        reply.answered = true;
        curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &reply.status);
    }
    curl_slist_free_all(list);
    curl_easy_cleanup(h);
    return reply;
}

/* The path of a resource below the collection that a Location header names: the part of the URI after the authority. */
inline std::string pathOf(const std::string &uri)
{
    const auto scheme = uri.find("://");
    if (scheme == std::string::npos) return uri;
    const auto slash = uri.find('/', scheme + 3);
    return slash == std::string::npos ? std::string() : uri.substr(slash);
}

/* A directory of its own for the files of the daemon, and curl, for the duration of the test. */
struct Fixture {
    explicit Fixture(const char *prefix)
    {
        std::string pattern = std::string("/tmp/") + prefix + "-XXXXXX";
        std::vector<char> buffer(pattern.begin(), pattern.end());
        buffer.push_back('\0');
        if (mkdtemp(buffer.data())) {
            g_dir = buffer.data();
            mkdir((g_dir + "/docroot").c_str(), 0700);
        }
        curl_global_init(CURL_GLOBAL_DEFAULT);
    }
    ~Fixture()
    {
        curl_global_cleanup();
        if (!g_dir.empty()) std::filesystem::remove_all(g_dir);
    }
    bool ok() const { return !g_dir.empty(); }
    int result() const { std::printf("%d passed, %d failed\n", g_pass, g_fail); return g_fail == 0 ? 0 : 1; }
};

} /* namespace daemonharness */

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_TEST_DAEMON_HARNESS_HH_ */
