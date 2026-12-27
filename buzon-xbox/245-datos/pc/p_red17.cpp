// p_red17 host puerto segundos [libro]: NetworkManager de verdad (hilos, socket, cambio a cifrado) contra un servidor 1.7.10.
// La cuenta es de mentira: joinServer solo escribe el hash, que Cifra.java compara con el suyo. NATIVO17=1: protocolo 5 nativo.
#include "cliente.h"
#include "NetworkManager.h"
#include "NetHandler.h"
#include "MicrosoftAccount.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "Packet0KeepAlive.h"
#include "Packet1Login.h"
#include "Packet3Chat.h"
#include "Packet13PlayerLookMove.h"
#include "Packet102WindowClick.h"
#include "Packet204ClientInfo.h"
#include "Packet203AutoComplete.h"
#include "Packet205ClientCommand.h"
#include "Packet250CustomPayload.h"
#include "Packet255KickDisconnect.h"
#include "protocol/PreFlatteningAdapter.h"
#include <map>
#include <random>
#include <thread>
#include <chrono>
// Antes que las de la biblioteca (--allow-multiple-definition).
namespace MicrosoftAccounts {
bool hasAccount() { return true; }
bool ensureFreshToken(std::string &, const std::atomic<bool> *, bool) { return true; }
bool joinServer(const std::string &h, std::string &, const std::atomic<bool> *) { printf("HASH %s\n", h.c_str()); fflush(stdout); return true; }
}
namespace protocol { std::unique_ptr<IProtocolAdapter> createProtocolAdapter(int id, const std::string &h, int p) {
	if (getenv("NATIVO17")) return std::make_unique<java17::Connection17>(h, p);
	return std::make_unique<PreFlatteningAdapter>(id, h, p); } }
struct Mano : NetHandler {
	NetworkManager *red = nullptr; std::map<int, int> n; bool fuera = false, dentro = false; int chat = 0;
	void registerPacket(Packet &p) override { n[p.getPacketId()]++; }
	void handleKeepAlive(Packet0KeepAlive &p) override { n[0]++; red->addToSendQueue(new Packet0KeepAlive(p.randomId)); }
	void handleLogin(Packet1Login &) override { dentro = true; printf("LOGIN\n"); red->addToSendQueue(new Packet204ClientInfo("en_US", 1, 0, true, 2, true)); std::string b = "vanilla"; red->addToSendQueue(Packet250CustomPayload::make("MC|Brand", std::vector<byte_t>(b.begin(), b.end()))); }
	void handleFlying(Packet10Flying &p) override { n[13]++; red->addToSendQueue(new Packet13PlayerLookMove(p.xPosition, p.yPosition, p.stance, p.zPosition, p.yaw, p.pitch, false)); }
	void handleMapChunk(Packet51MapChunk &) override { n[51]++; }
	void handleMapChunks(Packet56MapChunks &p) override { p.forEachColumn([&](const Packet56MapChunks::ColumnMeta &, const byte_t *, std::size_t, bool) { n[51]++; }); }
	void handleChat(Packet3Chat &p) override { ++chat; printf("CHAT %s\n", p.message.c_str()); }
	void handleStatistics17(protocol::java17::PacketStatistics17 &p) override { printf("ESTADISTICAS %s\n", huella(p).c_str()); }
	void handleWeatherStrength17(protocol::java17::PacketWeatherStrength17 &p) override { static int v[2]; if (v[p.thunder]++ % 40 == 0) printf("TIEMPO %s\n", huella(p).c_str()); }
	void handleTabComplete17(protocol::java17::PacketTabComplete17 &p) override { printf("TAB"); for (auto &m : p.matches) printf(" %s", m.c_str()); printf("\n"); }
	void handleKickDisconnect(Packet255KickDisconnect &p) override { fuera = true; printf("ECHADO %s\n", p.reason.c_str()); }
	void handleErrorMessage(const std::string &m, const std::vector<std::string> &a) override { if (!fuera) printf("DESCONEXION %s | %s\n", m.c_str(), a.empty() ? "" : a[0].c_str()); fuera = true; }
};
int main(int c, char **v) {
	iniciaJuego(); setvbuf(stdout, nullptr, _IONBF, 0);
	Mano h; const int seg = atoi(v[3]); const bool libro = c > 4 && !strcmp(v[4], "libro");
	{ NetworkManager red(v[1], atoi(v[2]), "x", &h, 5); h.red = &red;
	red.addToSendQueue(new Packet2ClientProtocol(61, "Player", v[1], atoi(v[2])));
	for (int t = 0; t < seg * 20 && !h.fuera; ++t) {
		red.processReadPackets();
		if (h.dentro && t % 60 == 20) red.addToSendQueue(new Packet3Chat("eco " + std::to_string(t)));
		if (h.dentro && t == 100) { red.addToSendQueue(new Packet203AutoComplete("/ti")); auto *e = new Packet205ClientCommand(); e->forceRespawn = 2; red.addToSendQueue(e); }
		if (libro && t == seg * 10) { ItemStack s(386, 1, 0); std::mt19937 r(245); std::vector<byte_t> b(60000); for (auto &x : b) x = (byte_t)r(); auto *g = new NBTTagCompound(); g->setByteArray("pages", b); s.setTagCompound(g); red.addToSendQueue(new Packet102WindowClick(0, 36, 0, false, &s, 1)); printf("LIBRO\n"); }
		++g_vuelta; std::this_thread::sleep_for(std::chrono::milliseconds(50)); }
	printf("%s; trozos %d, chat %d, recibidos %zu, enviados %zu bytes\n", h.fuera ? "FUERA" : "EN PIE", h.n[51], h.chat, red.getSocketReceivedByteCount(), red.getSocketSentByteCount());
	}
	printf("FIN LIMPIO\n"); return 0;
}
