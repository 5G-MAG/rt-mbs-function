/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: UserService announcement paths unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Covers the snapshot of the Service announcement paths that UserService publishes, which is what the
 * Announcement Channel worker thread and the MBS-5 handler thread read in place of the service's own
 * list of modes.
 *
 * The service is changed on the Open5GS event thread, by a PUT (update(), which replaces the model) and a
 * PATCH (modify(), which edits its list of modes in place), while the MBS-5 handler runs on the HTTP
 * server's own thread. The snapshot has to
 *   - follow every change of the modes, however it is made, including a PATCH that is refused after it has
 *     applied the modes, and not follow a PUT that is refused;
 *   - be readable from another thread while the modes change. The last case runs readers against writers;
 *     its value is under ThreadSanitizer (meson setup -Db_sanitize=thread), where a reader that walks the
 *     list of modes reports a data race. Without the sanitizer it only shows that nothing crashes.
 */

#include "UserService.hh"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "App.hh"
#include "ServAnnModeRules.hh"
#include "common.hh"
#include "openapi/model/MBSUserService.h"
#include "openapi/model/CJson.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;

/* App is built into the executable, not into libmbsf, and UserService.o refers to it through the
 * Ingest Session code it pulls in. Nothing this test does reaches App: the services have no Ingest
 * Sessions, so these are only here to link, and stop the test if a path ever does reach one. */
MBSF_NAMESPACE_START
const App &App::self() { std::abort(); }
const NfServer::AppMetadata &App::mbsfAppMetadata() const { std::abort(); }
Open5GSYamlDocument App::configDocument() const { std::abort(); }
int App::queuePush(const std::shared_ptr<Open5GSEvent> &) const { std::abort(); }
void App::dispatchEvent(Open5GSFSM &, Open5GSEvent &) const { std::abort(); }
MBSF_NAMESPACE_STOP

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; printf("FAIL: %s\n", what.c_str()); }
}

static std::string body(const std::string &modes, const std::string &serv_type = "BROADCAST")
{
    return "{\"extServiceIds\":[\"urn:test:paths\"],\"servType\":\"" + serv_type + "\","
           "\"servClass\":\"urn:oma:bcast:oma_bsc:st:1.0\",\"servAnnModes\":" + modes + ","
           "\"servNameDescs\":[{\"servName\":\"t\",\"servDescrip\":\"t\",\"language\":\"eng\"}],"
           "\"mainServLang\":\"eng\"}";
}

static std::string yn(bool b) { return b ? "yes" : "no"; }

/* The snapshot against the modes the service holds now, read the way the snapshot is meant to be built. */
static bool snapshot_matches(UserService &service, bool mbs5, bool channel)
{
    const ServAnnPaths held = servAnnPaths(service.getMBSUserService()->getServAnnModes());
    return held.mbs5 == mbs5 && held.distributionSession == channel
        && service.isServiceAnnModeViaMbs5() == mbs5 && service.requiresUserServiceAnnouncement() == channel;
}

static void expect(UserService &service, const std::string &when, bool mbs5, bool channel)
{
    check(snapshot_matches(service, mbs5, channel),
          when + ": MBS-5 " + yn(mbs5) + ", Announcement Channel " + yn(channel));
}

static void patch(UserService &service, const std::string &json)
{
    CJson j(CJson::parse(json));
    service.modify(j, true);
}

static void put(UserService &service, const std::string &json)
{
    CJson j(CJson::parse(json));
    service.update(j, true);
}

int main(int argc, char *argv[])
{
    {
        CJson j(CJson::parse(body("[\"VIA_MBS_5\"]")));
        UserService service(j, true);
        expect(service, "created with VIA_MBS_5", true, false);

        patch(service, "{\"servAnnModes\":[\"VIA_MBS_DISTRIBUTION_SESSION\"]}");
        expect(service, "PATCH to VIA_MBS_DISTRIBUTION_SESSION", false, true);

        patch(service, "{\"mainServLang\":\"fra\"}");
        expect(service, "PATCH of another attribute leaves the modes", false, true);

        patch(service, "{\"servAnnModes\":[\"PASSED_BACK\"]}");
        expect(service, "PATCH to PASSED_BACK", false, false);

        patch(service, "{\"servAnnModes\":[\"VIA_MBS_5\",\"VIA_MBS_DISTRIBUTION_SESSION\",\"PASSED_BACK\"]}");
        expect(service, "PATCH to all three", true, true);

        put(service, body("[\"VIA_MBS_5\"]"));
        expect(service, "PUT with VIA_MBS_5", true, false);

        /* A PUT that is refused leaves the service as it was: servType cannot change. */
        bool refused = false;
        try {
            put(service, body("[\"VIA_MBS_DISTRIBUTION_SESSION\"]", "MULTICAST"));
        } catch (const std::exception &) {
            refused = true;
        }
        check(refused, "a PUT that changes servType is refused");
        expect(service, "after the refused PUT", true, false);

        /* A PATCH refused by the name validation, which runs after the modes have been applied: the service
         * holds the new modes, so the snapshot must hold them too. */
        refused = false;
        try {
            patch(service, "{\"servAnnModes\":[\"VIA_MBS_DISTRIBUTION_SESSION\"],\"servNameDescs\":[{\"language\":\"eng\"}]}");
        } catch (const std::exception &) {
            refused = true;
        }
        check(refused, "a PATCH with an empty servNameDescs entry is refused");
        expect(service, "after the refused PATCH, which had applied the modes", false, true);
    }

    /* Readers on other threads while the modes change. */
    {
        CJson j(CJson::parse(body("[\"VIA_MBS_5\"]")));
        UserService service(j, true);
        std::atomic_bool stop{false};
        std::atomic<unsigned long> reads{0};
        std::vector<std::thread> readers;
        for (int i = 0; i < 4; i++) {
            readers.emplace_back([&service, &stop, &reads] () {
                while (!stop) {
                    // Either answer is valid at any instant; what is checked is that reading is safe.
                    (void)service.isServiceAnnModeViaMbs5();
                    (void)service.requiresUserServiceAnnouncement();
                    reads++;
                }
            });
        }
        const char *modes[] = {"[\"VIA_MBS_DISTRIBUTION_SESSION\"]", "[\"VIA_MBS_5\"]",
                               "[\"VIA_MBS_5\",\"PASSED_BACK\"]", "[\"PASSED_BACK\"]"};
        for (int round = 0; round < 2000; round++) {
            if (round % 2) put(service, body(modes[round % 4]));
            else patch(service, std::string("{\"servAnnModes\":") + modes[round % 4] + "}");
        }
        stop = true;
        for (auto &t : readers) t.join();
        check(reads > 0, "readers ran alongside 2000 PUT and PATCH changes of the modes");
        /* Round 1999 was a PUT with modes[3], PASSED_BACK. */
        expect(service, "after the last change", false, false);
    }

    printf("Test: UserServiceAnnPaths Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
