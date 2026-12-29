/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the TMGI in the MBS service type attribute of the Session Description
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

/* Cases 03c38e7e1863 and be0fbaf01ee0 (Object Distribution Method, TS 26.517 clauses 6.2.2.1 and 6.2.2.2), 1e5da92c7a8c (Packet Distribution Method, TS 26.517
 * clause 7.2.3.1) and 498e58fea442 (the announcement of a Packet Distribution Session, TS 26.346 clause 8A.3.1). The Session Description carried the
 * mbs-servicetype attribute for every Distribution Session, with the TMGI only where the MBSF held the TMGI that the MB-SMF had allocated: a Multicast session
 * identified by an SSM address had the attribute with no TMGI, which the attribute has no form for, and a TMGI that the Application Provider supplied was not
 * announced.
 *
 * TS 26.517 V19.3.0 clause 6.2.2.1: “When an MBS Session is of MBS Service Type Broadcast or when the Multicast MBS Session Type uses a TMGI as MBS Session ID, the
 * MBS service type of MBS Session declaration attribute as defined in clause 6.2.2.2 shall be present in the Session Description.”
 *
 * TS 26.517 V19.3.0 clause 7.2.3.1: “When the MBS User Service is of MBS Service Type Broadcast or when an MBS User Service of type Multicast uses a TMGI as its MBS
 * Session ID, the MBS service type of MBS Session declaration attribute as defined in clause 6.2.2.2 shall be present in the Session Description.”
 *
 * TS 26.346 V19.3.0 clause 8A.3.1: “This signalling shall include TMGI associated to this MBMS bearer, multicast IP address, UDP port and source IP address.”
 *
 * The attribute has the form of the TMGI as a decimal number.
 * TS 26.517 V19.3.0 clause 6.2.2.2: “tmgi = 1*15DIGIT”
 *
 * TS 26.517 V19.3.0 clause 6.2.2.2: “Octets 3 to 8 (MBS Service ID, MCC and MNC) shall be placed in the tmgi attribute of the MBS service type declaration line, and are encoded as a decimal number.”
 *
 * TS 26.517 V19.3.0 clause 6.2.2.2: “Because this is encoded as a decimal number, leading zeros of the MBS Service ID field may be omitted.”
 *
 * TS 26.517 V19.3.0 clause 6.2.2.2: “Therefore, TMGI = 70A886 32F451 (Hex) or 123869108302929 (Decimal)”
 *
 * The first part is the rule (AnnouncementTmgiRules.hh). The Session Description is built by UserServiceAnnBundle.cc with it, from the TMGI of the MBS Session or
 * else the TMGI in the mbsSessionId of the Distribution Session, and the address, port and source of the announcement were already part of it. The attribute is
 * not written, and the reason is logged, for a Broadcast session that has no TMGI yet: the line has no form without it. */

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

#include "AnnouncementTmgiRules.hh"

namespace at = com::fiveg_mag::ref_tools::mbsf::announcementtmgi;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("FAIL: %s failed.\n", what.c_str());
    }
}

int main()
{
    /* The example of the clause: MBS Service ID 70A886, MCC 234, MNC 15 with its filler. */
    const std::optional<uint64_t> example = at::tmgiDecimal("70A886", "234", "15");
    check(example && *example == 123869108302929ULL, "87810dcfeb0e the TMGI of the example of the clause is the decimal number the clause gives");
    check(example && *example == 0x70A88632F451ULL, "87810dcfeb0e which is the octets 3 to 8 of the TMGI, 70A886 32F451");

    /* Leading zeros and the case of the hexadecimal digits */
    const std::optional<uint64_t> lower = at::tmgiDecimal("00abcd", "001", "01");
    const std::optional<uint64_t> upper = at::tmgiDecimal("00ABCD", "001", "01");
    check(lower && upper && *lower == *upper, "the case of the hexadecimal digits of the MBS Service ID does not matter");
    check(lower && std::to_string(*lower).front() != '0', "the decimal number has no leading zeros");
    const std::optional<uint64_t> zeros = at::tmgiDecimal("000001", "001", "456");
    check(zeros && *zeros == 0x000001006154ULL, "a three digit MNC takes its third digit in place of the filler");
    const std::optional<uint64_t> zero_id = at::tmgiDecimal("000000", "001", "01");
    check(zero_id && *zero_id == 0x00000000F110ULL, "an MBS Service ID of zeros is in the number as zeros");

    /* At most fifteen digits */
    const std::optional<uint64_t> largest = at::tmgiDecimal("FFFFFF", "999", "999");
    check(largest && std::to_string(*largest).size() <= 15, "the number is of at most fifteen digits, as the attribute has it");

    /* What is no TMGI */
    check(!at::tmgiDecimal("70A88", "234", "15") && !at::tmgiDecimal("70A8866", "234", "15") && !at::tmgiDecimal("70A88G", "234", "15") &&
          !at::tmgiDecimal("", "234", "15"), "an MBS Service ID is six hexadecimal digits");
    check(!at::tmgiDecimal("70A886", "23", "15") && !at::tmgiDecimal("70A886", "2345", "15") && !at::tmgiDecimal("70A886", "23x", "15") &&
          !at::tmgiDecimal("70A886", "", "15"), "an MCC is three digits");
    check(!at::tmgiDecimal("70A886", "234", "1") && !at::tmgiDecimal("70A886", "234", "1234") && !at::tmgiDecimal("70A886", "234", "1x") &&
          !at::tmgiDecimal("70A886", "234", ""), "an MNC is two or three digits");

    /* When the attribute is there */
    check(at::attributeRequired(at::ServiceType::BROADCAST, true), "a Broadcast MBS Session has the attribute");
    check(at::attributeRequired(at::ServiceType::BROADCAST, false), "also while its TMGI is not known, which is reported");
    check(at::attributeRequired(at::ServiceType::MULTICAST, true), "a Multicast MBS Session that uses a TMGI has it");
    check(!at::attributeRequired(at::ServiceType::MULTICAST, false), "a Multicast MBS Session identified by an SSM address has not");

    /* What it says */
    const std::optional<std::string> broadcast = at::attributeValue(at::ServiceType::BROADCAST, example);
    check(broadcast && *broadcast == "broadcast 123869108302929", "the attribute of a Broadcast session is broadcast and the TMGI, as in the clause");
    const std::optional<std::string> multicast = at::attributeValue(at::ServiceType::MULTICAST, example);
    check(multicast && *multicast == "multicast 123869108302929", "the attribute of a Multicast session is multicast and the TMGI");
    check(!at::attributeValue(at::ServiceType::BROADCAST, std::nullopt) && !at::attributeValue(at::ServiceType::MULTICAST, std::nullopt),
          "there is no value without a TMGI, as the line has no form for it");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
