// Casos de login y tramas malas de la conexion nativa, en memoria. (El status usa sockets del juego, que en este arnes son de pega.)
#include "cliente.h"
#include "Packet255KickDisconnect.h"
using namespace protocol;
static std::string trama(int id, const std::string &b) { std::ostringstream o; writeNettyFrame(o, -1, id, (const uint8_t*)b.data(), b.size()); return o.str(); }
static std::string txt(const std::string &s) { ByteWriter w; w.utf8String(s); return std::string((char*)w.buf.data(), w.buf.size()); }
static void caso(const char *q, const std::string &b) { _putenv("NATIVO17=1"); Cliente cl(5, "servidor.ejemplo", 25610); std::ostringstream os; Packet2ClientProtocol p(78, "xeobox", "x", 1); cl.escribe(&p, os); printf("%s: ", q); std::istringstream is(b); try { while (auto r = cl.lee(is, os)) { printf("[%s] ", huella(*r).substr(0, 160).c_str()); if (auto *k = dynamic_cast<Packet255KickDisconnect*>(r.get())) printf("motivo \"%s\" ", k->reason.c_str()); } printf("fin limpio"); } catch (std::exception &e) { printf("corta: %s", e.what()); } printf("\n   enviado %s\n", hexa(os.str()).c_str()); }
int main() { iniciaJuego();
 const std::string exito = trama(2, txt("00000000-0000-0000-0000-000000000001") + txt("xeobox"));
 caso("login bien", exito + trama(0, std::string("\0\0\0\7", 4))); caso("expulsado en login", trama(0, txt("{\"text\":\"No estas\",\"color\":\"red\"}"))); caso("expulsado jugando", exito + trama(0x40, txt("\"Adios\"")));
 caso("compresion (1.8)", trama(3, "\1")); caso("sobran bytes", exito + trama(0, "12345")); caso("faltan bytes", exito + trama(0, "123")); caso("id malo", exito + trama(0x41, "")); caso("nombre largo", trama(2, txt("u") + txt("un nombre de mas de 16"))); caso("cortado", exito.substr(0, 9)); }
