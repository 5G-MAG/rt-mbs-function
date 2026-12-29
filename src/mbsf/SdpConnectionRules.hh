#ifndef _MBS_F_SDP_CONNECTION_RULES_HH_
#define _MBS_F_SDP_CONNECTION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: where the destination address goes in a Session Description of a Distribution Session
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
#include <string>

#include <rtsdp/ConnectionInformation.hh>
#include <rtsdp/MediaDescription.hh>
#include <rtsdp/SDP.hh>

#include "common.hh"

MBSF_NAMESPACE_START

namespace sdpconnection {

/** Puts the destination address of a Distribution Session in the "c=" line of its Session Description, at the level that its distribution method needs.
 *
 * A previous placement is replaced, so that a Session Description that is made again does not keep what it said before.
 *
 * \param sdp                  the Session Description, whose media descriptions are all there.
 * \param object_distribution  true for the Object Distribution Method, false for the Packet Distribution Method.
 * \param destination          the destination address (the multicast group of the Distribution Session); nothing is changed when it is empty.
 * \param family               the address family of the destination (AF_INET or AF_INET6).
 */
inline void place(LIBRTSDP_NAMESPACE_NAME(SDP) &sdp, bool object_distribution, const std::string &destination, int family)
{
    if (destination.empty()) return;
    if (object_distribution) {
        sdp.connectionInformation(std::shared_ptr<LIBRTSDP_NAMESPACE_NAME(ConnectionInformation)>());
        for (const auto &media : sdp.mediaDescriptions()) {
            media->connectionInformationClear();
            media->connectionInformationAdd(LIBRTSDP_NAMESPACE_NAME(ConnectionInformation)::makeConnectionInformation(destination, family));
        }
        return;
    }
    /* The media descriptions of a Packet Distribution Session share one destination, so the "c=" line is one for the session.
       Basis: 3GPP TS 26.346 V19.3.0, clause 8B.3.2.3. */
    for (const auto &media : sdp.mediaDescriptions()) media->connectionInformationClear();
    sdp.connectionInformation(LIBRTSDP_NAMESPACE_NAME(ConnectionInformation)::makeConnectionInformation(destination, family));
}

} /* namespace sdpconnection */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SDP_CONNECTION_RULES_HH_ */
