/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the quoted values in the Binding Indication of the MBSTF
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
 * This is the part of it where the MBSF, as NF Service Consumer of the MBSTF, reads the 3gpp-Sbi-Binding header of a response: the header is a comma-delimited list of
 * Binding Indications, whose parameters are separated by semicolons, and the recovery time (the date has a comma in it) and the callback URI prefix are quoted strings.
 * A comma or a semicolon inside a quoted string is part of the string, it does not end the indication or the parameter.
 *
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: "This header contains a comma-delimited list of Binding Indications from an HTTP server for storage and subsequent use by an HTTP client (see clause 6.12)."
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “recoverytime = "recoverytime=" OWS DQUOTE date-time DQUOTE”
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “EXAMPLE 10: Service response with one binding indication applying to the session context with a recovery time stamp associated with the NF Set indicated in "nfset" in the binding indication and with the binding level set to "nfinstance": 3gpp-Sbi-Binding: bl=nf-instance; nfinst=54804518-4191-46b3-955c-ac631f953ed8; nfset=set1.smfset.5gc.mnc012.mcc345; recoverytime= "Tue, 04 Feb 2020 08:49:37 GMT"”
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “EXAMPLE 11: Service response with one binding indication applying to the session context with a recovery time stamp associated with the NF Instance included the binding indication and with the binding level set to nfserviceinstance: 3gpp-Sbi-Binding: bl=nfservice-instance; nfservinst=xyz; nfinst=54804518-4191-46b3-955c-ac631f953ed8; recoverytime= "Tue, 04 Feb 2020 08:49:37 GMT"”
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “EXAMPLE 18: Subscription request with a Callback URI containing a prefix "/abc":”
 * TS 29.500 V19.7.1 clause 5.2.3.2.6: “3gpp-Sbi-Binding: bl=nf-set; nfset=set1.nefset.5gc.mnc012.mcc345; servname=nnef-event-exposure; callback-uri-prefix="/abc"”
 *
 * The functions are the header only ones of BindingIndicationRules.hh. The quoted string is as HTTP has it (RFC 9110, section 5.6.4); a backslash in it escapes the next character. */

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
    const std::string date("\"Tue, 04 Feb 2020 08:49:37 GMT\"");
    const std::string nfinst("54804518-4191-46b3-955c-ac631f953ed8"), nfset("set1.smfset.5gc.mnc012.mcc345");

    /* the examples of the clause that have a recovery time */
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=" + nfinst + "; nfset=" + nfset + "; recoverytime= " + date), ("bl=nf-instance; nfinst=" + nfinst + "; nfset=" + nfset).c_str()),
          "Example 10: the recovery time with its comma is not in the Routing Binding Indication, the rest is");
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=xyz; nfinst=" + nfinst + "; recoverytime= " + date), ("bl=nfservice-instance; nfservinst=xyz; nfinst=" + nfinst).c_str()),
          "Example 11: the same for the binding to an NF service instance");

    /* what follows a quoted string with a comma in it belongs to the same indication */
    CHECK(same(bi::routingBindingFrom("bl=nfservice-instance; nfservinst=xyz; nfinst=" + nfinst + "; recoverytime= " + date + "; no-redundancy=true"), nullptr),
          "no-redundancy after the recovery time is read: the binding is exclusive and none is sent");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=a; scope=callback; recoverytime=" + date + ", bl=nf-instance; nfinst=i1; recoverytime=" + date),
               "bl=nf-instance; nfinst=i1"),
          "two indications, each with a recovery time: the indication that is for the resource is read whole");

    /* a semicolon in a quoted string does not end the parameter */
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=" + nfinst + "; nfset=" + nfset + "; callback-uri-prefix=\"/a;b\""), ("bl=nf-instance; nfinst=" + nfinst + "; nfset=" + nfset).c_str()),
          "a callback URI prefix with a semicolon in it is one parameter, which is left out");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=set1.nefset.5gc.mnc012.mcc345; servname=nnef-event-exposure; callback-uri-prefix=\"/abc\""),
               "bl=nf-set; nfset=set1.nefset.5gc.mnc012.mcc345; servname=nnef-event-exposure"),
          "Example 18: the callback URI prefix is not in the Routing Binding Indication");

    /* a comma in a quoted string does not start another indication */
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=a; scope=callback; callback-uri-prefix=\"/p, bl=nf-instance; nfinst=other; x=1\", bl=nf-instance; nfinst=i1"), "bl=nf-instance; nfinst=i1"),
          "text in a quoted string that looks like an indication is not one");
    CHECK(same(bi::routingBindingFrom("bl=nf-set; nfset=a; scope=callback; callback-uri-prefix=\"/a\\\", bl=nf-instance; nfinst=bad; x=\\\"\", bl=nf-instance; nfinst=i1"), "bl=nf-instance; nfinst=i1"),
          "an escaped quote does not end the quoted string");

    /* a quoted string that is not closed is the rest of the header, and the part before it is read */
    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=i1; recoverytime=\"Tue, 04 Feb"), "bl=nf-instance; nfinst=i1"), "a quoted string that is not closed does not stop the indication before it");

    CHECK(same(bi::routingBindingFrom("bl=nf-instance; nfinst=i1; callback-uri-prefix=\"/a\\"), "bl=nf-instance; nfinst=i1"), "a backslash that ends the header does not lose the indication");

    /* what the store holds over an answer with a recovery time and no-redundancy */
    const std::string session("5b0d0ad4-4ab6-4cf4-8e7c-2f7c1b2f0a11");
    bi::Store store;
    store.noteAnswer("POST", {"dist-sessions"}, "http://127.0.0.1:7777/nmbstf-distsession/v1/dist-sessions/" + session, 201, "bl=nf-set; nfset=set1.mbstfset.5gc.mnc012.mcc345");
    const std::string exclusive("bl=nfservice-instance; nfservinst=xyz; nfinst=" + nfinst + "; recoverytime= " + date + "; no-redundancy=true");
    store.noteAnswer("PATCH", {"dist-sessions", session}, "", 200, exclusive.c_str());
    CHECK(!store.routingBindingFor("dist-sessions/" + session), "the answer with the recovery time and no-redundancy ends the binding that was held");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}
