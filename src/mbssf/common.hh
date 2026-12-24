#ifndef _MBSSF_COMMON_HH_
#define _MBSSF_COMMON_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: common values and macros
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* The MBS Security Function (MBSSF) is a module of the MBSF, which may also be co-located with the MBSTF (TS 26.502 V19.6.0 clause 4.3.4A).
 * It is kept free of the Open5GS and OpenAPI headers of the MBSF so that its key management, its MIKEY messages and its MBS-10 protocol can
 * be tested, and used by an MBSTF that co-locates it, on their own. */

#include <cstdint>
#include <vector>

#define MBSSF_NAMESPACE com::fiveg_mag::ref_tools::mbssf
#define MBSSF_NAMESPACE_START namespace MBSSF_NAMESPACE {
#define MBSSF_NAMESPACE_STOP  }
#define MBSSF_NAMESPACE_USING using namespace MBSSF_NAMESPACE

MBSSF_NAMESPACE_START

/** A string of octets: a key, an identifier, or a message. */
using Bytes = std::vector<std::uint8_t>;

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_COMMON_HH_ */
