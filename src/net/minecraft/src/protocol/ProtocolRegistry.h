#pragma once

#include "protocol/ProtocolAdapter.h"

#include <memory>
#include <string>
#include <vector>

namespace protocol
{

constexpr int kAutoProtocol = 0;
constexpr int kProtocol172 = 4;
constexpr int kProtocol1710 = 5;
// The version of this build, 1.7.10: what is used when nothing else says which one (each
// OptiCraft version has its own: 1.2.5=29, 1.5.2=61, 1.6.4=78, 1.7.10=5). It says nothing
// about how it is read: that is isNativeWireProtocol and createProtocolAdapter.
constexpr int kDefaultProtocol = kProtocol1710;
// Java 1.6.4 (protocol 78): the Packet classes read and write it themselves, no adapter.
constexpr int kNative164Protocol = 78;
// Java 1.5.2 (protocol 61) is also spoken natively, without an adapter: only 7 packets
// differ from 78 and they switch on Packet::wireProtocol(). The translators keep
// emitting 61 bytes too.
constexpr int kNative152Protocol = 61;
inline bool isNativeWireProtocol(int id)
{
	return id == kNative164Protocol || id == kNative152Protocol;
}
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
	int id = kDefaultProtocol;
	const char *name = "1.7.10";
	const char *badge = "1.7.10";
	ProtocolEra era = ProtocolEra::PreFlattening;
	ProtocolFamily family = ProtocolFamily::PreFlatteningNetty;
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
