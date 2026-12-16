// SPDX-License-Identifier: Apache-2.0
// usif/sif/sifcommon.h -- OURS (not Symbian source): SWI's launcher headers name the Software Install Framework; the
// release has no USIF (see usif/scr/scr.h). Declarations only.
#ifndef NEO_USIF_SIFCOMMON_H
#define NEO_USIF_SIFCOMMON_H
#include <e32std.h>
#include <usif/usifcommon.h>

namespace Usif
	{
	class CComponentInfo;
	class COpaqueNamedParams;
	enum TInstallStatus
		{
		ENewComponent,
		EUpgrade,
		EAlreadyInstalled,
		ENewerVersionAlreadyInstalled,
		EInvalid
		};
	enum TAuthenticity
		{
		ENotAuthenticated,
		EAuthenticated
		};
	}

#endif
