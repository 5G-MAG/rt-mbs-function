#ifndef _MBS_F_INGEST_ADDR_UPDATE_RULES_HH_
#define _MBS_F_INGEST_ADDR_UPDATE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the ingest addresses of a Distribution Session in an update of its Ingest Session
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

#include <memory>

#include "common.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/MbStfIngestAddr.h"

MBSF_NAMESPACE_START

namespace ingestaddr {

/** The members of ingEndpointAddrs that the Application Provider gave, put back into the stored representation of an Ingest Session that a PATCH is merged into.
 *
 * The representation the MBSF holds answers a request with the MBSTF's addresses (mbStfIngressTunAddr, mbStfListenAddr) and leaves out the ones that only a
 * request carries (afEgressTunAddr, afSsm), so merging a patch into it and reading the result as a request made an Ingest Session whose ingEndpointAddrs the
 * patch never named look as if the patch took them away.
 *
 * \param session_json  the representation the patch is merged into, as the stored session gives it in a response; changed.
 * \param stored        the stored session.
 */
inline void restoreRequestMembers(fiveg_mag_reftools::CJson &session_json, const reftools::mbsf::MBSUserDataIngSession &stored)
{
    /* Not read from the PATCH body but kept from the request that gave them: a patch that names none of them leaves them as they were.
       Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.4.2. */
    fiveg_mag_reftools::CJson infos(session_json.getObjectItemCaseSensitive("mbsDisSessInfos"));
    if (!infos.isObject()) return;
    for (const auto &[key, entry] : stored.getMbsDisSessInfos()) {
        if (!entry.has_value() || !entry.value()) continue;
        const auto &pck_distr_info = entry.value()->getPckDistrInfo();
        if (!pck_distr_info.has_value() || !pck_distr_info.value() || !pck_distr_info.value()->getIngEndpointAddrs()) continue;
        fiveg_mag_reftools::CJson addrs(infos.getObjectItemCaseSensitive(key).getObjectItemCaseSensitive("pckDistrInfo")
                                             .getObjectItemCaseSensitive("ingEndpointAddrs"));
        if (!addrs.isObject()) continue;
        fiveg_mag_reftools::CJson given(pck_distr_info.value()->getIngEndpointAddrs()->toJSON(true));
        for (const char *name : {"afEgressTunAddr", "afSsm"}) {
            fiveg_mag_reftools::CJson member(given.getObjectItemCaseSensitive(name));
            if (member.isNull() || !addrs.getObjectItemCaseSensitive(name).isNull()) continue;
            addrs.set(name, member);
        }
    }
}

/** The MBSTF's addresses of the stored Distribution Session, given to the same Distribution Session as an update reads it from a request.
 *
 * mbStfIngressTunAddr and mbStfListenAddr are what the MBSTF answers with and no request carries them, so an update read from a request never has them, and is
 * taken to change the stored session by that alone.
 *
 * \param update  the Distribution Session read from the request; changed.
 * \param stored  the stored Distribution Session.
 */
inline void keepMbStfAddresses(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &update,
                               const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &stored)
{
    /* The MBSTF's addresses are not the Application Provider's to give, so an update of the Distribution Session does not change them.
       Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.4.2. */
    if (!update || !stored) return;
    const auto &update_pck = update->getPckDistrInfo();
    const auto &stored_pck = stored->getPckDistrInfo();
    if (!update_pck.has_value() || !update_pck.value() || !update_pck.value()->getIngEndpointAddrs() ||
        !stored_pck.has_value() || !stored_pck.value() || !stored_pck.value()->getIngEndpointAddrs()) {
        return;
    }
    update_pck.value()->getIngEndpointAddrs()->setMbStfIngressTunAddr(stored_pck.value()->getIngEndpointAddrs()->getMbStfIngressTunAddr());
    update_pck.value()->getIngEndpointAddrs()->setMbStfListenAddr(stored_pck.value()->getIngEndpointAddrs()->getMbStfListenAddr());
}

} /* namespace ingestaddr */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_INGEST_ADDR_UPDATE_RULES_HH_ */
