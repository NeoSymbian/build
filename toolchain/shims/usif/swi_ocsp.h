// SPDX-License-Identifier: Apache-2.0
// swi_ocsp.h -- OURS (not Symbian source), force-included into fshell's swi (docs apps/store.md ST9): SWI's
// <swi/msisuihandlers.h> names TOCSPOutcome from Symbian's <ocsp.h>, which the release lacks (<ocsp.h> finds
// OpenSSL's). swi only passes it by reference in a UI callback that NeoSymbian never calls.
#ifndef NEO_SWI_OCSP_H
#define NEO_SWI_OCSP_H
class TOCSPOutcome;
#endif
