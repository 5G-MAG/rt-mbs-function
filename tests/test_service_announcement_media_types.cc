/* The media type the MBSF gives a User Service Descriptions document.
 *
 * TS 26.517 V19.2.0 clause A.2.1: “The profiles parameter (see clause E.2.2) shall include a fully-qualified term identifier from the controlled vocabulary specified in clause C.2.”
 *
 * TS 26.517 V19.2.0 clause A.2.1: “The version parameter (see clause E.2.3) shall contain the value "Rel19" to indicate conformance with this version of the present document.”
 *
 * TS 26.517 V19.2.0 clause E.2.2: “The contents of this attribute shall conform to either the pro-simple or pro-fancy productions specified in section 4.5 of IETF RFC 6381.”
 *
 * The identifier of the baseline profile is a URN, whose colons are not token characters, so it cannot be a pro-simple production (an unencodedv); the parameter is the
 * pro-fancy profiles* with the identifier percent-encoded (an encodedv with the empty charset and language). */

#include "ConformanceProfileRules.hh"
#include "ServiceAnnouncementMediaTypes.hh"

#include <cstdio>
#include <cstring>
#include <string>

namespace cp = com::fiveg_mag::ref_tools::mbsf::conformanceprofile;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) { g_pass++; } else { g_fail++; std::printf("FAIL: %s\n", what); }
}

int main()
{
    check(std::strcmp(USER_SERVICE_DESCRIPTIONS_MIME_TYPE,
                      "application/3gpp-mbs-user-service-descriptions+json;profiles*=''urn%3A3GPP%3A26517%3A17%3Abaseline;version=\"Rel19\"") == 0,
          "the User Service Descriptions media type carries the baseline profile as a pro-fancy production, and version Rel19");
    check(std::string("''") + BASELINE_DISTRIBUTION_SESSION_PROFILE_ENCODED == cp::percentEncode(BASELINE_DISTRIBUTION_SESSION_PROFILE),
          "and the encoded profile is the percent-encoded form of the identifier of clause C.2");
    check(cp::encodedv(std::string("''") + BASELINE_DISTRIBUTION_SESSION_PROFILE_ENCODED), "which is an encodedv of RFC 6381 clause 4.5");
    check(std::strstr(USER_SERVICE_DESCRIPTIONS_MIME_TYPE, "Rel18") == nullptr, "and no longer Rel18");
    std::printf("%d checks, %d failed\n", g_pass + g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
