#include "Packet203AutoComplete.h"

#include "NetHandler.h"
#include "java/String.h"

void Packet203AutoComplete::readPacketData(std::istream &is)
{
	text = readString(is, 32767);
}

void Packet203AutoComplete::writePacketData(std::ostream &os)
{
	writeString(text, os);
}

void Packet203AutoComplete::processPacket(NetHandler &nethandler)
{
	nethandler.handleAutoComplete(*this);
}

int_t Packet203AutoComplete::getPacketSize()
{
	return 2 + 2 * static_cast<int_t>(String::utf16Length(text));
}
