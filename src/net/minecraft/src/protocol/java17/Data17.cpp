#include "protocol/java17/Data17.h"

#include "CompressedStreamTools.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "NetClientHandler.h"
#include "Packet.h"
#include "Packet250CustomPayload.h"
#include "java/String.h"
#include "platform/Log.h"

#include <memory>
#include <stdexcept>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace java17
{

MemoryStream::MemoryStream(const uint8_t *data, std::size_t len)
    : std::istream(static_cast<std::streambuf *>(this))
{
	char *p = const_cast<char *>(reinterpret_cast<const char *>(data));
	setg(p, p, p + len);
}

void require(const ByteCursor &c, const char *what)
{
	if (!c.ok)
		throw std::runtime_error(std::string("Packet ended early: ") + what);
}

std::string readString(ByteCursor &c, int maxChars)
{
	const int32_t bytes = c.varint();
	require(c, "string length");
	if (bytes > maxChars * 4)
		throw std::runtime_error("The received encoded string buffer length is longer than maximum allowed (" +
		                         std::to_string(bytes) + " > " + std::to_string(maxChars * 4) + ")");
	if (bytes < 0)
		throw std::runtime_error("The received encoded string buffer length is less than zero! Weird string!");
	if (!c.need(static_cast<std::size_t>(bytes)))
		require(c, "string");
	std::string s(reinterpret_cast<const char *>(c.p), static_cast<std::size_t>(bytes));
	c.skip(static_cast<std::size_t>(bytes));
	// A string never has more UTF-16 units than UTF-8 bytes: count only when it could matter.
	if (bytes > maxChars && static_cast<int>(String::utf16Length(s)) > maxChars)
		throw std::runtime_error("The received string length is longer than maximum allowed (" +
		                         std::to_string(bytes) + " > " + std::to_string(maxChars) + ")");
	return s;
}

void writeString(ByteWriter &w, const std::string &s)
{
	if (s.size() > 32767)
		throw std::runtime_error("String too big (" + std::to_string(s.size()) + " bytes encoded, max 32767)");
	w.utf8String(s);
}

ItemStack *readStack(ByteCursor &c)
{
	require(c, "item");
	MemoryStream in(c.p, c.left);
	std::unique_ptr<ItemStack> stack(Packet::readItemStack(in));
	if (!in)
		throw std::runtime_error("Packet ended early: item");
	c.skip(in.consumed());
	return stack.release();
}

bool hasItem1710(int id)
{
	// Item.itemRegistry of Java 1.7.10, dumped from the real client. The gaps are the blocks
	// without an item of their own (beds, doors, wires...) and ids nobody uses.
	static const struct
	{
		uint16_t first, last;
	} kRanges[] = {
	    {1, 25}, {27, 33}, {35, 35}, {37, 54}, {56, 58}, {60, 62}, {65, 67}, {69, 70},
	    {72, 73}, {76, 82}, {84, 91}, {95, 103}, {106, 114}, {116, 116}, {119, 123}, {125, 131},
	    {133, 139}, {141, 143}, {145, 148}, {151, 164}, {170, 175}, {256, 408}, {417, 422}, {2256, 2267}};
	for (const auto &r : kRanges)
	{
		if (id < r.first)
			return false;
		if (id <= r.last)
			return true;
	}
	return false;
}

void writeStack(ByteWriter &w, ItemStack *stack)
{
	if (stack == nullptr || !hasItem1710(stack->itemID))
	{
		w.i16(-1);
		return;
	}
	w.i16(static_cast<int16_t>(stack->itemID));
	w.i8(static_cast<int8_t>(stack->stackSize));
	w.i16(static_cast<int16_t>(stack->getItemDamage()));
	// Java only sends the tag of damageable or share-tag items; in 1.7.10 that is every item.
	NBTTagCompound *tag = stack->getTagCompound();
	if (tag == nullptr)
	{
		w.i16(-1);
		return;
	}
	const std::vector<char> gz = CompressedStreamTools::compress(tag);
	if (gz.empty() || gz.size() > 32767)
		throw std::runtime_error("NBT payload is outside protocol limits");
	w.i16(static_cast<int16_t>(gz.size()));
	w.bytes(reinterpret_cast<const uint8_t *>(gz.data()), gz.size());
}

static bool sendPayload(NetClientHandler &net, const char *channel, const ByteWriter &w)
{
	if (w.buf.size() >= 32767)
	{
		MC_LOG_WARN("net.java17", "%s not sent: %u bytes\n", channel, static_cast<unsigned>(w.buf.size()));
		return false;
	}
	const byte_t *data = reinterpret_cast<const byte_t *>(w.buf.data());
	net.addToSendQueue(Packet250CustomPayload::make(channel, std::vector<byte_t>(data, data + w.buf.size())));
	return true;
}

bool sendBook(NetClientHandler &net, ItemStack *book, bool sign)
{
	const char *channel = sign ? "MC|BSign" : "MC|BEdit";
	try
	{
		ByteWriter w;
		writeStack(w, book);
		return sendPayload(net, channel, w);
	}
	catch (const std::exception &e)
	{
		MC_LOG_WARN("net.java17", "%s not sent: %s\n", channel, e.what());
		return false;
	}
}

bool sendCommand(NetClientHandler &net, int kind, int x, int y, int z, const std::string &command)
{
	try
	{
		ByteWriter w;
		w.i8(static_cast<int8_t>(kind));
		w.i32(x);
		if (kind == 0)
		{
			w.i32(y);
			w.i32(z);
		}
		writeString(w, command);
		return sendPayload(net, "MC|AdvCdm", w);
	}
	catch (const std::exception &e)
	{
		MC_LOG_WARN("net.java17", "MC|AdvCdm not sent: %s\n", e.what());
		return false;
	}
}

void appendMetadata78(ByteCursor &c, ByteWriter &out)
{
	for (;;)
	{
		const uint8_t key = c.u8();
		require(c, "metadata");
		out.u8(key);
		if (key == 0x7F)
			return;
		const uint8_t *from = c.p;
		switch (key >> 5)
		{
		case 0: c.skip(1); break;
		case 1: c.skip(2); break;
		case 2:
		case 3: c.skip(4); break;
		case 4:
			// Only names travel as strings. The class reads 64 characters at most and Java
			// allows any length: a longer name is cut instead of closing the connection.
			out.str16BE(truncateUtf8Safe(readString(c, 32767), 64));
			from = c.p;
			break;
		case 5:
		{
			std::unique_ptr<ItemStack> stack(readStack(c));
			// A ground item (index 10) of a modded server that this build lacks: show stone, an
			// EntityItem without a stack is not a state the client handles.
			if (stack == nullptr && (key & 0x1F) == 10)
			{
				out.i16(1);
				out.i8(1);
				out.i16(0);
				out.i16(-1);
				from = c.p;
			}
			break;
		}
		case 6: c.skip(12); break;
		default: // 7: Java adds an empty entry and reads on; no server sends it
			throw std::runtime_error("Unknown metadata type");
		}
		require(c, "metadata value");
		out.bytes(from, static_cast<std::size_t>(c.p - from));
	}
}

void readInto(Packet &packet, const uint8_t *data, std::size_t len)
{
	MemoryStream in(data, len);
	packet.readPacketData(in);
	if (!in)
		throw std::runtime_error("Packet ended early");
	if (in.consumed() != len)
		throw std::runtime_error("Packet was larger than expected: " + std::to_string(len - in.consumed()) +
		                         " bytes extra");
}

} // namespace java17
} // namespace protocol
