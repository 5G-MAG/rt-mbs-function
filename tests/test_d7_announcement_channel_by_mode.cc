/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the announcement channel carries the bundle of a service that selected it, and of no other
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

/* Defect D7 of the multi-repository conformance tests (rt-mbs-examples, mbs-conformance): a service announced only with VIA_MBS_5 was put on the
 * carousel of the MBS User Service Announcement Channel (MBS-4-MC) as well. UserDataIngSession::userServiceAnnBundled() adds the bundle of an Ingest Session
 * to the channel where announcementmodes::onAnnouncementChannel() says so, for all eight combinations of the three modes.
 *
 * TS 26.502 V19.6.0 Table 4.5.3-1: “Determines whether the MBS User Service Announcement compiled by the MBSF is advertised to the MBSF Client at reference point MBS-5 and/or advertised to the MBSF Client via the MBS Distribution Session and/or passed back to the MBS Application Provider via reference point Nmb10.”
 * TS 29.580 V19.6.0 Table 6.1.6.3.3-1: “Indicates that the MBS User Service Announcement compiled by the MBSF is advertised to the MBSF Client via the MBS Distribution Session at reference point MBS-4-MC.”
 * TS 29.580 V19.6.0 Table 6.1.6.3.3-1: “Indicates that the MBS User Service Announcement compiled by the MBSF is advertised to the MBSF Client at reference point MBS-5.”
 *
 * The mode that stands for the channel is VIA_MBS_DISTRIBUTION_SESSION, so a service that does not list it is not advertised there.
 */

#include <cstdio>
#include <string>

#include "AnnouncementModes.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

static announcementmodes::Set modes(bool mbs5, bool dist, bool passed_back)
{
    announcementmodes::Set set;
    set.viaMbs5 = mbs5;
    set.viaDistributionSession = dist;
    set.passedBack = passed_back;
    return set;
}

int main()
{
    /* The service that chose the channel is on it, alone or with the other modes. */
    check(announcementmodes::onAnnouncementChannel(modes(false, true, false)), "VIA_MBS_DISTRIBUTION_SESSION alone is on the channel");
    check(announcementmodes::onAnnouncementChannel(modes(true, true, false)), "VIA_MBS_DISTRIBUTION_SESSION with VIA_MBS_5 is on the channel");
    check(announcementmodes::onAnnouncementChannel(modes(false, true, true)), "VIA_MBS_DISTRIBUTION_SESSION with PASSED_BACK is on the channel");
    check(announcementmodes::onAnnouncementChannel(modes(true, true, true)), "all three modes is on the channel");

    /* The one that did not is not on it: VIA_MBS_5 is advertised at MBS-5, and PASSED_BACK is passed back. */
    check(!announcementmodes::onAnnouncementChannel(modes(true, false, false)), "VIA_MBS_5 alone is not on the channel");
    check(!announcementmodes::onAnnouncementChannel(modes(false, false, true)), "PASSED_BACK alone is not on the channel");
    check(!announcementmodes::onAnnouncementChannel(modes(true, false, true)), "VIA_MBS_5 with PASSED_BACK is not on the channel");
    check(!announcementmodes::onAnnouncementChannel(modes(false, false, false)), "no mode, not on the channel");

    /* Being on the channel needs a bundle, so the service has the bundle written as well. */
    for (int bits = 0; bits < 8; bits++) {
        const announcementmodes::Set set = modes(bits & 1, bits & 2, bits & 4);
        check(!announcementmodes::onAnnouncementChannel(set) || announcementmodes::needsBundle(set),
              "a service on the channel has its bundle written (mode bits " + std::to_string(bits) + ")");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
