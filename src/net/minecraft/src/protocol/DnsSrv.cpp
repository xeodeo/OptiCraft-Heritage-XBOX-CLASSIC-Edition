#include "protocol/DnsSrv.h"
#include "platform/PlatformConfig.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <vector>

#if PLATFORM_XBOX && !defined(NO_NETWORK)
#include "platform/Log.h"
#include "xbox/system/XboxNetwork.h"
#elif !PLATFORM_PS2 && !PLATFORM_WII && !PLATFORM_XBOX && !defined(CTR_PLATFORM) && !defined(__PSP__) && !defined(NO_NETWORK)
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <windns.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#endif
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

uint16_t readBe16(const uint8_t *p)
{
	return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

bool decodeDnsName(const uint8_t *pkt, std::size_t len, std::size_t &offset,
                   std::string &out, bool advanceOffset = true)
{
	out.clear();
	std::size_t cur = offset;
	std::size_t endOffset = offset;
	bool jumped = false;
	int steps = 0;

	while (cur < len && steps < 64)
	{
		++steps;
		const uint8_t labelLen = pkt[cur];
		if (labelLen == 0)
		{
			if (!jumped)
				endOffset = cur + 1;
			if (advanceOffset)
				offset = endOffset;
			return true;
		}
		if ((labelLen & 0xC0) == 0xC0)
		{
			if (cur + 1 >= len)
				return false;
			const std::size_t ptr =
			    (static_cast<std::size_t>(labelLen & 0x3F) << 8) | pkt[cur + 1];
			if (ptr >= len)
				return false;
			if (!jumped)
				endOffset = cur + 2;
			cur = ptr;
			jumped = true;
			continue;
		}
		if ((labelLen & 0xC0) != 0)
			return false;
		++cur;
		if (cur + labelLen > len)
			return false;
		if (!out.empty())
			out.push_back('.');
		out.append(reinterpret_cast<const char *>(pkt + cur), labelLen);
		cur += labelLen;
	}
	return false;
}

bool isIpLiteral(const std::string &host)
{
	if (host.empty())
		return true;
	if (host.find(':') != std::string::npos)
		return true; // IPv6 literal
	bool hasDot = false;
	for (char ch : host)
	{
		if (ch == '.')
			hasDot = true;
		else if (!std::isdigit(static_cast<unsigned char>(ch)))
			return false;
	}
	return hasDot;
}

#if !PLATFORM_PS2 && !PLATFORM_WII && !PLATFORM_XBOX && !defined(CTR_PLATFORM) && !defined(__PSP__) && !defined(NO_NETWORK) && !defined(_WIN32)
bool buildSrvQuery(const std::string &qname, uint16_t id, std::vector<uint8_t> &out)
{
	if (qname.empty() || qname.size() > 240)
		return false;
	out.clear();
	// 12-byte RFC 1035 header: ID, RD=1 (0x0100), QDCOUNT=1
	out.push_back(static_cast<uint8_t>(id >> 8));
	out.push_back(static_cast<uint8_t>(id & 0xFF));
	out.push_back(0x01);
	out.push_back(0x00);
	out.push_back(0x00);
	out.push_back(0x01);
	for (int i = 0; i < 6; ++i)
		out.push_back(0x00);

	std::size_t start = 0;
	while (start < qname.size())
	{
		std::size_t dot = qname.find('.', start);
		if (dot == std::string::npos)
			dot = qname.size();
		const std::size_t labelLen = dot - start;
		if (labelLen == 0 || labelLen > 63)
			return false;
		out.push_back(static_cast<uint8_t>(labelLen));
		for (std::size_t i = start; i < dot; ++i)
			out.push_back(static_cast<uint8_t>(qname[i]));
		start = dot + 1;
	}
	out.push_back(0x00); // root label
	out.push_back(0x00);
	out.push_back(33);   // QTYPE = SRV
	out.push_back(0x00);
	out.push_back(1);    // QCLASS = IN
	return true;
}

std::vector<std::string> loadPosixNameservers()
{
	std::vector<std::string> servers;
	std::ifstream f("/etc/resolv.conf");
	std::string line;
	while (std::getline(f, line))
	{
		std::size_t i = 0;
		while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
			++i;
		if (line.compare(i, 10, "nameserver") != 0)
			continue;
		i += 10;
		while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
			++i;
		std::size_t end = i;
		while (end < line.size() && !std::isspace(static_cast<unsigned char>(line[end])))
			++end;
		if (end > i)
		{
			std::string ip = line.substr(i, end - i);
			in_addr addr{};
			if (::inet_aton(ip.c_str(), &addr) != 0)
				servers.push_back(ip);
		}
	}
	return servers;
}
#endif

} // namespace

bool parseDnsSrvResponse(const uint8_t *packet, std::size_t length, uint16_t expectedId,
                         std::string &targetOut, uint16_t &portOut)
{
	if (packet == nullptr || length < 12)
		return false;
	if (readBe16(packet) != expectedId)
		return false;
	const uint16_t flags = readBe16(packet + 2);
	if ((flags & 0x8000) == 0 || (flags & 0x000F) != 0)
		return false;

	const uint16_t qdCount = readBe16(packet + 4);
	const uint16_t anCount = readBe16(packet + 6);
	std::size_t off = 12;

	std::string dummyName;
	for (uint16_t q = 0; q < qdCount; ++q)
	{
		if (!decodeDnsName(packet, length, off, dummyName) || off + 4 > length)
			return false;
		off += 4;
	}

	bool found = false;
	uint16_t bestPriority = 0xFFFF;
	int32_t bestWeight = -1;
	std::string bestTarget;
	uint16_t bestPort = 0;

	for (uint16_t a = 0; a < anCount; ++a)
	{
		if (!decodeDnsName(packet, length, off, dummyName) || off + 10 > length)
			return false;
		const uint16_t rtype = readBe16(packet + off);
		const uint16_t rclass = readBe16(packet + off + 2);
		const uint16_t rdlen = readBe16(packet + off + 8);
		off += 10;
		if (off + rdlen > length)
			return false;

		if (rtype == 33 && rclass == 1 && rdlen >= 7)
		{
			const uint16_t priority = readBe16(packet + off);
			const uint16_t weight = readBe16(packet + off + 2);
			const uint16_t srvPort = readBe16(packet + off + 4);
			std::size_t targetOff = off + 6;
			std::string target;
			if (decodeDnsName(packet, length, targetOff, target, false) &&
			    !target.empty() && target != "." && srvPort > 0)
			{
				if (!found || priority < bestPriority ||
				    (priority == bestPriority && static_cast<int32_t>(weight) > bestWeight))
				{
					found = true;
					bestPriority = priority;
					bestWeight = static_cast<int32_t>(weight);
					bestTarget = target;
					bestPort = srvPort;
				}
			}
		}
		off += rdlen;
	}

	if (!found)
		return false;
	while (!bestTarget.empty() && bestTarget.back() == '.')
		bestTarget.pop_back();
	targetOut = bestTarget;
	portOut = bestPort;
	return true;
}

SrvResolution resolveMinecraftSrv(const std::string &host, int defaultPort, bool forceQuery)
{
	SrvResolution res{host, defaultPort, false};
	if (!forceQuery && defaultPort != 25565)
		return res;
	if (host.empty() || isIpLiteral(host))
		return res;

#if PLATFORM_XBOX && !defined(NO_NETWORK)
	// Xbox has no dnsapi.dll; delegate SRV lookup to XboxNetwork's public-DNS UDP query.
	char target[256];
	int srvPort = 0;
	if (XboxNetwork::resolveMinecraftSrv(host.c_str(), target, sizeof(target), &srvPort))
	{
		res.host = target;
		res.port = srvPort;
		res.fromSrv = true;
		MC_LOG_INFO("proto", "DNS SRV %s -> %s:%d\n", host.c_str(), res.host.c_str(), res.port);
	}
#elif !PLATFORM_PS2 && !PLATFORM_WII && !PLATFORM_XBOX && !defined(CTR_PLATFORM) && !defined(__PSP__) && !defined(NO_NETWORK)
#ifdef _WIN32
	HMODULE dnsMod = ::LoadLibraryA("dnsapi.dll");
	if (dnsMod != nullptr)
	{
		using DnsQueryFn = LONG(WINAPI *)(PCSTR, WORD, DWORD, PVOID, PDNS_RECORD *, PVOID *);
		using DnsFreeFn = VOID(WINAPI *)(PVOID, DNS_FREE_TYPE);
		auto qfn = reinterpret_cast<DnsQueryFn>(::GetProcAddress(dnsMod, "DnsQuery_A"));
		auto ffn = reinterpret_cast<DnsFreeFn>(::GetProcAddress(dnsMod, "DnsRecordListFree"));
		if (qfn != nullptr && ffn != nullptr)
		{
			const std::string qname = "_minecraft._tcp." + host;
			PDNS_RECORD recs = nullptr;
			if (qfn(qname.c_str(), 33, 0, nullptr, &recs, nullptr) == 0 && recs != nullptr)
			{
				bool found = false;
				uint16_t bestPrio = 0xFFFF;
				for (PDNS_RECORD cur = recs; cur != nullptr; cur = cur->pNext)
				{
					if (cur->wType == 33 && cur->Data.SRV.pNameTarget != nullptr &&
					    cur->Data.SRV.wPort > 0 &&
					    (!found || cur->Data.SRV.wPriority < bestPrio))
					{
						found = true;
						bestPrio = cur->Data.SRV.wPriority;
						res.host = reinterpret_cast<const char *>(cur->Data.SRV.pNameTarget);
						while (!res.host.empty() && res.host.back() == '.')
							res.host.pop_back();
						res.port = static_cast<int>(cur->Data.SRV.wPort);
						res.fromSrv = true;
					}
				}
				ffn(recs, DnsFreeRecordList);
			}
		}
		::FreeLibrary(dnsMod);
	}
#else
	const std::vector<std::string> servers = loadPosixNameservers();
	if (servers.empty())
		return res;

	const uint16_t txId = 0x4F43; // 'OC'
	std::vector<uint8_t> query;
	if (!buildSrvQuery("_minecraft._tcp." + host, txId, query))
		return res;

	for (const std::string &ns : servers)
	{
		const int fd = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
		if (fd < 0)
			continue;

		sockaddr_in dst{};
		dst.sin_family = AF_INET;
		dst.sin_port = htons(53);
		if (::inet_aton(ns.c_str(), &dst.sin_addr) == 0)
		{
			::close(fd);
			continue;
		}

		(void)::sendto(fd, query.data(), query.size(), 0,
		               reinterpret_cast<const sockaddr *>(&dst), sizeof(dst));

		fd_set readSet;
		FD_ZERO(&readSet);
		FD_SET(fd, &readSet);
		struct timeval tv{};
		tv.tv_sec = 0;
		tv.tv_usec = 800000; // 800 ms cap
		if (::select(fd + 1, &readSet, nullptr, nullptr, &tv) > 0)
		{
			uint8_t resp[2048];
			const ssize_t n = ::recvfrom(fd, resp, sizeof(resp), 0, nullptr, nullptr);
			if (n > 12)
			{
				std::string target;
				uint16_t srvPort = 0;
				if (parseDnsSrvResponse(resp, static_cast<std::size_t>(n), txId, target, srvPort))
				{
					res.host = target;
					res.port = static_cast<int>(srvPort);
					res.fromSrv = true;
					::close(fd);
					return res;
				}
			}
		}
		::close(fd);
	}
#endif
#else
	(void)host;
	(void)defaultPort;
	(void)forceQuery;
#endif
	return res;
}

} // namespace protocol
