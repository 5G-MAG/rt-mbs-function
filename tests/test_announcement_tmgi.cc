/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: mbs-servicetype TMGI encoding unit test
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

/* Covers tmgi_announcement_value() (utilities.cc), the encoding of the tmgi field of a Session
 * Description's mbs-servicetype attribute for the TMGI of the MB-SMF library, whose PLMN is an ogs_plmn_id_t. The encoding itself is announcementtmgi::tmgiDecimal()
 * (AnnouncementTmgiRules.hh), which test_03c38e7e1863_be0fbaf01ee0_1e5da92c7a8c_498e58fea442_announcement_tmgi covers on the digits of the PLMN.
 *
 * The MBS Service ID the library gives is the one of the Tmgi type of TS 29.571, which is six digits and no fewer; the MBSF used to take a shorter string as the number it
 * spells, and does not any more (case 4):
 * TS 29.571 V19.8.0 Table 5.9.4.2-1: “MBS Service ID consisting of a 6-digit fixed-length hexadecimal number between 000000 and FFFFFF.”
 *
 * Case 1 is not an invented expectation: TS 26.517 V18.6.0 clause 6.2.2.2 works the encoding
 * through for one PLMN and one MBS Service ID and states the decimal result, so the clause itself
 * supplies both the input and the answer. See the commit introducing this file for the citation. */

#include "ogs-core.h"
#include "ogs-proto.h"

#include <cstdio>
#include <string>

#include "common.hh"
#include "utilities.hh"

int main(int argc, char *argv[])
{
    ogs_core_initialize();
    /* utilities.cc logs on the malformed-input path (case 4), and ogs_log_vprintf() aborts on an
       uninstalled domain, so the MBSF's own domain has to exist before anything here calls in.
       The real MBSF installs it from Open5GSNetworkFunction's startup; this is the same call. */
    initialise_logging();

    size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

    /* Case 1: the worked example from TS 26.517 V18.6.0 clause 6.2.2.2 -- MCC 234, MNC 15,
     * MBS Service ID 70A886, giving TMGI 70A886 32F451 (hex) or 123869108302929 (decimal). */
    {
        ogs_plmn_id_t plmn;
        ogs_plmn_id_build(&plmn, 234, 15, 2);
        auto value = MBSF_NAMESPACE::tmgi_announcement_value(plmn, "70A886");
        CHECK(value.has_value(), "a well-formed MBS Service ID encodes to a value");
        if (value) {
            CHECK(value.value() == 123869108302929ULL,
                  "MCC 234 / MNC 15 / MBS Service ID 70A886 encodes to the decimal TMGI of the worked example");
        }
    }

    /* Case 2: the MBS Service ID is hexadecimal, so upper and lower case must encode the same way. Leading zeros of the MBS Service ID may be omitted from the
     * decimal form (the header of this file has the clause), which is what dropping the top octets amounts to here: the MBS Service ID itself keeps its six digits. */
    {
        ogs_plmn_id_t plmn;
        ogs_plmn_id_build(&plmn, 234, 15, 2);
        auto upper = MBSF_NAMESPACE::tmgi_announcement_value(plmn, "00ABcd");
        auto lower = MBSF_NAMESPACE::tmgi_announcement_value(plmn, "00abcd");
        CHECK(upper.has_value() && lower.has_value() && upper.value() == lower.value(),
              "case in the MBS Service ID does not change the encoded value");
    }

    /* Case 3: a 3-digit MNC occupies the nibble a 2-digit MNC fills with 0xF, so the two must not
     * encode alike. This is what makes the digit count, rather than the numeric value, the thing
     * the caller has to pass to ogs_plmn_id_build(). */
    {
        ogs_plmn_id_t plmn_2digit, plmn_3digit;
        ogs_plmn_id_build(&plmn_2digit, 234, 15, 2);
        ogs_plmn_id_build(&plmn_3digit, 234, 15, 3);
        auto two = MBSF_NAMESPACE::tmgi_announcement_value(plmn_2digit, "70A886");
        auto three = MBSF_NAMESPACE::tmgi_announcement_value(plmn_3digit, "70A886");
        CHECK(two.has_value() && three.has_value() && two.value() != three.value(),
              "a 2-digit and a 3-digit MNC of the same numeric value encode differently");
    }

    /* Case 4: anything that is not a whole hexadecimal number yields no value, so the caller omits
     * the attribute rather than writing a line no receiver can parse. */
    {
        ogs_plmn_id_t plmn;
        ogs_plmn_id_build(&plmn, 234, 15, 2);
        CHECK(!MBSF_NAMESPACE::tmgi_announcement_value(plmn, "").has_value(),
              "an empty MBS Service ID yields no value");
        CHECK(!MBSF_NAMESPACE::tmgi_announcement_value(plmn, "70A88G").has_value(),
              "a non-hexadecimal digit yields no value");
        CHECK(!MBSF_NAMESPACE::tmgi_announcement_value(plmn, "70A886 ").has_value(),
              "trailing characters after the MBS Service ID yield no value");
        /* The MBS Service ID is six digits, so a shorter or a longer string is none, whatever its digits (the header of this file has the table). */
        CHECK(!MBSF_NAMESPACE::tmgi_announcement_value(plmn, "abcd").has_value(),
              "an MBS Service ID of fewer than six digits yields no value");
        CHECK(!MBSF_NAMESPACE::tmgi_announcement_value(plmn, "0070A886").has_value(),
              "an MBS Service ID of more than six digits yields no value");
    }

#undef CHECK

    std::fprintf(stderr, "\n%zu checks, %zu failed\n", total, failed);

    ogs_core_terminate();

    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
