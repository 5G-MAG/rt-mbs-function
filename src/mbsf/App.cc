/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Main app entry point
 ******************************************************************************
 * Copyright: (C)2025 British Broadcasting Corporation
 * Author(s): David Waring <david.waring2@bbc.co.uk>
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

#include "ogs-core.h"

#include <stdexcept>

#include "common.hh"
#include "Context.hh"
#include "mbsf-version.h"
#include "MBSFEventHandler.hh"
#include "MBSFNetworkFunction.hh"
#include "NfServerHeaderRules.hh"
#include "Open5GSFSM.hh"
#include "Open5GSEvent.hh"
#include "Open5GSSockAddr.hh"
#include "openapi/api/IndividualMBSUserServiceDocumentApi-info.h"
#include "openapi/api/IndividualMBSUserDataIngestSessionDocumentApi-info.h"

#include "App.hh"

MBSF_NAMESPACE_USING;

static App *self = nullptr;
static EventHandler *event_handler = nullptr;

extern "C" int app_initialize(const char *const argv[])
{
    if (!self) {
        try {
            self = new App(argv);
            self->initialise();
            event_handler = new MBSFEventHandler();
            self->registerEventHandler(event_handler);
            self->startEventHandler();
        } catch (std::exception &err) {
            ogs_error("Fatal error: %s", err.what());
            return OGS_ERROR;
        }
        return OGS_OK;
    }

    ogs_error("Attempt to initalise the application whilst already initialised");

    return OGS_ERROR;
}

extern "C" void app_terminate(void)
{
    if (event_handler) {
        self->registerEventHandler(nullptr);
        delete event_handler;
        event_handler = nullptr;
    }

    if (self) {
        delete self;
        self = nullptr;
        return;
    }

    ogs_error("Attempt to terminate when application whilst in a non-initialised state");

    return;
}

MBSF_NAMESPACE_START

App::App(const char *const argv[])
    :m_app()     // initialise logging first
    ,m_context() // initialise logging first
    ,m_appMetadata(MBSF_NAME, MBSF_VERSION, "")
{
    initialise_logging();

    m_app.reset(new MBSFNetworkFunction());
    m_app->initialise();
    m_context.reset(new Context());

    m_app->configureLoggingDomain();
}

void App::initialise()
{
    static const char serviceName[] = NMBSF_MBS_US_API_NAME;
    static const char supportedFeatures[] = "0";
    static const char apiVersion[] = NMBSF_MBS_US_API_VERSION;

    static const char userDataIngestSessionServiceName[] = NMBSF_MBS_UD_INGEST_API_NAME;
    static const char userDataIngestSessionSupportedFeatures[] = "1";
    static const char userDataIngestSessionApiVersion[] = NMBSF_MBS_UD_INGEST_API_VERSION;

    if (!m_app->sbiParseConfig("mbsf")) {
        throw std::runtime_error("Open5GS parse SBI configuration failed!");
    }

    if (!m_context->parseConfig()) {
        throw std::runtime_error("Unable to load MBSF configuration!");
    }

    std::vector<std::shared_ptr<Open5GSSockAddr> > addrs(m_context->MBSFUserServicesAddresses());
    m_app->addNFService(serviceName, supportedFeatures, apiVersion, addrs, std::optional<int> {m_context->capacity.activeUserServicesSoftLimit});

    std::vector<std::shared_ptr<Open5GSSockAddr> > ingest_session_addrs(m_context->MBSFUserDataIngestSessionAddresses());
    m_app->addNFService(userDataIngestSessionServiceName, userDataIngestSessionSupportedFeatures, userDataIngestSessionApiVersion, ingest_session_addrs, std::optional<int> {m_context->capacity.activeDistributionSessionsSoftLimit});

    std::string nf_name("MBSF-");
    nf_name += m_app->serverName();
    m_appMetadata.serverName(nf_name);
    /* The answers of the layers below the API handlers name the same product. */
    nfserverheader::product(nf_name);

    if (!m_app->sbiOpen()) {
        throw std::runtime_error("Open SBI servers failed!");
    }
}

void App::startEventHandler()
{
    if (!m_app->startEventHandler()) {
        throw std::runtime_error("Unable to start event processing thread!");
    }
}

App::~App()
{
    m_context.reset();
    m_app.reset();
}

const App &App::self()
{
    if (!::self) {
        throw std::runtime_error("Application is not initialised!");
    }
    return *::self;
}

EventHandler *App::registerEventHandler(EventHandler *event_handler)
{
    EventHandler *old = m_eventHandler;
    m_eventHandler = event_handler;
    return old;
}

Open5GSYamlDocument App::configDocument() const
{
    return m_app->configFileDocument();
}

int App::queuePush(const std::shared_ptr<Open5GSEvent> &event) const
{
   return m_app->pushEvent(event);

}


void App::dispatchEvent(Open5GSFSM &fsm, Open5GSEvent &event) const
{
    if (m_eventHandler) {
        m_eventHandler->dispatch(fsm, event);
    }
}

const NfServer::AppMetadata &App::mbsfAppMetadata() const
{
    return m_appMetadata;
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
