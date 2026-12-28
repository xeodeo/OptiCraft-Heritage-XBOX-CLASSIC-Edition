#pragma once

// Clean-room protocol adapter boundary separating NetworkManager/NetClientHandler
// from wire framing, crypto streams, and version-specific packet translation.

#include <istream>
#include <memory>
#include <ostream>
#include <string>

class EncryptionAdapter_189;
class Packet;

namespace protocol
{

enum class ProtocolFamily
{
	Native125,
	PreNettyLegacy,      // Beta 1.7.3 (14) .. Java 1.6.4 (78)
	PreFlatteningNetty,  // Java 1.7.2 (4) .. Java 1.12.2 (340)
	ModernJava,          // Java 1.13 (393) .. Java 26.3 (777)
	Bedrock              // Bedrock Edition via RakNet UDP
};

struct ProtocolCapabilities
{
	ProtocolFamily family = ProtocolFamily::Native125;
	bool usesCustomTransport = false;      // true for RakNet UDP (Bedrock)
	bool needsClientYOffset = false;       // true for 1.8+ Java and Bedrock foot-Y PosLook
	bool supportsTcpEncryption = true;     // false on UDP (Bedrock uses its own AES-256-CFB8)
	int maxWorldHeight = 256;
	int minWorldY = 0;
};

class IProtocolAdapter
{
public:
	virtual ~IProtocolAdapter() = default;

	virtual int targetProtocolId() const = 0;
	virtual ProtocolCapabilities capabilities() const = 0;

	// Custom-transport hooks (used by RakNet/Bedrock; default returns false so
	// NetworkManager opens its normal TCP JavaNetwork::Socket).
	virtual bool openConnection(const std::string &host, int port)
	{
		(void)host;
		(void)port;
		return false;
	}
	virtual void closeConnection() {}

	// Translate one serverbound native Packet and emit zero or more wire frames.
	virtual void writeTranslated(Packet *packet, std::ostream &os) = 0;

	// Read from wire (blocking until one translated native Packet is ready or EOF).
	// May write immediate wire responses (handshake/login/encryption/config/pong) to os.
	virtual std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) = 0;

	// Returns true once immediately after EncryptionResponse has been written AND
	// flushed to os so NetworkManager can wrap the TCP streams atomically.
	virtual bool pollEncryptionActivated() = 0;

	// Non-owning pointer to TCP stream cipher state (for CryptoStreamBuf wrapping).
	virtual EncryptionAdapter_189 *encryption() = 0;

	// Suppresses NetworkManager's 1200-tick idle read timeout while decoding large
	// initial configuration payloads or initial chunks.
	virtual bool suppressTimeoutKick() const { return false; }

	// Native dialect this adapter reads and writes (Packet::wireProtocol): 61 (Java 1.5.2) or
	// 78 (Java 1.6.4). Everything it hands to the Packet classes must be in that layout.
	virtual int wireDialect() const { return 61; }

	// Horses through this translator (encargo 212, see Packet::hasHorseWire):
	// 0 = none (the 61 dialect only), 1 = horses, leads and horse inventory with a server
	// that moves the mount itself (1.7/1.8), 2 = the same with a 1.9+ server, where the
	// client drives the mount and the translator sends Vehicle Move.
	virtual int horseWire() const { return 0; }

	// The native Java 1.7.10 connection (Packet::isJava17).
	virtual bool java17() const { return false; }

	// Flush/keepalive hook driven once per tick if needed by UDP transports.
	virtual void tick() {}
};

} // namespace protocol
