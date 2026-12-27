// Lo que hace NetworkManager con un protocolo, sin sockets ni hilos: traductor o clases Packet nativas.
#pragma once
#include "caida.h"
#include "Packet.h"
#include "Block.h"
#include "Material.h"
#include "ChunkBlockMap.h"
#include "CreativeTabs.h"
#include "WorldType.h"
#include "BiomeGenBase.h"
#include "Item.h"
#include "DataWatcher.h"
#include "ProtocolTranslator340IO.h"
#include "Packet2ClientProtocol.h"
#include "Packet20NamedEntitySpawn.h"
#include "Packet24MobSpawn.h"
#include "Packet51MapChunk.h"
#include "Packet56MapChunks.h"
#include "protocol/ProtocolAdapter.h"
#include "protocol/ProtocolRegistry.h"
#include "protocol/WireCodec.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/java17/Connection17.h"
#include "protocol/java17/Packets17.h"
#include <cstdio>
#include <memory>
#include <sstream>
#include <typeinfo>
namespace protocol { std::unique_ptr<IProtocolAdapter> createProtocolAdapter(int id, const std::string &host, int port); }
struct Cliente {
	int proto; std::unique_ptr<protocol::IProtocolAdapter> ad; std::unique_ptr<Translator340Connection> t340;
	explicit Cliente(int p, const std::string &h = "127.0.0.1", int port = 25565) : proto(p) {
		int horse = 0;
		if (p == 5 && getenv("NATIVO17")) { ad.reset(new protocol::java17::Connection17(h, port)); horse = 1; }
		else if (p == 340) { t340.reset(new Translator340Connection(h, port)); horse = 2; }
		else if (!protocol::isNativeWireProtocol(p)) { ad = protocol::createProtocolAdapter(p, h, port); if (!ad) { printf("sin adaptador %d\n", p); exit(2); } horse = ad->horseWire(); }
		Packet::setWireProtocol(ad ? ad->wireDialect() : t340 ? 61 : p);
		Packet::setTranslatorHorses(horse != 0, horse == 2);
	}
	std::unique_ptr<Packet> lee(std::istream &is, std::ostream &os) {
		if (t340) { auto p = t340->readOneTranslated(is); t340->flushInjected(os); return p; }
		return ad ? ad->readTranslated(is, os) : Packet::readPacket(is, false);
	}
	void escribe(Packet *p, std::ostream &os) { if (t340) { t340->writeTranslated(p, os); t340->flushInjected(os); } else if (ad) ad->writeTranslated(p, os); else Packet::writePacket(p, os); }
};
inline void iniciaJuego() { Material::initialize(); Block::initialize(); ChunkBlockMap::initialize(); Item::initItems(); CreativeTabs::initialize(); WorldType::initialize(); BiomeGenBase::initialize(); (void)Packet::getNewPacket(0); }
inline std::string hexa(const std::string &s) { static const char d[] = "0123456789abcdef"; std::string o; o.reserve(s.size()*2); for (unsigned char c : s) { o += d[c>>4]; o += d[c&15]; } return o; }
inline uint64_t fnv(const void *v, size_t n) { uint64_t h = 1469598103934665603ull; const unsigned char *p = (const unsigned char*)v; while (n--) { h ^= *p++; h *= 1099511628211ull; } return h; }
// El objeto que recibe NetClientHandler: id, tamano y todos sus campos por writePacketData, mas lo que esa funcion no escribe.
inline std::string huella(Packet &p) {
	std::ostringstream o; char t[160];
	try { p.writePacketData(o); } catch (std::exception &e) { o << "!EXC"; }
	std::string s = o.str(), r;
	if (auto *k = dynamic_cast<Packet51MapChunk*>(&p)) { const bool b = k->ensureDecompressed(); snprintf(t, sizeof t, "51 %d %d %d %x %x %d %zu %016llx", k->xCh, k->zCh, (int)k->includeInitialize, k->yChMin, k->yChMax, (int)b, k->chunkData.size(), (unsigned long long)fnv(k->chunkData.data(), k->chunkData.size())); return t; }
	if (auto *k = dynamic_cast<Packet56MapChunks*>(&p)) { r = "56"; k->forEachColumn([&](const Packet56MapChunks::ColumnMeta &c, const byte_t *d, std::size_t n, bool sky) { snprintf(t, sizeof t, " %d,%d,%x,%x,%d,%zu,%016llx", c.chunkX, c.chunkZ, (int)c.primaryMask, (int)c.addMask, (int)sky, n, (unsigned long long)fnv(d, n)); r += t; }); return r; }
	namespace j = protocol::java17;
	if (auto *k = dynamic_cast<j::PacketStatistics17*>(&p)) { r = "300"; for (auto &v : k->values) r += " " + v.first + "=" + std::to_string(v.second); return r; }
	if (auto *k = dynamic_cast<j::PacketWeatherStrength17*>(&p)) { snprintf(t, sizeof t, "301 %d %.9g", (int)k->thunder, k->strength); return t; }
	if (auto *k = dynamic_cast<j::PacketTabComplete17*>(&p)) { r = "302"; for (auto &v : k->matches) r += " " + hexa(v); return r; }
	std::ostringstream m; if (auto *k = dynamic_cast<j::PacketSpawnPlayer17*>(&p)) m << k->uuid << '|' << k->skinUrl() << '|';
	if (auto *k = dynamic_cast<Packet24MobSpawn*>(&p)) DataWatcher::writeObjectsInListToStream(k->getMetadata(), m);
	if (auto *k = dynamic_cast<Packet20NamedEntitySpawn*>(&p)) DataWatcher::writeObjectsInListToStream(k->getWatchedMetadata(), m);
	snprintf(t, sizeof t, "%d ", (int)p.getPacketId()); r = t; r += s.size() > 4000 ? "h" + std::to_string(s.size()) + ":" + std::to_string(fnv(s.data(), s.size())) : hexa(s); if (!m.str().empty()) r += " m" + hexa(m.str()); return r;
}
