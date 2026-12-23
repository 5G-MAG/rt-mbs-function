/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the bit rate an Object Distribution Session is provisioned for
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

/* Case 33ac47bd82f5, the bit rate the MBSF provisions an Object Distribution Session for at the MBSTF.
 *
 * TS 26.517 V19.3.0 clause 6.1.1: “The MBS Distribution Session shall be provisioned to accommodate the bit rate of the aggregated object flow, accounting for in-band carriage of metadata units, protocol header overheads, and FEC redundancy (if configured).”
 *
 * TS 29.581 V19.3.0 Table 6.1.6.2.4-1: “The maximum bit rate for this MBS Distribution Session”
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.14-1: “The overhead of AL-FEC protection, corresponding to a proportion of the (unprotected) MBS data, expressed in the form of a percentage.”
 *
 * The MBSF gave the MBSTF the maxContBitRate unchanged as mbr, so a session with AL-FEC configured, metadata units sent in-band or packets with headers
 * was provisioned for the bit rate of the objects alone. provisionedbitrate::provision() adds the three for an Object Distribution Session and leaves
 * the rate of a Packet Distribution Session as it is (the clause is of the Object Distribution Method). AL-FEC comes from fecOverHead, which is a
 * percentage of the unprotected data; metadata and headers are operator options because no clause gives a size for either (the headers use the MTU
 * option of the SDP bandwidth line). The arithmetic is exact in whole bits per second and rounds up, as a session may not be provisioned for less than
 * it needs. */

#include <cstdio>
#include <optional>
#include <string>

#include "ProvisionedBitRateRules.hh"

namespace pbr = com::fiveg_mag::ref_tools::mbsf::provisionedbitrate;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) {
        g_pass++;
        printf("INFO: %s passed.\n", what);
    } else {
        g_fail++;
        printf("FAIL: %s\n", what);
    }
}

static void check_string(const std::string &got, const std::string &expect, const char *what)
{
    if (got == expect) {
        g_pass++;
        printf("INFO: %s passed.\n", what);
    } else {
        g_fail++;
        printf("FAIL: %s: got \"%s\", expected \"%s\"\n", what, got.c_str(), expect.c_str());
    }
}

int main(void)
{
    pbr::Overheads none;

    /* Nothing configured: the rate is passed on exactly as it was given, in the unit it was given in. */
    check_string(pbr::provision("OBJECT", "5 Mbps", none), "5 Mbps", "an Object Distribution Session with nothing to add keeps the maxContBitRate as it is");

    /* AL-FEC: 20 percent of the unprotected data is repair data, so 5 Mbps of objects need 6 Mbps. */
    {
        pbr::Overheads fec;
        fec.fecOverHeadPercent = 20;
        check_string(pbr::provision("OBJECT", "5 Mbps", fec), "6000000 bps", "the AL-FEC overhead of 20 percent is added to the object bit rate");
        check_string(pbr::provision("OBJECT", "125000 Kbps", fec), "150000000 bps", "the AL-FEC overhead is added to a rate given in Kbps");
        check_string(pbr::provision("OBJECT", "0.125 Gbps", fec), "150000000 bps", "the AL-FEC overhead is added to a fractional rate given in Gbps");
        check_string(pbr::provision("OBJECT", "5 mbps", fec), "6000000 bps", "the unit of the rate is read without regard to case");
    }

    /* An overhead of 0 percent (no repair data) adds nothing, and the rate stays as given. */
    {
        pbr::Overheads fec;
        fec.fecOverHeadPercent = 0;
        check_string(pbr::provision("OBJECT", "5 Mbps", fec), "5 Mbps", "an AL-FEC overhead of 0 percent leaves the rate as given");
    }

    /* In-band metadata: 2 percent of the object data. */
    {
        pbr::Overheads metadata;
        metadata.metadataOverheadPercent = 2;
        check_string(pbr::provision("OBJECT", "5 Mbps", metadata), "5100000 bps", "the in-band metadata allowance is added to the object bit rate");
    }

    /* Headers: IPv4 and UDP are 28 octets, so a 1500-octet packet carries 1472 of content. 5000000 * 1500 / 1472 = 5095108.69, rounded up. */
    {
        pbr::Overheads headers;
        headers.mtu = 1500;
        check_string(pbr::provision("OBJECT", "5 Mbps", headers), "5095109 bps", "the IPv4 and UDP headers of a full packet are added to the object bit rate");
        headers.ipv6 = true;
        /* 5000000 * 1500 / 1452 = 5165289.26, rounded up. */
        check_string(pbr::provision("OBJECT", "5 Mbps", headers), "5165290 bps", "the IPv6 and UDP headers are added, and they are larger");
        headers.mtu = 20;
        check_string(pbr::provision("OBJECT", "5 Mbps", headers), "5 Mbps", "an MTU that no header fits in adds nothing");
    }

    /* All three: 5000000 * 1.20 * 1.02 * 1500 / 1472 = 6236413.04, rounded up. */
    {
        pbr::Overheads all;
        all.fecOverHeadPercent = 20;
        all.metadataOverheadPercent = 2;
        all.mtu = 1500;
        check_string(pbr::provision("OBJECT", "5 Mbps", all), "6236414 bps", "FEC, metadata and headers are added together");
        check(pbr::toBitsPerSecond(pbr::provision("OBJECT", "5 Mbps", all)).value_or(0) >= 6000000 + 100000,
              "the provisioned rate exceeds the rate of the objects by at least the FEC and metadata shares");
    }

    /* A Packet Distribution Session is not covered by the clause: the rate is given as it came, whatever is configured. */
    {
        pbr::Overheads all;
        all.fecOverHeadPercent = 20;
        all.metadataOverheadPercent = 2;
        all.mtu = 1500;
        check_string(pbr::provision("PACKET", "5 Mbps", all), "5 Mbps", "a Packet Distribution Session keeps the maxContBitRate as it is");
    }

    /* A negative overhead is not a percentage of anything and is not applied. */
    {
        pbr::Overheads bad;
        bad.fecOverHeadPercent = -5;
        check_string(pbr::provision("OBJECT", "5 Mbps", bad), "5 Mbps", "a negative AL-FEC overhead is not applied");
    }

    /* A string that is not a BitRate is passed on as it is, for the MBSTF to refuse. */
    {
        pbr::Overheads fec;
        fec.fecOverHeadPercent = 20;
        check_string(pbr::provision("OBJECT", "fast", fec), "fast", "a string that is not a BitRate is not changed");
        check_string(pbr::provision("OBJECT", "5Mbps", fec), "5Mbps", "a BitRate without its space is not changed");
        check_string(pbr::provision("OBJECT", "5 Mbit", fec), "5 Mbit", "a BitRate with an unknown unit is not changed");
        check(!pbr::toBitsPerSecond("1.").has_value(), "a number that ends in a point is not a BitRate");
    }

    /* The reading of a BitRate: exact, with a fraction of a bit per second rounded up. */
    check(pbr::toBitsPerSecond("125 Mbps") == std::optional<uint64_t>(125000000ULL), "125 Mbps is 125000000 bits per second");
    check(pbr::toBitsPerSecond("1.2 Mbps") == std::optional<uint64_t>(1200000ULL), "1.2 Mbps is exactly 1200000 bits per second");
    check(pbr::toBitsPerSecond("0.0000001 Mbps") == std::optional<uint64_t>(1ULL), "a tenth of a bit per second is rounded up to one");
    check(pbr::toBitsPerSecond("2 Tbps") == std::optional<uint64_t>(2000000000000ULL), "2 Tbps is 2000000000000 bits per second");

    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
