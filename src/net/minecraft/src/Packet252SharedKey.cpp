#include "Packet252SharedKey.h"

#include <utility>
#include "NetHandler.h"

Packet252SharedKey::Packet252SharedKey(std::vector<byte_t> encryptedSecret, std::vector<byte_t> encryptedToken)
	: sharedSecret(std::move(encryptedSecret))
	, verifyToken(std::move(encryptedToken))
{
}

void Packet252SharedKey::readPacketData(std::istream &is)
{
	sharedSecret = readBytesFromStream(is);
	verifyToken = readBytesFromStream(is);
}

void Packet252SharedKey::writePacketData(std::ostream &os)
{
	writeByteArray(os, sharedSecret);
	writeByteArray(os, verifyToken);
}

void Packet252SharedKey::processPacket(NetHandler &nethandler)
{
	nethandler.handleSharedKey(*this);
}

int_t Packet252SharedKey::getPacketSize()
{
	return 2 + static_cast<int_t>(sharedSecret.size()) + 2 + static_cast<int_t>(verifyToken.size());
}
