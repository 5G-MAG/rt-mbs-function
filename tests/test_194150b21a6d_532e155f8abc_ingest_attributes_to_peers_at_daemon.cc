/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the attributes of an MBS Distribution Session that the MBSF gives to the MB-SMF and the MBSTF, test of the daemon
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

/* Cases 194150b21a6d (maxContDelay), 532e155f8abc (maxContBitRate), 1ad4c180b9fd (trafficMarkingInfo), c54781467f20 (the User Plane traffic flow information),
 * e8697e3a29ad 9c1c735ab46a (distrMethod and the enumeration DistributionMethod), 2c493428d459 f23880842ef5 (pckDistrInfo and objDistrInfo only with their method),
 * 57652a64c328 2807de4c215e 4e57b88672c5 39b9631a95d2 2ed61a6d257c 9a0ce768e491 (the object distribution), 6e44f06a8aeb 892528b615f4 (the packet distribution),
 * 406c46a3d981 5867b104a950 2694deb21c79 (what goes to the MB-SMF), 57a59bc29171 d8ff860cbec2 (restrictedFlag), 2f5d2050f822 (the NULL entry of the PATCH),
 * 720eadf92b15 (actPeriods and actPeriodsRepRule) and 113aceef7975 (a ServiceAnnouncementMode that this version does not define) of the MBSDistributionSessionInfo
 * and the MBSUserDataIngSession of the Nmbsf_MBSUserDataIngestSession API.
 *
 * An Ingest Session is answered only when the MB-SMF has created its MBS Session and the MBSTF its Distribution Session, so the test starts the real open5gs-mbsfd (its
 * path is the first argument) with an NRF at a MbsfPeers (MbsfPeers.hh), which is also the MB-SMF and the MBSTF that the NRF names. Each attribute is proved by what the
 * stand-ins were asked, and by the refusal of the combinations that the clause rules out. The MBSF is given the addresses of the User Plane traffic flow by its configuration
 * (broadcastDistribution, source 10.0.0.1 and destination 232.1.1.1).
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "maxContDelay | PacketDelBudget | O | 0..1 | Represents the maximum end-to-end distribution delay that is tolerated for content distribution in this MBS Distribution Session. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "maxContBitRate | BitRate | M | 1 | Represents the maximum bit rate for content distribution in this MBS Distribution Session. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “trafficMarkingInfo | string | O | 0..1 | Contains traffic marking information (e.g. a Differentiated Services Code Point) to be applied by the MBSTF to outgoing traffic. This attribute shall be encoded as a two octets string in hexadecimal representation. The first octet shall contain the DSCP value in the IPv4 Type-of-Service or the IPv6 Traffic-Class field, and the second octet shall contain the ToS/Traffic Class mask field, which shall be set to "0xFC". |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "mbsServInfo | MbsServiceInfo | O | 0..1 | Contains the MBS Service Information for the MBS session. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “pckDistrInfo | PacketDistrMethInfo | C | 0..1 | Represents the MBS Distribution Session parameters for the case where the Packet Distribution Method is used. This attribute shall be present only when the "distrMethod" attribute is set to "PACKET". (NOTE 3) |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “objDistrInfo | ObjectDistrMethInfo | C | 0..1 | Represents the MBS Distribution Session parameters for the case where the Object Distribution Method is used. This attribute shall be present only when the "distrMethod" attribute value is set to "OBJECT". (NOTE 3) |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “locationDependent | boolean | O | 0..1 | Represents an indication that this MBS Distribution Session belongs to a location-dependent MBS. This attribute shall be: - set to "true" to indicate that the MBS Distribution Session belongs to a location-dependent MBS; or - set to "false" to indicate that the MBS Distribution Session does not belong to a location-dependent MBS. The default value is "false", if omitted. |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “restrictedFlag | boolean | O | 0..1 | Represents an indication that this MBS Distribution Session is not open to any UE, i.e. restricted to a set of UEs according to their MBS related subscription information. This attribute may be present only if the parent MBS User Service is of multicast service type. This attribute shall be: - set to "true" to indicate that this MBS Distribution Session is restricted to a set of UE(s); or - set to "false" to indicate that this MBS Distribution Session is open to any UE. The default value is "false", if omitted. |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "mbsSessionId | MbsSessionId | O | 0..1 | Represents the identifier of the MBS Session to which the MBS Distribution Session is related. It is set to either the Temporary Mobile Group Identity (TMGI) allocated for the MBS Session corresponding to this MBS Distribution Session, the Source-Specific Multicast (SSM) IP address of the MBS Session corresponding to this MBS Distribution Session or both. (NOTE 1, NOTE 2) |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.5-1: "objAcqMethod | ObjAcquisitionMethod | M | 1 | Represents the object(s) acquisition method. |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.5-1: “objAcqIds | array(Uri) | M | 0..N | Represents the URL (expressed as a path relative to the object ingest base URL provided in the "objIngUri" attribute) pointing to the root object(s) to be pulled by or pushed to the MBSTF and then ingested and distributed during this MBS Distribution Session. (NOTE 1, NOTE 4) |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.5-1: “objIngUri | Uri | O | 0..1 | Represents the object ingest base URI. It contains a URL prefix that is replaced by the object distribution base URL by the MBSTF to derive the object distribution URI prior to the distribution of the ingested objects. When the "objDistrUri" attribute is present, this attribute shall also be present. (NOTE 2, NOTE 3) |”
 * TS 29.580 V19.6.0 Table 6.2.6.2.5-1: "objDistrUri | Uri | O | 0..1 | Represents the object distribution base URL. It contains a URL prefix with which the MBSTF replaces the object ingest base URL to derive the object distribution URL prior to the distribution of the ingested objects. (NOTE 3) |"
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: "mbsDisSessInfos | map(MBSDistributionSessionInfo) | M | 1..N | Represents one or more MBS Distribution Session(s) composing the MBS User Data Ingest Session. The key of the map shall be any unique string encoded value. |"
 * TS 26.502 V19.6.0 Table 4.5.6-2: "User Plane traffic flow information | 1..1 | MBSF | Details of the MBS-4-MC User Plane traffic flow to be used by the MBSTF for this MBS Distribution Session, including the transport session identifier to be used to label User Plane packets inside the unicast tunnel at reference point Nmb9."
 */

#include "MbsfPeers.hh"

using namespace daemonharness;

/* What the peers have been asked and what the daemon logged as a problem, for the reading of a failure. */
static void dumpPeersAndLog(const MbsfPeers &peers)
{
    for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 1500).c_str());
    std::ifstream log(g_dir + "/mbsf.log");
    std::string line;
    while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
}

static const char *const MBSTF = "/nmbstf-distsession/v1/dist-sessions";
static const char *const MBSMF = "/nmbsmf-mbssession/v1/mbs-sessions";

/* The request that the peers get for the Ingest Session created next, at \p route: waits for one more than \p before; the body, empty if it did not come. */
static std::string bodyAfter(const MbsfPeers &peers, const std::string &route, size_t before)
{
    if (!waitFor([&] { return peers.requestsTo("POST", route).size() > before; }, 20)) return std::string();
    return peers.requestsTo("POST", route)[before].body;
}

/* An MBS User Service of the type \p type, created at the daemon; its identifier. */
static std::string createService(unsigned port, const std::string &type, const std::string &id, const std::string &modes = "\"PASSED_BACK\"")
{
    const Reply reply = request(port, "POST", "/nmbsf-mbs-us/v1/mbs-user-services",
        "{\"extServiceIds\":[\"" + id + "\"],\"servClass\":\"urn:oma:bcast:oma_bsc:st:1.0\",\"servType\":\"" + type + "\",\"servAnnModes\":[" + modes + "],"
        "\"servNameDescs\":[{\"language\":\"eng\",\"servName\":\"Service\"}],\"mainServLang\":\"eng\"}");
    return reply.status == 201 ? createdId(reply) : std::string();
}

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-ingest-attrs");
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
        const std::string broadcast = createService(port, "BROADCAST", "urn:example:broadcast");
        const std::string multicast = createService(port, "MULTICAST", "urn:example:multicast");
        check(!broadcast.empty() && !multicast.empty(), "the broadcast and the multicast MBS User Service are created");
        const std::string collection = "/nmbsf-mbs-ud-ingest/v1/sessions";

        /* An Object Distribution Session, pulled, with every attribute that is for the MBSTF. */
        const std::string pull = "{\"maxContBitRate\":\"2 Mbps\",\"maxContDelay\":150,\"trafficMarkingInfo\":\"B8FC\",\"distrMethod\":\"OBJECT\",\"locationDependent\":true,"
            "\"objDistrInfo\":{\"operatingMode\":\"COLLECTION\",\"objAcqMethod\":\"PULL\",\"objAcqIds\":[\"a/index.html\",\"a/seg1.m4s\"],\"objIngUri\":\"http://127.0.0.1:9/ingest/\","
            "\"objDistrUri\":\"http://dist.example.org/live/\"}," + tmgiSessionId("000011") + "}";
        size_t tf = peers.requestsTo("POST", MBSTF).size(), smf = peers.requestsTo("POST", MBSMF).size();
        const Reply pulled = request(port, "POST", collection, ingestBody(broadcast, "\"O1\":" + pull));
        check(pulled.status == 201, "9a0ce768e491 the PULL acquisition of objects is accepted (got " + std::to_string(pulled.status) + ")");
        const std::string tf_pull = bodyAfter(peers, MBSTF, tf), smf_pull = bodyAfter(peers, MBSMF, smf);
        std::printf("INFO: MBSTF request: %s\nINFO: MB-SMF request: %s\n", tf_pull.c_str(), smf_pull.c_str());
        check(matches(tf_pull, "\"maxDelay\"\\s*:\\s*150"), "194150b21a6d the maximum delay of the Distribution Session is the maxContDelay (150)");
        check(matches(tf_pull, "\"mbr\"\\s*:\\s*\"2 Mbps\""), "532e155f8abc the maximum bit rate that the MBSTF gets is the maxContBitRate (2 Mbps)");
        check(matches(tf_pull, "\"dscpMarking\"\\s*:\\s*\"B8FC\""), "1ad4c180b9fd the traffic marking that the MBSTF gets is the trafficMarkingInfo (B8FC: the DSCP octet and the mask FC)");
        const std::string flow = objectMember(tf_pull, "upTrafficFlowInfo");
        check(matches(flow, "\"destIpAddr\"\\s*:\\s*\\{\\s*\"ipv4Addr\"\\s*:\\s*\"232.1.1.1\"") && matches(flow, "\"srcIpAddr\"\\s*:\\s*\\{\\s*\"ipv4Addr\"\\s*:\\s*\"10.0.0.1\"") &&
                  matches(flow, "\"portNumber\"\\s*:\\s*[0-9]+") && matches(flow, "\"transportSessionId\"\\s*:\\s*[0-9]+"),
              "c54781467f20 the MBSF nominates the User Plane traffic flow of the MBS-4-MC for the Distribution Session: the addresses of its configuration, a port and the transport session identifier");
        const std::string obj = objectMember(tf_pull, "objDistributionData");
        check(!obj.empty() && tf_pull.find("pktDistributionData") == std::string::npos, "e8697e3a29ad 9c1c735ab46a the Distribution Method OBJECT gives the MBSTF the object distribution data, and no packet data");
        check(matches(obj, "\"objDistributionOperatingMode\"\\s*:\\s*\"COLLECTION\""), "57652a64c328 the operating mode of the object distribution is given to the MBSTF (COLLECTION)");
        check(matches(obj, "\"objAcquisitionMethod\"\\s*:\\s*\"PULL\""), "2807de4c215e the acquisition method is given to the MBSTF (PULL)");
        check(matches(obj, "\"objAcquisitionIdsPull\"\\s*:\\s*\\[\\s*\"a/index.html\"\\s*,\\s*\"a/seg1.m4s\"\\s*\\]"), "4e57b88672c5 the objects to pull, as paths relative to the ingest base URL, are given to the MBSTF");
        check(matches(obj, "\"objIngestBaseUrl\"\\s*:\\s*\"http://127.0.0.1:9/ingest/\""), "39b9631a95d2 the object ingest base URL (objIngUri) is given to the MBSTF");
        check(matches(obj, "\"objDistributionBaseUrl\"\\s*:\\s*\"http://dist.example.org/live/\""), "2ed61a6d257c the object distribution base URL (objDistrUri) is given to the MBSTF, with which it replaces the ingest base URL");
        check(matches(smf_pull, "\"tmgi\"\\s*:\\s*\\{\\s*\"mbsServiceId\"\\s*:\\s*\"000011\"") && !matches(smf_pull, "\"tmgiAllocReq\"\\s*:\\s*true"),
              "406c46a3d981 the MBS Session Identifier that the consumer gave is the one that the MB-SMF is asked to create the MBS Session for, with no TMGI allocation");
        check(matches(smf_pull, "\"locationDependent\"\\s*:\\s*true"), "5867b104a950 a Distribution Session of a location-dependent MBS is a location-dependent MBS Session at the MB-SMF");

        /* The object distribution that is pushed, and the TMGI that the MBSF allocates when the consumer gives none. */
        const std::string push = "{\"maxContBitRate\":\"2 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"SINGLE\",\"objAcqMethod\":\"PUSH\",\"objAcqIds\":[]}}";
        tf = peers.requestsTo("POST", MBSTF).size();
        smf = peers.requestsTo("POST", MBSMF).size();
        const Reply pushed = request(port, "POST", collection, ingestBody(broadcast, "\"O2\":" + push));
        check(pushed.status == 201, "9a0ce768e491 the PUSH acquisition of objects is accepted (got " + std::to_string(pushed.status) + ")");
        const std::string tf_push = bodyAfter(peers, MBSTF, tf);
        check(matches(objectMember(tf_push, "objDistributionData"), "\"objAcquisitionMethod\"\\s*:\\s*\"PUSH\"") && matches(objectMember(tf_push, "objDistributionData"), "\"objDistributionOperatingMode\"\\s*:\\s*\"SINGLE\""),
              "2807de4c215e 57652a64c328 the PUSH acquisition method and the operating mode SINGLE are given to the MBSTF");
        check(matches(bodyAfter(peers, MBSMF, smf), "\"tmgiAllocReq\"\\s*:\\s*true") && matches(objectMember(pushed.body, "mbsSessionId"), "\"tmgi\""),
              "406c46a3d981 without an MBS Session Identifier the MBSF has the MB-SMF allocate a TMGI with the creation of the MBS Session, and the representation of the creation has it");

        /* The Packet Distribution Session, forward only, on a service that announces by the response. */
        tf = peers.requestsTo("POST", MBSTF).size();
        const Reply packet = request(port, "POST", collection, ingestBody(broadcast, "\"P1\":" + packetSession("1 Mbps", tmgiSessionId("000012") + ",\"mbsServInfo\":{\"mbsMediaComps\":{\"1\":{\"mbsMedCompNum\":1,\"mbsQoSReq\":{\"5qi\":9,\"maxBitRate\":\"2 Mbps\"}}}}")));
        check(packet.status == 201 && matches(packet.body, "\"operatingMode\"\\s*:\\s*\"PACKET_FORWARD_ONLY\""),
              "892528b615f4 a Packet Distribution Session in the forward-only mode is created, for a service whose announcement the Application Provider handles (PASSED_BACK) (got " + std::to_string(packet.status) + ")");
        const std::string tf_packet = bodyAfter(peers, MBSTF, tf);
        std::printf("INFO: MBSTF request for the packet session: %s\n", tf_packet.c_str());
        check(tf_packet.find("objDistributionData") == std::string::npos && matches(tf_packet, "PACKET_FORWARD_ONLY"),
              "e8697e3a29ad 9c1c735ab46a 6e44f06a8aeb the Distribution Method PACKET gives the MBSTF the packet distribution mode (forward only) and no object data");
        check(matches(peers.requestsTo("POST", MBSMF).back().body, "\"5qi\"\\s*:\\s*9"), "2694deb21c79 the MBS service information of the Distribution Session is given to the MB-SMF");

        /* What each method has and has not. */
        const Reply packet_with_object = request(port, "POST", collection, ingestBody(broadcast, "\"X1\":" + packetSession("1 Mbps", "\"objDistrInfo\":{\"operatingMode\":\"SINGLE\",\"objAcqMethod\":\"PULL\",\"objAcqIds\":[]}")));
        check(packet_with_object.status == 400, "2c493428d459 f23880842ef5 objDistrInfo is for the method OBJECT only: a PACKET session that has it is refused with 400 (got " + std::to_string(packet_with_object.status) + ")");
        const Reply object_with_packet = request(port, "POST", collection, ingestBody(broadcast,
            "\"X2\":{\"maxContBitRate\":\"1 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"SINGLE\",\"objAcqMethod\":\"PULL\",\"objAcqIds\":[]},"
            "\"pckDistrInfo\":{\"operatingMode\":\"PACKET_FORWARD_ONLY\",\"pckIngMethod\":\"UNICAST\",\"ingEndpointAddrs\":{}}}"));
        check(object_with_packet.status == 400, "2c493428d459 f23880842ef5 pckDistrInfo is for the method PACKET only: an OBJECT session that has it is refused with 400 (got " + std::to_string(object_with_packet.status) + ")");
        const Reply no_ingest_uri = request(port, "POST", collection, ingestBody(broadcast,
            "\"X3\":{\"maxContBitRate\":\"1 Mbps\",\"distrMethod\":\"OBJECT\",\"objDistrInfo\":{\"operatingMode\":\"SINGLE\",\"objAcqMethod\":\"PULL\",\"objAcqIds\":[\"a\"],\"objDistrUri\":\"http://dist.example.org/live/\"}}"));
        check(no_ingest_uri.status == 400 && matches(no_ingest_uri.body, "\"param\"\\s*:\\s*\"[^\"]*objIngUri\""),
              "39b9631a95d2 when objDistrUri is present objIngUri has to be: without it the creation is refused with 400 that names objIngUri (got " + std::to_string(no_ingest_uri.status) + ")");


        /* The traffic marking is two octets in hexadecimal, the mask octet is FC. */
        for (const std::string &marking : {std::string("B800"), std::string("B8"), std::string("ZZFC")}) {
            const Reply bad = request(port, "POST", collection, ingestBody(broadcast, "\"X5\":" + packetSession("1 Mbps", "\"trafficMarkingInfo\":\"" + marking + "\"")));
            check(bad.status == 400 && matches(bad.body, "trafficMarkingInfo"), "1ad4c180b9fd the traffic marking " + marking + " is not the DSCP octet and the mask FC: refused with 400 that names trafficMarkingInfo (got " + std::to_string(bad.status) + ")");
        }
        const Reply bad_info = request(port, "POST", collection, ingestBody(broadcast, "\"X6\":" + packetSession("1 Mbps", "\"mbsServInfo\":{\"mbsMediaComps\":\"x\"}")));
        check(bad_info.status == 400 && matches(bad_info.body, "mbsServInfo"), "2694deb21c79 a malformed MBS service information is refused with 400 that names it (got " + std::to_string(bad_info.status) + ")");

        /* restrictedFlag is for a multicast service. */
        const Reply restricted_broadcast = request(port, "POST", collection, ingestBody(broadcast, "\"X7\":" + packetSession("1 Mbps", "\"restrictedFlag\":true")));
        check(restricted_broadcast.status == 400 && matches(restricted_broadcast.body, "restrictedFlag"),
              "57a59bc29171 restrictedFlag may be included only if the parent MBS User Service is of multicast service type: for a broadcast one it is refused with 400 (got " + std::to_string(restricted_broadcast.status) + ")");
        smf = peers.requestsTo("POST", MBSMF).size();
        const Reply restricted = request(port, "POST", collection, ingestBody(multicast, "\"M1\":" + packetSession("1 Mbps", "\"restrictedFlag\":true")));
        check(restricted.status == 201, "57a59bc29171 restrictedFlag is accepted for a multicast service (got " + std::to_string(restricted.status) + ")");
        const std::string smf_restricted = bodyAfter(peers, MBSMF, smf);
        std::printf("INFO: MB-SMF request for the restricted multicast session: %s\n", smf_restricted.c_str());
        check(!matches(smf_restricted, "\"anyUeInd\"\\s*:\\s*true"), "d8ff860cbec2 a Distribution Session that is restricted to a set of UEs is an MBS Session that is not open to any UE at the MB-SMF: no anyUeInd true");
        smf = peers.requestsTo("POST", MBSMF).size();
        check(request(port, "POST", collection, ingestBody(multicast, "\"M2\":" + packetSession("1 Mbps"))).status == 201, "d8ff860cbec2 a multicast Distribution Session that is not restricted is created");
        check(matches(bodyAfter(peers, MBSMF, smf), "\"anyUeInd\"\\s*:\\s*true"), "d8ff860cbec2 and one that is not restricted (restrictedFlag omitted, which is false) is open to any UE at the MB-SMF: anyUeInd true");

        /* The schedule: actPeriods or actPeriodsRepRule, not both, under 5MBS2. */
        const std::string window = "\"actPeriods\":[{\"startTime\":\"" + timeIn(3600) + "\",\"stopTime\":\"" + timeIn(7200) + "\"}]";
        const std::string rule = "\"actPeriodsRepRule\":{\"startTime\":\"" + timeIn(3600) + "\",\"duration\":3600,\"repetitionInterval\":86400}";
        const std::string info = "\"S1\":" + packetSession("1 Mbps");
        const Reply both = request(port, "POST", collection, ingestBody(broadcast, info, "\"suppFeat\":\"1\"," + window + "," + rule));
        check(both.status == 400 && matches(both.body, "actPeriods") && matches(both.body, "actPeriodRepRule"),
              "720eadf92b15 with the 5MBS2 feature actPeriods and actPeriodsRepRule are mutually exclusive: both are refused with 400 that names both (got " + std::to_string(both.status) + ")");
        check(request(port, "POST", collection, ingestBody(broadcast, info, "\"suppFeat\":\"1\"," + window)).status == 201, "720eadf92b15 actPeriods alone is accepted");
        check(request(port, "POST", collection, ingestBody(broadcast, info, "\"suppFeat\":\"1\"," + rule)).status == 201, "720eadf92b15 actPeriodsRepRule alone is accepted");

        /* A NULL entry of the PATCH removes a Distribution Session when the MBSPatchEnh feature is negotiated, and is not understood when it is not. */
        const std::string pair = "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000021")) + ",\"K2\":" + packetSession("1 Mbps", tmgiSessionId("000022"));
        const std::string other_pair = "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000023")) + ",\"K2\":" + packetSession("1 Mbps", tmgiSessionId("000024"));
        const Reply with_feature = request(port, "POST", collection, ingestBody(broadcast, pair, "\"suppFeat\":\"8\""));
        const Reply without_feature = request(port, "POST", collection, ingestBody(broadcast, other_pair));
        check(with_feature.status == 201 && without_feature.status == 201, "two Ingest Sessions of two Distribution Sessions are created, with and without the MBSPatchEnh feature");
        const Reply removed = request(port, "PATCH", pathOf(with_feature.header("location")), "{\"mbsDisSessInfos\":{\"K2\":null}}", "application/merge-patch+json");
        check(removed.status == 200 && removed.body.find("\"K2\"") == std::string::npos && removed.body.find("\"K1\"") != std::string::npos,
              "2f5d2050f822 with MBSPatchEnh the map entry that is NULL removes the Distribution Session whose key it has (200, the representation has K1 only) (got " + std::to_string(removed.status) + ")");
        const Reply not_removed = request(port, "PATCH", pathOf(without_feature.header("location")), "{\"mbsDisSessInfos\":{\"K2\":null}}", "application/merge-patch+json");
        check(not_removed.status == 400, "2f5d2050f822 without MBSPatchEnh the NULL entry is not a removal: the PATCH is refused with 400 (got " + std::to_string(not_removed.status) + ")");
        check(request(port, "GET", pathOf(without_feature.header("location"))).body.find("\"K2\"") != std::string::npos, "2f5d2050f822 and the Distribution Session is still there");

        /* A ServiceAnnouncementMode that this version does not define is ignored. */
        const std::string future = createService(port, "BROADCAST", "urn:example:future", "\"FUTURE_MODE\"");
        check(!future.empty(), "113aceef7975 an MBS User Service that has a ServiceAnnouncementMode that this version does not define is created");
        const Reply future_session = request(port, "POST", collection, ingestBody(future, "\"F1\":" + packetSession("1 Mbps", tmgiSessionId("000031"))));
        check(future_session.status == 201, "113aceef7975 and an Ingest Session for it (got " + std::to_string(future_session.status) + ")");
        const std::string future_body = ingestBody(future, "\"F1\":" + packetSession("1 Mbps", tmgiSessionId("000031")));
        bool announced = false;
        waitFor([&] {
            const Reply again = request(port, "PUT", pathOf(future_session.header("location")), future_body);
            announced = again.body.find("mbsUserServiceAnmt") != std::string::npos;
            return again.status == 200 && !matches(again.body, "\"mbsDistSessState\"\\s*:\\s*\"INACTIVE\"");
        }, 20);
        check(!announced, "113aceef7975 the mode that is not defined is not one of the three: nothing is announced for it, in the response or at MBS-5");
    }
    if (g_fail != 0) dumpPeersAndLog(peers);
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
