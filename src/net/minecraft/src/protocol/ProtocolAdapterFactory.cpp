#include "protocol/ProtocolRegistry.h"

#include "AuthJson.h"
#include "ProtocolTranslator189.h"
#include "ProtocolTranslator189IO.h"
#include "java/JavaNetwork.h"
#include "Packet.h"
#include "platform/Log.h"
#include "protocol/BedrockAdapter.h"
#include "protocol/DnsSrv.h"
#include "protocol/ModernJavaAdapter.h"
#include "protocol/PreFlatteningAdapter.h"
#include "protocol/PreNettyLegacyAdapter.h"
#include "protocol/RakNetClient.h"
#include "protocol/WireCodec.h"
#include "protocol/java17/Connection17.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace
{

class Translator189Adapter final : public IProtocolAdapter
{
public:
	Translator189Adapter(const std::string &host, int port)
	    : host_(host)
	    , port_(port)
	    , conn_(host, port)
	{
	}

	int targetProtocolId() const override { return kProtocol189; }

	ProtocolCapabilities capabilities() const override
	{
		return capabilitiesForProtocol(kProtocol189);
	}

	void writeTranslated(Packet *packet, std::ostream &os) override
	{
		(void)conn_.writeTranslated(packet, os);
	}

	std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) override
	{
		return conn_.readOneTranslated(is, os);
	}

	bool pollEncryptionActivated() override { return conn_.encryptionActivated(); }

	EncryptionAdapter_189 *encryption() override { return conn_.encryption(); }

	// 1.8.9 has horses, leads and the horse inventory, and its server still moves the
	// mount it is steered (encargo 214, see Packet::hasHorseWire).
	int horseWire() const override { return 1; }

private:
	std::string host_;
	int port_ = 25565;
	Translator189Connection conn_;
};

bool readNettyPacketFromSocket(JavaNetwork::Socket &sock, std::vector<uint8_t> &out)
{
	uint32_t len = 0;
	int shift = 0;
	for (int i = 0; i < 5; ++i)
	{
		char ch = 0;
		const int r = sock.read(&ch, 1);
		if (r <= 0)
			return false;
		const uint8_t b = static_cast<uint8_t>(ch);
		len |= static_cast<uint32_t>(b & 0x7Fu) << shift;
		if ((b & 0x80u) == 0)
			break;
		shift += 7;
	}
	if (len == 0 || len > 1048576u)
		return false;
	out.resize(len);
	std::size_t off = 0;
	while (off < len)
	{
		const int r = sock.read(reinterpret_cast<char *>(out.data() + off),
		                        static_cast<int>(len - off));
		if (r <= 0)
			return false;
		off += static_cast<std::size_t>(r);
	}
	return true;
}

bool writeAllSocket(JavaNetwork::Socket &sock, const uint8_t *data, std::size_t len)
{
	return sock.write(reinterpret_cast<const char *>(data), static_cast<int>(len)) && sock.flush();
}

int inferNettyProtocolFromStatus(int reportedProto, const std::string &versionName, int fallbackProbe)
{
	if (isModernJavaProtocol(reportedProto) ||
	    isPreFlatteningNettyProtocol(reportedProto))
		return reportedProto;

	// Parse common version tags in custom proxy/MOTD strings (when proxy
	// sets version.protocol = -1 or 999 or future snapshot >= 0x40000000).
	struct VerTag { const char *needle; int proto; };
	static const VerTag kTags[] = {
	    {"26.3", 777},   {"26.2", 776},   {"26.1", 775},
	    {"1.21.11", 774},{"1.21.10", 773},{"1.21.9", 773}, {"1.21.8", 772},
	    {"1.21.7", 772}, {"1.21.6", 771}, {"1.21.5", 770}, {"1.21.4", 769},
	    {"1.21.3", 768}, {"1.21.2", 768}, {"1.21.1", 767}, {"1.21", 767},
	    {"1.20.6", 766}, {"1.20.5", 766}, {"1.20.4", 765}, {"1.20.3", 765},
	    {"1.20.2", 764}, {"1.20.1", 763}, {"1.20", 763},   {"1.19.4", 762},
	    {"1.19.3", 761}, {"1.19.2", 760}, {"1.19.1", 760}, {"1.19", 759},
	    {"1.18.2", 758}, {"1.18.1", 757}, {"1.18", 757},   {"1.17.1", 756},
	    {"1.17", 755},   {"1.16.5", 754}, {"1.16.4", 754}, {"1.16.3", 753},
	    {"1.16.2", 751}, {"1.16.1", 736}, {"1.16", 735},   {"1.15.2", 578},
	    {"1.14.4", 498}, {"1.13.2", 404}, {"1.12.2", 340}, {"1.12.1", 338},
	    {"1.12", 335},   {"1.11.2", 316}, {"1.10.2", 210}, {"1.9.4", 110},
	    {"1.8.9", 47},   {"1.8", 47},     {"1.7.10", 5},   {"1.7", 4},
	};
	for (const auto &t : kTags)
	{
		if (versionName.find(t.needle) != std::string::npos)
			return t.proto;
	}
	if ((reportedProto & 0x40000000) != 0 || reportedProto > 777)
		return 777;
	return fallbackProbe > 0 ? fallbackProbe : kProtocol189;
}

bool pollNettySlp(const std::string &connectHost, int connectPort,
                  const std::string &handshakeHost, int handshakePort,
                  int probeProto, int &resolvedProtoOut, std::string &motdOut,
                  int &onlineOut, int &maxOut, long long &pingMsOut,
                  std::vector<std::string> *playerNamesOut,
                  std::string *faviconOut = nullptr)
{
	std::unique_ptr<JavaNetwork::Socket> sock = JavaNetwork::createSocket();
	if (sock == nullptr)
		return false;
	// A vanilla 1.6.4 server measured 2.1-3.7 s to answer the ping on the PC (it waits
	// for the MC|PingHost tail before replying to a bare FE 01), so 3.5 s was a coin flip.
	sock->setReadTimeout(6000);
	if (!sock->connect(connectHost, connectPort))
		return false;

	const int usedProbe = probeProto > 0 ? probeProto : kProtocol189;
	ByteWriter hsBody;
	hsBody.varint(0x00);
	hsBody.varint(usedProbe);
	hsBody.utf8String(handshakeHost);
	hsBody.u16(static_cast<uint16_t>(handshakePort));
	hsBody.varint(1); // status

	ByteWriter hsFrame;
	hsFrame.varint(static_cast<int32_t>(hsBody.buf.size()));
	hsFrame.bytes(hsBody.buf);

	// Status request (id=0x00, length=1)
	hsFrame.varint(1);
	hsFrame.varint(0x00);

	if (!writeAllSocket(*sock, hsFrame.buf.data(), hsFrame.buf.size()))
	{
		sock->close();
		return false;
	}

	std::vector<uint8_t> resp;
	if (!readNettyPacketFromSocket(*sock, resp))
	{
		sock->close();
		return false;
	}

	ByteCursor c(resp.data(), resp.size());
	if (c.varint() != 0x00)
	{
		sock->close();
		return false;
	}
	const std::string statusJson = c.utf8String();
	if (!c.ok || statusJson.empty())
	{
		sock->close();
		return false;
	}

	AuthJson::Value root;
	if (AuthJson::parse(statusJson, root))
	{
		if (const AuthJson::Value *ver = root.member("version"))
		{
			int reported = 0;
			std::string verName;
			if (const AuthJson::Value *p = ver->member("protocol"))
			{
				if (p->type == AuthJson::Value::Type::Number)
					reported = static_cast<int>(p->number);
			}
			if (const AuthJson::Value *n = ver->member("name"))
			{
				if (n->type == AuthJson::Value::Type::String)
					verName = n->text;
			}
			resolvedProtoOut = inferNettyProtocolFromStatus(reported, verName, usedProbe);
		}
	}

	if (!translator189::statusTo125(statusJson, motdOut, onlineOut, maxOut, playerNamesOut, faviconOut))
	{
		// Fallback minimal extraction if AuthJson structure differed
		motdOut = "Minecraft Server";
		onlineOut = 0;
		maxOut = 0;
	}

	// Single-socket latency measurement
	const auto t0 = std::chrono::steady_clock::now();
	ByteWriter pingBody;
	pingBody.varint(0x01);
	pingBody.i64(static_cast<int64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
	                                    t0.time_since_epoch())
	                                    .count()));
	ByteWriter pingFrame;
	pingFrame.varint(static_cast<int32_t>(pingBody.buf.size()));
	pingFrame.bytes(pingBody.buf);

	if (writeAllSocket(*sock, pingFrame.buf.data(), pingFrame.buf.size()))
	{
		std::vector<uint8_t> pong;
		if (readNettyPacketFromSocket(*sock, pong))
		{
			const auto t1 = std::chrono::steady_clock::now();
			pingMsOut = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
		}
	}

	sock->close();
	return true;
}

bool pollPreNettySlp(const std::string &host, int port, int requestedProto,
                     int &resolvedProtoOut, std::string &motdOut, int &onlineOut,
                     int &maxOut, long long &pingMsOut)
{
	std::unique_ptr<JavaNetwork::Socket> sock = JavaNetwork::createSocket();
	if (sock == nullptr)
		return false;
	sock->setReadTimeout(3500);
	const auto t0 = std::chrono::steady_clock::now();
	if (!sock->connect(host, port))
		return false;

	// b1.8..1.3 servers expect single byte 0xFE; 1.4..1.6 servers also answer 0xFE 0x01.
	const bool useExtended = (requestedProto == kAutoProtocol || requestedProto >= 39);
	std::vector<uint8_t> req = {0xFE, 0x01};
	if (!useExtended)
		req.resize(1);
	// Java 1.6.4 Packet254ServerPing.writePacketData: FE 01 then a Packet250 "MC|PingHost"
	// (protocol byte, host, port). A 1.6 server only answers right away once it has that
	// tail; 1.4/1.5 servers reply to FE 01 and close, ignoring the rest. The byte is always
	// 78: this is the 1.6 ping, whatever version this build is.
	if (requestedProto == kAutoProtocol || requestedProto >= 73)
	{
		auto put16 = [&req](int v) {
			req.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
			req.push_back(static_cast<uint8_t>(v & 0xFF));
		};
		auto putStr16 = [&req, &put16](const std::string &s) {
			put16(static_cast<int>(s.size()));
			for (unsigned char ch : s) // host names and the channel are ASCII
			{
				req.push_back(0);
				req.push_back(ch);
			}
		};
		req.push_back(0xFA);
		putStr16("MC|PingHost");
		put16(static_cast<int>(1 + 2 + 2 * host.size() + 4));
		req.push_back(static_cast<uint8_t>(kNative164Protocol));
		putStr16(host);
		req.push_back(static_cast<uint8_t>((port >> 24) & 0xFF));
		req.push_back(static_cast<uint8_t>((port >> 16) & 0xFF));
		req.push_back(static_cast<uint8_t>((port >> 8) & 0xFF));
		req.push_back(static_cast<uint8_t>(port & 0xFF));
	}
	if (!writeAllSocket(*sock, req.data(), req.size()))
	{
		sock->close();
		return false;
	}
	uint8_t hdr[3] = {};
	int got = 0;
	while (got < 3)
	{
		const int r = sock->read(reinterpret_cast<char *>(hdr + got), 3 - got);
		if (r <= 0)
			break;
		got += r;
	}
	if (got < 3 || hdr[0] != 0xFF)
	{
		sock->close();
		return false;
	}
	const uint16_t charLen = static_cast<uint16_t>((static_cast<uint16_t>(hdr[1]) << 8) | hdr[2]);
	std::vector<uint8_t> utf16(static_cast<std::size_t>(charLen) * 2u);
	std::size_t off = 0;
	while (off < utf16.size())
	{
		const int r = sock->read(reinterpret_cast<char *>(utf16.data() + off),
		                         static_cast<int>(utf16.size() - off));
		if (r <= 0)
			break;
		off += static_cast<std::size_t>(r);
	}
	const auto t1 = std::chrono::steady_clock::now();
	pingMsOut = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
	sock->close();

	std::string text;
	text.reserve(utf16.size() / 2);
	for (std::size_t i = 0; i + 1 < off; i += 2)
	{
		const uint16_t ch = static_cast<uint16_t>((static_cast<uint16_t>(utf16[i]) << 8) | utf16[i + 1]);
		if (ch == 0)
			text.push_back('\0');
		else if (ch < 0x80u)
			text.push_back(static_cast<char>(ch));
		else if (ch < 0x800u)
		{
			text.push_back(static_cast<char>(0xC0u | (ch >> 6)));
			text.push_back(static_cast<char>(0x80u | (ch & 0x3Fu)));
		}
		else
		{
			text.push_back(static_cast<char>(0xE0u | (ch >> 12)));
			text.push_back(static_cast<char>(0x80u | ((ch >> 6) & 0x3Fu)));
			text.push_back(static_cast<char>(0x80u | (ch & 0x3Fu)));
		}
	}

	// Format A (1.4-1.6): "\xC2\xA7" "1\0proto\0ver\0motd\0online\0max"
	if (text.size() >= 4 && text.rfind("\xC2\xA7" "1", 0) == 0 && text.find('\0') != std::string::npos)
	{
		std::vector<std::string> fields;
		std::size_t start = 0;
		for (std::size_t i = 0; i <= text.size(); ++i)
		{
			if (i == text.size() || text[i] == '\0')
			{
				fields.push_back(text.substr(start, i - start));
				start = i + 1;
			}
		}
		if (fields.size() >= 6)
		{
			const int proto = std::atoi(fields[1].c_str());
			if (proto > 0)
				resolvedProtoOut = proto;
			motdOut = fields[3];
			onlineOut = std::atoi(fields[4].c_str());
			maxOut = std::atoi(fields[5].c_str());
			return true;
		}
	}

	// Format B (b1.8-1.3): "motd§online§max"
	const std::string sep = "\xC2\xA7";
	const std::size_t last = text.rfind(sep);
	const std::size_t prev = (last != std::string::npos && last > 0) ? text.rfind(sep, last - 1) : std::string::npos;
	if (prev != std::string::npos && last != std::string::npos)
	{
		motdOut = text.substr(0, prev);
		onlineOut = std::atoi(text.substr(prev + sep.size(), last - (prev + sep.size())).c_str());
		maxOut = std::atoi(text.substr(last + sep.size()).c_str());
		// b1.8..1.3 answer this old format; kept on 61 as the 1.5.2 build did (an
		// explicit protocol in the server entry is what reaches those servers).
		resolvedProtoOut = kNative152Protocol;
		return true;
	}
	return false;
}

} // namespace

std::unique_ptr<IProtocolAdapter> createProtocolAdapter(int id, const std::string &host, int port)
{
	const char *adapterName = nullptr;
	std::unique_ptr<IProtocolAdapter> adapter;
	if (id == kProtocol189)
	{
		adapterName = "Translator189Adapter";
		adapter = std::make_unique<Translator189Adapter>(host, port);
	}
	else if (isBedrockProtocol(id))
	{
		adapterName = "BedrockAdapter";
		adapter = std::make_unique<BedrockAdapter>(id, host, port);
	}
	else if (isModernJavaProtocol(id))
	{
		adapterName = "ModernJavaAdapter";
		adapter = std::make_unique<ModernJavaAdapter>(id, host, port);
	}
#if OPTICRAFT_NATIVE17
	// 1.7.10 read and written directly (buzon 245). 1.7.2 stays in the adapter below, and so
	// does 1.7.10 when the option is off.
	else if (id == kProtocol1710)
	{
		adapterName = "Connection17";
		adapter = std::make_unique<java17::Connection17>(host, port);
	}
#endif
	else if (isPreFlatteningNettyProtocol(id))
	{
		adapterName = "PreFlatteningAdapter";
		adapter = std::make_unique<PreFlatteningAdapter>(id, host, port);
	}
	else if (isPreNettyProtocol(id))
	{
		adapterName = "PreNettyLegacyAdapter";
		adapter = std::make_unique<PreNettyLegacyAdapter>(id, host, port);
	}
	if (adapter != nullptr)
	{
		const ProtocolDescriptor *desc = findProtocol(id);
		MC_LOG_INFO("proto", "adapter=%s proto=%d (%s) port=%d\n",
		            adapterName, id, desc != nullptr ? desc->name : "?", port);
	}
	else if (!isNativeWireProtocol(id) && id != kAutoProtocol)
	{
		MC_LOG_WARN("proto", "no adapter for proto=%d\n", id);
	}
	return adapter;
}

bool pollServerUnified(const std::string &host, int port, int requestedVersion,
                       int &resolvedVersionOut, std::string &motdOut,
                       int &onlineOut, int &maxOut, long long &pingMsOut,
                       std::vector<std::string> *playerNamesOut,
                       std::string *faviconOut)
{
	resolvedVersionOut = requestedVersion;
	if (playerNamesOut != nullptr)
		playerNamesOut->clear();

	auto logPollResult = [&](const char *kind, bool ok) {
		if (ok)
		{
			const ProtocolDescriptor *desc = findProtocol(resolvedVersionOut);
			MC_LOG_INFO("proto", "poll %s ok: req=%d -> detected=%d (%s) ping=%lldms players=%d/%d\n",
			            kind, requestedVersion, resolvedVersionOut,
			            desc != nullptr ? desc->name : "?", pingMsOut, onlineOut, maxOut);
		}
		else
		{
			MC_LOG_INFO("proto", "poll %s failed: req=%d port=%d\n", kind, requestedVersion, port);
		}
		return ok;
	};

	if (isBedrockProtocol(requestedVersion))
	{
		BedrockPongInfo info{};
		if (!RakNetClient::pingServer(host, port, info, pingMsOut, 1500))
			return logPollResult("bedrock", false);
		motdOut = info.serverName.empty() ? "Bedrock Server" : info.serverName;
		onlineOut = info.onlinePlayers;
		maxOut = info.maxPlayers;
		resolvedVersionOut = (info.protocolVersion >= 400)
		                         ? (kBedrockAutoProtocol + info.protocolVersion)
		                         : kBedrockLatestProtocol;
		return logPollResult("bedrock", true);
	}

	const SrvResolution srv = resolveMinecraftSrv(host, port);
	const std::string &targetHost = srv.host;
	const int targetPort = srv.port;

	if (requestedVersion == kAutoProtocol)
	{
		int protoOut = kDefaultProtocol;
		if (pollNettySlp(targetHost, targetPort, host, port, kProtocol189, protoOut, motdOut,
		                 onlineOut, maxOut, pingMsOut, playerNamesOut, faviconOut))
		{
			resolvedVersionOut = protoOut;
			return logPollResult("auto/netty-47", true);
		}
		// Some modern servers/proxies close status Handshakes claiming protocol 47;
		// retry with a modern Netty probe (1.21.4 = 769) before falling back to Pre-Netty.
		if (pollNettySlp(targetHost, targetPort, host, port, 769, protoOut, motdOut,
		                 onlineOut, maxOut, pingMsOut, playerNamesOut, faviconOut))
		{
			resolvedVersionOut = protoOut;
			return logPollResult("auto/netty-769", true);
		}
		protoOut = kNative164Protocol; // it answers the old ping but may not say its version
		if (pollPreNettySlp(targetHost, targetPort, kAutoProtocol, protoOut, motdOut,
		                    onlineOut, maxOut, pingMsOut))
		{
			resolvedVersionOut = protoOut;
			return logPollResult("auto/pre-netty", true);
		}
		BedrockPongInfo info{};
		if (RakNetClient::pingServer(host, port, info, pingMsOut, 600))
		{
			motdOut = info.serverName.empty() ? "Bedrock Server" : info.serverName;
			onlineOut = info.onlinePlayers;
			maxOut = info.maxPlayers;
			resolvedVersionOut = (info.protocolVersion >= 400)
			                         ? (kBedrockAutoProtocol + info.protocolVersion)
			                         : kBedrockLatestProtocol;
			return logPollResult("auto/bedrock", true);
		}
		return logPollResult("auto", false);
	}

	if (isPreNettyProtocol(requestedVersion) || isNativeWireProtocol(requestedVersion))
	{
		int protoOut = requestedVersion;
		const bool ok = pollPreNettySlp(targetHost, targetPort, requestedVersion, protoOut, motdOut,
		                                onlineOut, maxOut, pingMsOut);
		if (ok && protoOut > 0)
			resolvedVersionOut = protoOut;
		return logPollResult("pre-netty", ok);
	}

	int protoOut = requestedVersion;
	const bool ok = pollNettySlp(targetHost, targetPort, host, port, requestedVersion, protoOut, motdOut,
	                             onlineOut, maxOut, pingMsOut, playerNamesOut, faviconOut);
	if (ok && protoOut > 0)
		resolvedVersionOut = protoOut;
	return logPollResult("netty", ok);
}

} // namespace protocol
