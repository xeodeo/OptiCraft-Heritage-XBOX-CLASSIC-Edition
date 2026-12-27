#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace protocol
{

struct SrvResolution
{
	std::string host;
	int port = 25565;
	bool fromSrv = false;
};

// Parse a raw RFC 1035 DNS SRV response packet (wire format).
// Exposed independently so unit tests can verify DNS compression pointers
// and lowest-priority SRV selection deterministically without network I/O.
bool parseDnsSrvResponse(const uint8_t *packet, std::size_t length, uint16_t expectedId,
                         std::string &targetOut, uint16_t &portOut);

// Resolves _minecraft._tcp.<host> when host is not an IP literal and
// defaultPort == 25565 (or when forceQuery is true). Falls back cleanly to
// {host, defaultPort, false} on IP literals, unsupported console SDKs, or
// missing records.
SrvResolution resolveMinecraftSrv(const std::string &host, int defaultPort, bool forceQuery = false);

} // namespace protocol
