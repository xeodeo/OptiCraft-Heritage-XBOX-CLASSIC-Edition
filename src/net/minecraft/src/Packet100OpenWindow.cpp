#include "Packet100OpenWindow.h"
#include "java/String.h"

#include "NetHandler.h"

void Packet100OpenWindow::readPacketData(std::istream &is)
{
	windowId = IOUtil::readUnsignedByte(is);
	inventoryType = IOUtil::readUnsignedByte(is);
	windowTitle = readString(is, 32);
	slotsCount = IOUtil::readUnsignedByte(is);
	// Java 1.5.2 (proto 61, Packet100OpenWindow.java:35): whether windowTitle is custom/localized.
	useProvidedWindowTitle = IOUtil::readBoolean(is);
	if (Packet::hasHorseWire() && inventoryType == 11)
		entityId = IOUtil::readInt(is);
}

void Packet100OpenWindow::writePacketData(std::ostream &os)
{
	IOUtil::writeByte(os, windowId & 0xff);
	IOUtil::writeByte(os, inventoryType & 0xff);
	writeString(windowTitle, os);
	IOUtil::writeByte(os, slotsCount & 0xff);
	IOUtil::writeBoolean(os, useProvidedWindowTitle);
	if (Packet::hasHorseWire() && inventoryType == 11)
		IOUtil::writeInt(os, entityId);
}

void Packet100OpenWindow::processPacket(NetHandler &nethandler)
{
	nethandler.handleOpenWindow(*this);
}

int_t Packet100OpenWindow::getPacketSize()
{
	return ((Packet::hasHorseWire() && inventoryType == 11) ? 8 : 4) + String::utf16Length(windowTitle);
}
