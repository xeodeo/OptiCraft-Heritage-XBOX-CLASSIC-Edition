#pragma once

#include "protocol/ProtocolAdapter.h"

#include <memory>
#include <string>
#include <vector>

namespace protocol
{

constexpr int kAutoProtocol = 0;
// Java 1.6.4 (protocol 78) is the native client wire protocol of the 1.6.4 build (each
// OptiCraft version speaks its own real protocol: 1.2.5=29, 1.5.2=61, 1.6.4=78).
constexpr int kNativeProtocol = 78;
// Java 1.5.2 (protocol 61) is also spoken natively, without an adapter: only 7 packets
// differ from 78 and they switch on Packet::wireProtocol(). The translators keep
// emitting 61 bytes too.
constexpr int kNative152Protocol = 61;
inline bool isNativeWireProtocol(int id)
{
	return id == kNativeProtocol || id == kNative152Protocol;
}
constexpr int kProtocol172 = 4;
constexpr int kProtocol1710 = 5;
constexpr int kProtocol189 = 47;
constexpr int kProtocol1122 = 340;
constexpr int kProtocol1132 = 404;
constexpr int kProtocol1165 = 754;
constexpr int kProtocol1204 = 765;
constexpr int kProtocol1214 = 769;
constexpr int kProtocol263 = 777;
constexpr int kBedrockAutoProtocol = 100000;
constexpr int kBedrockLatestProtocol = 102193;

enum class ProtocolEra
{
	Auto = 0,
	ModernJava = 1,    // 1.13 - 26.3
	PreFlattening = 2, // 1.7.2 - 1.12.2
	Legacy = 3,        // Beta 1.7.3 - 1.6.4 (incl. 1.2.5 Native)
	Bedrock = 4        // Bedrock Edition (RakNet UDP)
};

struct ProtocolDescriptor
{
	int id = kNativeProtocol;
	const char *name = "1.2.5";
	const char *badge = "1.2.5";
	ProtocolEra era = ProtocolEra::Legacy;
	ProtocolFamily family = ProtocolFamily::Native125;
	bool supported = true;
	int defaultPort = 25565;
};

const std::vector<ProtocolDescriptor> &allProtocols();
std::vector<const ProtocolDescriptor *> protocolsInEra(ProtocolEra era);
const ProtocolDescriptor *findProtocol(int id);
ProtocolCapabilities capabilitiesForProtocol(int id);
int nextProtocolInList(int currentId, int delta);
int canonicalOcProtoId(int javaProtocolId);

bool isBedrockProtocol(int id);
bool isPreNettyProtocol(int id);
bool isPreFlatteningNettyProtocol(int id);
bool isModernJavaProtocol(int id);

// Factory + status probe implemented cleanly in ProtocolAdapterFactory.cpp
// so registry/metadata consumers can link without pulling full Packet/IO deps.
std::unique_ptr<IProtocolAdapter> createProtocolAdapter(int id, const std::string &host, int port);

bool pollServerUnified(const std::string &host, int port, int requestedVersion,
                       int &resolvedVersionOut, std::string &motdOut,
                       int &onlineOut, int &maxOut, long long &pingMsOut,
                       std::vector<std::string> *playerNamesOut = nullptr,
                       std::string *faviconOut = nullptr);

} // namespace protocol
