#include "Packet206SetObjective.h"

#include "NetHandler.h"
#include "java/String.h"

void Packet206SetObjective::readPacketData(std::istream &is)
{
	objectiveName = readString(is, 16);
	objectiveDisplayName = readString(is, 32);
	change = IOUtil::readByte(is);
}

void Packet206SetObjective::writePacketData(std::ostream &os)
{
	writeString(objectiveName, os);
	writeString(objectiveDisplayName, os);
	IOUtil::writeByte(os, static_cast<byte_t>(change));
}

void Packet206SetObjective::processPacket(NetHandler &nethandler)
{
	nethandler.handleSetObjective(*this);
}

int_t Packet206SetObjective::getPacketSize()
{
	return 2 + 2 * static_cast<int_t>(String::utf16Length(objectiveName))
	         + 2 + 2 * static_cast<int_t>(String::utf16Length(objectiveDisplayName)) + 1;
}
