#include "Packet205ClientCommand.h"

#include "NetHandler.h"

void Packet205ClientCommand::readPacketData(std::istream &is)
{
	forceRespawn = IOUtil::readByte(is);
}

void Packet205ClientCommand::writePacketData(std::ostream &os)
{
	IOUtil::writeByte(os, static_cast<byte_t>(forceRespawn & 0xFF));
}

void Packet205ClientCommand::processPacket(NetHandler &nethandler)
{
	nethandler.handleClientCommand(*this);
}

int_t Packet205ClientCommand::getPacketSize()
{
	return 1;
}
