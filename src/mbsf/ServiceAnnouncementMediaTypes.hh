#ifndef MBSF_SERVICE_ANNOUNCEMENT_MEDIA_TYPES_HH
#define MBSF_SERVICE_ANNOUNCEMENT_MEDIA_TYPES_HH
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: service announcement media types
 ******************************************************************************
 * License: 5G-MAG Public License v1
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://drive.google.com/file/d/1cinCiA778IErENZ3JN52VFW-1ffHpx7Z/view
 */

/* The User Service Descriptions media type and the parameters TS 26.517 annex A.2.1 requires with
   it.

   The two announcement documents carry different version values, and that is the specification's
   own wording rather than an oversight here: TS 26.517 V19.2.0 annex A.2.1 states "The version parameter (see
   clause E.2.3) shall contain the value "Rel19" to indicate conformance with this version of the present
   document" for these descriptions, while the object manifest's own annex states "Rel17", its schema not
   having been revised.

   The profile is the one clause 12.4 names for the Baseline MBS Distribution Session Profile,
   spelled with 17 in its third field also in the Release 19 document. */
#define USER_SERVICE_DESCRIPTIONS_MEDIA_TYPE "application/3gpp-mbs-user-service-descriptions+json"
#define BASELINE_DISTRIBUTION_SESSION_PROFILE "urn:3GPP:26517:17:baseline"
/* The profiles parameter is a pro-simple or a pro-fancy production of RFC 6381 clause 4.5 (TS 26.517 annex E.2.2). A URN has colons, which are not token characters, so
   it is not an unencodedv, and the parameter is the pro-fancy profiles* with the identifier percent-encoded (an encodedv with the empty charset and language). */
#define BASELINE_DISTRIBUTION_SESSION_PROFILE_ENCODED "urn%3A3GPP%3A26517%3A17%3Abaseline"
#define USER_SERVICE_DESCRIPTIONS_MIME_TYPE \
    USER_SERVICE_DESCRIPTIONS_MEDIA_TYPE ";profiles*=''" BASELINE_DISTRIBUTION_SESSION_PROFILE_ENCODED ";version=\"Rel19\""

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* MBSF_SERVICE_ANNOUNCEMENT_MEDIA_TYPES_HH */
