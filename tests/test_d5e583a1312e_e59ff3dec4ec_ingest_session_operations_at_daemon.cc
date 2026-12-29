/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the operations of the Nmbsf_MBSUserDataIngestSession API, test of the daemon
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

/* Cases d5e583a1312e e59ff3dec4ec ec1777f15640 80693ec67ba9 (the collection of Ingest Sessions and the structure of the resource URIs), 037d2edc22ad c83cde37ba6f
 * b6b3af069c4e 3464bc25b328 d82e3c4a228b (the attributes of the session), 17762f193aec e1712fb05d4f (the creation), de35e4186c26 10d8139946ff 1064a0ce9207 02d2288708b9
 * f0999911ca5d (the retrieval), 776912fa356b 69012ca27848 9849faecd360 acfb737954f4 a6dc1aeed79b b24f836bd014 (the PUT), 398bc0793fe3 2680b6709940 (the PATCH),
 * 101796fa3b5e 8e076ac56e23 ad1caa7f5b3e eaaf4644feb7 (the deletion), 3666fda9f8e8 56e19c11105b 2c7905d6037d 14a4564ad413 (adding and removing Distribution Sessions, and
 * the announcement that the response gives back) and 7203ee3fd076 9128d03a08b5 (the PUT and the PATCH of a status subscription) of the Nmbsf_MBSUserDataIngestSession API.
 *
 * An Ingest Session is answered only when the MB-SMF has created its MBS Session and the MBSTF its Distribution Session, so the test starts the real open5gs-mbsfd (its
 * path is the first argument) with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF that the NRF names, and drives the API over HTTP/2.
 * The MBS User Service is a broadcast one that announces by the response of the Ingest Session and at MBS-5.
 *
 * TS 29.580 V19.6.0 clause 6.2.3.2.1: "This resource represents the collection of MBS User Data Ingest Sessions managed by the MBSF."
 * TS 29.580 V19.6.0 Table 6.2.3.2.3.1-3: "array(MBSUserDataIngSession) | M | 0..N | 200 OK | Successful case. All the active MBS User Data Ingest Sessions managed by the MBSF are returned."
 * TS 29.580 V19.6.0 clause 6.2.3.1: "Figure 6.2.3.1-1 depicts the resource URIs structure for the Nmbsf_MBSUserDataIngestSession API."
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: "mbsUserServId | string | M | 1 | Represents the Identifier of the parent MBS User Service instance. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: "mbsDisSessInfos | map(MBSDistributionSessionInfo) | M | 1..N | Represents one or more MBS Distribution Session(s) composing the MBS User Data Ingest Session. The key of the map shall be any unique string encoded value. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: "suppFeat | SupportedFeatures | C | 0..1 | Used to negotiate the supported optional features (defined in clause 6.2.8) of the API. This attribute shall be present in an HTTP POST/PUT request and response, if feature negotiation needs to take place. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: “mbsUserServiceAnmt | UserServiceDescription | O | 0..1 | Represents the MBS User Service Announcement currently associated with the MBS User Data Ingest Session. This attribute may be present only in an HTTP PUT/PATCH response to an MBS User Data Ingest Session update/modification request and only if all the constituent MBS Distribution Session(s) are in the "ESTABLISHED" or "ACTIVE" state and the "PASSED_BACK" MBS User Service Announcement mode is provisioned within the MBS User Service Announcement mode(s) supported by the parent MBS User Service instance identified by the "mbsUserServId" attribute. |”
 * TS 29.580 V19.6.0 Table 6.2.3.3.3.1-3: “MBSUserDataIngSession | M | 1 | 200 OK | Successful case. The requested "Individual MBS User Data Ingest Session" resource is successfully returned.”
 * TS 29.580 V19.6.0 Table 6.2.3.3.3.2-2: “MBSUserDataIngSession | M | 1 | Contains the updated representation of the existing "Individual MBS User Data Ingest Session" resource that is to be updated.”
 * TS 29.580 V19.6.0 Table 6.2.3.3.3.2-3: “MBSUserDataIngSession | M | 1 | 200 OK | Successful case. The concerned "Individual MBS User Data Ingest Session" resource is successfully updated and a representation of the updated resource is returned to the NF service consumer in the response body.”
 * TS 29.580 V19.6.0 Table 6.2.3.3.3.3-3: “MBSUserDataIngSession | M | 1 | 200 OK | Successful case. The concerned "Individual MBS User Data Ingest Session" resource is successfully modified and a representation of the updated resource is returned to the NF service consumer in the response body.”
 * TS 29.580 V19.6.0 Table 6.2.3.3.3.4-3: “n/a | | | 204 No Content | Successful case. The concerned "Individual MBS User Data Ingest Session" resource is successfully deleted.”
 * TS 29.580 V19.6.0 clause 5.3.2.2.1: “The following procedures are supported by the "Nmbsf_MBSUserDataIngestSession_Create" service operation:”
 * TS 29.580 V19.6.0 clause 5.3.2.3.1: “The following procedures are supported by the "Nmbsf_MBSUserDataIngestSession_Retrieve" service operation:”
 * TS 29.580 V19.6.0 clause 5.3.2.4.1: “The following procedures are supported by the "Nmbsf_MBSUserDataIngestSession_Update" service operation:”
 * TS 29.580 V19.6.0 clause 5.3.2.5.1: “The following procedures are supported by the "Nmbsf_MBSUserDataIngestSession_Delete" service operation:”
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “- if an existing MBS Distribution Session shall be deleted, the AF shall include the corresponding map entry set to the value "NULL" within the "mbsDisSessInfos" attribute with the map key set to its string-based map key provisioned during the request that initially created the MBS Distribution Session.”
 * TS 26.502 V19.6.0 clause 4.5.5: "MBS Distribution Sessions may be added to or removed from an MBS User Data Ingest Session by the MBS Application Provider at any time, subject to the minimum number specified above. The MBS User Service Announcement may need to change as a consequence to refer to a revised set of corresponding MBS Distribution Session Announcements."
 * TS 26.502 V19.6.0 clause 4.5.1: "7bis. Alternatively, the MBS User Service Announcement may be made available to the MBS Application Provider, in which case the MBS-Aware Application obtains it via an application-private MBS Application Service and then provides it to the MBSF Client by means of MBS User Service Control."
 * TS 26.502 V19.6.0 clause 7.2.3.3: "Output parameters (Optional): MBS User Data Ingest Session resource entity, including subordinate MBS Distribution Session data entities(s)."
 * TS 29.580 V19.6.0 clause A.3: "API for MBS User Data Ingest Session Service."
 * TS 29.580 V19.6.0 clause A.3: "description: Identifier of the Individual MBS User Data Ingest Session resource."
 * TS 29.580 V19.6.0 clause A.3: "is successfully updated and a representation of the updated resource is returned in the"
 * TS 29.580 V19.6.0 clause A.3: "is successfully modified and a representation of the updated resource is returned in the"
 */

#include "MbsfPeers.hh"

using namespace daemonharness;

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 600).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

/* How many times the text \p what is in \p text. */
static size_t countOf(const std::string &text, const std::string &what)
{
    size_t n = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) n++;
    return n;
}

/* The PUT of \p body to \p path, repeated until the answer is 200 and has the announcement with \p locators Session Descriptions (it has one when all the Distribution Sessions
 * are ESTABLISHED or ACTIVE), for at most \p seconds; the last answer. */
static Reply putUntilAnnounced(unsigned port, const std::string &path, const std::string &body, size_t locators, int seconds)
{
    Reply last;
    const auto begin = std::chrono::steady_clock::now();
    do {
        last = request(port, "PUT", path, body);
        if (last.status == 200 && countOf(last.body, "\"sessionDescriptionLocator\"") == locators && last.body.find("\"mbsUserServiceAnmt\"") != std::string::npos) return last;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    } while (std::chrono::steady_clock::now() - begin < std::chrono::seconds(seconds));
    return last;
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-ingest-ops");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    g_nrfUri = peers.apiRoot();

    const unsigned port = freePort();
    g_mbsafPort = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30, "  broadcastDistribution:\n    sourceAddress: 10.0.0.1\n    destinationAddress: 232.1.1.1\n");
    check(up, "the daemon starts with an NRF that it can reach");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");
        const std::string service_body = "{\"extServiceIds\":[\"urn:example:service\"],\"servClass\":\"urn:oma:bcast:oma_bsc:st:1.0\",\"servType\":\"BROADCAST\","
            "\"servAnnModes\":[\"PASSED_BACK\",\"VIA_MBS_5\"],\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"Service\",\"servDescrip\":\"Description\"}],\"mainServLang\":\"eng\"}";
        const std::string service = createdId(request(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services", service_body));
        check(!service.empty(), "the MBS User Service of the Ingest Sessions is created");
        const std::string API = "/nmbsf-mbs-ud-ingest/v1";
        const std::string collection = API + "/sessions";
        const std::string key1 = "Key 1 a_b-c.d~e";
        const std::string info1 = packetSession("1 Mbps", tmgiSessionId("000001"));
        const std::string info2 = packetSession("1 Mbps", tmgiSessionId("000002"));

        /* The collection resource: an array, empty until a session is created. */
        const Reply empty = request(port, "GET", collection);
        check(empty.answered && empty.status == 200 && matches(empty.body, "^\\s*\\[\\s*\\]\\s*$"),
              "d5e583a1312e e59ff3dec4ec the GET of the collection of Ingest Sessions is answered 200 with an array, which is empty when there is no session (got " + std::to_string(empty.status) + ")");

        /* The attributes that a creation needs: the parent service and at least one Distribution Session. */
        const Reply no_parent = request(port, "POST", collection, "{\"mbsDisSessInfos\":{\"K1\":" + info1 + "}}");
        check(no_parent.status == 400 && matches(no_parent.body, "\"cause\"\\s*:\\s*\"MANDATORY_IE_MISSING\"") && matches(no_parent.body, "\"param\"\\s*:\\s*\"mbsUserServId\""),
              "037d2edc22ad mbsUserServId is mandatory: a creation without it is refused with 400 MANDATORY_IE_MISSING that names the attribute (got " + std::to_string(no_parent.status) + ")");
        const Reply no_infos = request(port, "POST", collection, "{\"mbsUserServId\":\"" + service + "\"}");
        check(no_infos.status == 400 && matches(no_infos.body, "\"cause\"\\s*:\\s*\"MANDATORY_IE_MISSING\"") && matches(no_infos.body, "\"param\"\\s*:\\s*\"mbsDisSessInfos\""),
              "c83cde37ba6f mbsDisSessInfos is mandatory: a creation without it is refused with 400 MANDATORY_IE_MISSING that names the attribute (got " + std::to_string(no_infos.status) + ")");
        const Reply no_entry = request(port, "POST", collection, ingestBody(service, ""));
        check(no_entry.status == 400 && matches(no_entry.body, "\"cause\"\\s*:\\s*\"MANDATORY_IE_INCORRECT\"") && matches(no_entry.body, "\"param\"\\s*:\\s*\"mbsDisSessInfos\""),
              "c83cde37ba6f mbsDisSessInfos has one entry at least (1..N): a map with none is refused with 400 MANDATORY_IE_INCORRECT that names the attribute (got " + std::to_string(no_entry.status) + ")");
        check(request(port, "GET", collection).body.find("mbsUserServId") == std::string::npos, "d5e583a1312e the creations that were refused left no Ingest Session in the collection");

        /* The creation: 201, the Location that names the new resource under the structure of the API, the representation. */
        const Reply created = request(port, "POST", collection, ingestBody(service, "\"" + key1 + "\":" + info1, "\"suppFeat\":\"19\""));
        const std::string id = createdId(created);
        const std::string path = pathOf(created.header("location"));
        check(created.answered && created.status == 201, "17762f193aec e1712fb05d4f the POST to the collection creates the Ingest Session: 201 (got " + std::to_string(created.status) + ")");
        check(!id.empty() && path == collection + "/" + id,
              "ec1777f15640 80693ec67ba9 the Ingest Session is the resource sessions/{id} of the version v1 of the service nmbsf-mbs-ud-ingest: the Location is " + created.header("location"));
        check(created.member("mbsUserServId", "\"" + service + "\""), "037d2edc22ad the representation of the Ingest Session names its parent MBS User Service");
        check(created.body.find("\"" + key1 + "\"") != std::string::npos, "3464bc25b328 the key of the Distribution Session is the string that the consumer gave (here with spaces and punctuation, which are kept)");
        const std::string dist_id = stringMember(created.body, "mbsDistSessionId");
        check(matches(dist_id, "^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$"),
              "b6b3af069c4e the MBSF gives the Distribution Session its identifier, in the representation of the creation (" + dist_id + ")");
        check(created.member("suppFeat", "\"9\""), "d82e3c4a228b the MBSF answers the features that it supports of the ones offered: 19 offered, 9 answered (got " + stringMember(created.body, "suppFeat") + ")");
        check(created.body.find("mbsUserServiceAnmt") == std::string::npos, "2c7905d6037d the announcement is not in the answer to the creation, which is for the answer to an update");

        /* The retrieval: the same resource by its identifier, and in the collection. */
        const Reply got = request(port, "GET", path);
        check(got.answered && got.status == 200, "de35e4186c26 10d8139946ff 1064a0ce9207 the GET of the Individual Ingest Session is answered 200 (got " + std::to_string(got.status) + ")");
        check(got.member("mbsUserServId", "\"" + service + "\"") && got.body.find("\"" + key1 + "\"") != std::string::npos && stringMember(got.body, "mbsDistSessionId") == dist_id,
              "02d2288708b9 f0999911ca5d the retrieval returns the Ingest Session that the identifier in the path names, with its Distribution Session entities");
        check(request(port, "GET", collection + "/" + service).status == 404, "f0999911ca5d the identifier is that of the Ingest Session: another identifier is no such resource (404)");
        const Reply listed = request(port, "GET", collection);
        check(listed.status == 200 && matches(listed.body, "^\\s*\\[") && countOf(listed.body, "\"mbsUserServId\"") == 1 && stringMember(listed.body, "mbsDistSessionId") == dist_id,
              "d5e583a1312e e59ff3dec4ec the collection holds the Ingest Session that was created, as an array of one");

        /* The update that adds a Distribution Session: the PUT answers with the updated representation, and once the Distribution Sessions are up the announcement. */
        const std::string both = ingestBody(service, "\"" + key1 + "\":" + info1 + ",\"K2\":" + info2, "\"suppFeat\":\"19\"");
        const Reply added = request(port, "PUT", path, both);
        check(added.answered && added.status == 200, "776912fa356b 69012ca27848 9849faecd360 a6dc1aeed79b the PUT is answered 200 (got " + std::to_string(added.status) + ")");
        check(added.body.find("\"K2\"") != std::string::npos && added.body.find("\"" + key1 + "\"") != std::string::npos && matches(objectMember(added.body, "K2"), "\"mbsDistSessionId\"\\s*:\\s*\"[0-9a-f-]{36}\""),
              "acfb737954f4 3666fda9f8e8 the answer to the PUT is the updated Ingest Session: the Distribution Session that the PUT adds is in it with the identifier that the MBSF gave it");
        const Reply announced = putUntilAnnounced(port, path, both, 2, 40);
        check(announced.status == 200 && countOf(announced.body, "\"sessionDescriptionLocator\"") == 2,
              "2c7905d6037d 56e19c11105b the answer to the PUT gives the announcement to the Application Provider, with a Session Description for each of the two Distribution Sessions (got " +
              std::to_string(countOf(announced.body, "\"sessionDescriptionLocator\"")) + ")");
        check(matches(objectMember(announced.body, "mbsUserServiceAnmt"), "\"serviceIds\"\\s*:\\s*\\[\\s*\"urn:example:service\"\\s*\\]"),
              "14a4564ad413 the External service identifier of the MBS User Service is in the announcement, as the service has it");
        check(announced.body.find("mbsUserServiceAnmtUrl") != std::string::npos, "2c7905d6037d the answer has where the announcement is retrieved at MBS-5 as well, as the service announces by both");
        const Reply no_dist_session = request(port, "PUT", path, "{\"mbsUserServId\":\"" + service + "\"}");
        check(no_dist_session.status == 400, "b24f836bd014 the body of the PUT is an MBSUserDataIngSession, which needs its Distribution Sessions: one without is refused with 400 (got " + std::to_string(no_dist_session.status) + ")");

        /* The update that removes a Distribution Session: the PATCH with the NULL entry, and the announcement that refers to the revised set. */
        const Reply removed = request(port, "PATCH", path, "{\"mbsDisSessInfos\":{\"K2\":null}}", "application/merge-patch+json");
        check(removed.answered && removed.status == 200, "398bc0793fe3 2680b6709940 the PATCH is answered 200 with the representation (got " + std::to_string(removed.status) + ")");
        check(removed.body.find("\"K2\"") == std::string::npos && removed.body.find("\"" + key1 + "\"") != std::string::npos,
              "398bc0793fe3 3666fda9f8e8 the answer to the PATCH is the Ingest Session without the Distribution Session that the NULL entry removed");
        check(waitFor([&] {
                  const Reply m = request(g_mbsafPort, "GET", "/3gpp-mbs-user-service-discovery/v1/user-service-descriptions?service-class=urn%3Aoma%3Abcast%3Aoma_bsc%3Ast%3A1.0", "", "application/json", {}, true);
                  return m.status == 200 && countOf(m.body, "\"sessionDescriptionLocator\"") == 1 && m.body.find("K2.sdp") == std::string::npos;
              }, 40),
              "56e19c11105b the announcement at MBS-5 is revised: it has the Session Description of the one Distribution Session that is left");
        const Reply revised = putUntilAnnounced(port, path, ingestBody(service, "\"" + key1 + "\":" + info1, "\"suppFeat\":\"19\""), 1, 40);
        check(revised.status == 200 && countOf(revised.body, "\"sessionDescriptionLocator\"") == 1 && revised.body.find("K2.sdp") == std::string::npos,
              "56e19c11105b the announcement that the answer to the PUT gives refers to the revised set of Distribution Sessions (got " + std::to_string(countOf(revised.body, "\"sessionDescriptionLocator\"")) + " Session Descriptions)");

        /* The status subscription: its PUT and PATCH answer 200 with the updated representation. */
        const std::string notif = peers.apiRoot() + "/notify/";
        const Reply subscribed = request(port, "POST", API + "/status-subscriptions",
            "{\"mbsIngSessionId\":\"" + id + "\",\"eventSubscs\":[{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}],\"notifUri\":\"" + notif + "1\"}");
        check(subscribed.status == 201, "the status subscription of the Ingest Session is created (got " + std::to_string(subscribed.status) + ")");
        const std::string sub_path = pathOf(subscribed.header("location"));
        const Reply sub_put = request(port, "PUT", sub_path,
            "{\"mbsIngSessionId\":\"" + id + "\",\"eventSubscs\":[{\"statusEvent\":\"USER_DATA_ING_SESS_TERMINATED\"}],\"notifUri\":\"" + notif + "3\"}");
        check(sub_put.status == 200 && sub_put.member("notifUri", "\"" + notif + "3\""),
              "7203ee3fd076 the PUT of the status subscription is answered 200 with the updated representation (got " + std::to_string(sub_put.status) + ")");
        const Reply sub_patch = request(port, "PATCH", sub_path, "{\"notifUri\":\"" + notif + "2\"}", "application/merge-patch+json");
        check(sub_patch.status == 200 && sub_patch.member("notifUri", "\"" + notif + "2\"") && sub_patch.member("mbsIngSessionId", "\"" + id + "\""),
              "9128d03a08b5 the PATCH of the status subscription is answered 200 with the updated representation (got " + std::to_string(sub_patch.status) + ")");

        /* The deletion: 204 with no body, the Distribution Sessions are released at the MBSTF, and the resource is gone. */
        const Reply deleted = request(port, "DELETE", path);
        check(deleted.answered && deleted.status == 204 && deleted.body.empty(),
              "101796fa3b5e 8e076ac56e23 ad1caa7f5b3e eaaf4644feb7 the DELETE of the Individual Ingest Session is answered 204 with no body (got " + std::to_string(deleted.status) + ")");
        check(waitFor([&peers] { return !peers.requests("DELETE", "/nmbstf-distsession/v1/dist-sessions/").empty(); }, 20),
              "101796fa3b5e the deletion releases the Distribution Session at the MBSTF");
        check(request(port, "GET", path).status == 404, "eaaf4644feb7 the Ingest Session is deleted: a GET of it is 404");
        check(matches(request(port, "GET", collection).body, "^\\s*\\[\\s*\\]\\s*$"), "d5e583a1312e the collection is empty again");
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
