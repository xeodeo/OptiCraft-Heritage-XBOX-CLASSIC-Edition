#include <winsock2.h>
#include <ws2tcpip.h>
#include <SDL_net.h>
struct _TCPsocket { SOCKET s; bool listo; };
struct _SDLNet_SocketSet { TCPsocket t; };
int SDLNet_Init() { WSADATA d; return WSAStartup(0x202, &d); }
const char *SDLNet_GetError() { return "winsock"; }
int SDLNet_ResolveHost(IPaddress *a, const char *h, Uint16 p) { addrinfo q{}, *r = nullptr; q.ai_family = AF_INET; if (getaddrinfo(h, nullptr, &q, &r) || !r) return -1; a->host = ((sockaddr_in *)r->ai_addr)->sin_addr.s_addr; a->port = htons(p); freeaddrinfo(r); return 0; }
TCPsocket SDLNet_TCP_Open(IPaddress *a) { SOCKET s = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in d{}; d.sin_family = AF_INET; d.sin_addr.s_addr = a->host; d.sin_port = a->port; if (connect(s, (sockaddr *)&d, sizeof d)) { closesocket(s); return nullptr; } return new _TCPsocket{s, false}; }
void SDLNet_TCP_Close(TCPsocket t) { closesocket(t->s); delete t; }
SDLNet_SocketSet SDLNet_AllocSocketSet(int) { return new _SDLNet_SocketSet{nullptr}; }
void SDLNet_FreeSocketSet(SDLNet_SocketSet s) { delete s; }
int SDLNet_TCP_AddSocket(SDLNet_SocketSet s, TCPsocket t) { s->t = t; return 1; }
int SDLNet_TCP_DelSocket(SDLNet_SocketSet s, TCPsocket) { s->t = nullptr; return 0; }
int SDLNet_CheckSockets(SDLNet_SocketSet s, Uint32 ms) { fd_set f; FD_ZERO(&f); FD_SET(s->t->s, &f); timeval v{(long)(ms / 1000), (long)(ms % 1000 * 1000)}; int n = select(0, &f, nullptr, nullptr, &v); s->t->listo = n > 0; return n; }
int SDLNet_SocketReady(TCPsocket t) { return t->listo; }
int SDLNet_TCP_Recv(TCPsocket t, void *b, int n) { t->listo = false; return recv(t->s, (char *)b, n, 0); }
int SDLNet_TCP_Send(TCPsocket t, const void *b, int n) { return send(t->s, (const char *)b, n, 0); }
