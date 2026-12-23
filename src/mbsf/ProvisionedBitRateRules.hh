#ifndef _MBS_F_PROVISIONED_BIT_RATE_RULES_HH_
#define _MBS_F_PROVISIONED_BIT_RATE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the bit rate an Object Distribution Session is provisioned for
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

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "common.hh"

MBSF_NAMESPACE_START

/** The maximum bit rate (mbr) that the MBSF gives the MBSTF for a Distribution Session.
 *
 * For the Object Distribution Method the Distribution Session has to carry more than the objects: the in-band metadata units, the protocol headers of every
 * packet and the AL-FEC repair data. maxContBitRate is the bit rate of the aggregated object flow, so the mbr is that rate with the three added. For the
 * Packet Distribution Method the clause says nothing, and the rate is given as it came.
 *
 * What each of the three adds is not defined by the specifications as a number, so it is worked out as follows (an assumption, each factor on its own and
 * applied together because a repair packet and a metadata packet carry headers as well):
 *  - AL-FEC: fecOverHead is a percentage of the unprotected data, so the data grows by that percentage.
 *  - Metadata: the share of the traffic that the FDT Instances and other metadata units take is not defined anywhere, so it is an operator percentage of the
 *    object data (mbsf.inBandMetadataOverheadPercent), and absent means that none is added.
 *  - Headers: the IP and UDP headers of a packet filled to the link MTU, as the SDP bandwidth line already does (mbsf.sdpBandwidthMtu); absent means that
 *    none is added.
 * With nothing to add the mbr is the string maxContBitRate was given as.
 */
namespace provisionedbitrate {

/** What is added to the aggregated object flow to give the rate to provision. */
struct Overheads {
    std::optional<int32_t> fecOverHeadPercent;       /**< FECConfig.fecOverHead, a percentage of the unprotected data. */
    std::optional<size_t> metadataOverheadPercent;   /**< The operator's percentage of object data that metadata units take in-band. */
    std::optional<size_t> mtu;                       /**< The link MTU, in octets, that the packets are sent over. */
    bool ipv6 = false;                               /**< Whether the packets are IPv6 (40 octets of IP header) rather than IPv4 (20). */
};

/** Reads a BitRate (TS 29.571: a number, a space and one of bps, Kbps, Mbps, Gbps, Tbps, the unit read without regard to case) as bits per second, exactly,
 * rounding a fraction of a bit per second up. Gives nothing for a string that is not a BitRate.
 *
 * Basis: 3GPP TS 29.571 V19.8.0, clause 5.5.2.
 */
inline std::optional<uint64_t> toBitsPerSecond(const std::string &bit_rate)
{
    size_t pos = 0;
    unsigned __int128 whole = 0;
    size_t whole_digits = 0;
    while (pos < bit_rate.size() && bit_rate[pos] >= '0' && bit_rate[pos] <= '9') {
        whole = whole * 10 + static_cast<unsigned>(bit_rate[pos] - '0');
        if (whole > (static_cast<unsigned __int128>(1) << 80)) return std::nullopt;
        pos++;
        whole_digits++;
    }
    if (whole_digits == 0) return std::nullopt;

    std::string fraction;
    if (pos < bit_rate.size() && bit_rate[pos] == '.') {
        pos++;
        while (pos < bit_rate.size() && bit_rate[pos] >= '0' && bit_rate[pos] <= '9') {
            fraction += bit_rate[pos];
            pos++;
        }
        if (fraction.empty()) return std::nullopt;
    }
    if (pos >= bit_rate.size() || bit_rate[pos] != ' ') return std::nullopt;
    pos++;

    std::string unit;
    for (; pos < bit_rate.size(); pos++) {
        char c = bit_rate[pos];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        unit += c;
    }
    uint64_t multiplier;
    if (unit == "bps") multiplier = 1ULL;
    else if (unit == "kbps") multiplier = 1000ULL;
    else if (unit == "mbps") multiplier = 1000000ULL;
    else if (unit == "gbps") multiplier = 1000000000ULL;
    else if (unit == "tbps") multiplier = 1000000000000ULL;
    else return std::nullopt;

    unsigned __int128 bps = whole * multiplier;
    /* The fraction of the unit: up to 18 digits are read exactly and a further digit other than 0 only makes the value a part of a bit per second larger. */
    const size_t read_digits = fraction.size() < 18 ? fraction.size() : 18;
    unsigned __int128 fraction_value = 0;
    unsigned __int128 fraction_scale = 1;
    for (size_t idx = 0; idx < read_digits; idx++) {
        fraction_value = fraction_value * 10 + static_cast<unsigned>(fraction[idx] - '0');
        fraction_scale *= 10;
    }
    bool remainder = false;
    for (size_t idx = read_digits; idx < fraction.size(); idx++) {
        if (fraction[idx] != '0') remainder = true;
    }
    bps += fraction_value * multiplier / fraction_scale;
    if ((fraction_value * multiplier) % fraction_scale != 0) remainder = true;
    /* What is left of a bit per second is rounded up. */
    if (remainder) bps += 1;
    if (bps > UINT64_MAX) return std::nullopt;
    return static_cast<uint64_t>(bps);
}

/** Writes @p bits_per_second as a BitRate.
 *
 * Basis: 3GPP TS 29.571 V19.8.0, clause 5.5.2.
 */
inline std::string fromBitsPerSecond(uint64_t bits_per_second)
{
    return std::to_string(bits_per_second) + " bps";
}

/** The factor by which the IP and UDP headers of packets filled to @p mtu octets enlarge the content of the packets, as the numerator and the denominator
 * (mtu and mtu less the headers); 1 over 1 when there is no MTU, or one that no header fits in.
 *
 * Basis: RFC 768 for the 8-octet UDP header and RFC 8200 clause 3 for the 40-octet IPv6 header; the IPv4 header is 20 octets without options (RFC 791).
 */
inline std::pair<uint64_t, uint64_t> headerRatio(const std::optional<size_t> &mtu, bool ipv6)
{
    const uint64_t transport_header = (ipv6 ? 40 : 20) + 8;
    if (!mtu || *mtu <= transport_header) return {1, 1};
    return {*mtu, *mtu - transport_header};
}

/** The bit rate to provision for a Distribution Session whose method is @p distribution_method (OBJECT or PACKET) and whose aggregated flow is
 * @p max_cont_bit_rate, with @p overheads added when the method is OBJECT.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 6.1.1.
 */
inline std::string provision(const std::string &distribution_method, const std::string &max_cont_bit_rate, const Overheads &overheads)
{
    if (distribution_method != "OBJECT") return max_cont_bit_rate;
    const auto content = toBitsPerSecond(max_cont_bit_rate);
    if (!content) return max_cont_bit_rate;

    const uint64_t fec = (overheads.fecOverHeadPercent && *overheads.fecOverHeadPercent > 0) ? static_cast<uint64_t>(*overheads.fecOverHeadPercent) : 0;
    const uint64_t metadata = overheads.metadataOverheadPercent.value_or(0);
    const auto header = headerRatio(overheads.mtu, overheads.ipv6);
    if (fec == 0 && metadata == 0 && header.first == header.second) return max_cont_bit_rate;

    /* All integers, rounded up: rate * (100 + fec) / 100 * (100 + metadata) / 100 * mtu / (mtu - headers). */
    const unsigned __int128 numerator = static_cast<unsigned __int128>(*content) * (100 + fec) * (100 + metadata) * header.first;
    const unsigned __int128 denominator = static_cast<unsigned __int128>(100) * 100 * header.second;
    const unsigned __int128 provisioned = (numerator + denominator - 1) / denominator;
    if (provisioned > UINT64_MAX) return max_cont_bit_rate;
    return fromBitsPerSecond(static_cast<uint64_t>(provisioned));
}

} // namespace provisionedbitrate

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_PROVISIONED_BIT_RATE_RULES_HH_ */
