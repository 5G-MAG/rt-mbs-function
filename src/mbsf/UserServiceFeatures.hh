#ifndef _MBS_F_USER_SERVICE_FEATURES_HH_
#define _MBS_F_USER_SERVICE_FEATURES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: feature negotiation of the Nmbsf_MBSUserService API
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <optional>
#include <string>

#include "common.hh"
#include "openapi/model/MBSUserService.h"

MBSF_NAMESPACE_START

namespace userservicefeat {

/** The suppFeat that the response to a create or a replace of an MBS User Service carries, from the one that the consumer offered.
 *
 * The Nmbsf_MBSUserService API defines no optional feature (its table of supported features has no row), so none of what is offered is supported and the
 * features supported by both are none: the response says 0 where the offer was something. No offer is no negotiation, and nothing is answered. The value
 * is the one digit that the Nmbsf_MBSUserDataIngestSession API answers when none of the offered features is supported.
 */
inline std::optional<std::string> negotiate(const std::optional<std::string> &offered)
{
    /* The supported features are those that both the consumer and the MBSF support, and the API has none.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.1.8. */
    if (!offered.has_value()) return std::nullopt;
    return std::string("0");
}

/** Replaces the suppFeat of @p service, as the consumer offered it, by the one negotiated. */
inline void negotiate(reftools::mbsf::MBSUserService &service)
{
    service.setSuppFeat(negotiate(service.getSuppFeat()));
}

} /* namespace userservicefeat */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_USER_SERVICE_FEATURES_HH_ */
