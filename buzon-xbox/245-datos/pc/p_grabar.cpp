// Graba una sesion real: p_grabar host puerto proto segundos salida ordenes.txt [nombre]
// salida.s2c = bytes del servidor tal cual; salida.ev = "n id hex": paquete nativo mandado tras leer n paquetes.
#include <winsock2.h>
#include <ws2tcpip.h>
#include "cliente.h"
#include "EncryptionAdapter_189.h"
#include "Packet205ClientCommand.h"
#include "Packet252SharedKey.h"
#include "Packet253ServerAuthData.h"
#include <chrono>
#include <fstream>
#include <mutex>
#include <thread>
struct SB : std::streambuf { SOCKET s; FILE *f; std::unique_ptr<EncryptionAdapter_189> enc; bool ei = false, eo = false; char b[65536]; SB(SOCKET x, FILE *g) : s(x), f(g) {}
 int underflow() override { int n = recv(s, b, sizeof b, 0); if (n <= 0) return EOF; if (ei) { std::vector<uint8_t> d; enc->decrypt((uint8_t*)b, n, d); memcpy(b, d.data(), n); } fwrite(b, 1, n, f); setg(b, b, b + n); return (unsigned char)b[0]; }
 std::streamsize xsputn(const char *p, std::streamsize n) override { if (!eo) return send(s, p, (int)n, 0); std::vector<uint8_t> t; enc->encrypt((const uint8_t*)p, n, t); return send(s, (const char*)t.data(), (int)n, 0); } int overflow(int c) override { char h = (char)c; xsputn(&h, 1); return c; } };
int main(int c, char **v) { setvbuf(stdout, 0, _IONBF, 0); iniciaJuego(); WSADATA w; WSAStartup(0x202, &w); SOCKET s = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(atoi(v[2])); inet_pton(AF_INET, v[1], &a.sin_addr); if (connect(s, (sockaddr*)&a, sizeof a)) { puts("no conecta"); return 1; }
 const std::string sal = v[5], nom = c > 7 ? v[7] : "xeobox"; const int proto = atoi(v[3]); FILE *f = fopen((sal + ".s2c").c_str(), "wb"), *ev = fopen((sal + ".ev").c_str(), "w"); SB buf(s, f); std::istream is(&buf); std::ostream os(&buf); std::recursive_mutex m; Cliente cl(proto, v[1], atoi(v[2])); int n = 0; bool fin = false;
 auto manda = [&](Packet &p) { std::lock_guard<std::recursive_mutex> g(m); std::ostringstream o; p.writePacketData(o); fprintf(ev, "%d %d %s\n", n, (int)p.getPacketId(), hexa(o.str()).c_str()); fflush(ev); cl.escribe(&p, os); };
 auto mandab = [&](int id, const std::string &b) { auto p = Packet::getNewPacket(id); if (!p) return; std::istringstream i(b); p->readPacketData(i); manda(*p); };
 { Packet2ClientProtocol p(Packet::wireProtocol(), nom, v[1], atoi(v[2])); manda(p); }
 std::map<int,int> cuenta;
 std::thread rd([&] { try { for (;;) { auto p = cl.lee(is, os); if (!p) { if (is.good()) continue; break; } { std::lock_guard<std::recursive_mutex> g(m); n++; cuenta[p->getPacketId()]++; } const int id = p->getPacketId(); if (id == 13) { std::ostringstream o; p->writePacketData(o); std::string b = o.str(); if (b.size() >= 41 && !(proto >= 393)) for (int i = 0; i < 8; i++) std::swap(b[8 + i], b[16 + i]); mandab(13, b); } if (id == 0) manda(*p); if (id == 252) { if (!cl.ad && !cl.t340) buf.ei = true; Packet205ClientCommand r(0); manda(r); }
 if (id == 253) { auto &q = (Packet253ServerAuthData&)*p; buf.enc.reset(new EncryptionAdapter_189()); buf.enc->setupEncryptionRaw((const uint8_t*)q.serverId.data(), q.serverId.size(), (const uint8_t*)q.publicKeyDer.data(), q.publicKeyDer.size(), (const uint8_t*)q.verifyToken.data(), q.verifyToken.size(), true); auto &e = buf.enc->encryptionResponse(); size_t a = e[0] << 8 | e[1], t = 2 + a, k = e[t] << 8 | e[t+1]; Packet252SharedKey r(std::vector<byte_t>(e.begin() + 2, e.begin() + t), std::vector<byte_t>(e.begin() + t + 2, e.begin() + t + 2 + k)); manda(r); buf.eo = true; }
 if (id == 255) printf("EXPULSADO %s\n", huella(*p).c_str()); } } catch (std::exception &e) { printf("excepcion %s\n", e.what()); } fin = true; });
 auto t0 = std::chrono::steady_clock::now(); auto t = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
 std::ifstream in(v[6]); std::string l; while (!fin && std::getline(in, l)) { std::istringstream i(l); double at; int id; std::string h, b; if (!(i >> at >> id)) continue; i >> h; for (size_t k = 0; k + 1 < h.size(); k += 2) b += (char)strtol(h.substr(k, 2).c_str(), 0, 16); while (!fin && t() < at) Sleep(10); mandab(id, b); }
 while (!fin && t() < atof(v[4])) Sleep(20); printf("%s tras %.1f s, %d paquetes:", fin ? "CORTADO" : "en pie", t(), n); for (auto &q : cuenta) printf(" %d:%d", q.first, q.second); puts(""); closesocket(s); rd.join(); fclose(f); fclose(ev); return fin && t() < atof(v[4]); }
