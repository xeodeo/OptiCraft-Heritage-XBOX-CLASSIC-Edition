#include "Packet4UpdateTime.h"

#include "NetHandler.h"

void Packet4UpdateTime::readPacketData(std::istream &is)
{
	// Java 1.5.2 (proto 61, Packet4UpdateTime.java:19-22): worldAge precedes time of day.
	worldAge = IOUtil::readLong(is);
	time = IOUtil::readLong(is);
}

void Packet4UpdateTime::writePacketData(std::ostream &os)
{
	IOUtil::writeLong(os, worldAge);
	IOUtil::writeLong(os, time);
}

void Packet4UpdateTime::processPacket(NetHandler &nethandler)
{
	nethandler.handleUpdateTime(*this);
}

int_t Packet4UpdateTime::getPacketSize()
{
	return 16;
}
