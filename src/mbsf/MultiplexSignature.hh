#ifndef _MBSF_MULTIPLEX_SIGNATURE_HH_
#define _MBSF_MULTIPLEX_SIGNATURE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: what the members of a multiplex have to share
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ServiceInfoCombination.hh"
#include "openapi/model/MBSDistributionSessionInfo.h"

/* Whether the Distribution Session is flagged as part of a multiplex. */
inline bool multiplexed(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info)
{
    const auto &flag = info->getMultiplexedServFlag();
    return flag.has_value() && flag.value();
}

/* What makes Distribution Sessions one multiplex, as the text the members are compared on: the target service areas that they have to have in common, and whether they are
 * location-dependent, as the multiplexes of location-dependent Distribution Sessions are MBS Sessions of their own. The MBS Service Information is combined
 * (ServiceInfoCombination.hh), except where mbsf.multiplexedServiceInfo says identical. The MBS Frequency Selection Area identifier, the restricted membership flag
 * and the application identifier are not compared: the sentences name the target service areas only, so a member that gives another one still shares the MBS Session,
 * which takes them as multiplex_shared_fsa_id() and multiplex_shared_restricted_flag() say. The location dependence is the one of clause 4.5.2 of the same specification.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
inline std::string multiplex_signature(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info)
{
    const bool combined = com::fiveg_mag::ref_tools::mbsf::serviceinfocombination::mode() ==
                          com::fiveg_mag::ref_tools::mbsf::serviceinfocombination::Mode::COMBINE;
    std::string signature;
    const auto &tgt = info->getTgtServAreas();
    if (tgt.has_value() && tgt.value()) signature += tgt.value()->toJSON(true).serialise();
    signature += '|';
    const auto &ext = info->getExtTgtServAreas();
    if (ext.has_value() && ext.value()) signature += ext.value()->toJSON(true).serialise();
    signature += '|';
    const auto &service_info = info->getMbsServInfo();
    if (!combined && service_info.has_value() && service_info.value()) signature += service_info.value()->toJSON(true).serialise();
    signature += '|';
    const auto &location_dependent = info->getLocationDependent();
    signature += (location_dependent.has_value() && location_dependent.value()) ? "1" : "0";
    return signature;
}

/* What the members of a multiplex that name the MBS Session Identifier of another have to share, for the answer that refuses one that does not. */
inline const char *multiplex_must_share()
{
    return com::fiveg_mag::ref_tools::mbsf::serviceinfocombination::mode() == com::fiveg_mag::ref_tools::mbsf::serviceinfocombination::Mode::COMBINE
               ? "the same target service areas and locationDependent"
               : "the same target service areas, mbsServInfo and locationDependent";
}

/* The MBS Frequency Selection Area identifier of the MBS Session of a multiplex, which has one: the first that a member gives, in the order of the members (the one that
 * makes the MBS Session first). Nothing when no member gives one.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
inline std::optional<std::string> multiplex_shared_fsa_id(const std::vector<std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo>> &members)
{
    for (const auto &member : members) {
        if (member && member->getMbsFSAId().has_value()) return member->getMbsFSAId();
    }
    return std::nullopt;
}

/* The restricted membership flag of the MBS Session of a multiplex, which has one: set if any member sets it, so that no member that asked for a restricted set of UEs is
 * open to any UE; false when members give it and none sets it, and nothing when no member gives it.
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
inline std::optional<bool> multiplex_shared_restricted_flag(const std::vector<std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo>> &members)
{
    std::optional<bool> shared;
    for (const auto &member : members) {
        if (!member || !member->getRestrictedFlag().has_value()) continue;
        shared = shared.value_or(false) || member->getRestrictedFlag().value();
    }
    return shared;
}

#endif /* _MBSF_MULTIPLEX_SIGNATURE_HH_ */
