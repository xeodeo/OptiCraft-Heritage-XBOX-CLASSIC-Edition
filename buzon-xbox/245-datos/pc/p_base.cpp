// Lo que ve el cliente y lo que sale por el cable, sin red: p_base proto [sesion|-] [vueltas]
// 1) repite la sesion grabada; 2) tramas al azar y tramas reales estropeadas; 3) paquetes nativos al azar. Semilla = protocolo.
#include "cliente.h"
#include "fijo.h"
#include <fstream>
#include <iterator>
#include <random>
using namespace protocol;
static std::string fichero(const std::string &p) { std::ifstream i(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(i), {}); }
int main(int c, char **v) { const int proto = atoi(v[1]); const std::string ses = c > 2 && v[2][0] != '-' ? v[2] : ""; const int N = c > 3 ? atoi(v[3]) : 20000; iniciaJuego(); setvbuf(stdout, 0, _IOFBF, 1 << 20);
 Cliente cl(proto); std::ostringstream os; auto sal = [&](const char *q) { if (!os.str().empty()) { std::string s = os.str(); printf("%s%s\n", q, s.size() > 6000 ? ("h" + std::to_string(fnv(s.data(), s.size()))).c_str() : hexa(s).c_str()); os.str(""); } };
 const bool netty = proto == 4 || proto == 5 || proto == 47 || proto >= 107; std::vector<std::pair<uint32_t, std::vector<uint8_t>>> reales; int umbral = -1; long np = 0;
 auto manda = [&](int id, const std::string &b) { try { auto p = Packet::getNewPacket(id); if (!p) return; std::istringstream i(b); p->readPacketData(i); cl.escribe(p.get(), os); } catch (std::exception &e) { printf("CX %d\n", id); } printf("C %d", id); sal(" "); puts(""); };
 auto lee = [&](std::istream &is, const char *q, int tope) { int k = 0; try { while (k < tope) { auto p = cl.lee(is, os); sal("W "); if (!p) { if (is.good() && is.peek() != EOF) continue; break; } k++; np++; g_ms += 7; printf("%s%s\n", q, huella(*p).c_str()); } } catch (std::exception &e) { printf("%sEXC\n", q); } sal("W "); return k; };
 if (!ses.empty()) { std::istringstream is(fichero(ses + ".s2c")); std::ifstream ev(ses + ".ev"); std::string l; int n = 0; while (std::getline(ev, l)) { std::istringstream i(l); int en, id; std::string h, b; i >> en >> id >> h; if (en > n) n += lee(is, "S ", en - n); for (size_t k = 0; k + 1 < h.size(); k += 2) b += (char)strtol(h.substr(k, 2).c_str(), 0, 16); manda(id, b); } lee(is, "S ", 1 << 30);
  if (netty) { std::istringstream r(fichero(ses + ".s2c")); bool login = true; uint32_t id; std::vector<uint8_t> b; while (readNettyFrame(r, umbral, id, b)) { if (login) { if (id == 3 && proto >= 47) { umbral = b[0] & 127; if (b[0] & 128) umbral |= (b[1] & 127) << 7; } if (id == 2) login = false; } else reales.push_back({id, b}); b.clear(); } } }
 else { Packet2ClientProtocol p(Packet::wireProtocol(), "a", "127.0.0.1", 25565); try { cl.escribe(&p, os); } catch (std::exception &e) { puts("CX 2"); } sal("W "); if (netty) { ByteWriter w; w.utf8String("00000000-0000-0000-0000-000000000001"); w.utf8String("a"); std::ostringstream f; writeNettyFrame(f, -1, 2, w.buf.data(), w.buf.size()); std::istringstream is(f.str()); lee(is, "S ", 9); } }
 printf("== sesion: %ld paquetes, %zu tramas, umbral %d\n", np, reales.size(), umbral); np = 0;
 std::mt19937 r(proto);
 for (int n = 0; n < N; n++) { std::vector<uint8_t> b; uint32_t id; const int m = r() % 4;
  if (m == 3 && !reales.empty()) { auto &q = reales[r() % reales.size()]; id = q.first; b = q.second; if (b.size() > 20000) continue; int k = r() % 4; while (k-- && !b.empty()) b[r() % b.size()] = r() % 2 ? r() : r() % 4; if (r() % 5 == 0) b.resize(r() % (b.size() + 1)); }
  else { id = netty ? r() % (proto >= 393 ? 0x90 : 0x50) : r() % 256; b.resize(r() % 90); for (auto &x : b) x = m == 0 ? r() : m == 1 ? r() % 16 : (r() % 4 ? 0 : r() % 64); }
  ++g_vuelta; if (!netty && (id == 253 || id == 252)) continue; // cifrado: no llamar a nadie
  std::ostringstream f; if (netty) writeNettyFrame(f, umbral, id, b.data(), b.size()); else { f.put((char)id); f.write((char*)b.data(), b.size()); }
  std::istringstream is(f.str()); char q[24]; snprintf(q, sizeof q, "F%x ", id); if (getenv("ULTIMA") && g_vuelta == atol(getenv("ULTIMA"))) { fprintf(stderr, "trama %x:", id); for (auto x : b) fprintf(stderr, "%02x", x); fputc(10, stderr); } lee(is, q, 4096); }
 printf("== azar: %ld paquetes\n", np);
 for (int n = 0; n < N; n++) { int id = r() % 256; ++g_vuelta; if (id == 2 || id == 252 || id == 1) continue; std::string b(600, 0); const int m = r() % 3; for (auto &x : b) x = m == 0 ? r() % 256 : m == 1 ? r() % 8 : (r() % 4 ? 0 : r() % 64); manda(id, b); }
 printf("== fin reloj %lld\n", (long long)g_ms); return 0; }
