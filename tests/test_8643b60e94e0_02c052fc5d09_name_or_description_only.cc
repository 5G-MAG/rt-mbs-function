/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: an announcement of a service that has a name only or a description only
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Cases 8643b60e94e0 and 02c052fc5d09, the service names and the service descriptions of an MBS User Service Announcement.
 *
 * TS 26.502 V19.6.0 Table 4.5.7-1: “A set of distinguishing names for the MBS User Service, one per language.”
 *
 * TS 26.502 V19.6.0 Table 4.5.7-1: “A set of descriptions of the MBS User Service, one per language.”
 *
 * TS 29.580 V19.6.0 Table 6.1.6.2.3-1: “At least one of the "servName" attribute and the "servDescrip" attribute shall be included.”
 *
 * The announcement has one or more of each (Service names 1..*, Service descriptions 1..*) and the Application Provider need give one of the two per language, so the
 * specifications are not consistent with one another (a spec defect candidate). The MBSF works with both: an entry that gives a name only is announced with that name
 * as its description, and an entry that gives a description only is announced with it as its name, so that the announcement is complete in each language given. */

#include <cstdio>
#include <string>

#include "ServiceNameDescRules.hh"

namespace snd = com::fiveg_mag::ref_tools::mbsf::servicenamedesc;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) { g_pass++; } else { g_fail++; std::printf("FAIL: %s\n", what); }
}

int main()
{
    const snd::Entry both{std::string("Evening news"), std::string("The news of the evening")};
    check(snd::announcedName(both) == std::optional<std::string>("Evening news"), "both given: the name is the name");
    check(snd::announcedDescription(both) == std::optional<std::string>("The news of the evening"), "both given: the description is the description");

    const snd::Entry name_only{std::string("Evening news"), std::nullopt};
    check(snd::announcedName(name_only) == std::optional<std::string>("Evening news"), "name only: the name is the name");
    check(snd::announcedDescription(name_only) == std::optional<std::string>("Evening news"), "name only: the description is the name, so that the announcement has one");

    const snd::Entry description_only{std::nullopt, std::string("The news of the evening")};
    check(snd::announcedName(description_only) == std::optional<std::string>("The news of the evening"), "description only: the name is the description, so that the announcement has one");
    check(snd::announcedDescription(description_only) == std::optional<std::string>("The news of the evening"), "description only: the description is the description");

    const snd::Entry neither{std::nullopt, std::nullopt};
    check(!snd::announcedName(neither).has_value() && !snd::announcedDescription(neither).has_value(), "neither: nothing is announced (the request is refused before)");

    const snd::Entry empty_name{std::string(""), std::string("A description")};
    check(snd::announcedName(empty_name) == std::optional<std::string>(""), "an empty name that is given is the name given");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
