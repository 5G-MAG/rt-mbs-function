/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS FSA identifier and the NR parameters in the AvailabilityInformation of an announcement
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
 * Case 61f321876198:
 * TS 38.300 V19.5.0 clause 16.10.6.5.1: "Mobility procedures for MBS reception allow the UE to start or continue receiving MBS service(s) when changing cells. The gNB may indicate in the MCCH the list of neighbour cells providing the same MBS broadcast service(s) as provided in the serving cell. This allows the UE, e.g., to request unicast reception of the service before moving to a cell not providing the MBS broadcast service(s) using PTM transmission. To avoid the need to read MBS broadcast related system information and potentially MCCH on neighbour frequencies, the UE is made aware of which frequency is providing which MBS broadcast services via PTM, through User Service Description, as defined in TS 26.517 [46], or the combination of the following:"
 */

/* Case 25c2e45baab0 (the MBS FSA identifier of a Broadcast MBS Distribution Session), e435311b8034 (the radio parameters of it), 475cf3debd5e (aRFCNValue) and
 * 65ee1b88c9a6 (freqBandIndicator). The AvailabilityInformation of the announcement carries the mbsFSAId property that the Application Provider gave, and the
 * nrParameters property, an NrParameterSet for each radio frequency that the operator configured for it, which has both of its properties.
 *
 * TS 26.502 V19.6.0 Table 4.5.8-1: "MBS Frequency Selection Area (FSA) Identifier | 0..1 | MBS Application Provider or MB-SMF | (Broadcast MBS Session only.) Identifies a preconfigured area within which, and in proximity to, the cell(s) are announcing the MBS FSA ID and the associated frequency corresponding to the advertised MBS Distribution Session (see NOTE)."
 * TS 26.502 V19.6.0 Table 4.5.8-1: "Radio parameters | 0..* | MBSF | (Broadcast MBS Session only.) Radio transmission parameters of the advertised MBS Distribution Session in its target service areas. The values are obtained by the MBSF from the OAM using the MBS Frequency Selection Area (FSA) Identifier (see above) as the lookup key."
 * TS 26.517 V19.3.0 Table 5.2.9-1: "mbsFSAId | MbsFsaId | C | 0..1 | (Broadcast MBS Distribution Session only.) The MBS Frequency Selection Area (FSA) Identifier of the (broadcast) MBS Distribution Session in the parent service area, as defined in table 4.5.8-1 of TS 26.502 [6]."
 * TS 26.517 V19.3.0 Table 5.2.9-1: "nrParameters | array(NrParameterSet) | M | 1..N | (Broadcast MBS Distribution Session only.) The New Radio transmission parameters in the parent service areas, expressed using the data type specified in table 5.2.9-2."
 * TS 26.517 V19.3.0 Table 5.2.9-2: "freqBandIndicator | Uinteger | M | 1 | NR frequency band number, corresponding to the FreqBandIndicatorNR parameter in clause 6.3.2 of TS 38.331 [42]."
 * TS 26.517 V19.3.0 Table 5.2.9-2: "aRFCNValue | Uinteger | M | 1 | ARFCN applicable to a downlink NR global frequency raster, corresponding to the ARFCN-ValueNR parameter specified in clause 6.3.2 of TS 38.331 [42]."
 *
 * Cases 60db04733902 (the Service Announcement of a broadcast MBS Session may include the MBS FSA ID and the frequency information) and c245ddaa4a7a (different service
 * providers of localized services, each with its own target service area and FSA identifier):
 * TS 23.247 V19.3.0 clause 6.11: "If the MBS Session is for broadcast, the Service Announcement may include the MBS FSA ID(s) and optional frequency information associated with the broadcast MBS session and may also include an indication that the MBS Session is intended for NR (e)RedCap UEs, UEs that are neither NR RedCap UEs nor NR eRedCap UEs, any kind of UEs as defined in TS 26.502 [18]."
 * TS 22.261 V19.15.0 clause 6.41.2.10: "The operator of a hosting network shall support a mechanism allowing different service providers of localized services to disseminate their services and content over broadcast/multicast transport. This mechanism should also provide means to include diverse content in the same transmission, e.g., to include advertisements with other content, or to include multiple content in the same media delivered to the user."
 *
 * The OpenAPI of TS 26.517 (NrParameterSet) lists both properties as required, so every set that is announced has both.  */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "AvailabilityInfo.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/MbsServiceArea.h"

using fiveg_mag_reftools::CJson;
using reftools::mbsf::MbsServiceArea;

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

static bool has_key(const CJson &object, const char *name)
{
    for (std::size_t i = 0; i < object.arraySize(); i++) {
        const char *key = object.index(i).key();
        if (key && std::string(key) == name) return true;
    }
    return false;
}

int main()
{
    const std::optional<std::shared_ptr<MbsServiceArea> > no_area = std::nullopt;

    /* The identifier that the Application Provider gave is the one that is announced. */
    {
        MBSF_NAMESPACE::AvailabilityInfo info(no_area, std::optional<std::string>("00B001"));
        const CJson json(info.json(false));
        const CJson fsa(member(json, "mbsFSAId"));
        CHECK(fsa.isString() && std::string(fsa.stringValue()) == "00B001", "25c2e45baab0 the MBS FSA identifier that was given is announced as mbsFSAId");
        CHECK(!has_key(json, "nrParameters"), "e435311b8034 with no radio parameters configured no nrParameters property is announced");
    }

    /* Without an identifier the property is left out, it has the cardinality 0..1. */
    {
        MBSF_NAMESPACE::AvailabilityInfo info(no_area, std::nullopt);
        const CJson json(info.json(false));
        CHECK(!has_key(json, "mbsFSAId"), "25c2e45baab0 with no MBS FSA identifier none is announced");
    }

    /* One NrParameterSet for each radio frequency, each with its two properties. */
    {
        MBSF_NAMESPACE::AvailabilityInfo info(no_area, std::optional<std::string>("00B001"));
        info.addNrParameters(78, 633334);
        info.addNrParameters(28, 156810);
        const CJson json(info.json(false));
        const CJson parameters(member(json, "nrParameters"));
        CHECK(parameters.isArray() && parameters.arraySize() == 2, "61f321876198 e435311b8034 60db04733902 one set of radio parameters for each frequency that is configured");
        if (parameters.isArray() && parameters.arraySize() == 2) {
            for (std::size_t i = 0; i < 2; i++) {
                const CJson set(parameters.index(i));
                CHECK(set.isObject() && has_key(set, "freqBandIndicator") && has_key(set, "aRFCNValue") && set.arraySize() == 2,
                      "475cf3debd5e 65ee1b88c9a6 every set of radio parameters has its freqBandIndicator and its aRFCNValue, as the OpenAPI requires, and nothing else");
            }
            const CJson first(parameters.index(0)), second(parameters.index(1));
            CHECK(member(first, "freqBandIndicator").isNumber() && static_cast<int>(member(first, "freqBandIndicator")) == 78, "65ee1b88c9a6 the frequency band number is the one that was configured");
            CHECK(member(first, "aRFCNValue").isNumber() && static_cast<int>(member(first, "aRFCNValue")) == 633334, "475cf3debd5e the ARFCN is the one that was configured, for the same frequency");
            CHECK(static_cast<int>(member(second, "freqBandIndicator")) == 28 && static_cast<int>(member(second, "aRFCNValue")) == 156810,
                  "475cf3debd5e 65ee1b88c9a6 the second frequency has its own band number and ARFCN");
        }
        const CJson fsa(member(json, "mbsFSAId"));
        CHECK(fsa.isString() && std::string(fsa.stringValue()) == "00B001", "25c2e45baab0 60db04733902 the identifier is announced with the radio parameters that it is the lookup key of");
    }

    /* Two providers of localized services: each Distribution Session is announced with the identifier of its own area, apart from the other. */
    {
        MBSF_NAMESPACE::AvailabilityInfo first(no_area, std::optional<std::string>("00B001"));
        MBSF_NAMESPACE::AvailabilityInfo second(no_area, std::optional<std::string>("00B002"));
        const CJson one(first.json(false)), two(second.json(false));
        CHECK(std::string(member(one, "mbsFSAId").stringValue()) == "00B001" && std::string(member(two, "mbsFSAId").stringValue()) == "00B002",
              "c245ddaa4a7a the announcements of two providers of localized services have each the FSA identifier of its own area");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
