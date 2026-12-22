#ifndef _MBS_F_MBSTF_INGEST_ADDR_RULES_HH_
#define _MBS_F_MBSTF_INGEST_ADDR_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the ingest addresses of a Distribution Session sent to the MBSTF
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
#include "openapi/model/MbStfIngestAddr.h"

MBSF_NAMESPACE_START

namespace ingestaddr {

/** The MbStfIngestAddr of a Distribution Session as it goes to the MBSTF in a request, from the one the MBSF holds for the session.
 *
 * afSsm is given to the MBSTF when the Distribution Session is created and not again: a whole-document update (the PATCH that replaces the representation) leaves it out.
 * The one the MBSF holds is shared with the stored Ingest Session, which keeps it, so what is left out is taken off a copy.
 *
 * \param stored          what the MBSF holds, which is not changed.
 * \param create_request  true for the Create request (POST), false for an update.
 */
inline std::shared_ptr<reftools::mbsf::MbStfIngestAddr> forRequest(const std::shared_ptr<reftools::mbsf::MbStfIngestAddr> &stored, bool create_request)
{
    /* afSsm is write-only and is for the Create request, so an update does not repeat it.
       Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.14. */
    if (create_request || !stored || !stored->getAfSsm().has_value()) return stored;
    std::shared_ptr<reftools::mbsf::MbStfIngestAddr> copy(new reftools::mbsf::MbStfIngestAddr(*stored));
    copy->setAfSsm(reftools::mbsf::MbStfIngestAddr::AfSsmType());
    return copy;
}

} /* namespace ingestaddr */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBSTF_INGEST_ADDR_RULES_HH_ */
