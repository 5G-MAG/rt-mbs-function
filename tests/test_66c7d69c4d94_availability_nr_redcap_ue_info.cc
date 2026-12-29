/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Target UE classes of an announced Distribution Session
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

/* Case 66c7d69c4d94, the Target UE classes of a broadcast MBS Distribution Session in its announcement. What the Application Provider gave as nrRedCapUeInfo
 * is what the announcement says about the classes of UE the session is suitable for; omitted, a UE takes the session to be for UEs that are not RedCap:
 *
 * TS 26.502 V19.6.0 clause 4.5.8: “Target UE classes | 0..* | MBS Application Provider | (Broadcast MBS Session only.) Indicates whether the MBS Distribution Session described by this announcement is suitable for consumption by NR RedCap UEs and/or non-NR RedCap UEs as defined in clause 6.19 of TS 23.247 [5].”
 * TS 26.517 V19.3.0 clause 5.2.9: “The nrRedCapUEInfo property indicates which classes of UE the MBS Distribution Session is suitable for consumption by.”
 * TS 26.517 V19.3.0 clause 5.2.9: “If omitted, no information is known and the value NON_REDCAP_UE_ONLY may be assumed.”
 *
 * This is AvailabilityInfo::setNrRedCapUeInfo(), which DistributionSessionInfo::populateAvailabilityInfo() calls for a broadcast service. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>

#include "AvailabilityInfo.hh"
#include "ServiceArea.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/NrRedCapUeInfo.h"

using fiveg_mag_reftools::CJson;
using reftools::mbsf::NrRedCapUeInfo;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

/** The value of the property @p name of @p json, or "" when @p json has none. */
static std::string value_of(const CJson &json, const char *name)
{
    for (std::size_t i = 0; i < json.arraySize(); i++) {
        const char *key = json.index(i).key();
        if (key && std::string(key) == name) { const char *value = json.index(i).stringValue(); return value ? value : std::string(); }
    }
    return std::string();
}

static bool has_key(const CJson &json, const char *name)
{
    for (std::size_t i = 0; i < json.arraySize(); i++) {
        const char *key = json.index(i).key();
        if (key && std::string(key) == name) return true;
    }
    return false;
}

static std::optional<std::shared_ptr<NrRedCapUeInfo> > info_of(NrRedCapUeInfo::Enum value)
{
    auto info = std::make_shared<NrRedCapUeInfo>();
    *info = value;
    return info;
}

int main()
{
    CJson area_json(CJson::parse(R"({"taiList":[{"plmnId":{"mcc":"262","mnc":"01"},"tac":"000005"}]})"));
    std::shared_ptr<MBSF_NAMESPACE::ServiceArea> area(new MBSF_NAMESPACE::ServiceArea(area_json, false));
    MBSF_NAMESPACE::AvailabilityInfo info(area);

    CHECK(!has_key(info.json(false), "nrRedCapUEInfo"), "7609da656f8b precondition: an announcement made without the information says nothing about it");

    info.setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_NR_REDCAP_UE_ONLY));
    CHECK(value_of(info.json(false), "nrRedCapUEInfo") == "NR_REDCAP_UE_ONLY", "7609da656f8b 52c200f70a63 NR_REDCAP_UE_ONLY is announced as nrRedCapUEInfo");

    info.setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE));
    CHECK(value_of(info.json(false), "nrRedCapUEInfo") == "BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE", "7609da656f8b BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE is announced");

    info.setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_NON_REDCAP_UE_ONLY));
    CHECK(value_of(info.json(false), "nrRedCapUEInfo") == "NON_REDCAP_UE_ONLY", "7609da656f8b NON_REDCAP_UE_ONLY is announced");

    info.setNrRedCapUeInfo(std::nullopt);
    CHECK(!has_key(info.json(false), "nrRedCapUEInfo"), "the information taken away is no longer announced, and is not announced as a value of its own");

    info.setNrRedCapUeInfo(info_of(NrRedCapUeInfo::VAL_NR_REDCAP_UE_ONLY));
    info.setNrRedCapUeInfo(std::optional<std::shared_ptr<NrRedCapUeInfo> >(std::shared_ptr<NrRedCapUeInfo>()));
    CHECK(!has_key(info.json(false), "nrRedCapUEInfo"), "a null value is not announced");

    /* The announcement owns its value: a later change of the Distribution Session is not a change of an announcement already made. */
    auto given = info_of(NrRedCapUeInfo::VAL_NR_REDCAP_UE_ONLY);
    info.setNrRedCapUeInfo(given);
    *given.value() = NrRedCapUeInfo::VAL_NON_REDCAP_UE_ONLY;
    CHECK(value_of(info.json(false), "nrRedCapUEInfo") == "NR_REDCAP_UE_ONLY", "the announcement keeps its own copy of the value");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
