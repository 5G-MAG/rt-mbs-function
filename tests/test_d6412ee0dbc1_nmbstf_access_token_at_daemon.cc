/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the access token for the Nmbstf-distsession API, test of the daemon with an NRF, an MB-SMF and an MBSTF that it can reach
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

/* Case d6412ee0dbc1: when OAuth2 is used (the MBSF is configured with oauth2.use_token), the MBSF obtains a token from the NRF before it consumes the Nmbstf-distsession
 * API. The test starts the real open5gs-mbsfd (its path is the first argument) with that configuration and an NRF at a MbsfPeers (MbsfPeers.hh), which is also the
 * MB-SMF and the MBSTF that the NRF names, creates an Ingest Session, which makes the MBSF consume the API, and reads what the NRF and the MBSTF were asked.
 *
 * TS 29.581 V19.3.0 clause 6.1.9: “If OAuth2 is used, an NF Service Consumer, prior to consuming services offered by the Nmbstf-distsession API, shall obtain a "token" from the authorization server, by invoking the Access Token Request service, as described in 3GPP TS 29.510 [10], clause 5.4.2.2.”
 * TS 29.581 V19.3.0 clause 6.1.9: “The Nmbstf-distsession API defines a single scope "nmbstf-distsession " for the entire service, and it does not define any additional scopes at resource or operation level.”
 *
 * Case da3ca4a6aee2: the MBSF, which is the AF towards the MB-SMF, is authorized by the 5GC for interacting with it, in the same way, for the Nmbsmf_MBSSession API.
 * TS 23.247 V19.3.0 clause 6.1.1: “The AF should be authorized by the 5GC for delivering MBS data to the 5GC and/or interacting with the 5GC.”
 * TS 29.532 V19.3.0 clause 6.2.9: “If OAuth2 is used, an NF Service Consumer, prior to consuming services offered by the Nmbsmf_MBSSession API, shall obtain a "token" from the authorization server, by invoking the Access Token Request service, as described in 3GPP TS 29.510 [10], clause 5.4.2.2.”
 */

#include "MbsfPeers.hh"

using namespace daemonharness;

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    Fixture fixture("mbsf-oauth");
    if (!fixture.ok()) { std::printf("mkdtemp failed\n"); return 2; }

    MbsfPeers peers;
    if (!peers.start()) { std::printf("the stand-in peers did not start\n"); return 2; }
    g_nrfUri = peers.apiRoot();

    const unsigned port = freePort();
    Daemon d;
    const bool up = start(d, argv[1], port, 30, "  oauth2:\n    use_token: true\n");
    check(up, "the daemon starts with oauth2.use_token");
    if (up) {
        check(waitForRegistration(peers, 30), "the daemon registers itself at the NRF");
        const std::string service = createBroadcastUserService(port);
        check(!service.empty(), "the MBS User Service for the Ingest Session is created");
        check(peers.requests("POST", "/oauth2/token").empty(), "d6412ee0dbc1 the MBSF asks for no token before it consumes an API");
        const Reply created = request(port, "POST", "/nmbsf-mbs-ud-ingest/v1/sessions", ingestBody(service, "\"K1\":" + packetSession("1 Mbps", tmgiSessionId("000001"))));
        std::printf("INFO: Ingest Session: %ld %s\n", created.status, created.body.c_str());
        check(created.answered && created.status == 201, "the Ingest Session is created (got " + std::to_string(created.status) + ")");

        const auto tokens = peers.requests("POST", "/oauth2/token");
        std::string for_mbstf;
        for (const auto &token : tokens) {
            std::printf("INFO: token request: %s %s\n", token.header("content-type").c_str(), token.body.c_str());
            if (token.body.find("nmbstf-distsession") != std::string::npos) for_mbstf = token.body;
        }
        check(!for_mbstf.empty(), "d6412ee0dbc1 the MBSF makes an Access Token Request for the scope of the Nmbstf-distsession API");
        check(matches(for_mbstf, "grant_type=client_credentials"), "d6412ee0dbc1 the Access Token Request is for the Client Credentials grant");
        check(matches(for_mbstf, "targetNfType=MBSTF") && matches(for_mbstf, "nfType=MBSF"), "d6412ee0dbc1 the Access Token Request names the MBSF as the consumer and the MBSTF as the producer");

        std::string for_mbsmf;
        for (const auto &token : tokens) if (token.body.find("nmbsmf-mbssession") != std::string::npos) for_mbsmf = token.body;
        check(!for_mbsmf.empty() && matches(for_mbsmf, "grant_type=client_credentials") && matches(for_mbsmf, "targetNfType=MB_SMF") && matches(for_mbsmf, "nfType=MBSF"),
              "da3ca4a6aee2 the MBSF makes an Access Token Request for the scope of the Nmbsmf-mbssession API, as the consumer of the MB-SMF, before it interacts with the 5GC");
        const auto mbsmf = peers.requests("POST", "/nmbsmf-mbssession/v1/mbs-sessions");
        check(!mbsmf.empty() && mbsmf[0].header("authorization") == "Bearer fake-token",
              "da3ca4a6aee2 the request to the MB-SMF carries the token that the NRF granted (got " + (mbsmf.empty() ? std::string("no request") : mbsmf[0].header("authorization")) + ")");

        const auto mbstf = peers.requests("POST", "/nmbstf-distsession/v1/dist-sessions");
        check(!mbstf.empty(), "the MBSF asks the MBSTF to create the Distribution Session");
        if (!mbstf.empty()) check(mbstf[0].header("authorization") == "Bearer fake-token",
                                  "d6412ee0dbc1 the request to the MBSTF carries the token that the NRF granted (got " + mbstf[0].header("authorization") + ")");
    }
    if (g_fail != 0) {
        for (const auto &r : peers.server.seen()) std::printf("PEER: %s %s %s\n", r.method.c_str(), r.path.c_str(), r.body.substr(0, 600).c_str());
        std::ifstream log(g_dir + "/mbsf.log");
        std::string line;
        while (std::getline(log, line)) if (line.find("ERROR") != std::string::npos || line.find("WARN") != std::string::npos) std::printf("LOG: %s\n", line.c_str());
    }
    return fixture.result();
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
