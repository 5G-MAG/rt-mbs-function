#ifndef _MBS_F_TEST_MBSF_PEERS_HH_
#define _MBS_F_TEST_MBSF_PEERS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the NRF, the MB-SMF and the MBSTF as one stand-in, for the tests that start the real open5gs-mbsfd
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

/* An MBS User Data Ingest Session is answered only when the MB-SMF has created its MBS Session and the MBSTF its Distribution Session, and the MBSF finds them
 * through the NRF. MbsfPeers is a FakeSbiPeers that is all three: it registers the MBSF, hands out the NF profiles of an MB-SMF and an MBSTF whose services are
 * at its own port, creates an MBS Session and a Distribution Session of what the request says (as a function that creates what it is asked would), and
 * keeps every request so that the test can say what the MBSF asked of each. It is no model of an MB-SMF or an MBSTF: it accepts what it is given. */

#include "DaemonHarness.hh"
#include "FakeSbiPeers.hh"

#include <atomic>
#include <ctime>
#include <functional>
#include <map>
#include <mutex>
#include <regex>
#include <string>
#include <vector>

namespace daemonharness {

/* The text of the JSON object that is the value of the member \p name of \p json, empty when there is none. */
inline std::string objectMember(const std::string &json, const std::string &name)
{
    const auto at = json.find("\"" + name + "\":");
    if (at == std::string::npos) return std::string();
    const std::size_t i = json.find('{', at);
    if (i == std::string::npos) return std::string();
    int depth = 0;
    bool in_string = false;
    for (std::size_t j = i; j < json.size(); j++) {
        const char c = json[j];
        if (in_string) { if (c == '\\') j++; else if (c == '"') in_string = false; continue; }
        if (c == '"') in_string = true;
        else if (c == '{') depth++;
        else if (c == '}' && --depth == 0) return json.substr(i, j - i + 1);
    }
    return std::string();
}

/* The value of the string member \p name of \p json, empty when there is none. */
inline std::string stringMember(const std::string &json, const std::string &name)
{
    std::smatch found;
    if (std::regex_search(json, found, std::regex("\"" + name + "\"\\s*:\\s*\"([^\"]*)\""))) return found[1];
    return std::string();
}

inline std::string timeIn(int seconds);

class MbsfPeers {
public:
    static constexpr const char *MBSTF_ID = "11111111-1111-4111-8111-111111111111";
    static constexpr const char *MBSMF_ID = "22222222-2222-4222-8222-222222222222";

    MbsfPeers() = default;
    MbsfPeers(const MbsfPeers &) = delete;
    MbsfPeers &operator=(const MbsfPeers &) = delete;
    /* The requests are answered on threads of the server, which have to end before the members that they use. */
    ~MbsfPeers()
    {
        server.stop();
        std::lock_guard<std::mutex> lock(m_notifierMutex);
        for (auto &notifier : m_notifiers) if (notifier.joinable()) notifier.join();
    }

    bool start() { return server.start([this](const PeerRequest &request) { return answer(request); }); }
    std::string apiRoot() const { return server.apiRoot(); }
    unsigned port() const { return server.port(); }

    /* What the stand-in MB-SMF answers to the creation of an MBS Session: the status, 201 unless a test says otherwise. */
    std::atomic<int> mbsSessionStatus{201};
    /* The status that the stand-in MBSTF answers to the creation of a Distribution Session. */
    std::atomic<int> distSessionStatus{201};
    /* The key that the consumer gave a Distribution Session, for which the stand-in MBSTF refuses the creation with 403 whatever distSessionStatus is, none by default. */
    std::string refusedConsumerKey;
    /* Whether the stand-in MBSTF reports the activation and the deactivation of a Distribution Session to the notification URI of its subscription (the
     * Nmbstf_DistSession_StatusNotify service operation), as the MBSTF does. */
    std::atomic<bool> reportsToMbsf{true};
    /* Members that the stand-in MB-SMF adds to the MBS Session that it returns (the text of JSON members without braces), none by default. */
    std::string mbsSessionExtra;
    /* Members that the stand-in MBSTF adds to the Distribution Session that it returns (the text of JSON members without braces), none by default. */
    std::string distSessionExtra;
    /* Members that the stand-in MBSTF adds to the objDistributionData of the Distribution Session that it returns, when the session has any (the text of JSON members
     * without braces, as the base URLs that the MBSTF assigns), none by default. */
    std::string objDistributionDataExtra;

    FakeSbiPeers server;

    std::vector<PeerRequest> requests(const std::string &method, const std::string &prefix) const { return server.seen(method, prefix); }
    /* The requests with the method \p method and exactly the path \p route (a path that has the query is the route without it). */
    std::vector<PeerRequest> requestsTo(const std::string &method, const std::string &route) const
    {
        std::vector<PeerRequest> found;
        for (const auto &request : server.seen()) if (request.method == method && request.route() == route) found.push_back(request);
        return found;
    }

private:
    std::string profile(const std::string &id, const std::string &type, const std::vector<std::string> &services) const
    {
        std::string text = "{\"nfInstanceId\":\"" + id + "\",\"nfType\":\"" + type + "\",\"nfStatus\":\"REGISTERED\",\"ipv4Addresses\":[\"127.0.0.1\"],\"nfServices\":[";
        bool first = true;
        for (const auto &service : services) {
            if (!first) text += ",";
            first = false;
            text += "{\"serviceInstanceId\":\"" + service + "\",\"serviceName\":\"" + service + "\",\"versions\":[{\"apiVersionInUri\":\"v1\",\"apiFullVersion\":\"1.0.0\"}],"
                    "\"scheme\":\"http\",\"nfServiceStatus\":\"REGISTERED\",\"ipEndPoints\":[{\"ipv4Address\":\"127.0.0.1\",\"port\":" + std::to_string(server.port()) + "}]}";
        }
        return text + "]}";
    }

    /* The stand-in MBSTF sends the MBSF the report of an event of the Distribution Session \p session, at the notification URI of the subscription that the MBSF made
     * with the creation (the MBSF names an address of any interface, which is the loopback interface here), a moment after the answer to the request that caused it. */
    void reportToMbsf(const std::string &session, const std::string &event)
    {
        std::string uri = stringMember(session, "notifyUri");
        const auto scheme = uri.find("://");
        if (scheme == std::string::npos) return;
        const auto slash = uri.find('/', scheme + 3);
        const auto colon = uri.rfind(':', slash);
        if (slash == std::string::npos || colon == std::string::npos || colon < scheme + 3) return;
        const unsigned port = static_cast<unsigned>(std::stoul(uri.substr(colon + 1, slash - colon - 1)));
        const std::string path = uri.substr(slash);
        const std::string correlation = stringMember(session, "notifyCorrelationId");
        const std::string body = "{\"reportList\":{\"eventReportList\":[{\"eventType\":\"" + event + "\",\"timeStamp\":\"" + timeIn(0) + "\"}],\"notifyCorrelationId\":\"" + correlation + "\"}}";
        std::lock_guard<std::mutex> lock(m_notifierMutex);
        m_notifiers.emplace_back([port, path, body] {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            request(port, "POST", path, body);
        });
    }

    PeerReply answer(const PeerRequest &r)
    {
        PeerReply reply;
        const std::string route = r.route();
        const std::string api = server.apiRoot();
        auto starts = [&route](const char *prefix) { return route.rfind(prefix, 0) == 0; };
        if (starts("/nnrf-nfm/v1/nf-instances/") && r.method == "PUT") {
            reply.status = 201;
            reply.body = "{\"nfInstanceId\":\"" + route.substr(std::string("/nnrf-nfm/v1/nf-instances/").size()) + "\",\"nfType\":\"MBSF\",\"nfStatus\":\"REGISTERED\"}";
            reply.headers["location"] = api + route;
        } else if (route == "/nnrf-nfm/v1/subscriptions" && r.method == "POST") {
            reply.status = 201;
            reply.body = "{\"nfStatusNotificationUri\":\"http://127.0.0.1:9/x\",\"subscriptionId\":\"sub1\"}";
            reply.headers["location"] = api + "/nnrf-nfm/v1/subscriptions/sub1";
        } else if (route == "/oauth2/token" && r.method == "POST") {
            /* The NRF as the authorization server: it grants a token to whoever asks. */
            reply.body = "{\"access_token\":\"fake-token\",\"token_type\":\"Bearer\",\"expires_in\":3600,\"scope\":\"nmbstf-distsession\"}";
        } else if (route == "/nnrf-disc/v1/nf-instances" && r.method == "GET") {
            std::string found;
            if (r.path.find("target-nf-type=MBSTF") != std::string::npos) found = profile(MBSTF_ID, "MBSTF", {"nmbstf-distsession"});
            else if (r.path.find("target-nf-type=MB_SMF") != std::string::npos) found = profile(MBSMF_ID, "MB_SMF", {"nmbsmf-mbssession", "nmbsmf-tmgi"});
            reply.body = "{\"validityPeriod\":3600,\"nfInstances\":[" + found + "]}";
            reply.headers["cache-control"] = "max-age=3600";
        } else if (route == "/nmbsmf-tmgi/v1/tmgi" && r.method == "POST") {
            reply.status = 201;
            reply.body = "{\"tmgiList\":[{\"mbsServiceId\":\"000002\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}],\"expirationTime\":\"2099-01-01T00:00:00Z\"}";
        } else if (route == "/nmbsmf-tmgi/v1/tmgi" && r.method == "DELETE") {
            reply.status = 204;
        } else if (route == "/nmbsmf-mbssession/v1/mbs-sessions" && r.method == "POST") {
            reply.status = mbsSessionStatus;
            if (reply.status == 201) {
                const std::string session = objectMember(r.body, "mbsSession");
                std::string id = objectMember(session, "mbsSessionId");
                std::string extra;
                if (id.empty()) {
                    id = "{\"tmgi\":{\"mbsServiceId\":\"000002\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}}";
                    extra = ",\"expirationTime\":\"2099-01-01T00:00:00Z\",\"tmgi\":{\"mbsServiceId\":\"000002\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}";
                }
                std::string type = stringMember(session, "serviceType");
                if (type.empty()) type = "BROADCAST";
                if (session.find("\"ingressTunAddrReq\":true") != std::string::npos) extra += ",\"ingressTunAddr\":[{\"ipv4Addr\":\"127.0.0.1\",\"portNumber\":5000}]";
                if (session.find("\"locationDependent\":true") != std::string::npos) extra += ",\"areaSessionId\":1";
                if (!mbsSessionExtra.empty()) extra += "," + mbsSessionExtra;
                reply.body = "{\"mbsSession\":{\"mbsSessionId\":" + id + ",\"serviceType\":\"" + type + "\"" + extra + "}}";
                std::lock_guard<std::mutex> lock(m_mutex);
                m_mbsSessionIds["mbs" + std::to_string(m_mbsSessions + 1)] = id;
                reply.headers["location"] = api + route + "/mbs" + std::to_string(++m_mbsSessions);
            } else {
                reply.body = "{\"title\":\"refused\",\"status\":" + std::to_string(reply.status) + "}";
                reply.headers["content-type"] = "application/problem+json";
            }
        } else if (starts("/nmbsmf-mbssession/v1/mbs-sessions/") && r.method == "PATCH" && !mbsSessionExtra.empty() && r.body.find("mbsServiceArea") != std::string::npos) {
            /* An update of the service area: the MB-SMF answers with the session as it keeps it, with what the test says it adds (the reduced area). */
            std::lock_guard<std::mutex> lock(m_mutex);
            const std::string key = route.substr(std::string("/nmbsmf-mbssession/v1/mbs-sessions/").size());
            reply.status = 200;
            reply.body = "{\"mbsSession\":{\"mbsSessionId\":" + m_mbsSessionIds[key] + ",\"serviceType\":\"BROADCAST\"," + mbsSessionExtra + "}}";
        } else if (starts("/nmbsmf-mbssession/v1/mbs-sessions/") && (r.method == "PATCH" || r.method == "DELETE")) {
            reply.status = 204;
        } else if (route == "/nmbstf-distsession/v1/dist-sessions" && r.method == "POST") {
            reply.status = distSessionStatus;
            if (!refusedConsumerKey.empty()) {
                const std::string correlation = stringMember(objectMember(r.body, "distSession"), "notifyCorrelationId");
                const std::string tail = "/" + refusedConsumerKey;
                if (correlation.size() >= tail.size() && correlation.compare(correlation.size() - tail.size(), tail.size(), tail) == 0) reply.status = 403;
            }
            if (reply.status == 201) {
                std::string session = objectMember(r.body, "distSession");
                const std::string id = stringMember(session, "distSessionId");
                if (!objDistributionDataExtra.empty()) {
                    const auto data = session.find("\"objDistributionData\"");
                    const auto brace = data == std::string::npos ? std::string::npos : session.find('{', data);
                    if (brace != std::string::npos) session.insert(brace + 1, objDistributionDataExtra + (session[brace + 1] == '}' ? "" : ","));
                }
                if (!distSessionExtra.empty() && session.size() > 1) session.insert(session.size() - 1, "," + distSessionExtra);
                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    m_distSessions[id] = session;
                }
                reply.body = "{\"distSession\":" + session + "}";
                reply.headers["location"] = api + route + "/" + id;
            } else {
                reply.body = "{\"title\":\"refused\",\"status\":" + std::to_string(reply.status) + "}";
                reply.headers["content-type"] = "application/problem+json";
            }
        } else if (starts("/nmbstf-distsession/v1/dist-sessions/") && r.method == "POST" && route.size() > 14 && route.compare(route.size() - 14, 14, "/subscriptions") == 0) {
            reply.status = 201;
            reply.body = r.body;
            reply.headers["location"] = api + route + "/mbstf-sub1";
        } else if (starts("/nmbstf-distsession/v1/dist-sessions/") && r.method == "DELETE" && route.find("/subscriptions/") != std::string::npos) {
            reply.status = 204;
        } else if (starts("/nmbstf-distsession/v1/dist-sessions/") && r.method == "PATCH") {
            const std::string id = route.substr(std::string("/nmbstf-distsession/v1/dist-sessions/").size());
            std::lock_guard<std::mutex> lock(m_mutex);
            reply.status = 200;
            /* The patch is applied as far as the state of the Distribution Session goes: a replacement of the state, or of the whole session. */
            std::string &session = m_distSessions[id];
            if (session.empty()) session = "{}";
            std::smatch found;
            if (std::regex_search(r.body, found, std::regex("\"path\"\\s*:\\s*\"/distSessionState\"\\s*,\\s*\"value\"\\s*:\\s*\"([A-Z_]+)\""))) {
                session = std::regex_replace(session, std::regex("\"distSessionState\"\\s*:\\s*\"[A-Z_]+\""), "\"distSessionState\":\"" + found[1].str() + "\"");
                /* An MBSTF tells the one that subscribed when the Distribution Session is activated or deactivated. */
                if (found[1].str() == "ACTIVE" && reportsToMbsf) reportToMbsf(session, "SESSION_ACTIVATED");
                else if (found[1].str() == "INACTIVE" && reportsToMbsf) reportToMbsf(session, "SESSION_DEACTIVATED");
            } else if (std::regex_search(r.body, std::regex("\"path\"\\s*:\\s*\"\""))) {
                const std::string whole = objectMember(r.body, "value");
                if (!whole.empty()) session = whole;
            }
            reply.body = session;
        } else if (starts("/nmbstf-distsession/v1/dist-sessions/") && r.method == "DELETE") {
            reply.status = 204;
        } else if (starts("/notify/moved") && r.method == "POST") {
            /* A receiver of notifications that has moved: it names the end point of the instance that takes its place. */
            reply.status = 307;
            reply.headers["location"] = api + "/notify/alternative";
        } else if (starts("/notify/") && r.method == "POST") {
            reply.status = 204;
        } else {
            reply.status = 404;
            reply.body = "{\"title\":\"not known\",\"status\":404}";
            reply.headers["content-type"] = "application/problem+json";
        }
        return reply;
    }

    std::mutex m_mutex;
    std::map<std::string, std::string> m_distSessions;
    std::map<std::string, std::string> m_mbsSessionIds;
    std::mutex m_notifierMutex;
    std::vector<std::thread> m_notifiers;
    int m_mbsSessions = 0;
};

/* Waits until \p done is true, for at most \p seconds; whether it is. */
inline bool waitFor(const std::function<bool()> &done, int seconds)
{
    const auto begin = std::chrono::steady_clock::now();
    while (!done()) {
        if (std::chrono::steady_clock::now() - begin >= std::chrono::seconds(seconds)) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    return true;
}

/* The daemon has registered itself at the NRF, which is what it does when it has started its clients. */
inline bool waitForRegistration(const MbsfPeers &peers, int seconds)
{
    return waitFor([&peers] { return !peers.requests("PUT", "/nnrf-nfm/v1/nf-instances/").empty(); }, seconds);
}

/* The last segment of the path of the Location header of a reply, which is the identifier of the resource that a POST has created. */
inline std::string createdId(const Reply &reply)
{
    const std::string location = reply.header("location");
    return location.substr(location.rfind('/') + 1);
}

/* The MBS User Service of a broadcast service, created at the daemon; the identifier that the MBSF gave it, empty when it was not created. */
inline std::string createBroadcastUserService(unsigned port)
{
    const Reply reply = request(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services",
        "{\"extServiceIds\":[\"urn:example:service\"],\"servClass\":\"https://www.example.org/service-class\",\"servType\":\"BROADCAST\",\"servAnnModes\":[\"PASSED_BACK\"],"
        "\"servNameDescs\":[{\"language\":\"en\",\"servName\":\"Service\"}]}");
    return reply.status == 201 ? createdId(reply) : std::string();
}

/* The text of the MBSDistributionSessionInfo of a Distribution Session that the MBSF is given packets for (the unicast ingest of the TS 26.502 packet
 * method), at the bit rate \p rate; \p extra is further members (the text of JSON members without braces), none by default. */
inline std::string packetSession(const std::string &rate, const std::string &extra = std::string())
{
    return "{\"maxContBitRate\":\"" + rate + "\",\"distrMethod\":\"PACKET\",\"pckDistrInfo\":{\"operatingMode\":\"PACKET_FORWARD_ONLY\",\"pckIngMethod\":\"UNICAST\","
           "\"ingEndpointAddrs\":{\"afEgressTunAddr\":{\"ipv4Addr\":\"127.0.0.1\",\"portNumber\":5004}}}" + (extra.empty() ? std::string() : "," + extra) + "}";
}

/* The text of an MBSUserDataIngSession for the MBS User Service \p user_service with the Distribution Sessions \p infos (the members of the map, without braces);
 * \p extra is further members of the session, none by default. */
inline std::string ingestBody(const std::string &user_service, const std::string &infos, const std::string &extra = std::string())
{
    return "{\"mbsUserServId\":\"" + user_service + "\",\"mbsDisSessInfos\":{" + infos + "}" + (extra.empty() ? std::string() : "," + extra) + "}";
}

/* The identifier of an MBS Session as a TMGI of a service number \p service, in the PLMN 001 01. */
inline std::string tmgiSessionId(const std::string &service)
{
    return "\"mbsSessionId\":{\"tmgi\":{\"mbsServiceId\":\"" + service + "\",\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"}}}";
}

/* The date and time \p seconds from now, as the date-time of the OpenAPI specifications has it. */
inline std::string timeIn(int seconds)
{
    const std::time_t at = std::time(nullptr) + seconds;
    std::tm parts{};
    gmtime_r(&at, &parts);
    char text[32];
    std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &parts);
    return text;
}

/* The text has a match for the regular expression \p expression. */
inline bool matches(const std::string &text, const std::string &expression)
{
    return std::regex_search(text, std::regex(expression));
}

} /* namespace daemonharness */

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_TEST_MBSF_PEERS_HH_ */
