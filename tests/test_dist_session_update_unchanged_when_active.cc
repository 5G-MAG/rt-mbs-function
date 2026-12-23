/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: an update of an MBS User Data Ingest Session that leaves a Distribution Session as it is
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

/* A PATCH of an MBS User Data Ingest Session whose body is {} (or names only actPeriods) answered 403 MODIFICATION_NOT_ALLOWED when a packet Distribution Session
 * of it was ACTIVE, and so did a PUT of the body that created it. Nothing of that Distribution Session was named, so nothing of it was updated.
 *
 * TS 29.580 V19.6.0 clause 5.3.2.4.2: “The other attributes, except for the "mbsSessionId", the "mbsDistSessionId" and the "locationDependent" attributes, which shall never be updated after being provisioned, all the other attributes within each map entry of the "mbsDisSessInfos" attribute encoded using the MBSDistributionSessionInfo data structure (for an HTTP PUT request) or the MBSUserDataIngSessionPatchEnh data structure (for an HTTP PATCH request) may be updated only if the corresponding MBS Distribution Session is in the "INACTIVE" state.”
 *
 * The cause was ingEndpointAddrs of pckDistrInfo. The MBSF answers a request with the addresses of the MBSTF (mbStfIngressTunAddr, mbStfListenAddr) and leaves out
 * the ones that only a request carries (afEgressTunAddr, afSsm); the patch is merged into that representation and read as a request, which has the first two never
 * and the others only when the Application Provider names them. The result differed from what is stored in both ways, so an update that changed nothing was
 * taken to change pckDistrInfo.
 *
 * ingestaddr::restoreRequestMembers() puts the members that only a request carries back into the representation a PATCH is merged into, and
 * ingestaddr::keepMbStfAddresses() gives the Distribution Session read from the request the MBSTF's addresses of the stored one. What the Application Provider does
 * change (here afEgressTunAddr) is still a change. */

#include "IngestAddrUpdateRules.hh"

#include "openapi/model/CJson.hh"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/MbStfIngestAddr.h"
#include "openapi/model/TunnelAddress.h"

#include <cstdio>
#include <memory>
#include <string>

namespace ingestaddr = com::fiveg_mag::ref_tools::mbsf::ingestaddr;
using fiveg_mag_reftools::CJson;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::MBSUserDataIngSession;
using reftools::mbsf::MbStfIngestAddr;
using reftools::mbsf::TunnelAddress;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/** The request that creates the Ingest Session: one packet Distribution Session K1 of the state @p state, which the Application Provider sends to the MBSF at
 *  127.0.0.1:5004, and, when @p with_object is true, an object Distribution Session K2. */
static std::string request_body(const std::string &state, bool with_object)
{
    std::string body = "{\"mbsUserServId\":\"u1\",\"actPeriods\":[{\"startTime\":\"2026-01-01T00:00:00Z\",\"stopTime\":\"2026-01-01T01:00:00Z\"}],"
                       "\"mbsDisSessInfos\":{\"K1\":{\"mbsDistSessState\":\"" + state + "\",\"maxContBitRate\":\"1 Mbps\",\"distrMethod\":\"PACKET\","
                       "\"pckDistrInfo\":{\"operatingMode\":\"PACKET_FORWARD_ONLY\",\"pckIngMethod\":\"UNICAST\","
                       "\"ingEndpointAddrs\":{\"afEgressTunAddr\":{\"ipv4Addr\":\"127.0.0.1\",\"portNumber\":5004}}}}";
    if (with_object) {
        body += ",\"K2\":{\"mbsDistSessState\":\"" + state + "\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\","
                "\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\",\"objIngUri\":\"http://media-origin-server:8080/\","
                "\"objAcqIds\":[\"a.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}}";
    }
    body += "}}";
    return body;
}

/** The Ingest Session as the MBSF holds it once the MBSTF has answered: the addresses of the MBSTF are in ingEndpointAddrs of K1. */
static MBSUserDataIngSession stored_session(const std::string &state, bool with_object)
{
    CJson body(CJson::parse(request_body(state, with_object)));
    MBSUserDataIngSession stored(body, true);
    auto k1 = stored.getMbsDisSessInfos().at("K1").value();
    auto addrs = k1->getPckDistrInfo().value()->getIngEndpointAddrs();
    CJson ingress(CJson::parse("{\"ipv4Addr\":\"127.0.0.1\",\"portNumber\":47429}"));
    CJson listen(CJson::parse("{\"ipv4Addr\":\"127.0.0.1\",\"portNumber\":47430}"));
    addrs->setMbStfIngressTunAddr(MbStfIngestAddr::MbStfIngressTunAddrType(std::make_shared<TunnelAddress>(ingress, false)));
    addrs->setMbStfListenAddr(MbStfIngestAddr::MbStfListenAddrType(std::make_shared<TunnelAddress>(listen, false)));
    return stored;
}

/** The ingEndpointAddrs of K1 in a representation of the Ingest Session. */
static CJson addrs_of(const CJson &session)
{
    return session.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K1")
                  .getObjectItemCaseSensitive("pckDistrInfo").getObjectItemCaseSensitive("ingEndpointAddrs");
}

static long port_of(const CJson &addrs, const char *member)
{
    CJson tunnel(addrs.getObjectItemCaseSensitive(member));
    return tunnel.isNull() ? -1 : static_cast<long>(tunnel.getObjectItemCaseSensitive("portNumber").numberValue());
}

int main()
{
    /* ---- The representation the PATCH is merged into. ---- */
    {
        MBSUserDataIngSession stored(stored_session("ACTIVE", true));
        CJson base(stored.toJSON(false));

        CJson addrs(addrs_of(base));
        CHECK(addrs.isObject() && addrs.getObjectItemCaseSensitive("afEgressTunAddr").isNull() && port_of(addrs, "mbStfIngressTunAddr") == 47429,
              "precondition: the representation of a response has the MBSTF's addresses and not the afEgressTunAddr of the request");

        ingestaddr::restoreRequestMembers(base, stored);
        addrs = addrs_of(base);
        CHECK(port_of(addrs, "afEgressTunAddr") == 5004,
              "the afEgressTunAddr that the Application Provider gave is back in the representation a PATCH is merged into");
        CHECK(port_of(addrs, "mbStfIngressTunAddr") == 47429 && port_of(addrs, "mbStfListenAddr") == 47430,
              "the MBSTF's addresses are left in it");

        /* What a patch that names afEgressTunAddr merges over is its restored value, and what the representation already says is not replaced. */
        CJson named(CJson::parse("{\"mbsDisSessInfos\":{\"K1\":{\"pckDistrInfo\":{\"ingEndpointAddrs\":{\"afEgressTunAddr\":{\"ipv4Addr\":\"127.0.0.1\",\"portNumber\":6000}}}}}}"));
        ingestaddr::restoreRequestMembers(named, stored);
        CHECK(port_of(addrs_of(named), "afEgressTunAddr") == 6000, "a member that the representation already has is not replaced by the stored one");

        CJson unknown(CJson::parse("{\"mbsDisSessInfos\":{\"K9\":{\"maxContBitRate\":\"1 Mbps\"}}}"));
        ingestaddr::restoreRequestMembers(unknown, stored);
        CHECK(unknown.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K9").arraySize() == 1,
              "a Distribution Session that is not stored is left as it is");

        CJson object_only(CJson::parse("{\"mbsDisSessInfos\":{\"K2\":{\"maxContBitRate\":\"10 Mbps\"}}}"));
        ingestaddr::restoreRequestMembers(object_only, stored);
        CHECK(object_only.getObjectItemCaseSensitive("mbsDisSessInfos").getObjectItemCaseSensitive("K2").arraySize() == 1,
              "a Distribution Session without pckDistrInfo is left as it is");

        CJson none(CJson::parse("{\"mbsUserServId\":\"u1\"}"));
        ingestaddr::restoreRequestMembers(none, stored);
        CHECK(none.arraySize() == 1, "a representation without Distribution Sessions is left as it is");
    }

    /* ---- The Distribution Session as the update reads it, against the stored one. ---- */
    for (const char *state : {"ACTIVE", "INACTIVE"}) {
        const std::string label = std::string("a ") + state + " Distribution Session: ";
        MBSUserDataIngSession stored(stored_session(state, false));
        auto stored_k1 = stored.getMbsDisSessInfos().at("K1").value();

        /* A PATCH of {}: the stored representation, restored, read as a request. */
        CJson base(stored.toJSON(false));
        ingestaddr::restoreRequestMembers(base, stored);
        MBSUserDataIngSession patched(base, true);
        auto update = patched.getMbsDisSessInfos().at("K1").value();
        CHECK(*update != *stored_k1, (label + "precondition: read from a request it has not the MBSTF's addresses, so it differs from the stored one").c_str());
        ingestaddr::keepMbStfAddresses(update, stored_k1);
        CHECK(*update == *stored_k1, (label + "an update that names nothing of it leaves it as it is").c_str());

        /* A PUT of the request that created it. */
        CJson put_body(CJson::parse(request_body(state, false)));
        MBSUserDataIngSession put(put_body, true);
        auto put_k1 = put.getMbsDisSessInfos().at("K1").value();
        ingestaddr::keepMbStfAddresses(put_k1, stored_k1);
        CHECK(*put_k1 == *stored_k1, (label + "a PUT of the body that created it leaves it as it is").c_str());

        /* A change of what the Application Provider gave is still a change. */
        CJson changed(stored.toJSON(false));
        ingestaddr::restoreRequestMembers(changed, stored);
        addrs_of(changed).getObjectItemCaseSensitive("afEgressTunAddr").set("portNumber", CJson::newNumber(6000));
        MBSUserDataIngSession changed_session(changed, true);
        auto changed_k1 = changed_session.getMbsDisSessInfos().at("K1").value();
        ingestaddr::keepMbStfAddresses(changed_k1, stored_k1);
        CHECK(*changed_k1 != *stored_k1, (label + "another afEgressTunAddr is a change").c_str());
    }

    /* ---- The MBSTF's addresses of a stored Distribution Session that has none, or an update that has no pckDistrInfo. ---- */
    {
        MBSUserDataIngSession stored(stored_session("ACTIVE", true));
        auto stored_k2 = stored.getMbsDisSessInfos().at("K2").value();
        CJson body(CJson::parse(request_body("ACTIVE", true)));
        MBSUserDataIngSession object_update(body, true);
        auto update_k2 = object_update.getMbsDisSessInfos().at("K2").value();
        ingestaddr::keepMbStfAddresses(update_k2, stored_k2);
        CHECK(*update_k2 == *stored_k2, "an object Distribution Session is as it was");
        auto update_k1 = object_update.getMbsDisSessInfos().at("K1").value();
        ingestaddr::keepMbStfAddresses(update_k1, stored_k2);
        CHECK(update_k1->getPckDistrInfo().has_value() && update_k1->getPckDistrInfo().value()->getIngEndpointAddrs()->getMbStfIngressTunAddr() == std::nullopt,
              "nothing is taken from a stored Distribution Session that has no pckDistrInfo");
    }

    std::fprintf(stderr, "%zu/%zu checks passed\n", total - failed, total);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
