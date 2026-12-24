/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: members of a multiplex that differ in what the sentences do not name
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Case a67404ff1a6f, MBS Distribution Sessions that are flagged as part of a multiplex and have identical target service areas are all multiplexed onto the same MBS
 * Session, whatever else they give.
 *
 * TS 26.502 V19.6.0 clause 4.5.6: “If set, all MBS Distribution Sessions in the scope of the same parent MBS User Data Ingest Session with identical or empty sets of Target service areas shall be multiplexed onto the same MBS Session.”
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: “Represents an indication that this MBS Distribution Session belongs to a multiplex, i.e. forms part of a set of MBS Distribution Sessions under the same parent MBS User Data Ingest Session with identical or empty set(s) of target service areas and multiplexed onto the same MBS Session.”
 *
 * The sentences name the target service areas as what the members have in common and no more, so a member that gives another MBS Frequency Selection Area identifier,
 * another restricted membership flag or another application identifier is not left out of the multiplex: it shares the MBS Session, which has one of each. What the MBS
 * Session takes is not said, so it takes the first MBS Frequency Selection Area identifier that a member gives and the restricted membership flag of any member that sets it
 * (Assumption). The Location-dependent service flag is compared, as it makes a multiplex a multiplex of its own:
 *
 * TS 26.502 V19.6.0 clause 4.5.2: “This feature may be combined with the Location-dependent service flag, in which case each location-dependent multiplex of MBS Distribution Sessions is mapped into a separate MBS Session.”
 */

#include "MultiplexSignature.hh"

#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/MbsServiceInfo.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

using namespace fiveg_mag_reftools;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::MbsServiceInfo;

namespace sic = com::fiveg_mag::ref_tools::mbsf::serviceinfocombination;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) { g_pass++; } else { g_fail++; std::printf("FAIL: %s\n", what); }
}

static std::shared_ptr<MbsServiceArea> area(const char *tac)
{
    CJson json = CJson::parse(std::string("{\"taiList\":[{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"") + tac + "\"}]}");
    return std::make_shared<MbsServiceArea>(json, true);
}

static std::shared_ptr<MbsServiceInfo> service_info(const char *app_id)
{
    auto info = std::make_shared<MbsServiceInfo>();
    info->setMbsSessionAmbr(std::string("10 Mbps"));
    info->setAfAppId(std::string(app_id));
    return info;
}

static std::shared_ptr<MBSDistributionSessionInfo> member()
{
    auto m = std::make_shared<MBSDistributionSessionInfo>();
    m->setMultiplexedServFlag(true);
    m->setTgtServAreas(area("000001"));
    m->setMbsServInfo(service_info("app-1"));
    m->setMbsFSAId(std::string("00B001"));
    m->setRestrictedFlag(false);
    return m;
}

int main()
{
    sic::mode() = sic::Mode::COMBINE;
    const auto base = member();

    {   /* what the sentences do not name does not take a member out of the multiplex */
        auto other_fsa = member(); other_fsa->setMbsFSAId(std::string("00B002"));
        check(multiplex_signature(base) == multiplex_signature(other_fsa), "another FSA identifier: the same multiplex");
        auto no_fsa = member(); no_fsa->setMbsFSAId(std::nullopt);
        check(multiplex_signature(base) == multiplex_signature(no_fsa), "no FSA identifier: the same multiplex");
        auto restricted = member(); restricted->setRestrictedFlag(true);
        check(multiplex_signature(base) == multiplex_signature(restricted), "another restricted membership flag: the same multiplex");
        auto other_app = member(); other_app->setMbsServInfo(service_info("app-2"));
        check(multiplex_signature(base) == multiplex_signature(other_app), "another application identifier: the same multiplex");
    }
    {   /* what they name does */
        auto other_area = member(); other_area->setTgtServAreas(area("000002"));
        check(multiplex_signature(base) != multiplex_signature(other_area), "other target service areas: another multiplex");
        auto no_area = member(); no_area->setTgtServAreas(std::nullopt);
        check(multiplex_signature(base) != multiplex_signature(no_area), "no target service areas (empty set) is not the set of the other");
        auto location = member(); location->setLocationDependent(true);
        check(multiplex_signature(base) != multiplex_signature(location), "location-dependent: a multiplex of its own");
        auto not_location = member(); not_location->setLocationDependent(false);
        check(multiplex_signature(base) == multiplex_signature(not_location), "location-dependent false is the same as absent");
    }
    {   /* the other mode of the service information still compares all of it, and still leaves the FSA identifier and the flag alone */
        sic::mode() = sic::Mode::IDENTICAL;
        auto other_app = member(); other_app->setMbsServInfo(service_info("app-2"));
        check(multiplex_signature(base) != multiplex_signature(other_app), "identical mode: another service information is another multiplex");
        auto other_fsa = member(); other_fsa->setMbsFSAId(std::string("00B002"));
        auto restricted = member(); restricted->setRestrictedFlag(true);
        check(multiplex_signature(base) == multiplex_signature(other_fsa), "identical mode: another FSA identifier is the same multiplex");
        check(multiplex_signature(base) == multiplex_signature(restricted), "identical mode: another restricted membership flag is the same multiplex");
        check(std::string(multiplex_must_share()).find("mbsServInfo") != std::string::npos, "identical mode: the refusal names the service information");
        sic::mode() = sic::Mode::COMBINE;
    }
    {   /* what the refusal names is what is compared */
        const std::string text(multiplex_must_share());
        check(text.find("target service areas") != std::string::npos && text.find("locationDependent") != std::string::npos, "the refusal names the areas and the location dependence");
        check(text.find("mbsFSAId") == std::string::npos && text.find("restrictedFlag") == std::string::npos && text.find("afAppId") == std::string::npos,
              "and not what is no longer compared");
    }
    {   /* the FSA identifier of the MBS Session */
        auto first = member(); first->setMbsFSAId(std::string("00B001"));
        auto second = member(); second->setMbsFSAId(std::string("00B002"));
        auto none = member(); none->setMbsFSAId(std::nullopt);
        check(multiplex_shared_fsa_id({first, second}) == std::optional<std::string>("00B001"), "the first FSA identifier that is given");
        check(multiplex_shared_fsa_id({none, second}) == std::optional<std::string>("00B002"), "a member that gives none leaves it to the next one");
        check(!multiplex_shared_fsa_id({none, none}).has_value(), "none given: none");
        check(!multiplex_shared_fsa_id({}).has_value(), "no members: none");
    }
    {   /* the restricted membership flag of the MBS Session */
        auto open = member(); open->setRestrictedFlag(false);
        auto restricted = member(); restricted->setRestrictedFlag(true);
        auto none = member(); none->setRestrictedFlag(std::nullopt);
        check(multiplex_shared_restricted_flag({open, restricted}) == std::optional<bool>(true), "restricted when any member says so");
        check(multiplex_shared_restricted_flag({restricted, open}) == std::optional<bool>(true), "whatever the order of the members");
        check(multiplex_shared_restricted_flag({open, none}) == std::optional<bool>(false), "open when members that give it say so");
        check(!multiplex_shared_restricted_flag({none, none}).has_value(), "none given: none");
        check(multiplex_shared_restricted_flag({none, restricted}) == std::optional<bool>(true), "a member that gives none does not hide the one that restricts");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
