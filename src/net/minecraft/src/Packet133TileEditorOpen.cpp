#include "Packet133TileEditorOpen.h"
#include "NetHandler.h"

void Packet133TileEditorOpen::readPacketData(std::istream &is)
{
	tileType = IOUtil::readByte(is);
	xPosition = IOUtil::readInt(is);
	yPosition = IOUtil::readInt(is);
	zPosition = IOUtil::readInt(is);
}

void Packet133TileEditorOpen::writePacketData(std::ostream &os)
{
	IOUtil::writeByte(os, tileType);
	IOUtil::writeInt(os, xPosition);
	IOUtil::writeInt(os, yPosition);
	IOUtil::writeInt(os, zPosition);
}

void Packet133TileEditorOpen::processPacket(NetHandler &nethandler)
{
	nethandler.handleTileEditorOpen(*this);
}

int_t Packet133TileEditorOpen::getPacketSize()
{
	return 13;
}
