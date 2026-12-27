#include "protocol/RakNetClient.h"

#include "java/System.h"
#include "platform/PlatformConfig.h"

#include <algorithm>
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

// Console RAM guard: bound RakNet split-packet reassembly for 64 MB Xbox / 32 MB PS2.
#if PLATFORM_PS2
constexpr std::size_t kMaxSplitBuckets = 16;
constexpr std::size_t kMaxSplitParts = 256;
constexpr std::size_t kMaxSplitTotalBytes = 512u * 1024u;
#elif PLATFORM_XBOX || PLATFORM_WII || defined(CTR_PLATFORM)
constexpr std::size_t kMaxSplitBuckets = 32;
constexpr std::size_t kMaxSplitParts = 384;
constexpr std::size_t kMaxSplitTotalBytes = 1u * 1024u * 1024u;
#else
constexpr std::size_t kMaxSplitBuckets = 64;
constexpr std::size_t kMaxSplitParts = 512;
constexpr std::size_t kMaxSplitTotalBytes = 4u * 1024u * 1024u;
#endif
constexpr std::size_t kMaxSentHistory = 64;

inline void writeU16BE(std::vector<uint8_t> &b, uint16_t v)
{
	b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
	b.push_back(static_cast<uint8_t>(v & 0xFF));
}

inline void writeU24LE(std::vector<uint8_t> &b, uint32_t v)
{
	b.push_back(static_cast<uint8_t>(v & 0xFF));
	b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
	b.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
}

inline void writeU32BE(std::vector<uint8_t> &b, uint32_t v)
{
	b.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
	b.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
	b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
	b.push_back(static_cast<uint8_t>(v & 0xFF));
}

inline void writeU64BE(std::vector<uint8_t> &b, uint64_t v)
{
	for (int s = 56; s >= 0; s -= 8)
		b.push_back(static_cast<uint8_t>((v >> s) & 0xFF));
}

inline uint16_t readU16BE(const uint8_t *p)
{
	return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

inline uint32_t readU24LE(const uint8_t *p)
{
	return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
	       (static_cast<uint32_t>(p[2]) << 16);
}

inline uint32_t readU32BE(const uint8_t *p)
{
	return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
	       (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

void writeDummyRakAddr(std::vector<uint8_t> &b, int port)
{
	b.push_back(4); // IPv4
	b.push_back(0x80 ^ 0xFF);
	b.push_back(0xFF);
	b.push_back(0xFF);
	b.push_back(0xFE ^ 0xFF);
	writeU16BE(b, static_cast<uint16_t>(port));
}

std::size_t skipRakAddr(const uint8_t *p, std::size_t len)
{
	if (len == 0) return 0;
	const uint8_t ver = p[0];
	if (ver == 4) return (len >= 7) ? 7u : 0u;
	if (ver == 6) return (len >= 29) ? 29u : 0u;
	return 0;
}

} // namespace

bool RakNetClient::parseBedrockMotd(const std::string &motd, BedrockPongInfo &out)
{
	out.rawMotd = motd;
	std::vector<std::string> fields;
	std::size_t start = 0;
	while (start <= motd.size())
	{
		const std::size_t semi = motd.find(';', start);
		if (semi == std::string::npos)
		{
			fields.push_back(motd.substr(start));
			break;
		}
		fields.push_back(motd.substr(start, semi - start));
		start = semi + 1;
	}
	if (fields.size() < 6 || (fields[0] != "MCPE" && fields[0] != "MCEE"))
		return false;
	out.serverName = fields[1];
	out.protocolVersion = std::atoi(fields[2].c_str());
	out.versionName = fields[3];
	out.onlinePlayers = std::atoi(fields[4].c_str());
	out.maxPlayers = std::atoi(fields[5].c_str());
	return true;
}

bool RakNetClient::pingServer(const std::string &host, int port,
                              BedrockPongInfo &infoOut, long long &pingMsOut,
                              int timeoutMs)
{
	auto udp = JavaNetwork::createUdpSocket();
	if (udp == nullptr)
		return false;
	if (!udp->connect(host, port))
		return false;

	const auto t0 = std::chrono::steady_clock::now();
	std::vector<uint8_t> ping;
	ping.reserve(33);
	ping.push_back(0x01); // UnconnectedPing
	writeU64BE(ping, static_cast<uint64_t>(System::currentTimeMillis()));
	ping.insert(ping.end(), kRakNetMagic, kRakNetMagic + 16);
	writeU64BE(ping, 0x4F434850494E4731ull);

	const int perTry = std::max<int>(100, std::min<int>(500, timeoutMs / 2));
	udp->setReadTimeout(perTry);

	uint8_t buf[2048];
	for (int attempt = 0; attempt < 2; ++attempt)
	{
		(void)udp->sendPacket(ping.data(), static_cast<int>(ping.size()));
		const int n = udp->recvPacket(buf, static_cast<int>(sizeof(buf)));
		if (n >= 35 && buf[0] == 0x1C &&
		    std::memcmp(buf + 17, kRakNetMagic, 16) == 0)
		{
			const uint16_t sLen = readU16BE(buf + 33);
			if (35 + static_cast<int>(sLen) <= n)
			{
				const std::string motd(reinterpret_cast<const char *>(buf + 35), sLen);
				if (parseBedrockMotd(motd, infoOut))
				{
					pingMsOut = std::chrono::duration_cast<std::chrono::milliseconds>(
					                std::chrono::steady_clock::now() - t0)
					                .count();
					udp->close();
					return true;
				}
			}
		}
	}
	udp->close();
	return false;
}

std::vector<uint8_t> RakNetClient::encodeFrameSetSingle(uint32_t seqNum,
                                                        uint8_t reliability,
                                                        uint32_t reliableIdx,
                                                        uint32_t orderIdx,
                                                        const uint8_t *payload,
                                                        std::size_t len)
{
	std::vector<uint8_t> out;
	out.reserve(len + 16);
	out.push_back(0x84); // Datagram valid
	writeU24LE(out, seqNum);
	out.push_back(static_cast<uint8_t>((reliability & 0x07u) << 5));
	writeU16BE(out, static_cast<uint16_t>(len * 8u));

	const bool isReliable = (reliability == 2 || reliability == 3 || reliability == 4 ||
	                         reliability == 6 || reliability == 7);
	const bool isSequenced = (reliability == 1 || reliability == 4);
	const bool isOrdered = (reliability == 1 || reliability == 3 || reliability == 4 ||
	                        reliability == 7);
	if (isReliable)
		writeU24LE(out, reliableIdx);
	if (isSequenced)
		writeU24LE(out, 0);
	if (isOrdered)
	{
		writeU24LE(out, orderIdx);
		out.push_back(0); // channel 0
	}
	if (payload != nullptr && len > 0)
		out.insert(out.end(), payload, payload + len);
	return out;
}

bool RakNetClient::parseFrameSetDatagram(const uint8_t *data, std::size_t len,
                                         uint32_t &seqNumOut,
                                         std::vector<std::vector<uint8_t>> &messagesOut,
                                         std::map<uint16_t, RakNetSplitBucket> &splits,
                                         std::size_t &splitTotalBytes)
{
	if (data == nullptr || len < 4 || (data[0] & 0x80u) == 0)
		return false;
	seqNumOut = readU24LE(data + 1);
	std::size_t pos = 4;

	while (pos + 3 <= len)
	{
		const uint8_t flags = data[pos++];
		const uint8_t rel = (flags >> 5) & 0x07u;
		const bool hasSplit = (flags & 0x10u) != 0;
		const uint16_t bitLen = readU16BE(data + pos);
		pos += 2;
		const std::size_t byteLen = (static_cast<std::size_t>(bitLen) + 7u) / 8u;

		const bool isReliable = (rel == 2 || rel == 3 || rel == 4 || rel == 6 || rel == 7);
		const bool isSequenced = (rel == 1 || rel == 4);
		const bool isOrdered = (rel == 1 || rel == 3 || rel == 4 || rel == 7);

		if (isReliable) { if (pos + 3 > len) return false; pos += 3; }
		if (isSequenced) { if (pos + 3 > len) return false; pos += 3; }
		if (isOrdered) { if (pos + 4 > len) return false; pos += 4; }

		uint32_t splitCount = 0;
		uint16_t splitId = 0;
		uint32_t splitIdx = 0;
		if (hasSplit)
		{
			if (pos + 10 > len) return false;
			splitCount = readU32BE(data + pos); pos += 4;
			splitId = readU16BE(data + pos); pos += 2;
			splitIdx = readU32BE(data + pos); pos += 4;
		}
		if (pos + byteLen > len)
			return false;
		const uint8_t *body = data + pos;
		pos += byteLen;

		if (!hasSplit)
		{
			messagesOut.emplace_back(body, body + byteLen);
			continue;
		}

		if (splitCount == 0 || splitCount > kMaxSplitParts || splitIdx >= splitCount)
			continue;
		if (splitTotalBytes + byteLen > kMaxSplitTotalBytes)
		{
			// Drop oldest incomplete split bucket to keep RAM strictly bounded.
			if (!splits.empty())
			{
				splitTotalBytes -= splits.begin()->second.totalBytes;
				splits.erase(splits.begin());
			}
			else
			{
				continue;
			}
		}

		if (splits.find(splitId) == splits.end() && splits.size() >= kMaxSplitBuckets)
		{
			splitTotalBytes -= splits.begin()->second.totalBytes;
			splits.erase(splits.begin());
		}

		RakNetSplitBucket &bucket = splits[splitId];
		if (bucket.totalCount == 0)
		{
			bucket.totalCount = splitCount;
			bucket.parts.resize(splitCount);
		}
		if (bucket.totalCount != splitCount || splitIdx >= bucket.parts.size())
			continue;
		if (bucket.parts[splitIdx].empty())
		{
			bucket.parts[splitIdx].assign(body, body + byteLen);
			bucket.receivedCount++;
			bucket.totalBytes += byteLen;
			splitTotalBytes += byteLen;
		}
		if (bucket.receivedCount == bucket.totalCount)
		{
			std::vector<uint8_t> merged;
			merged.reserve(bucket.totalBytes);
			for (const auto &p : bucket.parts)
				merged.insert(merged.end(), p.begin(), p.end());
			splitTotalBytes -= bucket.totalBytes;
			splits.erase(splitId);
			messagesOut.push_back(std::move(merged));
		}
	}
	return true;
}

RakNetClient::RakNetClient() = default;
RakNetClient::~RakNetClient() { close(); }

bool RakNetClient::connect(const std::string &host, int port, int timeoutMs)
{
	close();
	udp_ = JavaNetwork::createUdpSocket();
	if (udp_ == nullptr || !udp_->connect(host, port))
		return false;

	clientGuid_ = 0x4F43000000000000ull ^ static_cast<uint64_t>(System::currentTimeMillis());
	sendSeq_ = 0;
	sendReliableIdx_ = 0;
	sendOrderIdx_ = 0;
	splitId_ = 0;
	sentDatagrams_.clear();
	pendingAcks_.clear();
	splitBuckets_.clear();
	splitTotalBytes_ = 0;
	inbox_.clear();

	const int sliceMs = std::max<int>(200, timeoutMs / 4);
	udp_->setReadTimeout(250);
	uint8_t rx[2048];
	bool gotReply1 = false;
	bool useCookie = false;
	uint32_t cookie = 0;

	// Step 1: OpenConnectionRequest1 -> OpenConnectionReply1 (MTU negotiation)
	for (uint16_t tryMtu : {uint16_t(1492), uint16_t(1200), uint16_t(576)})
	{
		std::vector<uint8_t> req1(tryMtu, 0);
		req1[0] = 0x05;
		std::memcpy(&req1[1], kRakNetMagic, 16);
		req1[17] = 11; // RakNet protocol 11

		for (int attempt = 0; attempt < 2 && !gotReply1; ++attempt)
		{
			(void)udp_->sendPacket(req1.data(), static_cast<int>(req1.size()));
			const int n = udp_->recvPacket(rx, static_cast<int>(sizeof(rx)));
			if (n >= 28 && rx[0] == 0x06 && std::memcmp(rx + 1, kRakNetMagic, 16) == 0)
			{
				serverGuid_ = 0;
				for (int i = 0; i < 8; ++i)
					serverGuid_ = (serverGuid_ << 8) | rx[17 + i];
				const uint8_t sec = rx[25];
				if (sec && n >= 32)
				{
					useCookie = true;
					cookie = readU32BE(rx + 26);
					mtu_ = readU16BE(rx + n - 2);
				}
				else
				{
					mtu_ = readU16BE(rx + 26);
				}
				mtu_ = std::max<uint16_t>(576, std::min<uint16_t>(1492, mtu_));
				gotReply1 = true;
			}
		}
		if (gotReply1)
			break;
	}
	if (!gotReply1)
	{
		close();
		return false;
	}

	// Step 2: OpenConnectionRequest2 -> OpenConnectionReply2
	std::vector<uint8_t> req2;
	req2.reserve(40);
	req2.push_back(0x07);
	req2.insert(req2.end(), kRakNetMagic, kRakNetMagic + 16);
	if (useCookie)
	{
		writeU32BE(req2, cookie);
		req2.push_back(0); // clientDidNotWriteChallenge
	}
	writeDummyRakAddr(req2, port);
	writeU16BE(req2, mtu_);
	writeU64BE(req2, clientGuid_);

	bool gotReply2 = false;
	for (int attempt = 0; attempt < 3 && !gotReply2; ++attempt)
	{
		(void)udp_->sendPacket(req2.data(), static_cast<int>(req2.size()));
		const int n = udp_->recvPacket(rx, static_cast<int>(sizeof(rx)));
		if (n >= 30 && rx[0] == 0x08 && std::memcmp(rx + 1, kRakNetMagic, 16) == 0)
		{
			mtu_ = std::max<uint16_t>(576, std::min<uint16_t>(1492, readU16BE(rx + n - 3)));
			gotReply2 = true;
		}
	}
	if (!gotReply2)
	{
		close();
		return false;
	}

	// Step 3: RakNet ConnectionRequest (0x09) -> ConnectionRequestAccepted (0x10) -> NewIncomingConnection (0x13)
	std::vector<uint8_t> creq;
	creq.push_back(0x09);
	writeU64BE(creq, clientGuid_);
	writeU64BE(creq, static_cast<uint64_t>(System::currentTimeMillis()));
	creq.push_back(0); // security
	(void)sendReliableOrdered(creq.data(), creq.size());

	connected_.store(true, std::memory_order_release);
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(sliceMs * 2);
	while (std::chrono::steady_clock::now() < deadline && connected_.load(std::memory_order_acquire))
	{
		pumpIncoming(100);
		if (!inbox_.empty())
		{
			if (inbox_.front().size() == 1 && inbox_.front()[0] == 0x10)
			{
				inbox_.pop_front();
				return true;
			}
			return true;
		}
	}
	return connected_.load(std::memory_order_acquire);
}

void RakNetClient::close()
{
	if (connected_.load(std::memory_order_acquire) && udp_ != nullptr)
	{
		const uint8_t disc = 0x15; // DisconnectionNotification
		(void)sendReliableOrdered(&disc, 1);
	}
	connected_.store(false, std::memory_order_release);
	if (udp_ != nullptr)
	{
		udp_->close();
		udp_.reset();
	}
	std::lock_guard<std::mutex> lock(sendMutex_);
	sentDatagrams_.clear();
	pendingAcks_.clear();
	splitBuckets_.clear();
	splitTotalBytes_ = 0;
}

bool RakNetClient::sendReliableOrdered(const uint8_t *payload, std::size_t len)
{
	if (udp_ == nullptr || payload == nullptr || len == 0)
		return false;
	std::lock_guard<std::mutex> lock(sendMutex_);
	const std::size_t maxChunk = (mtu_ > 80) ? static_cast<std::size_t>(mtu_ - 64) : 512u;
	if (len <= maxChunk)
	{
		const uint32_t seq = sendSeq_++;
		const uint32_t ridx = sendReliableIdx_++;
		const uint32_t oidx = sendOrderIdx_++;
		std::vector<uint8_t> dgram = encodeFrameSetSingle(seq, 3, ridx, oidx, payload, len);
		sentDatagrams_[seq] = dgram;
		while (sentDatagrams_.size() > kMaxSentHistory)
			sentDatagrams_.erase(sentDatagrams_.begin());
		return udp_->sendPacket(dgram.data(), static_cast<int>(dgram.size()));
	}

	const uint16_t sid = splitId_++;
	const uint32_t oidx = sendOrderIdx_++;
	const uint32_t partCount = static_cast<uint32_t>((len + maxChunk - 1) / maxChunk);
	std::size_t off = 0;
	for (uint32_t i = 0; i < partCount; ++i)
	{
		const std::size_t piece = std::min<std::size_t>(maxChunk, len - off);
		const uint32_t seq = sendSeq_++;
		const uint32_t ridx = sendReliableIdx_++;
		std::vector<uint8_t> dgram;
		dgram.reserve(piece + 32);
		dgram.push_back(0x84);
		writeU24LE(dgram, seq);
		dgram.push_back(static_cast<uint8_t>((3u << 5) | 0x10u)); // ReliableOrdered + split
		writeU16BE(dgram, static_cast<uint16_t>(piece * 8u));
		writeU24LE(dgram, ridx);
		writeU24LE(dgram, oidx);
		dgram.push_back(0);
		writeU32BE(dgram, partCount);
		writeU16BE(dgram, sid);
		writeU32BE(dgram, i);
		dgram.insert(dgram.end(), payload + off, payload + off + piece);
		sentDatagrams_[seq] = dgram;
		while (sentDatagrams_.size() > kMaxSentHistory)
			sentDatagrams_.erase(sentDatagrams_.begin());
		if (!udp_->sendPacket(dgram.data(), static_cast<int>(dgram.size())))
			return false;
		off += piece;
	}
	return true;
}

bool RakNetClient::sendControl(const uint8_t *payload, std::size_t len)
{
	return sendReliableOrdered(payload, len);
}

bool RakNetClient::sendGameBatch(const uint8_t *batchPayload, std::size_t len)
{
	std::vector<uint8_t> frame;
	frame.reserve(len + 1);
	frame.push_back(0xFE);
	if (batchPayload != nullptr && len > 0)
		frame.insert(frame.end(), batchPayload, batchPayload + len);
	return sendReliableOrdered(frame.data(), frame.size());
}

void RakNetClient::sendAck(const std::vector<uint32_t> &seqs)
{
	if (udp_ == nullptr || seqs.empty())
		return;
	std::vector<uint32_t> sorted = seqs;
	std::sort(sorted.begin(), sorted.end());
	sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

	struct Range { uint32_t a; uint32_t b; };
	std::vector<Range> ranges;
	for (uint32_t v : sorted)
	{
		if (ranges.empty() || v > ranges.back().b + 1)
			ranges.push_back({v, v});
		else
			ranges.back().b = v;
	}
	std::vector<uint8_t> ack;
	ack.push_back(0xC0); // ACK
	writeU16BE(ack, static_cast<uint16_t>(std::min<std::size_t>(ranges.size(), 256u)));
	for (std::size_t i = 0; i < ranges.size() && i < 256u; ++i)
	{
		if (ranges[i].a == ranges[i].b)
		{
			ack.push_back(1);
			writeU24LE(ack, ranges[i].a);
		}
		else
		{
			ack.push_back(0);
			writeU24LE(ack, ranges[i].a);
			writeU24LE(ack, ranges[i].b);
		}
	}
	(void)udp_->sendPacket(ack.data(), static_cast<int>(ack.size()));
}

void RakNetClient::handleInternalMessage(const std::vector<uint8_t> &msg)
{
	if (msg.empty())
		return;
	const uint8_t id = msg[0];
	if (id == 0xFE)
	{
		inbox_.push_back(msg);
		return;
	}
	if (id == 0x10 && msg.size() >= 11) // ConnectionRequestAccepted
	{
		std::size_t off = 1;
		const std::size_t a0 = skipRakAddr(msg.data() + off, msg.size() - off);
		if (a0 == 0) return;
		off += a0 + 2; // sys index u16
		uint64_t pingTime = 0;
		for (int i = 0; i < 10 && off < msg.size(); ++i)
			off += skipRakAddr(msg.data() + off, msg.size() - off);
		if (off + 8 <= msg.size())
		{
			for (int i = 0; i < 8; ++i)
				pingTime = (pingTime << 8) | msg[off + i];
		}

		std::vector<uint8_t> nic;
		nic.push_back(0x13); // NewIncomingConnection
		writeDummyRakAddr(nic, 19132);
		for (int i = 0; i < 10; ++i)
			writeDummyRakAddr(nic, 19132);
		writeU64BE(nic, pingTime);
		writeU64BE(nic, static_cast<uint64_t>(System::currentTimeMillis()));
		(void)sendControl(nic.data(), nic.size());
		// Push synthetic marker so connect() knows handshake completed if desired
		inbox_.push_back({0x10});
		return;
	}
	if (id == 0x00 && msg.size() >= 9) // ConnectedPing -> ConnectedPong (0x03)
	{
		std::vector<uint8_t> pong;
		pong.push_back(0x03);
		pong.insert(pong.end(), msg.begin() + 1, msg.begin() + 9);
		writeU64BE(pong, static_cast<uint64_t>(System::currentTimeMillis()));
		(void)sendControl(pong.data(), pong.size());
		return;
	}
	if (id == 0x15) // DisconnectionNotification
	{
		inbox_.push_back(msg);
		connected_.store(false, std::memory_order_release);
		return;
	}
}

void RakNetClient::pumpIncoming(int timeoutMs)
{
	if (udp_ == nullptr)
		return;
	udp_->setReadTimeout(timeoutMs);
	std::vector<uint8_t> rx(std::max<int>(2048, static_cast<int>(mtu_) + 128));
	const int n = udp_->recvPacket(rx.data(), static_cast<int>(rx.size()));
	if (n < 0)
	{
		connected_.store(false, std::memory_order_release);
		return;
	}
	if (n == 0)
		return;

	const uint8_t hdr = rx[0];
	if ((hdr & 0x80u) != 0)
	{
		uint32_t seq = 0;
		std::vector<std::vector<uint8_t>> msgs;
		if (parseFrameSetDatagram(rx.data(), static_cast<std::size_t>(n), seq, msgs,
		                          splitBuckets_, splitTotalBytes_))
		{
			{
				std::lock_guard<std::mutex> lock(ackMutex_);
				pendingAcks_.push_back(seq);
			}
			for (const auto &m : msgs)
				handleInternalMessage(m);
		}
		std::vector<uint32_t> toAck;
		{
			std::lock_guard<std::mutex> lock(ackMutex_);
			toAck.swap(pendingAcks_);
		}
		if (!toAck.empty())
			sendAck(toAck);
	}
	else if (hdr == 0xC0) // ACK from server -> prune sentHistory
	{
		if (n >= 3)
		{
			std::size_t pos = 1;
			const uint16_t recCnt = readU16BE(rx.data() + pos);
			pos += 2;
			std::lock_guard<std::mutex> lock(sendMutex_);
			for (uint16_t r = 0; r < recCnt && pos < static_cast<std::size_t>(n); ++r)
			{
				const uint8_t isSingle = rx[pos++];
				if (isSingle && pos + 3 <= static_cast<std::size_t>(n))
				{
					sentDatagrams_.erase(readU24LE(rx.data() + pos));
					pos += 3;
				}
				else if (!isSingle && pos + 6 <= static_cast<std::size_t>(n))
				{
					const uint32_t a = readU24LE(rx.data() + pos);
					const uint32_t b = readU24LE(rx.data() + pos + 3);
					pos += 6;
					for (uint32_t k = a; k <= b; ++k) sentDatagrams_.erase(k);
				}
			}
		}
	}
	else if (hdr == 0xA0 && n >= 3) // NACK -> retransmit missing seqs
	{
		std::size_t pos = 1;
		const uint16_t recCnt = readU16BE(rx.data() + pos);
		pos += 2;
		std::lock_guard<std::mutex> lock(sendMutex_);
		for (uint16_t r = 0; r < recCnt && pos < static_cast<std::size_t>(n); ++r)
		{
			const uint8_t isSingle = rx[pos++];
			if (isSingle && pos + 3 <= static_cast<std::size_t>(n))
			{
				const auto it = sentDatagrams_.find(readU24LE(rx.data() + pos));
				if (it != sentDatagrams_.end())
					(void)udp_->sendPacket(it->second.data(), static_cast<int>(it->second.size()));
				pos += 3;
			}
			else if (!isSingle && pos + 6 <= static_cast<std::size_t>(n))
			{
				const uint32_t a = readU24LE(rx.data() + pos);
				const uint32_t b = readU24LE(rx.data() + pos + 3);
				pos += 6;
				for (uint32_t k = a; k <= b; ++k)
				{
					const auto it = sentDatagrams_.find(k);
					if (it != sentDatagrams_.end())
						(void)udp_->sendPacket(it->second.data(), static_cast<int>(it->second.size()));
				}
			}
		}
	}
}

bool RakNetClient::receiveMessage(std::vector<uint8_t> &msgOut, int timeoutMs)
{
	while (inbox_.empty() && connected_.load(std::memory_order_acquire))
		pumpIncoming(timeoutMs);

	while (!inbox_.empty())
	{
		std::vector<uint8_t> m = std::move(inbox_.front());
		inbox_.pop_front();
		if (!m.empty() && m[0] == 0x10)
			continue; // Skip internal accept notification during gameplay reads
		msgOut = std::move(m);
		return true;
	}
	return false;
}

void RakNetClient::tick()
{
	std::vector<uint32_t> toAck;
	{
		std::lock_guard<std::mutex> lock(ackMutex_);
		toAck.swap(pendingAcks_);
	}
	if (!toAck.empty())
		sendAck(toAck);
}

} // namespace protocol
