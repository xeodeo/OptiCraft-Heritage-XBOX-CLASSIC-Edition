#pragma once

// Building blocks of the native Java 1.7.10 protocol (5): strings, item stacks and entity
// metadata as net.minecraft.network.PacketBuffer and DataWatcher read and write them, with
// Java's limits. Everything throws std::runtime_error on bad data, which closes the
// connection with a message, as Java 1.7.10 does.

#include <cstddef>
#include <cstdint>
#include <istream>
#include <streambuf>
#include <string>
#include <vector>

#include "protocol/WireCodec.h"

class ItemStack;
class NetClientHandler;
class Packet;

namespace protocol
{
namespace java17
{

// Read-only stream over bytes already in memory, for the readers that want an istream
// (NBT, and the packets whose layout did not change since 1.6.4). No copy.
class MemoryStream : private std::streambuf, public std::istream
{
public:
	MemoryStream(const uint8_t *data, std::size_t len);
	std::size_t consumed() const { return static_cast<std::size_t>(gptr() - eback()); }
};

// PacketBuffer.readStringFromBuffer: maxChars counts UTF-16 units, not bytes.
std::string readString(ByteCursor &c, int maxChars);
void writeString(ByteWriter &w, const std::string &s);

// PacketBuffer.readItemStackFromBuffer. Null for an empty slot and for an item this build
// does not have; the bytes are consumed either way.
ItemStack *readStack(ByteCursor &c);
// PacketBuffer.writeItemStackToBuffer. A stack Java 1.7.10 has no item for goes as an empty
// slot: its server would build an ItemStack without an item and drop the player.
void writeStack(ByteWriter &w, ItemStack *stack);
bool hasItem1710(int id);

// C17PacketCustomPayload of the screens that send one. False, with the reason in the log, when
// it does not fit: Java catches that in the screen and stays connected too.
bool sendBook(NetClientHandler &net, ItemStack *book, bool sign);
// kind 0: command block at x, y, z. kind 1: minecart, its entity id in x.
bool sendCommand(NetClientHandler &net, int kind, int x, int y, int z, const std::string &command);

// DataWatcher.readWatchedListFromPacketBuffer, rewritten as the Java 1.6.4 list the Packet
// classes read: the only difference is how strings travel. Terminator included.
void appendMetadata78(ByteCursor &c, ByteWriter &out);

// Packets that kept their 1.6.4 layout, or were first put in it: lets the class read itself.
void readInto(Packet &packet, const uint8_t *data, std::size_t len);

// Throws when a read ran past the end of the packet.
void require(const ByteCursor &c, const char *what);

} // namespace java17
} // namespace protocol
