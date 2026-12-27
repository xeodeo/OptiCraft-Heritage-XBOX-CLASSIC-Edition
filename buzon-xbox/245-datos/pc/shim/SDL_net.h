// SDL_net no está en el árbol: lo justo para JavaNetwork.cpp, sobre Winsock (red_pc.cpp).
#pragma once
#include <SDL.h>
struct IPaddress { Uint32 host; Uint16 port; };
typedef struct _TCPsocket *TCPsocket;
typedef struct _SDLNet_SocketSet *SDLNet_SocketSet;
int SDLNet_Init(); const char *SDLNet_GetError(); int SDLNet_ResolveHost(IPaddress *, const char *, Uint16);
TCPsocket SDLNet_TCP_Open(IPaddress *); void SDLNet_TCP_Close(TCPsocket);
SDLNet_SocketSet SDLNet_AllocSocketSet(int); void SDLNet_FreeSocketSet(SDLNet_SocketSet);
int SDLNet_TCP_AddSocket(SDLNet_SocketSet, TCPsocket); int SDLNet_TCP_DelSocket(SDLNet_SocketSet, TCPsocket);
int SDLNet_CheckSockets(SDLNet_SocketSet, Uint32); int SDLNet_SocketReady(TCPsocket);
int SDLNet_TCP_Recv(TCPsocket, void *, int); int SDLNet_TCP_Send(TCPsocket, const void *, int);
