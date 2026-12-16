#include "Packet200Statistic.h"

#include "NetHandler.h"

void Packet200Statistic::readPacketData(std::istream &is)
{
	statId = IOUtil::readInt(is);
	// Java 1.6.4 (protocol 78) widened the amount from byte to int.
	amount = Packet::isWire78() ? IOUtil::readInt(is) : IOUtil::readByte(is);
}

void Packet200Statistic::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, statId);
	if (Packet::isWire78())
		IOUtil::writeInt(os, amount);
	else
		IOUtil::writeByte(os, amount);
}

void Packet200Statistic::processPacket(NetHandler &nethandler)
{
	nethandler.handleStatistic(*this);
}

int_t Packet200Statistic::getPacketSize()
{
	return Packet::isWire78() ? 9 : 6;
}
