#ifndef _MBS_F_TEST_APP_CONTEXT_SUPPORT_HH_
#define _MBS_F_TEST_APP_CONTEXT_SUPPORT_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: tests: an App whose Context is the default one
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

/* What the tests share that run code of the MBSF that reads App::self().context(): the App singleton is the program of the daemon (it parses mbsf.yaml and
 * opens the SBI sockets), so the test defines the singleton itself with a Context that has the defaults of the daemon, and sets the members of the Context
 * that the test needs before it runs the code. The event queue and the dispatch of the App are not stood up: if the code under test reached one, the test
 * would stop with abort().
 *
 * Include this header once, in the one source file of the test, after the includes of the code under test. */

#include <cstdio>
#include <cstdlib>
#include <memory>

#include "App.hh"
#include "Context.hh"

MBSF_NAMESPACE_START
App::App(const char *const []) : m_app(nullptr), m_context(new Context()), m_appMetadata("mbsf", "1.0.0", "MBSF"), m_eventHandler(nullptr) {}
App::~App() {}
const App &App::self() { static App app(nullptr); return app; }
const NfServer::AppMetadata &App::mbsfAppMetadata() const { return m_appMetadata; }
int App::queuePush(const std::shared_ptr<Open5GSEvent> &) const { std::fprintf(stderr, "App::queuePush() reached\n"); std::abort(); }
void App::dispatchEvent(Open5GSFSM &, Open5GSEvent &) const { std::fprintf(stderr, "App::dispatchEvent() reached\n"); std::abort(); }
Open5GSYamlDocument App::configDocument() const { std::fprintf(stderr, "App::configDocument() reached\n"); std::abort(); }
MBSF_NAMESPACE_STOP

#endif /* _MBS_F_TEST_APP_CONTEXT_SUPPORT_HH_ */
