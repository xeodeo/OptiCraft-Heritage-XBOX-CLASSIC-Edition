// La sesion grabada de un servidor 1.7.10 por el adaptador y por la conexion nativa: tienen que salir los mismos objetos.
// p_igual17 sesion   (diferencias queridas: ver normaliza)
#include "cliente.h"
#include <fstream>
#include <iterator>
#include <map>
using namespace protocol;
struct Linea { std::string clave, texto; };
// Una columna = la misma linea venga en un Packet51 o dentro de un Packet56. En el Nether/End el adaptador rellena el cielo
// con 0xFF: solo se comparan bloques, datos, luz y biomas cuando el nativo no trae cielo.
static void columna(std::vector<Linea> &o, int x, int z, int pm, int am, bool todo, const byte_t *d, size_t n, bool sky) {
	int s = 0, a = 0; for (int i = 0; i < 16; i++) { s += pm >> i & 1; a += am >> i & 1; } const size_t base = size_t(s) * 8192; char t[200];
	const size_t bio = todo ? 256 : 0; const uint64_t h1 = fnv(d, std::min(n, base)), hs = sky && n >= base + s * 2048u ? fnv(d + base, s * 2048u) : 0, hb = n >= bio ? fnv(d + n - bio, bio) : 0;
	snprintf(t, sizeof t, "col %d %d %x %x %d %016llx cielo %016llx bio %016llx", x, z, pm, am, (int)todo, (unsigned long long)h1, (unsigned long long)hs, (unsigned long long)hb); o.push_back({"51", t}); }
static std::vector<Linea> normaliza(Packet &p) { std::vector<Linea> o;
	if (auto *k = dynamic_cast<Packet56MapChunks*>(&p)) { k->forEachColumn([&](const Packet56MapChunks::ColumnMeta &c, const byte_t *d, size_t n, bool sky) { columna(o, c.chunkX, c.chunkZ, c.primaryMask, c.addMask, true, d, n, sky); }); return o; }
	if (auto *k = dynamic_cast<Packet51MapChunk*>(&p)) { if (k->includeInitialize && k->yChMin == 0) { char t[60]; snprintf(t, sizeof t, "quita %d %d", k->xCh, k->zCh); o.push_back({"51", t}); return o; } k->ensureDecompressed(); columna(o, k->xCh, k->zCh, k->yChMin, k->yChMax, k->includeInitialize, k->chunkData.data(), k->chunkData.size(), true); return o; }
	o.push_back({std::to_string((int)p.getPacketId()), huella(p)}); return o; }
static std::vector<Linea> pasa(const std::string &b, bool nativo) { if (nativo) _putenv("NATIVO17=1"); else _putenv("NATIVO17="); Cliente cl(5); std::ostringstream os; std::vector<Linea> o; { Packet2ClientProtocol p(78, "xeobox", "127.0.0.1", 25610); cl.escribe(&p, os); } std::istringstream is(b);
	try { while (auto p = cl.lee(is, os)) for (auto &l : normaliza(*p)) o.push_back(l); } catch (std::exception &e) { printf("%s EXC %s\n", nativo ? "nativo" : "adaptador", e.what()); } return o; }
int main(int, char **v) { iniciaJuego(); std::ifstream f(v[1], std::ios::binary); const std::string b(std::istreambuf_iterator<char>(f), {}); auto a = pasa(b, false), n = pasa(b, true); printf("adaptador %zu, nativo %zu\n", a.size(), n.size());
	// En orden dentro de cada tipo de paquete: lo que un lado no manda se ve como sobrante de ese tipo.
	std::map<std::string, std::pair<std::vector<std::string>, std::vector<std::string>>> m; for (auto &l : a) m[l.clave].first.push_back(l.texto); for (auto &l : n) m[l.clave].second.push_back(l.texto);
	int mal = 0; for (auto &q : m) { auto &x = q.second.first, &y = q.second.second; int d = 0; for (size_t i = 0; i < std::max(x.size(), y.size()); i++) { const std::string u = i < x.size() ? x[i] : "-", w = i < y.size() ? y[i] : "-"; if (u != w && d++ < 3) printf("%s #%zu\n  A %.700s\n  N %.700s\n", q.first.c_str(), i, u.c_str(), w.c_str()); } printf("paquete %s: %zu/%zu, %d distintos\n", q.first.c_str(), x.size(), y.size(), d); mal += d; } printf("TOTAL distintos %d\n", mal); return mal != 0; }
