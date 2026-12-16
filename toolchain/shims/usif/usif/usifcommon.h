// SPDX-License-Identifier: Apache-2.0
// usifcommon.h -- OURS (not Symbian source). Our variant .hrh defines SYMBIAN_UNIVERSAL_INSTALL_FRAMEWORK, so SWI's
// <swi/sisregistrysession.h> includes the Software Component Registry's <usif/usifcommon.h>, which the release doesn't
// have. Only the type that header names (RSisRegistrySession::GetComponentIdForUidL); the SCR itself isn't built.
#ifndef NEO_USIFCOMMON_H
#define NEO_USIFCOMMON_H
#include <e32def.h>

namespace Usif
	{
	typedef TInt TComponentId;
	// a component's SCOMO state (the writable registry's SetComponentStateL; ST9 serves reads only)
	enum TScomoState
		{
		EDeactivated = 0,
		EActivated = 1
		};
	}

#endif
