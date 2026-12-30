/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the redirection of a service request (307 and 308), as the producer that answers with it and as the consumer that follows it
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

/* Cases whose rows these tests prove as well:
 * Case 0f12e75f547a:
 * TS 29.580 V19.6.0 Table 6.2.5.2.3.1-3: "3gpp-Sbi-Target-Nf-Id | string | O | 0..1 | Identifier of the target NF service consumer (service) instance towards which the notification request is redirected."
 */

/* Cases 0a1e5e394157 and 35da534aee36 (the 307 and the 308 of the GET on the MBS User Services collection), c9b33920a798 (the Location header) and
 * 86d6b52599bf (the 3gpp-Sbi-Target-Nf-Id header), and the same responses of every other resource and method of the Nmbsf_MBSUserService and
 * Nmbsf_MBSUserDataIngestSession APIs, which the MBSF produces through one function. The MBSF never answered a request with a redirection.
 *
 * TS 29.580 V19.6.0 Table 6.1.3.2.3.1-3: “Temporary redirection.”
 *
 * TS 29.580 V19.6.0 Table 6.1.3.2.3.1-3: “Permanent redirection.”
 *
 * TS 29.580 V19.6.0 Table 6.1.3.2.3.1-4: “Contains an alternative URI of the resource located in an alternative MBSF (service) instance towards which the request is redirected.”
 *
 * TS 29.580 V19.6.0 Table 6.1.3.2.3.1-4: “Identifier of the target MBSF (service) instance towards which the request is redirected.”
 *
 * TS 29.500 V19.7.1 clause 6.10.9.1: “the URI of the target NF service instance towards which the request is redirected shall be given by the Location header field of the 307 Temporary Redirect or 308 Permanent Redirect response.”
 *
 * The specifications say that a request may be redirected and not when, so the MBSF redirects the requests that mbsf.redirects names (an alternative apiRoot, the
 * status, the method and the path it applies to), and the Location it gives is the request target at that apiRoot, which is the same resource at the
 * alternative instance. An entry that names no method and no path redirects every request, which is how an instance is drained.
 *
 * The header that names the instance is written as TS 29.500 gives it:
 *
 * TS 29.500 V19.7.1 clause 5.2.3.2.13: “indicates a NF Instance ID, as defined in TS 29.510 [8]; the ABNF is defined in clause 5.2.3.2.8.”
 *
 * The content is a RedirectResponse, which for a redirection to an NF service instance holds nothing, as its cause is for the other redirections:
 *
 * TS 29.571 V19.8.0 clause 5.2.4.21: “If the redirection is initiated by an SCP towards another SCP, this IE shall be present and set to”
 *
 * The MBSF as the consumer, of the MBSTF at Nmb2 and of the notification receiver at the notifUri, follows the redirection once:
 *
 * TS 29.500 V19.7.1 clause 6.10.9.1: “The HTTP client should then send the HTTP request towards the new target NF service instance using the same or a different SCP.”
 *
 * TS 29.580 V19.6.0 Table 6.2.5.2.3.1-3: “Contains an alternative URI representing the end point of an alternative NF consumer (service) instance towards which the notification should be redirected.”
 *
 * TS 29.580 V19.6.0 Table 6.2.5.2.3.1-3: “Identifier of the target NF service consumer (service) instance towards which the notification request is redirected.”
 *
 * When an SCP redirects the request to another SCP, the Location is ignored and the apiRoot of the target SCP is the one the request goes to:
 *
 * TS 29.500 V19.7.1 clause 6.10.9.1: “it shall use the apiRoot included in targetScp IE as the apiRoot of the request URI to retransmit the HTTP request message via the alternative SCP.”
 *
 * What is not done. The specifications give no rule for how many redirections a consumer follows; the MBSF follows one for a request, and a request that has been
 * redirected and is redirected again is answered as a failure. A 308 for a notification makes the Location the notifUri of the subscription, and a 308 for a request to
 * the MBSTF makes the instance of 3gpp-Sbi-Target-Nf-Id the MBSTF of the Distribution Session when the MBSF knows it; no clause of the specifications says what a
 * permanent redirection changes for the consumer, which is what RFC 9110 clause 15.4.9 gives. */

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "openapi/model/CJson.hh"

#include "RedirectRules.hh"

namespace rd = com::fiveg_mag::ref_tools::mbsf::redirect;
using fiveg_mag_reftools::CJson;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("FAIL: %s failed.\n", what.c_str());
    }
}

static rd::Entry entry(const std::string &api_root, int status, const std::optional<std::string> &method, const std::string &path,
                       const std::optional<rd::TargetNf> &target = std::nullopt)
{
    rd::Entry result;
    result.apiRoot = api_root;
    result.status = status;
    result.method = method;
    result.pathPrefix = path;
    result.target = target;
    return result;
}

int main()
{
    /* The apiRoot and the status of an entry. */
    check(rd::validStatus(307) && rd::validStatus(308), "307 and 308 are the redirections");
    check(!rd::validStatus(301) && !rd::validStatus(302) && !rd::validStatus(200) && !rd::validStatus(303), "no other status is one");
    check(rd::validApiRoot("http://127.0.0.59:7777") && rd::validApiRoot("https://mbsf2.example.net") && rd::validApiRoot("http://mbsf2.example.net:80/prefix"),
          "an apiRoot is an http or https URI with an authority, and may have a path");
    check(!rd::validApiRoot("") && !rd::validApiRoot("mbsf2.example.net") && !rd::validApiRoot("ftp://x") && !rd::validApiRoot("http://"),
          "a URI that is not one with an authority is not an apiRoot");
    check(!rd::validApiRoot("http://x:1/") && !rd::validApiRoot("http://x:1?a=b") && !rd::validApiRoot("http://x:1#f") && !rd::validApiRoot("http://x :1"),
          "nor is one with a trailing slash, a query, a fragment or a space");

    /* The producer: what a request is redirected to. */
    const std::string collection("/nmbsf-mbs-us/v1/mbs-user-services");
    const std::string individual("/nmbsf-mbs-us/v1/mbs-user-services/9c1f");
    const rd::TargetNf target{"54804518-4191-46b3-955c-ac631f953ed8", std::nullopt};
    {
        const std::vector<rd::Entry> entries{entry("http://127.0.0.59:7777", 307, std::nullopt, "")};
        const std::optional<rd::Decision> decision(rd::decide(entries, "GET", collection));
        check(decision && decision->status == 307, "an entry with no method and no path answers a request with its status (the 307 of the GET on the collection)");
        check(decision && decision->location == "http://127.0.0.59:7777" + collection, "the Location is the request target at the apiRoot of the entry");
        check(decision && !decision->targetNfIdHeader, "an entry that names no instance gives no 3gpp-Sbi-Target-Nf-Id header");
        const std::optional<rd::Decision> other(rd::decide(entries, "DELETE", individual));
        check(other && other->location == "http://127.0.0.59:7777" + individual, "it answers every method and every resource: the instance is drained");
        const std::optional<rd::Decision> query(rd::decide(entries, "GET", collection + "?a=b&c=d"));
        check(query && query->location == "http://127.0.0.59:7777" + collection + "?a=b&c=d", "the query of the request stays in the Location");
    }
    {
        const std::vector<rd::Entry> entries{entry("http://127.0.0.59:7777", 308, std::nullopt, "", target)};
        const std::optional<rd::Decision> decision(rd::decide(entries, "GET", collection));
        check(decision && decision->status == 308, "the 308 of the entry is the status of the answer");
        check(decision && decision->targetNfIdHeader && *decision->targetNfIdHeader == "nfinst=54804518-4191-46b3-955c-ac631f953ed8",
              "an entry that names the instance gives the 3gpp-Sbi-Target-Nf-Id header, nfinst=<NF instance ID>");
    }
    {
        const std::vector<rd::Entry> entries{entry("http://127.0.0.59:7777", 307, std::nullopt, "", rd::TargetNf{"54804518-4191-46b3-955c-ac631f953ed8", std::string("xyz")})};
        const std::optional<rd::Decision> decision(rd::decide(entries, "GET", collection));
        check(decision && decision->targetNfIdHeader && *decision->targetNfIdHeader == "nfinst=54804518-4191-46b3-955c-ac631f953ed8; nfservinst=xyz",
              "with a service instance the header is as the example of the header has it");
    }
    {
        const std::vector<rd::Entry> entries{entry("http://127.0.0.59:7777", 307, std::string("PUT"), "/nmbsf-mbs-us/v1/mbs-user-services"),
                                              entry("http://127.0.0.60:7777", 308, std::string("get"), "/nmbsf-mbs-ud-ingest")};
        const std::optional<rd::Decision> put(rd::decide(entries, "PUT", individual));
        check(put && put->location.rfind("http://127.0.0.59:7777/", 0) == 0, "an entry with a method and a path redirects the requests with that method below that path");
        check(!rd::decide(entries, "GET", individual), "and no other method");
        check(!rd::decide(entries, "PUT", "/nmbsf-mbs-us/v1/other"), "and no other path");
        check(!rd::decide(entries, "PUT", "/nmbsf-mbs-us/v1/mbs-user-servicesX"), "a path is below another one on a segment boundary");
        const std::optional<rd::Decision> second(rd::decide(entries, "GET", "/nmbsf-mbs-ud-ingest/v1/mbs-ud-ingest-sessions/x"));
        check(second && second->status == 308 && second->location == "http://127.0.0.60:7777/nmbsf-mbs-ud-ingest/v1/mbs-ud-ingest-sessions/x",
              "the method of an entry is read without regard to case, and the entry that matches decides");
    }
    {
        const std::vector<rd::Entry> entries{entry("http://a:1", 307, std::nullopt, "/nmbsf-mbs-us"), entry("http://b:1", 308, std::nullopt, "")};
        const std::optional<rd::Decision> first(rd::decide(entries, "GET", collection));
        check(first && first->location.rfind("http://a:1/", 0) == 0, "the first entry that matches decides");
        const std::optional<rd::Decision> later(rd::decide(entries, "GET", "/nmbsf-mbs-ud-ingest/v1/x"));
        check(later && later->location.rfind("http://b:1/", 0) == 0, "a later one decides for what the first does not name");
        check(!rd::decide(std::vector<rd::Entry>(), "GET", collection), "with no entry no request is redirected");
        check(!rd::decide(entries, "GET", ""), "a request with no target is not");
    }

    /* The header that names the instance, as the consumer reads it. */
    {
        const std::optional<rd::TargetNf> read(rd::parseTargetNfId("nfinst=54804518-4191-46b3-955c-ac631f953ed8; nfservinst=xyz"));
        check(read && read->nfInstanceId == "54804518-4191-46b3-955c-ac631f953ed8" && read->nfServiceInstanceId && *read->nfServiceInstanceId == "xyz",
              "0f12e75f547a the header is read for the NF instance and the NF service instance");
        const std::optional<rd::TargetNf> bare(rd::parseTargetNfId("nfinst=54804518-4191-46b3-955c-ac631f953ed8"));
        check(bare && !bare->nfServiceInstanceId, "the NF service instance is optional");
        check(!rd::parseTargetNfId("nfservinst=xyz") && !rd::parseTargetNfId("") && !rd::parseTargetNfId(nullptr) && !rd::parseTargetNfId("54804518"),
              "a header that gives no NF instance names none");
    }

    /* The content. */
    {
        const CJson body(CJson::parse(rd::responseContent()));
        check(body.isObject() && body.arraySize() == 0, "the content is a RedirectResponse with no attribute, as the cause is for an SCP and a SEPP");
    }

    /* The consumer: where a redirected request goes. */
    const std::string sent("http://127.0.0.59:7777/nmbstf-distsession/v1/dist-sessions/d1");
    {
        const std::optional<rd::Follow> follow(rd::follow(307, "http://127.0.0.60:7777/nmbstf-distsession/v1/dist-sessions/d1", nullptr, "", sent, false));
        check(follow && follow->uri == "http://127.0.0.60:7777/nmbstf-distsession/v1/dist-sessions/d1" && !follow->permanent && !follow->target,
              "a 307 with a Location is followed to it, and is not permanent");
    }
    {
        const std::optional<rd::Follow> follow(rd::follow(308, "http://127.0.0.60:7777/x/y", "nfinst=54804518-4191-46b3-955c-ac631f953ed8", "", sent, false));
        check(follow && follow->permanent && follow->target && follow->target->nfInstanceId == "54804518-4191-46b3-955c-ac631f953ed8",
              "0f12e75f547a a 308 is permanent, and the instance of the 3gpp-Sbi-Target-Nf-Id header is kept");
    }
    {
        const std::optional<rd::Follow> follow(rd::follow(307, "/nmbstf-distsession/v1/dist-sessions/d2", nullptr, "", sent, false));
        check(follow && follow->uri == "http://127.0.0.59:7777/nmbstf-distsession/v1/dist-sessions/d2", "a Location that is a path is read against the URI the request was sent to");
    }
    check(!rd::follow(307, "http://127.0.0.60:7777/x", nullptr, "", sent, true), "a request that has been redirected is not redirected again");
    check(!rd::follow(200, "http://127.0.0.60:7777/x", nullptr, "", sent, false) && !rd::follow(302, "http://127.0.0.60:7777/x", nullptr, "", sent, false) &&
          !rd::follow(404, "http://127.0.0.60:7777/x", nullptr, "", sent, false), "only a 307 and a 308 are followed");
    check(!rd::follow(307, nullptr, nullptr, "", sent, false) && !rd::follow(308, "", nullptr, "", sent, false), "an answer without a Location is not");
    check(!rd::follow(307, sent.c_str(), nullptr, "", sent, false), "nor is a Location that leads to where the request was sent");
    check(!rd::follow(307, "mbsf2/x", nullptr, "", sent, false), "nor is one that is no URI");
    {
        const std::string scp("{\"cause\":\"SCP_REDIRECTION\",\"targetScp\":\"http://127.0.0.70:8080\"}");
        const std::optional<rd::Follow> follow(rd::follow(308, "http://somewhere.else/impl", "nfinst=54804518-4191-46b3-955c-ac631f953ed8", scp, sent, false));
        check(follow && follow->uri == "http://127.0.0.70:8080/nmbstf-distsession/v1/dist-sessions/d1",
              "for the redirection of an SCP the Location is ignored and the request goes to its path at the apiRoot of targetScp");
        check(follow && !follow->permanent && !follow->target, "and the service instance is the same, so a 308 changes nothing about it");
        const std::string sepp("{\"cause\":\"SEPP_REDIRECTION\",\"targetSepp\":\"https://sepp.example.net/\"}");
        const std::optional<rd::Follow> sepp_follow(rd::follow(307, nullptr, nullptr, sepp, sent, false));
        check(sepp_follow && sepp_follow->uri == "https://sepp.example.net/nmbstf-distsession/v1/dist-sessions/d1", "a SEPP likewise, with or without a Location");
        const std::string no_target("{\"cause\":\"SCP_REDIRECTION\"}");
        const std::optional<rd::Follow> fallback(rd::follow(307, "http://127.0.0.60:7777/x", nullptr, no_target, sent, false));
        check(fallback && fallback->uri == "http://127.0.0.60:7777/x", "a cause with no target leaves the Location to be followed");
        const std::optional<rd::Follow> unreadable(rd::follow(307, "http://127.0.0.60:7777/x", nullptr, "not json", sent, false));
        check(unreadable && unreadable->uri == "http://127.0.0.60:7777/x", "content that is not read does not stop the redirection to the Location");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
