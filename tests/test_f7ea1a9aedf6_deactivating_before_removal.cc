/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: an ACTIVE Distribution Session that the Application Provider destroys is DEACTIVATING first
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

/* Case f7ea1a9aedf6, the other half of the end date-time of the Ingest Session: an Ingest Session or a Distribution Session that the Application Provider destroys
 * earlier than the provisioned end date-time. The MBSF deleted the Distribution Session at the MBSTF and the MB-SMF at once, and the MBSTF was never deactivated
 * before it was released.
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “(or immediately if the MBS Distribution Session or its parent MBS User Data Ingest Session are destroyed by the MBS Application Provider earlier than the provisioned end date–time)”
 *
 * TS 26.502 V19.6.0 clause 4.6.1: “an MBS Distribution Session in the ACTIVE state shall transition into the DEACTIVATNG state and the deactivation procedure described in steps 4a to 4d inclusive shall be followed.”
 *
 * expiry::deactivatesBeforeRemoval() says which Distribution Sessions that applies to: the ones that are ACTIVE, that no release or establishment is under way for,
 * and that the MBSTF holds (there is nothing to deactivate at the MBSTF otherwise). The deactivation is then the one of the severe error (the announcement is
 * withdrawn, the MB-SMF is told it is not active, the MBSTF is deactivated), after which the release of the MBSTF and of the MB-SMF is the usual removal; it
 * happens as soon as the Application Provider's request is received, not at a later tick. The reading of the spelling DEACTIVATNG is that of DEACTIVATING. */

#include <cstdio>

#include "ExpiryRules.hh"

namespace expiry = com::fiveg_mag::ref_tools::mbsf::expiry;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

int main(int, char *[])
{
    CHECK(expiry::deactivatesBeforeRemoval(true, true, true), "an ACTIVE Distribution Session that the MBSTF holds is deactivated before it is removed");
    CHECK(!expiry::deactivatesBeforeRemoval(false, true, true), "one that is not ACTIVE has nothing to deactivate");
    CHECK(!expiry::deactivatesBeforeRemoval(true, false, true), "one that is being released or established is already taken care of by that");
    CHECK(!expiry::deactivatesBeforeRemoval(true, true, false), "one that the MBSTF does not hold has nothing to deactivate there");
    CHECK(!expiry::deactivatesBeforeRemoval(false, false, false), "and none of them is none");

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
