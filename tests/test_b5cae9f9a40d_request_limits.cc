/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the size limit of the JSON body of a request, test of the daemon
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

/* Case b5cae9f9a40d, the protocol errors of the Nmbsf APIs: the part that the specifications make mandatory and that the MBSF could do without a
 * configuration key, the 413 for a body that is too large.
 *
 * Starts the real open5gs-mbsfd (its path is the first argument) with no maximum body size configured, and sends a POST to each of the collections of the
 * Nmbsf_MBSUserService and Nmbsf_MBSUserDataIngestSession APIs with a JSON body at the limit and one octet over it.
 *
 * TS 29.580 V19.6.0 clause 6.1.7.1: “Protocol errors and application errors specified in table 5.2.7.2-1 of 3GPP TS 29.500 [4] shall be supported for an HTTP method if the corresponding HTTP status codes are specified as mandatory for that HTTP method in table 5.2.7.1-1 of 3GPP TS 29.500 [4].”
 *
 * TS 29.500 V19.7.1 clause 5.2.7.2: “If the received HTTP request contains content larger than the NF is able to process, the NF shall reject the HTTP request with the HTTP status code "413 Content Too Large".”
 *
 * TS 29.501 V19.5.0 clause 6.2: “The maximum size of the JSON body of any HTTP request/response shall not exceed 16 million octets before compression is applied, if any.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “MAX_JSON_SIZE_EXCEEDED | 413 Content Too Large | The request is rejected because the JSON payload size exceeds the allowed maximum size (see clause 6.2 of TS 29.501 [5]).”
 *
 * Without mbsf.maxRequestBodySize the MBSF took a request of any size to the JSON parser. The body that is over the limit is refused with 413 and a ProblemDetails
 * whose cause is MAX_JSON_SIZE_EXCEEDED; a body of exactly 16 million octets is not over it and is refused, as it is not an MBS User Service, an Ingest Session or
 * a subscription, for what it is (400). The shared Open5GS SBI server truncates what it hands on past its own limit, so the size is taken from the Content-Length. */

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

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <thread>

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

static std::string g_dir;

static std::string writeFile(const std::string &name, const std::string &text)
{
    const std::string path = g_dir + "/" + name;
    std::ofstream out(path, std::ios::binary);
    out << text;
    return path;
}

/* A port that nothing listens on at the moment. */
static unsigned freePort()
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

static bool listening(unsigned port)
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

/* The configuration of an MBSF with its Nmbsf servers on \p port and no maximum body size. */
static std::string configuration(unsigned port)
{
    return "logger:\n  level: info\n"
           "global:\n  max:\n    ue: 128\n"
           "mbsf:\n"
           "  sbi:\n    server:\n      - address: 127.0.0.1\n        port: " + std::to_string(port) + "\n"
           "    client:\n      nrf:\n        - uri: http://127.0.0.1:" + std::to_string(freePort()) + "\n"
           "  mbsUserServices:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
           "  mbsUserDataIngestSession:\n    - addr: 127.0.0.1\n      port: " + std::to_string(port) + "\n"
           "  userServiceAnnouncement:\n    docRoot: " + g_dir + "/docroot\n"
           "mbsaf:\n  server:\n    - addr: 127.0.0.1\n      port: " + std::to_string(freePort()) + "\n";
}

/* Starts the daemon; false when it has not opened its port within \p seconds (it may have stopped). */
static bool start(Daemon &d, const std::string &daemon_path, unsigned port, int seconds)
{
    const std::string config = writeFile("mbsf.yaml", configuration(port));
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
};

static size_t onBody(char *data, size_t size, size_t n, void *out) { static_cast<std::string *>(out)->append(data, size * n); return size * n; }

/* A POST of a JSON body over HTTP/2 without TLS (the SBI of Open5GS). */
static Reply post(unsigned port, const std::string &path, const std::string &body)
{
    Reply reply;
    CURL *h = curl_easy_init();
    if (!h) return reply;
    struct curl_slist *headers = curl_slist_append(nullptr, "Content-Type: application/json");
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + path;
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_2_PRIOR_KNOWLEDGE));
    curl_easy_setopt(h, CURLOPT_POST, 1L);
    curl_easy_setopt(h, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &reply.body);
    curl_easy_setopt(h, CURLOPT_TIMEOUT, 60L);
    if (curl_easy_perform(h) == CURLE_OK) {
        reply.answered = true;
        curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &reply.status);
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(h);
    return reply;
}

/* A JSON body of exactly the size given, which is a valid JSON document but none of the resources of the APIs. */
static std::string jsonBodyOfSize(size_t size)
{
    const std::string head = R"({"padding": ")";
    const std::string tail = R"("})";
    return head + std::string(size - head.size() - tail.size(), 'a') + tail;
}

static bool causeIs(const Reply &reply, const std::string &cause)
{
    return std::regex_search(reply.body, std::regex("\"cause\"\\s*:\\s*\"" + cause + "\""));
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    const std::string daemon_path(argv[1]);
    char dir[] = "/tmp/mbsf-json-limit-XXXXXX";
    if (!mkdtemp(dir)) { std::printf("mkdtemp failed\n"); return 2; }
    g_dir = dir;
    mkdir((g_dir + "/docroot").c_str(), 0700);
    curl_global_init(CURL_GLOBAL_DEFAULT);

    const unsigned port = freePort();
    {
        Daemon d;
        const bool up = start(d, daemon_path, port, 30);
        check(up, "b5cae9f9a40d the daemon starts without a maximum body size");
        if (up) {
            const struct { const char *name; const char *path; } collections[] = {
                {"the MBS User Services of Nmbsf_MBSUserService", "/nmbsf-mbs-us/v1/mbs-user-services"},
                {"the Ingest Sessions of Nmbsf_MBSUserDataIngestSession", "/nmbsf-mbs-ud-ingest/v1/sessions"},
                {"the status subscriptions of Nmbsf_MBSUserDataIngestSession", "/nmbsf-mbs-ud-ingest/v1/status-subscriptions"},
            };
            for (const auto &collection : collections) {
                const Reply small = post(port, collection.path, R"({"padding": "a"})");
                check(small.answered && small.status == 400, std::string("a small body that is not a resource is refused for what it is at ") + collection.name +
                                                             " (400, got " + std::to_string(small.status) + ")");

                const Reply at_limit = post(port, collection.path, jsonBodyOfSize(16000000));
                check(at_limit.answered && at_limit.status != 413, std::string("a body of exactly 16 million octets is not over the limit at ") + collection.name +
                                                                   " (got " + std::to_string(at_limit.status) + ")");

                const Reply over = post(port, collection.path, jsonBodyOfSize(16000001));
                check(over.answered && over.status == 413, std::string("a body of 16 million and one octets is refused with 413 at ") + collection.name +
                                                           " (got " + std::to_string(over.status) + ")");
                const bool cause = causeIs(over, "MAX_JSON_SIZE_EXCEEDED");
                if (!cause) std::printf("      the answer: %s\n", over.body.substr(0, 300).c_str());
                check(cause, std::string("the ProblemDetails of the 413 has the cause MAX_JSON_SIZE_EXCEEDED at ") + collection.name);
            }
        }
    }

    curl_global_cleanup();
    std::filesystem::remove_all(g_dir);
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
