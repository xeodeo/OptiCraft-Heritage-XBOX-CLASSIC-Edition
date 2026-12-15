#include "Packet2ClientProtocol.h"

#include "NetHandler.h"
#include "java/String.h"

Packet2ClientProtocol::Packet2ClientProtocol(int_t protocolVersionIn, const jstring &usernameIn,
                                             const jstring &serverHostIn, int_t serverPortIn)
	: protocolVersion(protocolVersionIn)
	, username(usernameIn)
	, serverHost(serverHostIn)
	, serverPort(serverPortIn)
{
}

void Packet2ClientProtocol::readPacketData(std::istream &is)
{
	protocolVersion = IOUtil::readByte(is);
	username = readString(is, 16);
	serverHost = readString(is, 255);
	serverPort = IOUtil::readInt(is);
}

void Packet2ClientProtocol::writePacketData(std::ostream &os)
{
	IOUtil::writeByte(os, static_cast<byte_t>(protocolVersion));
	writeString(username, os);
	writeString(serverHost, os);
	IOUtil::writeInt(os, serverPort);
}

void Packet2ClientProtocol::processPacket(NetHandler &nethandler)
{
	nethandler.handleClientProtocol(*this);
}

int_t Packet2ClientProtocol::getPacketSize()
{
	return 3 + 2 * static_cast<int_t>(String::utf16Length(username))
	         + 2 * static_cast<int_t>(String::utf16Length(serverHost)) + 4;
}
