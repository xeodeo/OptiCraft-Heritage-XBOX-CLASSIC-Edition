#include "Packet208SetDisplayObjective.h"

#include "NetHandler.h"
#include "java/String.h"

void Packet208SetDisplayObjective::readPacketData(std::istream &is)
{
	scoreboardPosition = IOUtil::readByte(is);
	scoreName = readString(is, 16);
}

void Packet208SetDisplayObjective::writePacketData(std::ostream &os)
{
	IOUtil::writeByte(os, static_cast<byte_t>(scoreboardPosition));
	writeString(scoreName, os);
}

void Packet208SetDisplayObjective::processPacket(NetHandler &nethandler)
{
	nethandler.handleSetDisplayObjective(*this);
}

int_t Packet208SetDisplayObjective::getPacketSize()
{
	return 3 + 2 * static_cast<int_t>(String::utf16Length(scoreName));
}
