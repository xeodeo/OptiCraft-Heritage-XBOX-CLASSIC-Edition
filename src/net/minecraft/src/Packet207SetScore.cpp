#include "Packet207SetScore.h"

#include "NetHandler.h"
#include "java/String.h"

void Packet207SetScore::readPacketData(std::istream &is)
{
	itemName = readString(is, 16);
	updateOrRemove = IOUtil::readByte(is);
	if (updateOrRemove != 1)
	{
		scoreName = readString(is, 16);
		value = IOUtil::readInt(is);
	}
}

void Packet207SetScore::writePacketData(std::ostream &os)
{
	writeString(itemName, os);
	IOUtil::writeByte(os, static_cast<byte_t>(updateOrRemove));
	if (updateOrRemove != 1)
	{
		writeString(scoreName, os);
		IOUtil::writeInt(os, value);
	}
}

void Packet207SetScore::processPacket(NetHandler &nethandler)
{
	nethandler.handleSetScore(*this);
}

int_t Packet207SetScore::getPacketSize()
{
	return 2 + 2 * static_cast<int_t>(String::utf16Length(itemName))
	         + 2 + 2 * static_cast<int_t>(String::utf16Length(scoreName)) + 4 + 1;
}
