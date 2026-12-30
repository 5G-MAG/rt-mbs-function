/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the radio frequencies that the MBSF looks up with the MBS FSA identifier, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Case 5a0f6bf2249a. Covers Context::nrFrequenciesFor(), which gives the radio frequencies that the announcement of a Broadcast MBS Distribution Session carries
 * as its nrParameters. The MBSF has no OAM interface to interrogate, so the frequencies are the ones that the operator configured (mbsf.nrParameters), and the
 * value of the mbsFSAId property is the key that picks them. An entry that names no FSA identifier is the default for a session that names none, or none that is
 * listed.
 *
 * TS 26.517 V19.3.0 clause 5.2.9: "NOTE 2: The radio frequencies may be obtained by interrogating the OAM using the value of the mbsFSAId property as a lookup key."
 *
 * The entries are put into a real Context, in place of a whole configuration, by ContextTestAccess. */

#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "Context.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;

MBSF_NAMESPACE_START
struct ContextTestAccess {
    static void addNrFrequency(Context &context, const std::optional<std::string> &fsa_id, int32_t band, int32_t arfcn)
    {
        Context::NrFrequency entry;
        entry.mbsFSAId = fsa_id;
        entry.freqBandIndicator = band;
        entry.aRFCNValue = arfcn;
        context.m_nrFrequencies.push_back(entry);
    }
};
MBSF_NAMESPACE_STOP

/* Link seam, not test behaviour: Context.o refers to the rest of the MBSF, which refers to App (in the executable, not in libmbsf), a singleton that parses a
 * whole mbsf.yaml and opens the SBI sockets, and so is not constructed here. These members are never called on the path that this test takes; if one were, the
 * test would stop with abort(). */
#include "App.hh"
MBSF_NAMESPACE_START
const App &App::self() { std::fprintf(stderr, "App::self() reached\n"); std::abort(); }
const NfServer::AppMetadata &App::mbsfAppMetadata() const { std::abort(); }
int App::queuePush(const std::shared_ptr<Open5GSEvent> &) const { std::abort(); }
void App::dispatchEvent(Open5GSFSM &, Open5GSEvent &) const { std::abort(); }
Open5GSYamlDocument App::configDocument() const { std::abort(); }
MBSF_NAMESPACE_STOP

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

/* The band and the ARFCN of each entry that was found, in the order found, as "band/arfcn". */
static std::string listed(const std::vector<Context::NrFrequency> &found)
{
    std::string text;
    for (const auto &e : found) {
        if (!text.empty()) text += " ";
        text += std::to_string(e.freqBandIndicator) + "/" + std::to_string(e.aRFCNValue);
    }
    return text;
}

int main()
{
    Context context;
    ContextTestAccess::addNrFrequency(context, std::optional<std::string>("A1B2C3"), 78, 633334);
    ContextTestAccess::addNrFrequency(context, std::optional<std::string>("A1B2C3"), 79, 700000);
    ContextTestAccess::addNrFrequency(context, std::optional<std::string>("D4E5F6"), 28, 156810);
    ContextTestAccess::addNrFrequency(context, std::nullopt, 1, 422000);

    {
        const std::string found(listed(context.nrFrequenciesFor(std::optional<std::string>("A1B2C3"))));
        check(found == "78/633334 79/700000", "5a0f6bf2249a the frequencies of an FSA identifier are the ones listed for it, and only those (got " + found + ")");
    }
    {
        const std::string found(listed(context.nrFrequenciesFor(std::optional<std::string>("D4E5F6"))));
        check(found == "28/156810", "5a0f6bf2249a another FSA identifier has its own frequency (got " + found + ")");
    }
    {
        const std::string found(listed(context.nrFrequenciesFor(std::optional<std::string>("FFFFFF"))));
        check(found == "1/422000", "5a0f6bf2249a an FSA identifier that is not listed has the default entry, the one that names none (got " + found + ")");
    }
    {
        const std::string found(listed(context.nrFrequenciesFor(std::nullopt)));
        check(found == "1/422000", "5a0f6bf2249a a session that names no FSA identifier has the default entry (got " + found + ")");
    }

    Context without_default;
    ContextTestAccess::addNrFrequency(without_default, std::optional<std::string>("A1B2C3"), 78, 633334);
    {
        const std::string found(listed(without_default.nrFrequenciesFor(std::optional<std::string>("FFFFFF"))));
        check(found.empty(), "5a0f6bf2249a with no default entry an FSA identifier that is not listed has no frequency (got " + found + ")");
    }
    {
        const std::string found(listed(without_default.nrFrequenciesFor(std::nullopt)));
        check(found.empty(), "5a0f6bf2249a with no default entry a session that names no FSA identifier has no frequency (got " + found + ")");
    }

    Context empty;
    check(empty.nrFrequenciesFor(std::optional<std::string>("A1B2C3")).empty(), "5a0f6bf2249a with nothing configured there is no frequency to announce");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
