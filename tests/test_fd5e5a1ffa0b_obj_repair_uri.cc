/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the object repair base URL that an MBS User Data Ingest Session answers with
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

/* Case fd5e5a1ffa0b, the attribute objRepairUri of the Object Distribution Method Information of a Distribution Session.
 *
 * TS 29.580 V19.6.0 table 6.2.6.2.5-1: “objRepairUri | Uri | O | 0..1 | Represents the object repair base URL. It contains a URL prefix with which the MBSTF Client replaces the object distribution base URI when repairing objects that were not received completely intact from this MBS Distribution Session. The URL prefix value shall point to the MBS AS. This attribute may only be present in responses to MBS User Data Ingest Session creation/update/modification requests and only when object repair is provisioned for this MBS Distribution Session. |”
 *
 * The MBSF never set the attribute. objrepairuri::announce() puts it into the representation that the MBSF answers with, for the Distribution Sessions that object repair
 * is provisioned for, and objrepairuri::strip() takes it out of a body that is given as a request, so that an Application Provider that sends back what it was answered
 * with does not give the MBSF a value to hold and compare. */

#include <cstdio>
#include <optional>
#include <string>

#include "ObjRepairUriRules.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/ObjectDistrMethInfo.h"

using fiveg_mag_reftools::CJson;
namespace objrepairuri = com::fiveg_mag::ref_tools::mbsf::objrepairuri;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/* An Ingest Session with an object Distribution Session K1 and a packet Distribution Session K2 */
static CJson session()
{
    return CJson::parse(R"({
        "mbsUserServId": "service-1",
        "mbsDisSessInfos": {
            "K1": {"distrMethod": "OBJECT", "objDistrInfo": {"operatingMode": "CAROUSEL", "objAcqMethod": "PULL", "objAcqIds": ["a.bin"],
                                                              "objIngUri": "http://origin.example/", "objDistrUri": "http://dist.example/"}},
            "K2": {"distrMethod": "PACKET", "pckDistrInfo": {"operatingMode": "PACKET_FORWARD_ONLY"}}
        }
    })");
}

static std::string repairUriOf(const CJson &json, const char *key)
{
    CJson uri(json.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive(key).getObjectItemCaseSensitive("objDistrInfo")
              .getObjectItemCaseSensitive("objRepairUri"));
    return uri.isString() ? std::string(uri.stringValue()) : std::string("(none)");
}

int main()
{
    /* the response carries the URL of the sessions that object repair is provisioned for */
    {
        CJson body(session());
        objrepairuri::announce(body, [](const std::string &key) -> std::optional<std::string> {
            return key == "K1" ? std::optional<std::string>("http://as.example/repair/") : std::nullopt;
        });
        CHECK(repairUriOf(body, "K1") == "http://as.example/repair/", "fd5e5a1ffa0b the object Distribution Session is answered with its object repair base URL");
        CHECK(body.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K2").getObjectItemCaseSensitive("objDistrInfo").isNull(),
              "fd5e5a1ffa0b a packet Distribution Session gets no objDistrInfo");
        CHECK(std::string(body.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K1").getObjectItemCaseSensitive("objDistrInfo")
                          .getObjectItemCaseSensitive("objDistrUri").stringValue()) == "http://dist.example/",
              "fd5e5a1ffa0b the other members of objDistrInfo are as they were");
    }

    /* object repair that is not provisioned gives no attribute */
    {
        CJson body(session());
        objrepairuri::announce(body, [](const std::string &) -> std::optional<std::string> { return std::nullopt; });
        CHECK(repairUriOf(body, "K1") == "(none)", "fd5e5a1ffa0b a Distribution Session that object repair is not provisioned for is answered without the attribute");
        CJson empty(session());
        objrepairuri::announce(empty, [](const std::string &) -> std::optional<std::string> { return std::string(); });
        CHECK(repairUriOf(empty, "K1") == "(none)", "fd5e5a1ffa0b an empty URL is not announced");
        CJson no_sessions(CJson::parse(R"({"mbsUserServId": "service-1"})"));
        objrepairuri::announce(no_sessions, [](const std::string &) -> std::optional<std::string> { return std::string("http://as.example/"); });
        CHECK(no_sessions.getObjectItemCaseSensitive("mbsDisSessInfos").isNull(), "fd5e5a1ffa0b an Ingest Session without Distribution Sessions is left as it is");
    }

    /* a request that carries it, as when the answer is sent back, is read without it */
    {
        CJson sent_back(CJson::parse(R"({
            "mbsUserServId": "service-1",
            "mbsDisSessInfos": {
                "K1": {"distrMethod": "OBJECT", "objDistrInfo": {"operatingMode": "CAROUSEL", "objAcqMethod": "PULL", "objAcqIds": ["a.bin"],
                                                                  "objIngUri": "http://origin.example/", "objDistrUri": "http://dist.example/",
                                                                  "objRepairUri": "http://as.example/repair/"}},
                "K2": {"distrMethod": "PACKET", "pckDistrInfo": {"operatingMode": "PACKET_FORWARD_ONLY"}}
            }
        })"));
        CJson request_before(sent_back.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K1").getObjectItemCaseSensitive("objDistrInfo"));
        reftools::mbsf::ObjectDistrMethInfo held_before(request_before, true);
        CHECK(held_before.getObjRepairUri().has_value(), "fd5e5a1ffa0b read as it is, the request would give the MBSF a value to hold");

        objrepairuri::strip(sent_back);
        CHECK(repairUriOf(sent_back, "K1") == "(none)", "fd5e5a1ffa0b the attribute is taken out of a request");
        CJson request_after(sent_back.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K1").getObjectItemCaseSensitive("objDistrInfo"));
        reftools::mbsf::ObjectDistrMethInfo held_after(request_after, true);
        CHECK(!held_after.getObjRepairUri().has_value(), "fd5e5a1ffa0b what the MBSF reads from the request has no object repair base URL");
        CHECK(held_after.getObjAcqIds().size() == 1 && held_after.getObjIngUri().has_value() && held_after.getObjDistrUri().has_value(),
              "fd5e5a1ffa0b the other members of objDistrInfo are kept");
        CHECK(sent_back.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K2").getObjectItemCaseSensitive("pckDistrInfo").isObject(),
              "fd5e5a1ffa0b the other Distribution Sessions are kept");
    }

    /* a body without the attribute is not changed */
    {
        CJson body(session());
        const std::string before(body.serialise());
        objrepairuri::strip(body);
        CHECK(body.serialise() == before, "fd5e5a1ffa0b a request without the attribute is not changed");
        CJson none(CJson::parse(R"({"mbsUserServId": "service-1"})"));
        objrepairuri::strip(none);
        CHECK(none.serialise() == CJson::parse(R"({"mbsUserServId": "service-1"})").serialise(), "fd5e5a1ffa0b a body without Distribution Sessions is not changed");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
