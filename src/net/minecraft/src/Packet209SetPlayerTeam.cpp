#include "Packet209SetPlayerTeam.h"

#include "NetHandler.h"
#include "java/String.h"

void Packet209SetPlayerTeam::readPacketData(std::istream &is)
{
	teamName = readString(is, 16);
	mode = IOUtil::readByte(is);
	if (mode == 0 || mode == 2)
	{
		teamDisplayName = readString(is, 32);
		teamPrefix = readString(is, 16);
		teamSuffix = readString(is, 16);
		friendlyFire = IOUtil::readByte(is);
	}
	if (mode == 0 || mode == 3 || mode == 4)
	{
		const short_t count = IOUtil::readShort(is);
		playerNames.clear();
		if (count > 0)
		{
			playerNames.reserve(static_cast<std::size_t>(count));
			for (short_t i = 0; i < count; ++i)
				playerNames.push_back(readString(is, 16));
		}
	}
}

void Packet209SetPlayerTeam::writePacketData(std::ostream &os)
{
	writeString(teamName, os);
	IOUtil::writeByte(os, static_cast<byte_t>(mode));
	if (mode == 0 || mode == 2)
	{
		writeString(teamDisplayName, os);
		writeString(teamPrefix, os);
		writeString(teamSuffix, os);
		IOUtil::writeByte(os, static_cast<byte_t>(friendlyFire));
	}
	if (mode == 0 || mode == 3 || mode == 4)
	{
		IOUtil::writeShort(os, static_cast<int_t>(playerNames.size()));
		for (const jstring &name : playerNames)
			writeString(name, os);
	}
}

void Packet209SetPlayerTeam::processPacket(NetHandler &nethandler)
{
	nethandler.handleSetPlayerTeam(*this);
}

int_t Packet209SetPlayerTeam::getPacketSize()
{
	return 3 + 2 * static_cast<int_t>(String::utf16Length(teamName));
}
