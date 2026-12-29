/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the term identifiers of conformance profiles
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Cases 9180cb58f712 and a13f3bde3451, the term identifier of a conformance profile.
 *
 * TS 26.517 V19.3.0 clause 12.2: “The term identifiers in the controlled vocabulary shall conform to either the pro-simple or pro-fancy productions specified in clause 4.5 of IETF RFC 6381 [29], without the enclosing DQUOTE characters, i.e. only the unencodedv or encodedv productions respectively.”
 *
 * TS 26.517 V19.3.0 clause 12.2: “Profile identifiers defined in the present document shall be URNs conforming to IETF RFC 8141 [27].”
 *
 * TS 26.517 V19.3.0 clause 12.2: “Externally defined conformance profiles may use profile identifiers that are URNs conforming to IETF RFC 8141 [27] or URLs conforming to IETF RFC 3986 [34].”
 *
 * TS 26.517 V19.3.0 clause 12.2: “When a URL is used, it should also contain a date specifier in the form YYYY-MM.”
 *
 * The MBSF checks the identifiers that the operator lists (mbsf.conformanceProfiles) with validTermIdentifier(): a URN or a URL, and writable as an encodedv. A URN or a URL
 * cannot be an unencodedv as it stands, since the colon and the slash are not token characters, so it is checked in the encodedv form (percentEncode()). That the baseline
 * identifier of clause C.2 is not an unencodedv as written is a spec defect candidate. */

#include <cstdio>
#include <string>
#include <vector>

#include "ConformanceProfileRules.hh"

namespace cp = com::fiveg_mag::ref_tools::mbsf::conformanceprofile;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) { g_pass++; } else { g_fail++; std::printf("FAIL: %s\n", what); }
}

int main()
{
    /* the vocabulary of the present document */
    check(cp::validTermIdentifier(cp::baseline()), "7ad7949d325d the baseline profile identifier of the present document is a term identifier");
    check(cp::isUrn(cp::baseline()), "7ad7949d325d and a URN");

    /* URNs, RFC 8141 */
    check(cp::isUrn("urn:3GPP:26517:17:baseline"), "urn with the namespace identifier 3GPP");
    check(cp::isUrn("URN:Example:a-b"), "the word urn and the namespace identifier are case-insensitive");
    check(cp::isUrn("urn:example:a/b/c"), "slashes in the namespace specific string");
    check(cp::isUrn("urn:example:a%2Fb"), "a percent-encoded octet");
    check(cp::isUrn("urn:example:a?+r=1?=q=2#f"), "r-component, q-component and f-component");
    check(!cp::isUrn("urn:x:a"), "a namespace identifier of one character is too short");
    check(!cp::isUrn("urn:-ab:a"), "a namespace identifier does not start with a hyphen");
    check(!cp::isUrn("urn:ab-:a"), "or end with one");
    check(!cp::isUrn("urn:" + std::string(33, 'a') + ":x"), "or have more than 32 characters");
    check(!cp::isUrn("urn:example:"), "the namespace specific string is not empty");
    check(!cp::isUrn("urn:example:/a"), "and does not start with a slash");
    check(!cp::isUrn("urn:example:a b"), "a space is not allowed");
    check(!cp::isUrn("urn:example:a%2"), "a percent sign needs two hexadecimal digits");
    check(!cp::isUrn("urn:example"), "a URN has a namespace specific string");
    check(!cp::isUrn("http://example.com/a"), "a URL is no URN");

    /* URLs, RFC 3986 */
    check(cp::isUrl("https://example.com/profiles/2026-01/basic"), "an https URL");
    check(cp::isUrl("http://example.com/p?x=1#top"), "a query and a fragment");
    check(!cp::isUrl("urn:example:a"), "a URN is no URL");
    check(!cp::isUrl("example.com/profile"), "a URL has a scheme");
    check(!cp::isUrl("https:///profile"), "an http URL has a host");
    check(!cp::isUrl("https://example.com/a b"), "a space is not allowed");
    check(!cp::isUrl("https://example.com/a#b#c"), "one fragment at most");
    check(!cp::isUrl("1http://example.com"), "the scheme starts with a letter");
    check(cp::hasDateSpecifier("https://example.com/profiles/2026-01/basic"), "the date specifier YYYY-MM");
    check(!cp::hasDateSpecifier("https://example.com/profiles/basic"), "no date specifier");
    check(!cp::hasDateSpecifier("https://example.com/profiles/2026-13/basic"), "a month of 13 is none");
    check(!cp::hasDateSpecifier("https://example.com/120260-011"), "digits around it make it another number");

    /* the productions of RFC 6381 clause 4.5 */
    check(cp::unencodedv("baseline"), "unencodedv: one id-simple");
    check(cp::unencodedv("a,b-c,d_e"), "unencodedv: a list of them");
    check(!cp::unencodedv("urn:3GPP:26517:17:baseline"), "unencodedv: the colon is a tspecial, so a URN is none");
    check(!cp::unencodedv("a,,b"), "unencodedv: an empty element");
    check(!cp::unencodedv(""), "unencodedv: nothing");
    check(!cp::unencodedv("a b"), "unencodedv: a space");
    check(cp::encodedv("UTF-8'en'a%20b"), "encodedv: charset, language and an encoded octet");
    check(cp::encodedv("''abc.def"), "encodedv: charset and language left out, dot-separated elements");
    check(cp::encodedv("''abc,def"), "encodedv: a list");
    check(!cp::encodedv("abc"), "encodedv: the apostrophes are needed");
    check(!cp::encodedv("''abc..def"), "encodedv: an empty element between dots");
    check(!cp::encodedv("''.abc"), "encodedv: a leading dot");
    check(!cp::encodedv("''abc."), "encodedv: a trailing dot");
    check(!cp::encodedv("''a:b"), "encodedv: a colon has to be percent-encoded");
    check(!cp::encodedv("''a%2"), "encodedv: a truncated octet");
    check(!cp::encodedv("''a%2f"), "encodedv: the hexadecimal digits are capitals");
    check(!cp::encodedv("''"), "encodedv: nothing after the apostrophes");
    check(cp::percentEncode("urn:3GPP:26517:17:baseline") == "''urn%3A3GPP%3A26517%3A17%3Abaseline", "a URN percent-encoded");
    check(cp::encodedv(cp::percentEncode("urn:3GPP:26517:17:baseline")), "and that is an encodedv");

    /* the identifier as a whole */
    check(cp::validTermIdentifier("urn:ietf:params:example:profile-1"), "an external URN");
    check(cp::validTermIdentifier("https://example.com/profiles/2026-01/basic"), "an external URL");
    check(!cp::validTermIdentifier("baseline"), "a word is neither a URN nor a URL");
    check(!cp::validTermIdentifier("urn:example:a..b"), "an empty element between two dots cannot be written as an encodedv");
    check(!cp::validTermIdentifier(""), "nothing");
    check(!cp::validTermIdentifier("https://example.com/a b"), "a space");

    /* what is listed */
    const std::vector<std::string> configured{"urn:3GPP:26517:17:baseline", "not a profile", "https://example.com/p/2026-02", "urn:3GPP:26517:17:baseline"};
    const auto listed = cp::listed(configured);
    check(listed.size() == 2 && listed[0] == "urn:3GPP:26517:17:baseline" && listed[1] == "https://example.com/p/2026-02", "listed(): the term identifiers, in order, once each");

    /* The percent-encoded form of the profiles* parameter and the identifier itself name the same profile, and both are taken as input */
    check(cp::fromEncodedv("''urn%3A3GPP%3A26517%3A17%3Abaseline") == std::optional<std::string>("urn:3GPP:26517:17:baseline"), "the encodedv of the baseline profile is decoded");
    check(cp::fromEncodedv("UTF-8''urn%3A3GPP%3A26517%3A17%3Abaseline") == std::optional<std::string>("urn:3GPP:26517:17:baseline"), "also with the charset UTF-8");
    check(!cp::fromEncodedv("ISO-8859-1''urn%3A3GPP%3A26517%3A17%3Abaseline").has_value(), "another charset is not taken");
    check(!cp::fromEncodedv("urn%3A3GPP").has_value(), "an identifier without the two apostrophes is no encodedv");
    check(!cp::fromEncodedv("''a%3A1,b%3A2").has_value(), "and a list is not one identifier");
    check(cp::canonical("urn:3GPP:26517:17:baseline") == std::optional<std::string>("urn:3GPP:26517:17:baseline"), "the URN itself is the identifier");
    check(cp::canonical("''urn%3A3GPP%3A26517%3A17%3Abaseline") == std::optional<std::string>("urn:3GPP:26517:17:baseline"), "and so is its percent-encoded form");
    check(cp::canonical(cp::percentEncode("https://profiles.example.org/2026-01/high?x=1")) == std::optional<std::string>("https://profiles.example.org/2026-01/high?x=1"), "a URL is taken back from its percent-encoded form");
    check(!cp::canonical("''not%20a%20urn").has_value() && !cp::canonical("baseline").has_value(), "what is no URN or URL is none in either form");
    check(cp::validTermIdentifier("''urn%3A3GPP%3A26517%3A17%3Abaseline") && !cp::validTermIdentifier("''urn%3a3GPP"), "the percent-encoded form is a term identifier, with capitals in the octets as the clause has them");
    const std::vector<std::string> mixed{"''urn%3Aexample%3Aa", "urn:example:a", "urn:example:b"};
    check(cp::listed(mixed) == (std::vector<std::string>{"urn:example:a", "urn:example:b"}), "a list of both forms gives the identifiers once each, as URNs");
    using Profiles = std::optional<std::vector<std::optional<std::string>>>;
    const Profiles listed_profiles{std::vector<std::optional<std::string>>{std::string("urn:3GPP:26517:17:baseline"), std::string("urn:example:a")}};
    check(cp::conforms(listed_profiles, "''urn%3Aexample%3Aa") && cp::conforms(listed_profiles, "urn:example:a"), "a client that asks in either form finds the profile");
    check(!cp::conforms(listed_profiles, "''urn%3Aexample%3Ab"), "and one that is not listed is not found in either");
    check(cp::conforms(Profiles{}, "''urn%3A3GPP%3A26517%3A17%3Abaseline"), "a description without profiles conforms to the baseline in the encoded form too");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
