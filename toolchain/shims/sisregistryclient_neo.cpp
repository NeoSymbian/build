// SPDX-License-Identifier: Apache-2.0
// sisregistryclient_neo.cpp -- OURS (not Symbian source): the SIS registry client calls AppArc's SID checker
// (SWI's swisidchecker ECOM plug-in) makes, with the REAL sisregistryclient_v2U.def ordinal table.
//
// AppArc lists an app registered on a drive that is neither the system drive nor the ROM (E:) only if the checker
// finds its SID in the SIS registry. The 2010 client needs SWI's and the certificate stack (siscontroller, plan,
// securitymanager, swtypereginfo, ...), none of it built here. These send the 2010 requests (server, version and
// SIF opcodes as sisregistryclientserver.h) to SISREGSRV.EXE (NeoSymbian/store, docs apps/store.md "ST7 contracts"),
// which serves !SisRegistryServer from NEOINST's package records and is started here on demand, as the 2010 client
// started SisRegistryServer.exe. Every other export is the loud unimplemented-export stub until store ST9.
#include <e32std.h>
#include <f32file.h>
#include <swi/sisregistrysession.h>

namespace Swi
{

_LIT(KSisRegistryName, "!SisRegistryServer");
_LIT(KSisRegSrvExe, "sisregsrv.exe");
const TUid KSisRegSrvUid = {0xE0009003};
// TSisRegistryMessages with SYMBIAN_UNIVERSAL_INSTALL_FRAMEWORK
const TInt EIsSidPresent = 23;
const TInt ESidToFileName = 24;
const TInt KDefaultBufferSize = 2048;

static TInt StartSisRegistry()
	{
	RProcess server;
	TInt err = server.Create(KSisRegSrvExe, KNullDesC, TUidType(KNullUid, KNullUid, KSisRegSrvUid));
	if (err != KErrNone)
		{
		return err;
		}
	TRequestStatus stat;
	server.Rendezvous(stat);
	if (stat != KRequestPending)
		{
		server.Kill(KErrNone);
		}
	else
		{
		server.Resume();
		}
	User::WaitForRequest(stat);
	err = (server.ExitType() == EExitPanic) ? KErrGeneral : stat.Int();
	server.Close();
	return err;
	}

EXPORT_C TInt RSisRegistrySession::Connect()
	{
	TInt retry = 2;
	for (;;)
		{
		TInt err = CreateSession(KSisRegistryName, TVersion(1, 0, 0), 2);
		if ((err != KErrNotFound && err != KErrServerTerminated) || --retry == 0)
			{
			return err;
			}
		err = StartSisRegistry();
		if (err != KErrNone && err != KErrAlreadyExists)
			{
			return err;
			}
		}
	}

EXPORT_C TBool RSisRegistrySession::IsSidPresentL(TUid aSid)
	{
	TPckgC<TUid> sid(aSid);
	TPckgBuf<TBool> present;
	User::LeaveIfError(SendReceive(EIsSidPresent, TIpcArgs(&sid, &present)));
	return present();
	}

EXPORT_C void RSisRegistrySession::SidToFileNameL(TUid aSid, TDes& aFileName)
	{
	TPckgC<TUid> sid(aSid);
	HBufC* buffer = HBufC::NewLC(KDefaultBufferSize);
	TPtr ptr(buffer->Des());
	// -1: on any drive
	User::LeaveIfError(SendReceive(ESidToFileName, TIpcArgs(&sid, &ptr, -1)));
	aFileName.Copy(*buffer);
	CleanupStack::PopAndDestroy(buffer);
	}

EXPORT_C void RSisRegistrySession::SidToFileNameL(TUid aSid, TDes& aFileName, TDriveUnit aDrive)
	{
	TPckgC<TUid> sid(aSid);
	HBufC* buffer = HBufC::NewLC(KDefaultBufferSize);
	TPtr ptr(buffer->Des());
	User::LeaveIfError(SendReceive(ESidToFileName, TIpcArgs(&sid, &ptr, TInt(aDrive))));
	aFileName.Copy(*buffer);
	CleanupStack::PopAndDestroy(buffer);
	}

} // namespace Swi
