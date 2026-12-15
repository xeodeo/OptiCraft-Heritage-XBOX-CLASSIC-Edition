#include "Packet253ServerAuthData.h"

#include "NetHandler.h"
#include "java/String.h"

void Packet253ServerAuthData::readPacketData(std::istream &is)
{
	serverId = readString(is, 20);
	publicKeyDer = readBytesFromStream(is);
	verifyToken = readBytesFromStream(is);
}

void Packet253ServerAuthData::writePacketData(std::ostream &os)
{
	writeString(serverId, os);
	writeByteArray(os, publicKeyDer);
	writeByteArray(os, verifyToken);
}

void Packet253ServerAuthData::processPacket(NetHandler &nethandler)
{
	nethandler.handleServerAuthData(*this);
}

int_t Packet253ServerAuthData::getPacketSize()
{
	return 2 + 2 * static_cast<int_t>(String::utf16Length(serverId))
	         + 2 + static_cast<int_t>(publicKeyDer.size())
	         + 2 + static_cast<int_t>(verifyToken.size());
}
