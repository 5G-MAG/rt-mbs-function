/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: nrParameters of the AvailabilityInformation of a Broadcast Distribution Session, unit test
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

/* Case 7bfb92f39cec. The announcement of a Broadcast MBS Distribution Session always carries nrParameters, with the radio frequencies that the operator configured
 * for the MBS FSA identifier of the session (mbsf.nrParameters, the OAM interface that the specification names not being defined for the MBSF). Two defects are covered.
 *
 * - The AvailabilityInformation of a Broadcast session that gave no target service area, no MBS FSA identifier and no target UE classes was not made at all, so a
 *   session whose frequencies were configured only as the default entry (the one that names no FSA identifier) was announced without nrParameters.
 * - A Broadcast session that the MBSF has no radio frequency for was accepted and announced without nrParameters. The MBSF has no value to give, so it refuses the
 *   session where it is provisioned (ingbody::invalidParams(), with the lookup of the configured frequencies), naming mbsFSAId, which is what picks the frequencies.
 *
 * TS 26.517 V19.3.0 Table 5.2.9-1: “nrParameters | array(NrParameterSet) | M | 1..N | (Broadcast MBS Distribution Session only.) The New Radio transmission parameters in the parent service areas, expressed using the data type specified in table 5.2.9-2.”
 * TS 26.517 V19.3.0 clause 5.2.9: “NOTE 2: The radio frequencies may be obtained by interrogating the OAM using the value of the mbsFSAId property as a lookup key.”
 * TS 26.502 V19.6.0 Table 4.5.8-1: “Radio parameters | 0..* | MBSF | (Broadcast MBS Session only.) Radio transmission parameters of the advertised MBS Distribution Session in its target service areas. The values are obtained by the MBSF from the OAM using the MBS Frequency Selection Area (FSA) Identifier (see above) as the lookup key.”
 * TS 29.501 V19.5.0 clause 4.1: “NOTE: The semantics and procedures, as well as conditions, e.g. for the applicability and allowed combinations of attributes or values, not expressed in the OpenAPI definitions but defined in other parts of the specification also apply.”
 *
 * The presence M of the table is read with the schema of annex A.2.1, which lists no required property: a sender that always includes the property satisfies both. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "Context.hh"
#include "DistributionSessionDesc.hh"
#include "DistributionSessionInfo.hh"
#include "IngSessionBodyRules.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/MBSUserDataIngSession.h"

using fiveg_mag_reftools::CJson;
using namespace com::fiveg_mag::ref_tools::mbsf;
using reftools::mbsf::MBSUserDataIngSession;

MBSF_NAMESPACE_START
struct ContextTestAccess {
    static void addNrFrequency(Context &context, const std::optional<std::string> &fsa_id, int32_t band, int32_t arfcn)
    {
        Context::NrFrequency entry;
        entry.mbsFSAId = fsa_id;
        entry.freqBandIndicator = band;
        entry.aRFCNValue = arfcn;
        context.m_nrFrequencies.push_back(entry);
    }
    static void clearNrFrequencies(Context &context) { context.m_nrFrequencies.clear(); }
};
MBSF_NAMESPACE_STOP

#include "AppContextTestSupport.hh"

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static CJson member(const CJson &object, const char *name)
{
    for (std::size_t i = 0; i < object.arraySize(); i++) {
        const char *key = object.index(i).key();
        if (key && std::string(key) == name) return object.index(i);
    }
    return CJson::Null;
}

/* An OBJECT Distribution Session with @p extra (attributes as JSON, or empty) added to it. */
static std::string object_session(const std::string &extra = std::string())
{
    return std::string("{\"mbsDistSessState\":\"INACTIVE\",\"maxContBitRate\":\"10 Mbps\",\"distrMethod\":\"OBJECT\",") +
           "\"objDistrInfo\":{\"operatingMode\":\"STREAMING\",\"objAcqMethod\":\"PULL\"," +
           "\"objIngUri\":\"http://media-origin-server:8080/\",\"objAcqIds\":[\"a.mpd\"],\"objDistrUri\":\"http://localhost:8081/\"}" +
           (extra.empty() ? std::string() : "," + extra) + "}";
}

/* The nrParameters of the description that the Distribution Session @p session_json is announced with, as "band/arfcn" for each set separated by a space, or "(none)" when the
 * description has no nrParameters, or "(no availabilityInfos)" when it has no AvailabilityInformation at all. */
static std::string announced_parameters(const std::string &session_json, bool broadcast)
{
    CJson json(CJson::parse(session_json));
    MBSF_NAMESPACE::DistributionSessionInfo info(json, true);
    const auto description = info.populateDistributionSessionDesc("ing-1", "K1", broadcast);
    if (!description) return "(no description)";
    const CJson described(description->json(false));
    const CJson infos(member(described, "availabilityInfos"));
    if (!infos.isArray() || infos.arraySize() == 0) return "(no availabilityInfos)";
    const CJson parameters(member(infos.index(0), "nrParameters"));
    if (!parameters.isArray() || parameters.arraySize() == 0) return "(none)";
    std::string text;
    for (std::size_t i = 0; i < parameters.arraySize(); i++) {
        if (!text.empty()) text += " ";
        text += std::to_string(static_cast<int>(member(parameters.index(i), "freqBandIndicator"))) + "/" + std::to_string(static_cast<int>(member(parameters.index(i), "aRFCNValue")));
    }
    return text;
}

/* The invalidParams that the provisioning rule gives for a Broadcast (or other) body of one Distribution Session with @p extra, the configured frequencies being those of @p context. */
static std::map<std::string, std::string> refusals(const std::string &extra, const std::string &serv_type, const ingbody::NrFrequencyLookup &lookup)
{
    const std::string json = "{\"mbsUserServId\":\"a18a6754-d767-41f0-a469-530b922d3bd5\",\"mbsDisSessInfos\":{\"A\":" + object_session(extra) + "}}";
    CJson parsed(CJson::parse(json));
    MBSUserDataIngSession ing_session(parsed, true);
    return ingbody::invalidParams(ing_session, serv_type, lookup);
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char *const *)argv);
    ogs_app_parse_local_conf("mbsf");
    ogs_sbi_context_init(OpenAPI_nf_type_MBSF);

    const std::shared_ptr<Context> context = MBSF_NAMESPACE::App::self().context();

    /* A session with nothing but a default frequency configured: no target service area, no MBS FSA identifier, no target UE classes. */
    ContextTestAccess::addNrFrequency(*context, std::nullopt, 78, 633334);
    CHECK(announced_parameters(object_session(), true) == "78/633334",
          "7bfb92f39cec a Broadcast session that gives no target service area and no FSA identifier is announced with nrParameters of the default frequency");
    CHECK(announced_parameters(object_session(), false) == "(no availabilityInfos)",
          "7bfb92f39cec a session that is not Broadcast has no nrParameters, the property is for a Broadcast session only");

    /* The frequencies of an FSA identifier are announced with it, and those only. */
    ContextTestAccess::addNrFrequency(*context, std::optional<std::string>("00B001"), 28, 156810);
    ContextTestAccess::addNrFrequency(*context, std::optional<std::string>("00B001"), 79, 700000);
    CHECK(announced_parameters(object_session("\"mbsFSAId\":\"00B001\""), true) == "28/156810 79/700000",
          "7bfb92f39cec a Broadcast session is announced with the frequencies of its FSA identifier, every one of them");
    CHECK(announced_parameters(object_session("\"mbsFSAId\":\"00B002\""), true) == "78/633334",
          "7bfb92f39cec an FSA identifier that is not listed is announced with the default frequency");

    /* The provisioning of a Broadcast session that the MBSF has no frequency for. */
    ContextTestAccess::clearNrFrequencies(*context);
    ContextTestAccess::addNrFrequency(*context, std::optional<std::string>("00B001"), 28, 156810);
    const ingbody::NrFrequencyLookup configured = [&context](const std::optional<std::string> &fsa_id) { return !context->nrFrequenciesFor(fsa_id).empty(); };
    {
        const auto none = refusals(std::string(), "BROADCAST", configured);
        CHECK(none.size() == 1 && none.count("mbsDisSessInfos.A.mbsFSAId") == 1 && none.begin()->second.find("nrParameters") != std::string::npos,
              "7bfb92f39cec a Broadcast session that names no FSA identifier, with no default frequency, is refused naming mbsFSAId and nrParameters");
        const auto unlisted = refusals("\"mbsFSAId\":\"00B002\"", "BROADCAST", configured);
        CHECK(unlisted.size() == 1 && unlisted.count("mbsDisSessInfos.A.mbsFSAId") == 1,
              "7bfb92f39cec a Broadcast session whose FSA identifier has no frequency is refused naming mbsFSAId");
        const auto listed = refusals("\"mbsFSAId\":\"00B001\"", "BROADCAST", configured);
        CHECK(listed.empty(), "7bfb92f39cec a Broadcast session whose FSA identifier has a frequency is accepted");
        const auto multicast = refusals(std::string(), "MULTICAST", configured);
        CHECK(multicast.empty(), "7bfb92f39cec a Multicast session needs no radio frequency, the property is for a Broadcast session only");
        const auto unchecked = refusals(std::string(), "BROADCAST", nullptr);
        CHECK(unchecked.empty(), "7bfb92f39cec without the lookup of the configured frequencies the body is judged as before");
    }
    ContextTestAccess::addNrFrequency(*context, std::nullopt, 78, 633334);
    CHECK(refusals(std::string(), "BROADCAST", configured).empty(),
          "7bfb92f39cec a default frequency makes a Broadcast session that names no FSA identifier acceptable");
    ContextTestAccess::clearNrFrequencies(*context);

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
