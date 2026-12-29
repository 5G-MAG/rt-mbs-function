/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the backupnf parameter of the Binding Indication of the MBSTF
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

/* Case dd7eba51b822, the mandatory HTTP custom headers of TS 29.500 that the MBSF supports (TS 29.580 V19.6.0 clause 6.1.2.3 points at clause 5.2.3.2 of TS 29.500).
 * This is the part of it where the MBSF, as NF Service Consumer of the MBSTF, stores the Binding Indication of a response and sends it back as the
 * 3gpp-Sbi-Routing-Binding header: the backupnf parameter is one of the parameters of both headers, and so it is stored and sent back with the rest.
 *
 * TS 29.500 V19.7.1 clause 6.12.2: "The NF Service Consumer shall store the Binding Indication received from the NF Service Producer and include it in a 3gpp-Sbi-Routing-Binding header in subsequent related service requests targeting the NF Service Resource. The NF Service Consumer or the SCP shall use this information for selecting or reselecting an NF Service Producer which has access to the NF Service Resource context, for direct or indirect communication respectively, as specified in clause 6.3.1.0 of TS 23.501 [3]."
 * TS 29.500 V19.7.1 clause 5.2.3.2.5: “parametername = "nfinst" / "nfset" / "nfservinst" / "nfserviceset" / "servname" / "backupamfinst" / "backupnf"”
 * TS 29.500 V19.7.1 clause 5.2.3.2.5: "- for the definition and encoding of the backupnf see clause 5.2.3.2.6."
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “parametername = "nfinst" / "nfset" / "nfservinst" / "nfserviceset" / "servname" / "scope" / "backupamfinst" / "backupnf"”
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: "- backupnf: indicates the backup NF service instance identifier and/or the backup NF identifier as defined in clause 5.2.2.2.2 or in TS 29.510 [8], which shall be used when preferred binding entity is not reachable if supported."
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “EXAMPLE 12: Service response with one binding indication applying to the resource context pertaining to a group identified by "54804518-4191-46b3-955c-ac631f953ed1" together with a backup nf: 3gpp-Sbi-Binding: bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed0; nfset=set1.smfset.5gc.mnc012.mcc345; backupnf=54804519-4191-46b3-955c-ac631f953ed2; groupid=54804518-4191-46b3-955c-ac631f953ed1”
 *
 * The header of Example 12 is read as the MBSF reads the header of a response of the MBSTF; the groupid is for the Binding Indication only and is not in the
 * Routing Binding Indication, the backupnf is in both. The functions are the header only ones of BindingIndicationRules.hh. */

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "BindingIndicationRules.hh"

namespace bi = com::fiveg_mag::ref_tools::mbsf::bindingindication;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static bool same(const std::optional<std::string> &value, const char *expected)
{
    return expected ? (value && *value == expected) : !value;
}

int main()
{
    const std::string example12("bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed0; nfset=set1.smfset.5gc.mnc012.mcc345; backupnf=54804519-4191-46b3-955c-ac631f953ed2; groupid=54804518-4191-46b3-955c-ac631f953ed1");

    CHECK(same(bi::routingBindingFrom(example12),
               "bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed0; nfset=set1.smfset.5gc.mnc012.mcc345; backupnf=54804519-4191-46b3-955c-ac631f953ed2"),
          "Example 12: the backupnf is in the Routing Binding Indication, after the parameters that come before it, and the groupid is not");
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=i1; backupnf=b1"), "bl=nf-instance; nfinst=i1; backupnf=b1"), "a backupnf next to the nfinst");
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=i1; backupnf=b1; backupamfinst=a1"), "bl=nf-instance; nfinst=i1; backupnf=b1; backupamfinst=a1"),
          "the backupnf and the backupamfinst, in the order they come");
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=s1; nfserviceset=ss1; backupnf=b1"), "bl=nfservice-instance; nfservinst=s1; nfserviceset=ss1; backupnf=b1"),
          "a backupnf of an NF service instance binding");
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=i1; backupnf=b 1"), nullptr), "a backupnf that is no token makes the indication unusable, as any parameter of the header does");

    /* what is kept for the resource, and so what the next request carries */
    const std::string session("5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11");
    bi::Store store;
    store.noteAnswer("POST", {"dist-sessions"}, "http://127.0.0.1:7777/nmbstf-distsession/v1/dist-sessions/" + session, 201, example12.c_str());
    CHECK(store.routingBindingFor("dist-sessions/" + session) ==
              std::optional<std::string>("bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed0; nfset=set1.smfset.5gc.mnc012.mcc345; backupnf=54804519-4191-46b3-955c-ac631f953ed2"),
          "the Binding Indication of the answer that creates the resource is kept with its backupnf for the requests that target the resource");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
