// SPDX-License-Identifier: Apache-2.0
// neonet.h -- NEONET.DLL: the C++ client of NeoNet 1.2, the phone's IP stack over Wi-Fi and cellular (NEONET.EXE, docs
// hardware/wifi.md W5/W7, modem.md C10),
// for 2010-style C++ programs and ESOCK's neonet.prt. One RNeoNet session serves any number of sockets; a socket is
// a small id owned by the session (closed with it). Every call maps 1:1 onto a NeoNet op (neolink crates/net
// proto.rs). The waiting ops complete their TRequestStatus with a count, an id or an error; closing a socket
// completes its waiting ops with KErrCancel, closing the session cancels everything.
#ifndef NEONET_H
#define NEONET_H

#include <e32std.h>

// The network's state (RNeoNet::Status): {version 1, state, prefix, bearer (1.2; 0 before), ip[4], gateway[4], dns1[4],
// dns2[4]}; the IPv4 fields are the bearer's.
const TInt KNeoNetStatusSize = 20;
enum TNeoNetState { ENeoNetDown = 0, ENeoNetConfiguring = 1, ENeoNetUp = 2 };
enum TNeoNetBearer { ENeoNetBearerNone = 0, ENeoNetBearerWifi = 1, ENeoNetBearerCellular = 2 };
// (1.2) The cellular link's IPv6 address (RNeoNet::Status6): {version 1, up 0|1, prefix, 0, ip[16], gateway[16],
// dns1[16], dns2[16]}.
const TInt KNeoNetStatus6Size = 68;
// An IPv4 address and port as NeoNet 1.1 carries it: {ip[4], port big-endian[2]}.
const TInt KNeoNetEndpointSize = 6;
typedef TBuf8<KNeoNetEndpointSize> TNeoNetEndpoint;
// (1.2) Address families: an address's and an endpoint's first byte, Resolve's aFamily (ENeoNetAny: IPv4 preferred).
enum TNeoNetFamily { ENeoNetAny = 0, ENeoNetV4 = 4, ENeoNetV6 = 6 };
// (1.2) An address with its family, as Resolve answers: {family, addr[16]} (IPv4 in the first 4 bytes, the rest 0).
const TInt KNeoNetAddrSize = 17;
typedef TBuf8<KNeoNetAddrSize> TNeoNetAddr;
// (1.2) An endpoint with its family: {family, port big-endian[2], addr[16]} (IPv4 in the first 4 bytes). SendTo takes
// either form; RecvFrom and Accept write this form into a buffer that holds it, else the 6-byte form (IPv4 only).
const TInt KNeoNetEndpoint6Size = 19;
typedef TBuf8<KNeoNetEndpoint6Size> TNeoNetEndpoint6;
// Bytes one Send/Recv/SendTo/RecvFrom moves at most.
const TInt KNeoNetMaxIo = 8192;

// An IPv4 address as a number (192.168.3.1 = 0xC0A80301) from 4 bytes, and an endpoint's parts.
inline TUint32 NeoNetIp(const TDesC8& aIp4)
	{ return (TUint32)aIp4[0] << 24 | (TUint32)aIp4[1] << 16 | (TUint32)aIp4[2] << 8 | aIp4[3]; }
inline TUint NeoNetPort(const TDesC8& aEndpoint) { return (TUint)aEndpoint[4] << 8 | aEndpoint[5]; }
inline void NeoNetEndpoint(TDes8& aOut, TUint32 aIp, TUint aPort)
	{
	aOut.SetLength(KNeoNetEndpointSize);
	aOut[0] = (TUint8)(aIp >> 24); aOut[1] = (TUint8)(aIp >> 16); aOut[2] = (TUint8)(aIp >> 8); aOut[3] = (TUint8)aIp;
	aOut[4] = (TUint8)(aPort >> 8); aOut[5] = (TUint8)aPort;
	}
// (1.2) aAddr's address (4 bytes for ENeoNetV4, 16 for ENeoNetV6) and aPort as a 19-byte endpoint
inline void NeoNetEndpoint6(TDes8& aOut, TUint aFamily, const TDesC8& aAddr, TUint aPort)
	{
	aOut.FillZ(KNeoNetEndpoint6Size);
	aOut[0] = (TUint8)aFamily; aOut[1] = (TUint8)(aPort >> 8); aOut[2] = (TUint8)aPort;
	Mem::Copy(&aOut[3], aAddr.Ptr(), Min(aAddr.Length(), 16));
	}
// (1.2) the family of an endpoint of either form: ENeoNetV4, ENeoNetV6, or ENeoNetAny for no valid endpoint. Only for
// a valid one: its port, and its address (4 bytes for IPv4, 16 for IPv6)
inline TUint NeoNetEndpointFamily(const TDesC8& aEp)
	{
	if (aEp.Length() == KNeoNetEndpointSize)
		return ENeoNetV4;
	return aEp.Length() == KNeoNetEndpoint6Size && (aEp[0] == ENeoNetV4 || aEp[0] == ENeoNetV6) ? aEp[0] : ENeoNetAny;
	}
inline TUint NeoNetEndpointPort(const TDesC8& aEp)
	{ return aEp.Length() == KNeoNetEndpointSize ? NeoNetPort(aEp) : (TUint)aEp[1] << 8 | aEp[2]; }
inline TPtrC8 NeoNetEndpointAddr(const TDesC8& aEp)
	{ return aEp.Length() == KNeoNetEndpointSize ? aEp.Left(4) : aEp.Mid(3, aEp[0] == ENeoNetV6 ? 16 : 4); }

class RNeoNet : public RSessionBase
	{
public:
	// KErrNotFound until NEONET.EXE runs (SYSSTART starts it at boot)
	IMPORT_C TInt Connect();
	// the state and the bearer's IPv4 lease into aStatus (>= KNeoNetStatusSize); never waits
	IMPORT_C TInt Status(TDes8& aStatus) const;
	// (1.2) the cellular IPv6 address into aStatus6 (>= KNeoNetStatus6Size); never waits (KErrNotSupported: a 1.1 server)
	IMPORT_C TInt Status6(TDes8& aStatus6) const;
	// the IPv4 address of aName (a host name or a dotted address) into aIp (4 bytes), by DNS
	IMPORT_C void Resolve(const TDesC8& aName, TDes8& aIp, TRequestStatus& aStatus) const;
	// (1.2) an address of aName of aFamily (TNeoNetFamily) into aAddr (KNeoNetAddrSize); a 1.1 server writes 4 bytes of
	// IPv4 instead
	IMPORT_C void Resolve(const TDesC8& aName, TDes8& aAddr, TInt aFamily, TRequestStatus& aStatus) const;
	// a TCP connection to aIp:aPort: completes with its socket id once established (KErrCouldNotConnect, KErrNotReady
	// without an address)
	IMPORT_C void TcpConnect(TUint32 aIp, TUint aPort, TRequestStatus& aStatus) const;
	// (1.2) the same to the IPv6 address aIp6 (16 bytes, kept until the call completes)
	IMPORT_C void TcpConnect6(const TDesC8& aIp6, TUint aPort, TRequestStatus& aStatus) const;
	// listen on aPort: the listening socket's id (KErrInUse)
	IMPORT_C TInt TcpListen(TUint aPort) const;
	// the next connection to listener aId: completes with its socket id, the peer in aPeer (an endpoint)
	IMPORT_C void Accept(TInt aId, TDes8& aPeer, TRequestStatus& aStatus) const;
	// a UDP socket on aPort (0: any): its id
	IMPORT_C TInt UdpOpen(TUint aPort) const;
	// TCP: queue some of aData (<= KNeoNetMaxIo): completes with the bytes taken, waiting while the buffer is full
	IMPORT_C void Send(TInt aId, const TDesC8& aData, TRequestStatus& aStatus) const;
	// TCP: completes with the bytes read into aData, 0 once the peer closed; waits until something arrives
	IMPORT_C void Recv(TInt aId, TDes8& aData, TRequestStatus& aStatus) const;
	// UDP: one datagram to aTo (an endpoint of either form): completes with its length
	IMPORT_C void SendTo(TInt aId, const TDesC8& aData, const TDesC8& aTo, TRequestStatus& aStatus) const;
	// UDP: the next datagram into aData and its sender into aFrom: completes with its length (KErrOverflow: it didn't
	// fit and is gone)
	IMPORT_C void RecvFrom(TInt aId, TDes8& aData, TDes8& aFrom, TRequestStatus& aStatus) const;
	// close socket aId (TCP: its FIN goes after the queued data)
	IMPORT_C TInt CloseSocket(TInt aId) const;
	};

#endif
