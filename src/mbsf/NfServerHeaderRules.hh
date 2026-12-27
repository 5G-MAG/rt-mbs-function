#ifndef _MBS_F_NF_SERVER_HEADER_RULES_HH_
#define _MBS_F_NF_SERVER_HEADER_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the value of the Server response header of the Nmbsf APIs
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

MBSF_NAMESPACE_START

/** The Server header of a response of an Nmbsf API, which TS 26.517 sends to TS 29.580 and that to TS 29.500: <NFType>-<NF Instance ID> for an NF, pure functions on the
 * values given and the choice of mbsf.serverHeader, nfInstanceId (the default) or extended, which keeps the form with the host name, the release, the API and the
 * application that the MBSF sent before.
 */
namespace nfserverheader {

/** The NF type of the MBSF, the enumeration value of TS 29.510. */
inline const char *const NF_TYPE = "MBSF";

enum class Mode {
    NF_INSTANCE_ID,   ///< <NFType>-<NF Instance ID>
    EXTENDED          ///< the form of before
};

inline std::optional<Mode> parseMode(const std::string &value)
{
    if (value == "nfInstanceId") return Mode::NF_INSTANCE_ID;
    if (value == "extended") return Mode::EXTENDED;
    return std::nullopt;
}

/** The mode of the configuration, read before the first request and served by one thread. */
inline Mode &modeStorage()
{
    static Mode instance = Mode::NF_INSTANCE_ID;
    return instance;
}
inline Mode mode() { return modeStorage(); }
inline void mode(Mode value) { modeStorage() = value; }

/** The product of the server, <NFType>-<host name>, that an answer of a layer below the API handlers gives in the extended form or before the NF has an NF Instance ID:
 * those answers know no API and no application, and the type and the host name are what the Server header names. Set once at start-up. */
inline std::string &productStorage()
{
    static std::string instance = NF_TYPE;
    return instance;
}
inline const std::string &product() { return productStorage(); }
inline void product(const std::string &value) { productStorage() = value; }

/** The value of the header.
 *
 * \param mode              the choice of the configuration.
 * \param nf_instance_id    the NF Instance ID of the MBSF, nothing before it has one.
 * \param extended          the form of before, which is given when the mode asks for it or there is no NF Instance ID.
 *  Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.2. */
inline std::string value(Mode mode, const std::optional<std::string> &nf_instance_id, const std::string &extended)
{
    if (mode == Mode::EXTENDED || !nf_instance_id || nf_instance_id->empty()) return extended;
    return std::string(NF_TYPE) + "-" + *nf_instance_id;
}

} /* namespace nfserverheader */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_NF_SERVER_HEADER_RULES_HH_ */
