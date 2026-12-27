/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Application Service Description class
 ******************************************************************************
 * Copyright: (C)2025 British Broadcasting Corporation
 * Author(s): Dev Audsin <dev.audsin@bbc.co.uk>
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

// Open5GS includes
#include "ogs-app.h"
#include "ogs-sbi.h"

// standard Posix library includes
#include <stdlib.h>
#include <stdio.h>

// standard template library includes
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

// App header includes
#include "common.hh"
#include "App.hh"
#include "Context.hh"
#include "openapi/model/ApplicationServiceDescription.h"

// Header include for this class
#include "ApplicationServiceDesc.hh"
#include "ApplicationServiceEntryPointRules.hh"

using fiveg_mag_reftools::CJson;
using reftools::mbsf::ApplicationServiceDescription;
using fiveg_mag_reftools::ModelException;

MBSF_NAMESPACE_START

ApplicationServiceDesc::ApplicationServiceDesc(CJson &json, bool as_request)
    :m_applicationServiceDescription(new ApplicationServiceDescription(json, as_request))
{
}

ApplicationServiceDesc::ApplicationServiceDesc(const std::shared_ptr<reftools::mbsf::ApplicationServiceDescription> &application_service_description)
    :m_applicationServiceDescription(application_service_description)
{
}

ApplicationServiceDesc::ApplicationServiceDesc(const std::string &entry_point_locator,
                                               const std::optional<std::string> &content_type)
    :m_applicationServiceDescription(new ApplicationServiceDescription())
{
    /* The format is the one given or the one that the MBSF knows for the extension of the document, not one of the types the host has registered; a document
       of a format that is not known is no entry point, and it is the caller that leaves it out.
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.6A. */
    const std::optional<std::string> type = content_type ? content_type : entrypoint::contentType(entry_point_locator);
    if (!type) throw std::invalid_argument("no content type is known for the Application Service Entry Point document " + entry_point_locator);
    m_applicationServiceDescription->setEntryPointLocator(entry_point_locator);
    m_applicationServiceDescription->setContentType(*type);
}

CJson ApplicationServiceDesc::json(bool as_request = false) const
{
    return m_applicationServiceDescription->toJSON(as_request);
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

