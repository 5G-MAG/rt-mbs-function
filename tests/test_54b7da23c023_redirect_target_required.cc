/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the redirection names the NF instance that the request goes to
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

/* Case 54b7da23c023, the NF instance of a redirection.
 *
 * TS 29.500 V19.7.1 clause 6.10.9.1: “When redirecting a request to a different NF instance (e.g. in a same NF set), the NF (service) instance ID of the target NF (service) instance towards which the request is redirected should be indicated in the 3gpp-Sbi-Target-Nf-Id header of the 307 Temporary Redirect or 308 Permanent Redirect response”
 *
 * TS 29.581 V19.3.0 clause 6.1.10: “If an MBSTF redirects a service request to a different MBSTF using an 307 Temporary Redirect or 308 Permanent Redirect status code, the identity of the new MBSTF towards which the service request is redirected shall be indicated in the 3gpp-Sbi-Target-Nf-Id header of the 307 Temporary Redirect or 308 Permanent Redirect response as specified in clause 6.10.9.1 of 3GPP TS 29.500 [4].”
 *
 * The MBSF follows the stricter of the two for its own redirections: an entry of mbsf.redirects names the NF instance (nfInstanceId, a UUID, and optionally the
 * nfServiceInstanceId), so that every redirection carries the header; a configuration with an entry that names none stops the MBSF at start. Before, the target was
 * optional and a redirection left the header out. */

#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "RedirectRules.hh"

namespace rd = com::fiveg_mag::ref_tools::mbsf::redirect;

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

static bool refused(const std::optional<std::string> &instance, const std::optional<std::string> &service_instance)
{
    try {
        rd::requiredTarget(instance, service_instance);
    } catch (const std::out_of_range &) {
        return true;
    }
    return false;
}

int main()
{
    const std::string instance("54804518-4191-46b3-955c-ac631f953ed8");
    const std::string service_instance("54804518-4191-4453-569c-ac631f74765c");

    check(refused(std::nullopt, std::nullopt), "an entry that names no NF instance is refused");
    check(refused(std::nullopt, service_instance), "an NF service instance without the NF instance is refused");
    check(refused(std::string("not-a-uuid"), std::nullopt), "an NF instance ID that is not a UUID is refused");
    check(refused(std::string("54804518-4191-46b3-955c-ac631f953ed"), std::nullopt), "an NF instance ID that is a character short is refused");
    check(refused(instance, std::string("xyz")), "an NF service instance ID that is not a UUID is refused");

    {
        const rd::TargetNf target = rd::requiredTarget(instance, std::nullopt);
        check(target.nfInstanceId == instance && !target.nfServiceInstanceId, "an NF instance alone is accepted");
        check(rd::formatTargetNfId(target) == "nfinst=" + instance, "and gives the header nfinst=<NF instance ID>");
    }
    {
        const rd::TargetNf target = rd::requiredTarget(instance, service_instance);
        check(target.nfServiceInstanceId && *target.nfServiceInstanceId == service_instance, "an NF service instance is kept with it");
        check(rd::formatTargetNfId(target) == "nfinst=" + instance + "; nfservinst=" + service_instance, "and gives the header with nfservinst");
    }

    /* every redirection of an entry made this way carries the header */
    {
        rd::Entry entry;
        entry.apiRoot = "http://127.0.0.59:7777";
        entry.status = 307;
        entry.target = rd::requiredTarget(instance, std::nullopt);
        const std::vector<rd::Entry> entries { entry };
        const std::optional<rd::Decision> decision = rd::decide(entries, "GET", "/nmbsf-mbs-ud-ingest/v1/mbs-user-data-ingest-sessions/1");
        check(decision && decision->targetNfIdHeader && *decision->targetNfIdHeader == "nfinst=" + instance, "the redirection carries the 3gpp-Sbi-Target-Nf-Id header");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
