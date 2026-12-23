#ifndef _MBS_F_TMGI_RELEASE_HH_
#define _MBS_F_TMGI_RELEASE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the TMGI of an MBS Session that the MBSF has deleted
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

#include "common.hh"

MBSF_NAMESPACE_START

namespace tmgirelease {

/** Whether the MBSF has the MB-SMF de-allocate the TMGI of an MBS Session once the MB-SMF has released the session.
 *
 * @param mbsf_requested_tmgi The TMGI was allocated by the MB-SMF at the request of the MBSF, with the creation of the MBS Session. A TMGI that the MBS
 *                            Application Provider supplied is its own, and it de-allocates it.
 * @param location_dependent  The MBS Session is one of the parts of a location dependent service, whose other parts use the same TMGI.
 * @param session_is_over     The MBSF will not create the MBS Session again: the Distribution Session or its Ingest Session is deleted. The release of
 *                            step 4d of the life-cycle is not that, the Distribution Session is created again at the next active period under the TMGI.
 *
 * The de-allocation after a deletion is optional for the AF, and the AF does not keep a TMGI it has no use for.
 * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.4; 3GPP TS 23.247 V19.3.0, clause 7.3.2.
 */
inline bool deallocateAtDeletion(bool mbsf_requested_tmgi, bool location_dependent, bool session_is_over)
{
    return mbsf_requested_tmgi && !location_dependent && session_is_over;
}

} // namespace tmgirelease

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

#endif /* _MBS_F_TMGI_RELEASE_HH_ */
