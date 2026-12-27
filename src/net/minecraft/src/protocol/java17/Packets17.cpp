#include "protocol/java17/Packets17.h"

#include "AuthJson.h"
#include "NetHandler.h"

#include <stdexcept>

// No code_seg here on purpose: see Packets17.h.

namespace protocol
{
namespace java17
{
namespace
{

// PlayIn17 fills these from the 1.7.10 frame. The older byte format has no room for them.
[[noreturn]] void noOldWire()
{
	throw std::runtime_error("1.7.10 packet on an older connection");
}

std::string decodeBase64(const std::string &in)
{
	std::string out;
	unsigned value = 0;
	int bits = 0;
	for (const char ch : in)
	{
		unsigned digit;
		if (ch >= 'A' && ch <= 'Z')
			digit = ch - 'A';
		else if (ch >= 'a' && ch <= 'z')
			digit = ch - 'a' + 26;
		else if (ch >= '0' && ch <= '9')
			digit = ch - '0' + 52;
		else if (ch == '+')
			digit = 62;
		else if (ch == '/')
			digit = 63;
		else if (ch == '=')
			break;
		else
			return std::string();
		value = (value << 6) | digit;
		bits += 6;
		if (bits >= 8)
		{
			bits -= 8;
			out.push_back(static_cast<char>((value >> bits) & 0xff));
		}
	}
	return out;
}

} // namespace

PacketStatistics17::PacketStatistics17() = default;
PacketStatistics17::~PacketStatistics17() = default;
void PacketStatistics17::readPacketData(std::istream &) { noOldWire(); }
void PacketStatistics17::writePacketData(std::ostream &) { noOldWire(); }
void PacketStatistics17::processPacket(NetHandler &handler) { handler.handleStatistics17(*this); }

int_t PacketStatistics17::getPacketSize()
{
	std::size_t size = 0;
	for (const auto &value : values)
		size += value.first.size() + 5;
	return static_cast<int_t>(size);
}

PacketWeatherStrength17::PacketWeatherStrength17() = default;
PacketWeatherStrength17::~PacketWeatherStrength17() = default;
void PacketWeatherStrength17::readPacketData(std::istream &) { noOldWire(); }
void PacketWeatherStrength17::writePacketData(std::ostream &) { noOldWire(); }
void PacketWeatherStrength17::processPacket(NetHandler &handler) { handler.handleWeatherStrength17(*this); }
int_t PacketWeatherStrength17::getPacketSize() { return 5; }

PacketTabComplete17::PacketTabComplete17() = default;
PacketTabComplete17::~PacketTabComplete17() = default;
void PacketTabComplete17::readPacketData(std::istream &) { noOldWire(); }
void PacketTabComplete17::writePacketData(std::ostream &) { noOldWire(); }
void PacketTabComplete17::processPacket(NetHandler &handler) { handler.handleTabComplete17(*this); }

int_t PacketTabComplete17::getPacketSize()
{
	std::size_t size = 0;
	for (const std::string &match : matches)
		size += match.size() + 1;
	return static_cast<int_t>(size);
}

PacketSpawnPlayer17::PacketSpawnPlayer17() = default;
PacketSpawnPlayer17::~PacketSpawnPlayer17() = default;

int_t PacketSpawnPlayer17::getPacketSize()
{
	return Packet20NamedEntitySpawn::getPacketSize() + static_cast<int_t>(uuid.size() + textures.size());
}

std::string PacketSpawnPlayer17::skinUrl() const
{
	AuthJson::Value root;
	if (textures.empty() || !AuthJson::parse(decodeBase64(textures), root))
		return std::string();
	const AuthJson::Value *node = root.member("textures");
	node = node != nullptr ? node->member("SKIN") : nullptr;
	node = node != nullptr ? node->member("url") : nullptr;
	const std::string url = node != nullptr ? node->textOr(std::string()) : std::string();
	// Java's authlib checks Mojang's signature on the property. There is no copy of its key
	// here, so only Mojang's own texture host is accepted: a server cannot send this console
	// to fetch anything from another address.
	static const char kHost[] = "http://textures.minecraft.net/texture/";
	return url.compare(0, sizeof(kHost) - 1, kHost) == 0 ? url : std::string();
}

} // namespace java17
} // namespace protocol
