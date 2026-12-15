#include "Packet204ClientInfo.h"

#include "NetHandler.h"

Packet204ClientInfo::Packet204ClientInfo(const jstring &lang, int_t renderDist, int_t chatVis,
                                         bool chatCol, int_t diff, bool cape)
	: language(lang)
	, renderDistance(renderDist)
	, chatVisible(chatVis)
	, chatColours(chatCol)
	, gameDifficulty(diff)
	, showCape(cape)
{
}

void Packet204ClientInfo::readPacketData(std::istream &is)
{
	language = readString(is, 7);
	renderDistance = IOUtil::readByte(is);
	const byte_t flags = IOUtil::readByte(is);
	chatVisible = flags & 7;
	chatColours = (flags & 8) == 8;
	gameDifficulty = IOUtil::readByte(is);
	showCape = IOUtil::readBoolean(is);
}

void Packet204ClientInfo::writePacketData(std::ostream &os)
{
	writeString(language.size() > 7 ? language.substr(0, 7) : language, os);
	IOUtil::writeByte(os, static_cast<byte_t>(renderDistance));
	IOUtil::writeByte(os, static_cast<byte_t>((chatVisible & 7) | ((chatColours ? 1 : 0) << 3)));
	IOUtil::writeByte(os, static_cast<byte_t>(gameDifficulty));
	IOUtil::writeBoolean(os, showCape);
}

void Packet204ClientInfo::processPacket(NetHandler &nethandler)
{
	nethandler.handleClientInfo(*this);
}

int_t Packet204ClientInfo::getPacketSize()
{
	return 7;
}
