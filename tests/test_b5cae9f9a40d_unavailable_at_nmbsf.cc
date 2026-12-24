/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the NF and the NF services that are not available, test of the daemon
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

/* Case b5cae9f9a40d (the errors of TS 29.500 table 5.2.7.2-1 that a producer shall be able to generate), the daemon: starts the real open5gs-mbsfd (its path is the first argument) with
 * mbsf.unavailable and sends requests to its Nmbsf APIs over HTTP/2. The rules are tested on their own in test_b5cae9f9a40d_unavailable_nf_and_services.cc; what this test proves is that
 * the daemon answers with the 500 and the cause of the table when the operator has named the NF or the service of the request, answers as before otherwise (without the setting, for the
 * other service), and does not start with a name that is no service of the MBSF.
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The request is rejected due to the unavailability of the NF, and the requester may trigger an immediate re-selection of an alternative NF based on this information.”
 *
 * TS 29.500 V19.7.1 Table 5.2.7.2-1: “The request is rejected due to the unavailability of the NF service, and the requester may trigger an immediate re-selection of an alternative NF service based on this information.” */

#include "DaemonTestSupport.hh"

int main(int argc, char **argv)
{
    if (argc < 2) { std::printf("usage: %s <path of open5gs-mbsfd>\n", argv[0]); return 2; }
    const std::string daemon_path(argv[1]);
    char dir[] = "/tmp/mbsf-unavailable-XXXXXX";
    if (!mkdtemp(dir)) { std::printf("mkdtemp failed\n"); return 2; }
    g_dir = dir;
    mkdir((g_dir + "/docroot").c_str(), 0700);
    curl_global_init(CURL_GLOBAL_ALL);

    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, ""), port, 20);
        check(up, "no mbsf.unavailable: the daemon starts");
        if (up) {
            check(reachedTheHandler(send(port, "GET", USER_SERVICE_PATH, {})), "no mbsf.unavailable, Nmbsf_MBSUserService: the request reaches the API handler");
            check(reachedTheHandler(send(port, "GET", INGEST_PATH, {})), "no mbsf.unavailable, Nmbsf_MBSUserDataIngestSession: the request reaches the API handler");
        }
        d.stop();
    }
    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, "  unavailable: nf\n"), port, 20);
        check(up, "mbsf.unavailable nf: the daemon starts");
        if (up) {
            check(problemWith(send(port, "GET", USER_SERVICE_PATH, {}), 500, "NF_FAILOVER"), "the NF is not available, Nmbsf_MBSUserService: 500 and the cause NF_FAILOVER");
            check(problemWith(send(port, "GET", INGEST_PATH, {}), 500, "NF_FAILOVER"), "the NF is not available, Nmbsf_MBSUserDataIngestSession: 500 and the cause NF_FAILOVER");
            check(problemWith(send(port, "POST", NOTIFY_PATH, {}), 500, "NF_FAILOVER"), "the NF is not available, a notification: 500 and the cause NF_FAILOVER");
        }
        d.stop();
    }
    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, "  unavailable: nmbsf-mbs-us\n"), port, 20);
        check(up, "mbsf.unavailable nmbsf-mbs-us: the daemon starts");
        if (up) {
            check(problemWith(send(port, "GET", USER_SERVICE_PATH, {}), 500, "NF_SERVICE_FAILOVER"), "the service is not available, Nmbsf_MBSUserService: 500 and the cause NF_SERVICE_FAILOVER");
            check(reachedTheHandler(send(port, "GET", INGEST_PATH, {})), "the other service answers as before, Nmbsf_MBSUserDataIngestSession: the request reaches the API handler");
            check(reachedTheHandler(send(port, "POST", NOTIFY_PATH, {})), "a notification is answered as before");
        }
        d.stop();
    }
    {
        const unsigned port = freePort();
        Daemon d;
        const bool up = start(d, daemon_path, configuration(port, "  unavailable: nmbsf-mbs-nothing\n"), port, 10);
        check(!up, "mbsf.unavailable with a name that is no service of the MBSF: the daemon does not start");
        d.stop();
        check(contains(d.log(), "mbsf.unavailable") && contains(d.log(), "nmbsf-mbs-nothing"), "the log names the setting and the name that cannot be used");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
