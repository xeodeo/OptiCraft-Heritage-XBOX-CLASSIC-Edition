#include "Packet8UpdateHealth.h"

#include "NetHandler.h"

void Packet8UpdateHealth::readPacketData(std::istream &is)
{
	healthMP = Packet::isWire78() ? IOUtil::readFloat(is) : static_cast<float>(IOUtil::readShort(is));
	food = IOUtil::readShort(is);
	foodSaturation = IOUtil::readFloat(is);
}

void Packet8UpdateHealth::writePacketData(std::ostream &os)
{
	if (Packet::isWire78())
		IOUtil::writeFloat(os, healthMP);
	else
		IOUtil::writeShort(os, static_cast<int_t>(healthMP));
	IOUtil::writeShort(os, food);
	IOUtil::writeFloat(os, foodSaturation);
}

void Packet8UpdateHealth::processPacket(NetHandler &nethandler)
{
	nethandler.handleUpdateHealth(*this);
}

int_t Packet8UpdateHealth::getPacketSize()
{
	return Packet::isWire78() ? 10 : 8;
}
