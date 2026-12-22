/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: announcement attributes of an Ingest Session response unit test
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

/* Covers which announcement attributes the response to a create (POST) and to an update (PUT or PATCH) of an MBS User Data Ingest Session carries.
 * The decision is announcementmodes::responseAttributes(), which sendNmbsfMbsUserDataIngestResponse() calls once for the one response builder
 * that answers both the create and a deferred update.
 *
 * Case d67320ef7b62, the attribute mbsUserServiceAnmt:
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: “This attribute may be present only in an HTTP PUT/PATCH response to an MBS User Data Ingest Session update/modification request and only if all the constituent MBS Distribution Session(s) are in the "ESTABLISHED" or "ACTIVE" state and the "PASSED_BACK" MBS User Service Announcement mode is provisioned within the MBS User Service Announcement mode(s) supported by the parent MBS User Service instance identified by the "mbsUserServId" attribute.”
 *
 * Case 21dc478b2e33, the attribute mbsUserServiceAnmtUrl:
 *
 * TS 29.580 V19.6.0 Table 6.2.6.2.2-1: “This attribute may be present only in an HTTP PUT/PATCH response to an MBS User Data Ingest Session update/modification request and only if all the constituent MBS Distribution Session(s) are in the "ESTABLISHED" or "ACTIVE" state and the "VIA_MBS_5" MBS User Service Announcement mode is provisioned within the MBS User Service Announcement mode(s) supported by the parent MBS User Service instance identified by the "mbsUserServId" attribute.”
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

int main(int argc, char *argv[])
{
    const bool CREATE = false;
    const bool UPDATE = true;
    const bool ALL_UP = true;
    const bool NOT_ALL_UP = false;

    /* d67320ef7b62: mbsUserServiceAnmt */
    check(!announcementmodes::responseAttributes(modes(false, false, true), ALL_UP, CREATE).announcement,
          "d67320ef7b62 the response to a create does not carry mbsUserServiceAnmt (PASSED_BACK, all Distribution Sessions ESTABLISHED or ACTIVE)");
    check(!announcementmodes::responseAttributes(modes(true, true, true), ALL_UP, CREATE).announcement,
          "d67320ef7b62 the response to a create does not carry mbsUserServiceAnmt with all three modes either");
    check(announcementmodes::responseAttributes(modes(false, false, true), ALL_UP, UPDATE).announcement,
          "d67320ef7b62 the response to an update carries mbsUserServiceAnmt (PASSED_BACK, all Distribution Sessions ESTABLISHED or ACTIVE)");
    check(announcementmodes::responseAttributes(modes(true, true, true), ALL_UP, UPDATE).announcement,
          "d67320ef7b62 the response to an update carries mbsUserServiceAnmt with all three modes");
    check(!announcementmodes::responseAttributes(modes(false, false, true), NOT_ALL_UP, UPDATE).announcement,
          "d67320ef7b62 the response to an update does not carry mbsUserServiceAnmt while a Distribution Session is neither ESTABLISHED nor ACTIVE");
    check(!announcementmodes::responseAttributes(modes(true, true, false), ALL_UP, UPDATE).announcement,
          "d67320ef7b62 the response to an update does not carry mbsUserServiceAnmt without the PASSED_BACK mode");

    /* 21dc478b2e33: mbsUserServiceAnmtUrl */
    check(!announcementmodes::responseAttributes(modes(true, false, false), ALL_UP, CREATE).announcementUrl,
          "21dc478b2e33 the response to a create does not carry mbsUserServiceAnmtUrl (VIA_MBS_5, all Distribution Sessions ESTABLISHED or ACTIVE)");
    check(!announcementmodes::responseAttributes(modes(true, true, true), ALL_UP, CREATE).announcementUrl,
          "21dc478b2e33 the response to a create does not carry mbsUserServiceAnmtUrl with all three modes either");
    check(announcementmodes::responseAttributes(modes(true, false, false), ALL_UP, UPDATE).announcementUrl,
          "21dc478b2e33 the response to an update carries mbsUserServiceAnmtUrl (VIA_MBS_5, all Distribution Sessions ESTABLISHED or ACTIVE)");
    check(announcementmodes::responseAttributes(modes(true, true, true), ALL_UP, UPDATE).announcementUrl,
          "21dc478b2e33 the response to an update carries mbsUserServiceAnmtUrl with all three modes");
    check(!announcementmodes::responseAttributes(modes(true, false, false), NOT_ALL_UP, UPDATE).announcementUrl,
          "21dc478b2e33 the response to an update does not carry mbsUserServiceAnmtUrl while a Distribution Session is neither ESTABLISHED nor ACTIVE");
    check(!announcementmodes::responseAttributes(modes(false, true, true), ALL_UP, UPDATE).announcementUrl,
          "21dc478b2e33 the response to an update does not carry mbsUserServiceAnmtUrl without the VIA_MBS_5 mode");

    /* Each attribute follows its own mode: neither is a stand-in for the other. */
    check(!announcementmodes::responseAttributes(modes(true, false, false), ALL_UP, UPDATE).announcement &&
              !announcementmodes::responseAttributes(modes(false, false, true), ALL_UP, UPDATE).announcementUrl,
          "d67320ef7b62 21dc478b2e33 mbsUserServiceAnmt follows PASSED_BACK alone and mbsUserServiceAnmtUrl follows VIA_MBS_5 alone");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
