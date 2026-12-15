#include "Packet1Login.h"

#include "NetHandler.h"
#include "WorldType.h"
#include "java/String.h"

Packet1Login::Packet1Login(const jstring &usernameIn, int_t protocolVersionIn) :
	protocolVersion(protocolVersionIn),
	username(usernameIn)
{
}

void Packet1Login::readPacketData(std::istream &is)
{
	// Java 1.5.2 (proto 61, Packet1Login.java:31-46): no username string on wire,
	// gameType+hardcore bit packed in one byte, dimension is a signed byte.
	WorldType::initialize();
	protocolVersion = IOUtil::readInt(is);
	const jstring terrainName = readString(is, 16);
	terrainType = WorldType::parseWorldType(terrainName);
	if (terrainType == nullptr)
		terrainType = WorldType::DEFAULT;
	const int_t modeByte = IOUtil::readByte(is);
	hardcoreMode = (modeByte & 8) == 8;
	serverMode = modeByte & ~8;
	dimension = static_cast<int_t>(static_cast<signed char>(IOUtil::readByte(is)));
	difficultySetting = IOUtil::readByte(is);
	worldHeight = IOUtil::readByte(is);
	maxPlayers = IOUtil::readByte(is);
}

void Packet1Login::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, protocolVersion);
	writeString(terrainType != nullptr ? terrainType->func_48628_a() : jstring(), os);
	int_t modeByte = serverMode & 7;
	if (hardcoreMode)
		modeByte |= 8;
	IOUtil::writeByte(os, static_cast<byte_t>(modeByte));
	IOUtil::writeByte(os, static_cast<byte_t>(dimension));
	IOUtil::writeByte(os, difficultySetting);
	IOUtil::writeByte(os, worldHeight);
	IOUtil::writeByte(os, maxPlayers);
}

void Packet1Login::processPacket(NetHandler &nethandler)
{
	nethandler.handleLogin(*this);
}

int_t Packet1Login::getPacketSize()
{
	const int_t terrainLength = terrainType != nullptr ? static_cast<int_t>(String::utf16Length(terrainType->func_48628_a())) : 0;
	return 4 + static_cast<int_t>(String::utf16Length(username)) + 4 + 7 + 7 + terrainLength;
}
