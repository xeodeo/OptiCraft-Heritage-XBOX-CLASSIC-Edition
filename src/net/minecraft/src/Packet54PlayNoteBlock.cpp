#include "Packet54PlayNoteBlock.h"

#include "NetHandler.h"

void Packet54PlayNoteBlock::readPacketData(std::istream &is)
{
	xLocation = IOUtil::readInt(is);
	yLocation = IOUtil::readShort(is);
	zLocation = IOUtil::readInt(is);
	instrumentType = IOUtil::readUnsignedByte(is);
	pitch = IOUtil::readUnsignedByte(is);
	// Java 1.5.2 (proto 61, Packet54PlayNoteBlock.java:33): trailing 12-bit blockId.
	blockId = IOUtil::readShort(is) & 4095;
}

void Packet54PlayNoteBlock::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, xLocation);
	IOUtil::writeShort(os, yLocation);
	IOUtil::writeInt(os, zLocation);
	os.put(static_cast<char>(instrumentType));
	os.put(static_cast<char>(pitch));
	IOUtil::writeShort(os, blockId & 4095);
}

void Packet54PlayNoteBlock::processPacket(NetHandler &nethandler)
{
	nethandler.handlePlayNoteBlock(*this);
}

int_t Packet54PlayNoteBlock::getPacketSize()
{
	return 14;
}
