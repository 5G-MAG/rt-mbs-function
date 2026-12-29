/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the no-redundancy parameter of the Binding Indication of the MBSTF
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
 * 3gpp-Sbi-Routing-Binding header: when the Binding Indication says that the resource is exclusively bound to an NF service instance (no-redundancy), the requests that target
 * the resource carry no Routing Binding Indication at all, and the one that was held for the resource before is not sent any more.
 *
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “no-red-value = "true"”
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “- no-redundancy: it is a boolean set to true indicating that the resource is exclusively bound to the NF service instance identified in the binding indication. It may be present in a binding with any scope, i.e. "other-service", "subscription-events" or "callback", or with no scope parameter. When this parameter is present, the blvalue shall be set to "nfservice-instance", the nfservinst parameter shall be present and either the nfserviceset parameter or the nfinst parameter shall be present. The nfserviceset or nfinst parameter included in the binding indication shall only be used to identify the NF service instance and shall not be considered as a binding entity for reselection. The no-redundancy parameter shall only be signaled if the receiver of this information is known to support this parameter (see clause 6.12.1). Subsequently, when sending further requests targeting a resource with no-redundancy, the HTTP client shall not include any routing binding indication in the request message (to prevent the SCP from performing any reselection).”
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: "EXAMPLE 17: Service response with a binding indication applying to the resource context which is exclusively bound to a specific NF service instance."
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: "3gpp-Sbi-Binding: bl=nfservice-instance; nfservinst=xyz; nfinst=54804518-4191-46b3-955c-ac631f953ed8; no-redundancy=true"
 *
 * The header of Example 17 is read as the MBSF reads the header of a response of the MBSTF. The functions are the header only ones of BindingIndicationRules.hh.
 * For an indication of the resource that says no-redundancy but does not have the binding level and the parameters that the clause requires with it, the specification
 * says nothing; it is read as the exclusive binding that it says (implementation choice: a stale Routing Binding Indication is the one thing that must not be sent). */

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
    const std::string example17("bl=nfservice-instance; nfservinst=xyz; nfinst=54804518-4191-46b3-955c-ac631f953ed8; no-redundancy=true");
    const std::string redundant("bl=nfservice-instance; nfservinst=xyz; nfinst=54804518-4191-46b3-955c-ac631f953ed8");

    /* the reading of the header */
    CHECK(same(bi::routingBindingFrom(example17), nullptr), "Example 17: no Routing Binding Indication is made of a binding that is exclusive to an NF service instance");
    CHECK(same(bi::routingBindingFrom(redundant), redundant.c_str()), "the same binding without no-redundancy is sent back as it is");
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=xyz; nfserviceset=setxyz.snnsmf-pdusession.nfi54804518-4191-46b3-955c-ac631f953ed8.5gc.mnc012.mcc345; no-redundancy=true"), nullptr),
          "the nfserviceset instead of the nfinst identifies the NF service instance, and the binding is exclusive as well");
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=xyz; nfinst=i1; no-redundancy=false"), "bl=nfservice-instance; nfservinst=xyz; nfinst=i1"),
          "a value other than true is not the boolean set to true, the binding is as any other (the ABNF allows true only)");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=other; scope=callback, " + example17), nullptr),
          "the indication that is for the resource is the one that counts, after one for callbacks");
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=xyz; nfinst=i1; scope=other-service; no-redundancy=true"), nullptr),
          "an exclusive binding for other services is no binding for the resource (no routing binding is made of it)");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=set1; no-redundancy=true"), nullptr), "an indication that says no-redundancy without the level that the clause requires is read as exclusive (implementation choice)");

    /* what is kept for the resource, and so what the next request carries */
    const std::string session("5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11"), other("0c3c1d0e-6a9b-4b61-9d0e-6b7a86a7d5f4");
    const std::string location("http://127.0.0.1:7777/nmbstf-distsession/v1/dist-sessions/" + session);
    bi::Store store;
    store.noteAnswer("POST", {"dist-sessions"}, location, 201, "bl=nf-set; nfset=set1.mbstfset.5gc.mnc012.mcc345");
    CHECK(store.routingBindingFor("dist-sessions/" + session) == std::optional<std::string>("bl=nf-set; nfset=set1.mbstfset.5gc.mnc012.mcc345"), "the binding of the creation is kept");
    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 200, example17.c_str());
    CHECK(!store.routingBindingFor("dist-sessions/" + session), "an answer that makes the resource exclusive to an NF service instance ends the binding that was held: the next request carries none");
    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 200, nullptr);
    CHECK(!store.routingBindingFor("dist-sessions/" + session), "and an answer with no Binding Indication does not bring it back");
    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 204, redundant.c_str());
    CHECK(store.routingBindingFor("dist-sessions/" + session) == std::optional<std::string>(redundant), "an answer with a binding that is not exclusive makes it a resource that is sent with a binding again");

    store.noteAnswer("POST", {"dist-sessions"}, "http://127.0.0.1:7777/nmbstf-distsession/v1/dist-sessions/" + other, 201, example17.c_str());
    CHECK(!store.routingBindingFor("dist-sessions/" + other), "a resource that is exclusive from its creation has no binding held");
    CHECK(store.size() == 1, "and nothing else is kept for it");

    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 400, example17.c_str());
    CHECK(store.routingBindingFor("dist-sessions/" + session) == std::optional<std::string>(redundant), "the exclusive binding of an answer that is an error is not used: the one held stays");
    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 200, "bl=nfservice-instance; nfservinst=xyz; nfinst=i1; scope=other-service; no-redundancy=true");
    CHECK(store.routingBindingFor("dist-sessions/" + session) == std::optional<std::string>(redundant), "an indication for other services does not end the binding of the resource");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
