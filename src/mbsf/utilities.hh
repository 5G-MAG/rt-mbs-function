#ifndef _MBSF_UTILITIES_HH_
#define _MBSF_UTILITIES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Common utility functions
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
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <ctime>

#include "ogs-proto.h"

#include "common.hh"

MBSF_NAMESPACE_START

std::string trim_slashes(const std::string &path);

/* The value the tmgi field of a Session Description's mbs-servicetype attribute takes for a TMGI of the MB-SMF library (its PLMN as ogs_plmn_id_t, its MBS Service
   ID), or nullopt if mbs_service_id is not the six hexadecimal digits an MBS Service ID is, see announcementtmgi::tmgiDecimal() (AnnouncementTmgiRules.hh), which
   does the encoding.

   TS 26.517 V19.3.0 clause 6.2.2.2: "Octets 3 to 8 (MBS Service ID, MCC and MNC) shall be placed in the tmgi attribute of the MBS service type declaration line,
   and are encoded as a decimal number." */
std::optional<uint64_t> tmgi_announcement_value(const ogs_plmn_id_t &plmn, const std::string &mbs_service_id);

std::string time_point_to_http_datetime_str(const std::chrono::system_clock::time_point &datetime);
std::string time_point_to_iso8601_utc_str(const std::chrono::system_clock::time_point &datetime);
std::chrono::system_clock::time_point to_time_point_iso8601(const std::string &datetime);
std::string time_t_to_str(time_t time);

bool validate_mbr(const std::string &mbr);

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_TF_UTILITIES_HH_ */
