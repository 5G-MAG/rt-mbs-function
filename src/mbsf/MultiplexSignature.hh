#ifndef _MBSF_MULTIPLEX_SIGNATURE_HH_
#define _MBSF_MULTIPLEX_SIGNATURE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: what the members of a multiplex have to share
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/
#include <memory>
#include <string>

#include "ServiceInfoCombination.hh"
#include "openapi/model/MBSDistributionSessionInfo.h"

/* Whether the Distribution Session is flagged as part of a multiplex. */
inline bool multiplexed(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info)
{
    const auto &flag = info->getMultiplexedServFlag();
    return flag.has_value() && flag.value();
}

/* What the MB-SMF is told about an MBS Session, as the text the members of a multiplex are compared on: the members share what cannot be combined, and a member that says
 * something else keeps an MBS Session of its own. The MBS Service Information is combined (ServiceInfoCombination.hh), except where mbsf.multiplexedServiceInfo says identical.
 * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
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
    if (combined) {
        if (service_info.has_value() && service_info.value() && service_info.value()->getAfAppId().has_value()) signature += service_info.value()->getAfAppId().value();
    } else {
        if (service_info.has_value() && service_info.value()) signature += service_info.value()->toJSON(true).serialise();
    }
    signature += '|';
    const auto &fsa_id = info->getMbsFSAId();
    if (fsa_id.has_value()) signature += fsa_id.value();
    signature += '|';
    const auto &location_dependent = info->getLocationDependent();
    signature += (location_dependent.has_value() && location_dependent.value()) ? "1" : "0";
    signature += '|';
    const auto &restricted = info->getRestrictedFlag();
    signature += (restricted.has_value() && restricted.value()) ? "1" : "0";
    return signature;
}

/* What the members of a multiplex that name the MBS Session Identifier of another have to share, for the answer that refuses one that does not. */
inline const char *multiplex_must_share()
{
    return com::fiveg_mag::ref_tools::mbsf::serviceinfocombination::mode() == com::fiveg_mag::ref_tools::mbsf::serviceinfocombination::Mode::COMBINE
               ? "the same target service areas, afAppId of mbsServInfo, mbsFSAId, locationDependent and restrictedFlag"
               : "the same target service areas, mbsServInfo, mbsFSAId, locationDependent and restrictedFlag";
}

#endif /* _MBSF_MULTIPLEX_SIGNATURE_HH_ */
