// SPDX-License-Identifier: Apache-2.0
// usif/scr/scr.h -- OURS (not Symbian source): the release has no USIF, but SWI's headers name the Software Component
// Registry under SYMBIAN_UNIVERSAL_INSTALL_FRAMEWORK. Only what the SIS registry client and fshell's swi compile
// against (docs apps/store.md ST9): declarations, no SCR. A call into the SCR falls to the unimplemented stub.
#ifndef NEO_USIF_SCR_H
#define NEO_USIF_SCR_H
#include <e32std.h>
#include <f32file.h>
#include <usif/usifcommon.h>

namespace Usif
	{
	class RSoftwareComponentRegistry;
	class CPropertyEntry;
	class CComponentEntry;
	class CVersionedComponentId;
	enum TScrComponentOperationType
		{
		EScrCompInstall = 0,
		EScrCompUpgrade,
		EScrCompHidden
		};
	const TLanguage KUnspecifiedLocale = TLanguage(0);
	}

#endif
