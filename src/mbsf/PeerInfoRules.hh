#ifndef _MBS_F_PEER_INFO_RULES_HH_
#define _MBS_F_PEER_INFO_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the 3gpp-Sbi-NF-Peer-Info header of the messages of the Nmbsf APIs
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
#include "RedirectRules.hh"

MBSF_NAMESPACE_START

/** The value of the 3gpp-Sbi-NF-Peer-Info header, pure functions on the values given. The header carries the IDs of the NF instance that sends the message (srcinst) and,
 * when it is known, of the one that receives it (dstinst), as peerinfo items separated by a semicolon and a space, the form of the examples of clause 5.2.3.2.21 of TS 29.500.
 */
namespace peerinfo {

/** The name of the header. */
inline const char *const HEADER = "3gpp-Sbi-NF-Peer-Info";

/** The value for a message that the NF instance @p source sends to @p destination, or nothing when the source is not known, as the header has to contain the source
 * peer information. An ID that is not an NF instance ID (a UUID) is not put in, as an ID of another form would not be the token of the ABNF either.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.3.2.21.
 */
inline std::optional<std::string> value(const std::optional<std::string> &source, const std::optional<std::string> &destination = std::nullopt)
{
    if (!source || !redirect::validNfId(*source)) return std::nullopt;
    std::string text("srcinst=" + *source);
    if (destination && redirect::validNfId(*destination)) text += "; dstinst=" + *destination;
    return text;
}

} // namespace peerinfo

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_PEER_INFO_RULES_HH_ */
