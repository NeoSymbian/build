// SPDX-License-Identifier: Apache-2.0
// neonetprt.cpp -- NEONET.PRT: ESOCK's KAfInet protocol module (TCP, UDP, the host resolver) over NeoNet 1.2, the
// phone's IP stack in NEONET.EXE (docs hardware/wifi.md W5a, modem.md C10). Addresses are KAfInet or KAfInet6
// TInetAddrs, as TCPIP6 takes them (P.I.P.S. opens AF_INET6 sockets on KAfInet); an IPv4-mapped one is IPv4, the rest
// go to NeoNet as 1.2 IPv6 endpoints. No TCPIP6, no NIF: every socket call becomes a NeoNet call
// through NEONET.DLL, and ESOCK's own connection stack is NEOTIER.DLL's always-up one. The module runs in ESOCK's
// IP data thread, so nothing here blocks: each waiting NeoNet call is an active object (CNeoOp) whose completion
// becomes an MSocketNotify up-call. A socket's waiting calls are cancelled by closing its NeoNet socket (NEONET then
// completes them with KErrCancel).
#include "neonetprt.h"

// ---- addresses
// a NeoNet address (4 bytes for IPv4, 16 for ENeoNetV6) as a TInetAddr
static TInetAddr InetAddr(TUint aFamily, const TUint8* aIp, TUint aPort)
	{
	if (aFamily != ENeoNetV6)
		return TInetAddr(NeoNetIp(TPtrC8(aIp, 4)), aPort);
	TIp6Addr ip;
	Mem::Copy(ip.u.iAddr8, aIp, 16);
	return TInetAddr(ip, aPort);
	}

// an IPv6 address that isn't IPv4 in IPv6 clothes (TInetAddr::Address() gives those as IPv4)
static TBool IsIp6(const TInetAddr& aAddr)
	{
	return aAddr.Family() == KAfInet6 && !aAddr.IsV4Mapped() && !aAddr.IsV4Compat();
	}

// aAddr as a NeoNet endpoint: the 1.1 form for IPv4 (any NeoNet takes it), the 1.2 form for IPv6
static void ToEndpoint(const TInetAddr& aAddr, TDes8& aOut)
	{
	if (IsIp6(aAddr))
		NeoNetEndpoint6(aOut, ENeoNetV6, TPtrC8(aAddr.Ip6Address().u.iAddr8, 16), aAddr.Port());
	else
		NeoNetEndpoint(aOut, aAddr.Address(), aAddr.Port());
	}

// an endpoint NEONET wrote (either form); unspecified if it isn't one
static TInetAddr FromEndpoint(const TDesC8& aEp)
	{
	TUint family = NeoNetEndpointFamily(aEp);
	return family == ENeoNetAny ? TInetAddr() : InetAddr(family, NeoNetEndpointAddr(aEp).Ptr(), NeoNetEndpointPort(aEp));
	}

// the cellular link's IPv6 address (STATUS6), if it holds one
static TBool CellIp6(const RNeoNet& aNet, TInetAddr& aAddr)
	{
	TBuf8<KNeoNetStatus6Size> st;
	if (aNet.Status6(st) != KErrNone || st.Length() < KNeoNetStatus6Size || st[0] != 1 || st[1] != 1)
		return EFalse;
	aAddr = InetAddr(ENeoNetV6, st.Ptr() + 4, aAddr.Port());
	return ETrue;
	}

// ---- the session
CNeoSession* CNeoSession::NewL()
	{
	CNeoSession* s = new (ELeave) CNeoSession;
	CleanupStack::PushL(s);
	User::LeaveIfError(s->iNet.Connect());
	CleanupStack::Pop(s);
	s->iRefs = 1;
	return s;
	}

// ---- one waiting call
CNeoOp::CNeoOp(CNeoSap& aSap, TKind aKind) : CActive(EPriorityStandard), iSap(aSap), iKind(aKind)
	{
	CActiveScheduler::Add(this);
	}

void CNeoOp::RunL()
	{
	iSap.Done(iKind, iStatus.Int());
	}

void CNeoOp::DoCancel()
	{
	iSap.Cancelled(iKind);
	}

// ---- a socket
CNeoSap* CNeoSap::NewL(TUint aSockType, CNeoSession* aSession)
	{
	CNeoSap* s = new (ELeave) CNeoSap(aSockType);
	CleanupStack::PushL(s);
	s->ConstructL(aSession);
	CleanupStack::Pop(s);
	return s;
	}

CNeoSap::CNeoSap(TUint aSockType) : iSockType(aSockType), iId(-1), iRxPtr(NULL, 0), iTxPtr(NULL, 0)
	{
	}

void CNeoSap::ConstructL(CNeoSession* aSession)
	{
	if (aSession)
		(iSession = aSession)->Open();							// an accepted connection: the listener's session
	else
		iSession = CNeoSession::NewL();
	iRx = HBufC8::NewL(KNeoNetMaxIo);
	iRxPtr.Set(iRx->Des());
	iTx = HBufC8::NewL(KNeoNetMaxIo);
	iTxPtr.Set(iTx->Des());
	iConnectOp = new (ELeave) CNeoOp(*this, CNeoOp::EConnect);
	iRecvOp = new (ELeave) CNeoOp(*this, CNeoOp::ERecv);
	iSendOp = new (ELeave) CNeoOp(*this, CNeoOp::ESend);
	iAcceptOp = new (ELeave) CNeoOp(*this, CNeoOp::EAccept);
	iLocal.SetFamily(KAfInet);
	iRemote.SetFamily(KAfInet);
	}

CNeoSap::~CNeoSap()
	{
	delete iConnectOp;										// each cancels its call first
	delete iRecvOp;
	delete iSendOp;
	delete iAcceptOp;
	CloseSocket();
	if (iSession)
		iSession->Close();
	delete iRx;
	delete iTx;
	}

void CNeoSap::CloseSocket()
	{
	if (iId >= 0)
		{
		iSession->iNet.CloseSocket(iId);
		iId = -1;
		}
	}

// a cancelled call: make NEONET answer it (KErrCancel), so CActive::Cancel's wait ends
void CNeoSap::Cancelled(CNeoOp::TKind aKind)
	{
	if (aKind == CNeoOp::EConnect)
		iSession->iNet.Close();								// no id yet: the session goes, and its waits with it
	else
		CloseSocket();
	}

// ESOCK starts a SAP once a socket sits on it. An accepted connection gets its notifier earlier, while it waits on
// the listener's queue with no socket above (its shim would fault on an up-call), so it receives from the start but
// what came before is announced only now
void CNeoSap::Start()
	{
	iStarted = ETrue;
	if (iSocket && iPendingError != KErrNone)
		iSocket->Error(iPendingError, MSocketNotify::EErrorRecv);
	else if (iSocket && iRxReady)
		iSocket->NewData(Stream() ? iRxPtr.Length() - iRxPos : 1);
	else if (iSocket && iEof)
		iSocket->NewData(KNewDataEndofData);
	iPendingError = KErrNone;
	StartRecv();
	}

// an unbound address is the one of the interface the socket uses: the cellular IPv6 address for an IPv6 peer, or no
// peer on a KAfInet6 socket (only cellular has IPv6), else the active bearer's IPv4 address (STATUS)
void CNeoSap::LocalName(TSockAddr& aAddr) const
	{
	TInetAddr a(iLocal);
	if (a.IsUnspecified() && iSession->iNet.Handle())
		{
		TBuf8<KNeoNetStatusSize> st;
		if (IsIp6(iRemote) || (iRemote.IsUnspecified() && iLocal.Family() == KAfInet6))
			CellIp6(iSession->iNet, a);
		else if (iSession->iNet.Status(st) == KErrNone && st.Length() >= KNeoNetStatusSize && st[1] == ENeoNetUp)
			a.SetAddress(NeoNetIp(st.Mid(4, 4)));
		}
	aAddr = a;
	}

TInt CNeoSap::SetLocalName(TSockAddr& aAddr)
	{
	iLocal = aAddr;
	return !Stream() && iId < 0 ? OpenUdp() : KErrNone;		// a datagram socket binds now
	}

void CNeoSap::RemName(TSockAddr& aAddr) const
	{
	aAddr = iRemote;
	}

TInt CNeoSap::SetRemName(TSockAddr& aAddr)
	{
	iRemote = aAddr;
	return KErrNone;
	}

TInt CNeoSap::GetOption(TUint /*aLevel*/, TUint /*aName*/, TDes8& /*aOption*/) const
	{
	return KErrNotSupported;
	}

// shortcut: options are accepted and ignored (NeoNet has none yet); apps that set TCP_NODELAY and the like go on
TInt CNeoSap::SetOption(TUint /*aLevel*/, TUint /*aName*/, const TDesC8& /*aOption*/)
	{
	return KErrNone;
	}

void CNeoSap::Ioctl(TUint /*aLevel*/, TUint /*aName*/, TDes8* /*aOption*/)
	{
	iSocket->Error(KErrNotSupported, MSocketNotify::EErrorIoctl);
	}

void CNeoSap::CancelIoctl(TUint /*aLevel*/, TUint /*aName*/)
	{
	}

TInt CNeoSap::OpenUdp()
	{
	TInt r = iSession->iNet.UdpOpen(iLocal.Port());
	if (r < 0)
		return r;
	iId = r;
	StartRecv();
	return KErrNone;
	}

void CNeoSap::AutoBind()
	{
	if (!Stream() && iId < 0)
		OpenUdp();
	}

void CNeoSap::ActiveOpen()
	{
	if (!Stream())												// a "connected" datagram socket: a default peer
		{
		TInt r = iId < 0 ? OpenUdp() : KErrNone;
		if (r != KErrNone)
			{
			iSocket->Error(r, MSocketNotify::EErrorConnect);
			return;
			}
		iConnected = ETrue;
		iSocket->ConnectComplete();
		return;
		}
	if (IsIp6(iRemote))
		{
		iIp6.Copy(iRemote.Ip6Address().u.iAddr8, 16);
		iSession->iNet.TcpConnect6(iIp6, iRemote.Port(), iConnectOp->Status());
		}
	else
		iSession->iNet.TcpConnect(iRemote.Address(), iRemote.Port(), iConnectOp->Status());
	iConnectOp->Go();
	}

void CNeoSap::ActiveOpen(const TDesC8& /*aConnectionData*/)
	{
	ActiveOpen();
	}

TInt CNeoSap::PassiveOpen(TUint /*aQueSize*/)
	{
	if (!Stream())
		return KErrNotSupported;
	// shortcut: one waiting connection (NeoNet's backlog)
	TInt r;
	if (iLocal.Port() == 0)
		{
		// bound to port 0 (std, Tokio: bind then listen): an ephemeral port below NeoNet's own (49152 up, for its
		// outgoing connections), the next one while NeoNet says it is in use; getsockname reports it
		const TUint KFirst = 32768, KCount = 16384;
		TUint port = KFirst + User::FastCounter() % KCount;
		TInt tries = 64;
		while ((r = iSession->iNet.TcpListen(port)) == KErrInUse && --tries > 0)
			port = KFirst + (port - KFirst + 1) % KCount;
		if (r >= 0)
			iLocal.SetPort(port);
		}
	else
		r = iSession->iNet.TcpListen(iLocal.Port());
	if (r < 0)
		return r;
	iId = r;
	iSession->iNet.Accept(iId, iPeer, iAcceptOp->Status());
	iAcceptOp->Go();
	return KErrNone;
	}

TInt CNeoSap::PassiveOpen(TUint aQueSize, const TDesC8& /*aConnectionData*/)
	{
	return PassiveOpen(aQueSize);
	}

void CNeoSap::Shutdown(TCloseType aOption)
	{
	iConnectOp->Cancel();
	iAcceptOp->Cancel();
	iRecvOp->Cancel();
	iRxReady = EFalse;
	if (aOption != EStopOutput && aOption != EImmediate && iSendOp->IsActive())
		{
		iClosing = ETrue;										// the queued bytes go first (Done ESend closes)
		return;
		}
	iSendOp->Cancel();
	CloseSocket();
	if (aOption != EImmediate)
		iSocket->CanClose();
	}

void CNeoSap::Shutdown(TCloseType aOption, const TDesC8& /*aDisconnectionData*/)
	{
	Shutdown(aOption);
	}

TUint CNeoSap::Write(const TDesC8& aDesc, TUint /*aOptions*/, TSockAddr* aAddr)
	{
	if (iSendOp->IsActive() || iClosing)
		return 0;												// CanSend follows once NEONET took the last write
	TInt n = Min(aDesc.Length(), KNeoNetMaxIo);
	if (Stream())
		{
		if (!iConnected || iId < 0)
			return 0;
		iTxPtr.Copy(aDesc.Left(n));
		iTxPos = 0;
		StartSend();
		return n;
		}
	if (iId < 0)
		{
		TInt r = OpenUdp();
		if (r != KErrNone)
			{
			iSocket->Error(r, MSocketNotify::EErrorSend);
			return 0;
			}
		}
	TInetAddr to(aAddr ? TInetAddr(*aAddr) : iRemote);
	iTxPtr.Copy(aDesc.Left(n));
	ToEndpoint(to, iTo);
	iSession->iNet.SendTo(iId, iTxPtr, iTo, iSendOp->Status());
	iSendOp->Go();
	return aDesc.Length();										// a datagram: all or nothing
	}

void CNeoSap::StartSend()
	{
	iTxRest.Set(iTxPtr.Mid(iTxPos));
	iSession->iNet.Send(iId, iTxRest, iSendOp->Status());
	iSendOp->Go();
	}

void CNeoSap::StartRecv()
	{
	if (iId < 0 || iRecvOp->IsActive() || iRxReady || !(iConnected || !Stream()))
		return;
	iRxPtr.Zero();
	iRxPos = 0;
	if (Stream())
		iSession->iNet.Recv(iId, iRxPtr, iRecvOp->Status());
	else
		iSession->iNet.RecvFrom(iId, iRxPtr, iPeer, iRecvOp->Status());
	iRecvOp->Go();
	}

void CNeoSap::GetData(TDes8& aDesc, TUint /*aOptions*/, TSockAddr* aAddr)
	{
	if (!iRxReady)
		{
		aDesc.Zero();
		return;
		}
	if (Stream())
		{
		// ESOCK sets the length it wants (at most what NewData announced) and we fill that much in place, as
		// commsfw's ipc.prt does; a zero length asks for what fits
		TInt avail = iRxPtr.Length() - iRxPos;
		TInt n = Min(aDesc.Length() ? aDesc.Length() : aDesc.MaxLength(), avail);
		Mem::Copy(const_cast<TUint8*>(aDesc.Ptr()), iRxPtr.Ptr() + iRxPos, n);
		aDesc.SetLength(n);
		iRxPos += n;
		if (iRxPos < iRxPtr.Length())
			return;
		}
	else
		{
		aDesc.Copy(iRxPtr.Left(Min(aDesc.MaxLength(), iRxPtr.Length())));	// the rest of the datagram is lost
		if (aAddr)
			*aAddr = FromEndpoint(iPeer);
		}
	iRxReady = EFalse;
	StartRecv();
	}

void CNeoSap::Done(CNeoOp::TKind aKind, TInt aResult)
	{
	switch (aKind)
		{
	case CNeoOp::EConnect:
		if (aResult < 0)
			{
			iSocket->Error(aResult, MSocketNotify::EErrorConnect);
			return;
			}
		iId = aResult;
		iConnected = ETrue;
		iSocket->ConnectComplete();
		StartRecv();
		return;
	case CNeoOp::EAccept:
		{
		if (aResult < 0)
			{
			iSocket->Error(aResult, MSocketNotify::EErrorConnect);
			return;
			}
		CNeoSap* conn = NULL;
		TRAPD(r, conn = CNeoSap::NewL(KSockStream, iSession));
		if (r != KErrNone)
			{
			iSession->iNet.CloseSocket(aResult);
			iSocket->Error(r, MSocketNotify::EErrorConnect);
			return;
			}
		conn->iId = aResult;
		conn->iConnected = ETrue;
		conn->iLocal = iLocal;
		conn->iRemote = FromEndpoint(iPeer);
		iSession->iNet.Accept(iId, iPeer, iAcceptOp->Status());		// the next one
		iAcceptOp->Go();
		conn->StartRecv();
		iSocket->ConnectComplete(*conn);							// ESOCK owns it now
		return;
		}
	case CNeoOp::ERecv:
		if (aResult == KErrCancel)
			return;
		if (Stream() && aResult == 0)
			iEof = ETrue;											// the peer closed
		else if (aResult >= 0)
			iRxReady = ETrue;
		else if (aResult == KErrOverflow && !Stream())
			{
			StartRecv();											// a datagram too big for us: dropped
			return;
			}
		if (!iSocket || !iStarted)
			{
			if (aResult < 0)
				iPendingError = aResult;
			return;													// Start announces it
			}
		if (aResult < 0)
			iSocket->Error(aResult, MSocketNotify::EErrorRecv);
		else if (iEof)
			iSocket->NewData(KNewDataEndofData);
		else
			iSocket->NewData(Stream() ? aResult : 1);
		return;
	case CNeoOp::ESend:
		if (aResult < 0)
			{
			if (aResult != KErrCancel)
				iSocket->Error(aResult, MSocketNotify::EErrorSend);
			return;
			}
		if (Stream() && (iTxPos += aResult) < iTxPtr.Length())
			{
			StartSend();											// NEONET took part of it: the rest
			return;
			}
		iTxPtr.Zero();
		if (iClosing)
			{
			CloseSocket();
			iSocket->CanClose();
			return;
			}
		iSocket->CanSend();
		return;
		}
	}

TInt CNeoSap::SecurityCheck(MProvdSecurityChecker* /*aChecker*/)
	{
	return KErrNone;
	}

// ---- the resolver
CNeoResolver* CNeoResolver::NewL()
	{
	CNeoResolver* r = new (ELeave) CNeoResolver;
	CleanupStack::PushL(r);
	r->iOp = new (ELeave) COp(*r);
	CleanupStack::Pop(r);
	return r;
	}

CNeoResolver::~CNeoResolver()
	{
	delete iOp;
	iNet.Close();
	}

// The family asked for is the record's: KAfInet (A), KAfInet6 (AAAA), or none (P.I.P.S.: either, IPv4 first). Next()
// after an IPv4 answer to "either" gives the IPv6 address when the cellular link holds one (AI_ADDRCONFIG's rule), so
// getaddrinfo lists both; otherwise one answer is all.
void CNeoResolver::GetByName(TNameRecord& aName)
	{
	iQuery = &aName;
	iName.Copy(aName.iName.Left(iName.MaxLength()));
	TInt r = iNet.Handle() ? KErrNone : iNet.Connect();
	TInt family;
	TInetAddr ip6;
	if (iName == iAnswered && iLast.CmpAddr(TInetAddr::Cast(aName.iAddr)))
		{
		iAnswered.Zero();										// Next()
		if (r == KErrNone && !(iAnyFamily && iLast.Family() == KAfInet && CellIp6(iNet, ip6)))
			r = KErrNotFound;
		family = ENeoNetV6;
		}
	else
		{
		TUint want = aName.iAddr.Family();
		family = want == KAfInet6 ? ENeoNetV6 : want == KAfInet ? ENeoNetV4 : ENeoNetAny;
		iAnyFamily = family == ENeoNetAny;
		}
	if (r != KErrNone)
		{
		iNotify->QueryComplete(r);
		return;
		}
	iAddr.Zero();
	iNet.Resolve(iName, iAddr, family, iOp->Status());
	iOp->Go();
	}

// a 1.2 NEONET answers {family, address[16]}, a 1.1 one 4 bytes of IPv4
void CNeoResolver::Resolved(TInt aResult)
	{
	TUint family = iAddr.Length() == 4 ? ENeoNetV4 : iAddr.Length() == KNeoNetAddrSize ? iAddr[0] : ENeoNetAny;
	if (aResult == KErrNone && (family == ENeoNetV4 || family == ENeoNetV6))
		{
		iLast = InetAddr(family, iAddr.Ptr() + (iAddr.Length() == 4 ? 0 : 1), 0);
		iQuery->iAddr = iLast;
		iAnswered = iName;
		}
	else if (aResult == KErrNone)
		aResult = KErrNotFound;
	iNotify->QueryComplete(aResult);
	}

void CNeoResolver::GetByAddress(TNameRecord& /*aName*/)
	{
	iNotify->QueryComplete(KErrNotSupported);				// shortcut: no reverse lookups in NeoNet
	}

void CNeoResolver::SetHostName(TDes& aNameBuf)
	{
	iHostName = aNameBuf.Left(iHostName.MaxLength());
	}

void CNeoResolver::GetHostName(TDes& aNameBuf)
	{
	_LIT(KDefault, "neosymbian");
	aNameBuf = (iHostName.Length() ? TPtrC(iHostName) : TPtrC(KDefault)).Left(aNameBuf.MaxLength());
	}

void CNeoResolver::CancelCurrentOperation()
	{
	iOp->Cancel();
	}

TInt CNeoResolver::SecurityCheck(MProvdSecurityChecker* /*aChecker*/)
	{
	return KErrNone;
	}

// ---- the protocols and the family
static void Describe(TServerProtocolDesc& aDesc, TUint aSockType)
	{
	TBool tcp = aSockType == KSockStream;
	_LIT(KTcp, "tcp");
	_LIT(KUdp, "udp");
	aDesc.iName = tcp ? KTcp() : KUdp();
	aDesc.iAddrFamily = KAfInet;
	aDesc.iSockType = aSockType;
	aDesc.iProtocol = tcp ? KProtocolInetTcp : KProtocolInetUdp;
	aDesc.iVersion = TVersion(1, 0, 0);
	aDesc.iByteOrder = EBigEndian;
	aDesc.iServiceInfo = tcp ? (KSIStreamBased | KSIInOrder | KSIReliable | KSIGracefulClose)
		: (KSIConnectionLess | KSIDatagram | KSIGracefulClose);
	aDesc.iNamingServices = KNSNameResolution;					// RHostResolver opens on either
	aDesc.iSecurity = KSocketNoSecurity;
	aDesc.iMessageSize = tcp ? KSocketMessageSizeIsStream : 4096;	// NeoNet's UDP buffer
	aDesc.iServiceTypeInfo = ESocketSupport | ECantProcessMBufChains;
	aDesc.iNumSockets = KUnlimitedSockets;
	}

CServProviderBase* CNeoProtocol::NewSAPL(TUint aSockType)
	{
	return CNeoSap::NewL(aSockType);
	}

CHostResolvProvdBase* CNeoProtocol::NewHostResolverL()
	{
	return CNeoResolver::NewL();
	}

void CNeoProtocol::Identify(TServerProtocolDesc* aDesc) const
	{
	Describe(*aDesc, iSockType);
	}

CProtocolBase* CNeoFamily::NewProtocolL(TUint aSockType, TUint /*aProtocol*/)
	{
	return new (ELeave) CNeoProtocol(aSockType);
	}

TUint CNeoFamily::ProtocolList(TServerProtocolDesc*& aList)
	{
	aList = new TServerProtocolDesc[2];							// index 1 = tcp, 2 = udp (ip.neonet.esk)
	if (!aList)
		return 0;
	Describe(aList[0], KSockStream);
	Describe(aList[1], KSockDatagram);
	return 2;
	}

// ordinal 1: ESOCK's entry point into a protocol module
extern "C"
	{
	IMPORT_C CProtocolFamilyBase* InstallNeoNet();
	EXPORT_C CProtocolFamilyBase* InstallNeoNet()
		{
		return new CNeoFamily;
		}
	}
