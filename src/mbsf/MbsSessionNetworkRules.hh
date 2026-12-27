#ifndef _MBS_F_MBS_SESSION_NETWORK_RULES_HH_
#define _MBS_F_MBS_SESSION_NETWORK_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the DNN and the S-NSSAI of an MBS Session
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the “License”).  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an “AS IS” BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <cctype>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** The Data Network Name and the S-NSSAI that the MBSF selects for an MBS Session, from its configuration: the Application Provider gives neither at Nmb10, and the
 * parameters to the Nmbsmf_MBSSession_Create are "Selected by MBSF based on MBS Application Provider authorisation".
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9.
 */
namespace mbssessionnetwork {

/** The S-NSSAI of TS 23.003 V19.9.0 clause 28.4.2: the slice/service type, and the slice differentiator where there is one. */
struct Snssai {
    uint8_t sst = 0;
    std::optional<std::string> sd;   /**< six hexadecimal digits, upper case */

    bool operator==(const Snssai &other) const { return sst == other.sst && sd == other.sd; }
};

/** The Data Network Name of the configuration value @p value, which is an APN Network Identifier: one or more labels of letters, digits and hyphens, none
 * empty, none longer than 63 characters, separated by dots, with at most 63 octets once encoded (a length octet for each label, so 62 characters), not
 * starting with "rac", "lac", "sgsn" or "rnc", not ending in the label "gprs", and not "*". Nothing for any other value.
 *
 * Basis: 3GPP TS 23.003 V19.9.0, clause 9.1.1.
 */
inline std::optional<std::string> parseDnn(const std::string &value)
{
    if (value.empty() || value.size() > 62 || value == "*") return std::nullopt;
    std::string lower;
    for (const char c : value) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const char *reserved : {"rac", "lac", "sgsn", "rnc"}) {
        if (lower.compare(0, std::strlen(reserved), reserved) == 0) return std::nullopt;
    }
    if (lower == "gprs" || (lower.size() > 5 && lower.compare(lower.size() - 5, 5, ".gprs") == 0)) return std::nullopt;

    std::size_t label_start = 0;
    for (std::size_t i = 0; i <= value.size(); i++) {
        if (i == value.size() || value[i] == '.') {
            if (i == label_start || i - label_start > 63) return std::nullopt;
            label_start = i + 1;
        } else if (!std::isalnum(static_cast<unsigned char>(value[i])) && value[i] != '-') {
            return std::nullopt;
        }
    }
    return value;
}

/** The S-NSSAI of the configuration values @p sst (decimal, 0 to 255) and @p sd (six hexadecimal digits, or empty for none). Nothing for a value that is not one:
 * the SD field has FFFFFF for no SD value, which is given by leaving it out.
 *
 * Basis: 3GPP TS 23.003 V19.9.0, clause 28.4.2.
 */
inline std::optional<Snssai> parseSnssai(const std::string &sst, const std::string &sd)
{
    if (sst.empty() || sst.size() > 3) return std::nullopt;
    unsigned value = 0;
    for (const char c : sst) {
        if (!std::isdigit(static_cast<unsigned char>(c))) return std::nullopt;
        value = value * 10 + static_cast<unsigned>(c - '0');
    }
    if (value > 255) return std::nullopt;

    Snssai snssai;
    snssai.sst = static_cast<uint8_t>(value);
    if (!sd.empty()) {
        if (sd.size() != 6) return std::nullopt;
        std::string upper;
        for (const char c : sd) {
            if (!std::isxdigit(static_cast<unsigned char>(c))) return std::nullopt;
            upper += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        if (upper == "FFFFFF") return std::nullopt;   /* the value that stands for no slice differentiator */
        snssai.sd = upper;
    }
    return snssai;
}

/** The Snssai data type as JSON text (TS 29.571 clause 5.4.4.2), for the context at the PCF. */
inline std::string snssaiJson(const Snssai &snssai)
{
    std::string json("{\"sst\":" + std::to_string(snssai.sst));
    if (snssai.sd) json += ",\"sd\":\"" + *snssai.sd + "\"";
    return json + "}";
}

} // namespace mbssessionnetwork

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBS_SESSION_NETWORK_RULES_HH_ */
