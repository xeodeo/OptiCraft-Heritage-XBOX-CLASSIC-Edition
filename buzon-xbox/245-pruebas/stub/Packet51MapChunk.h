#pragma once
#include "Packet.h"
#include "java/Type.h"
class Packet51MapChunk: public Packet { public: int xCh=0,zCh=0,yChMin=0,yChMax=0; bool includeInitialize=false;
 void setDecoded(int x,int z,bool g,int m,std::vector<byte_t>&&d,int a){ id=51; xCh=x; zCh=z; includeInitialize=g; yChMin=m; yChMax=a; data.assign(d.begin(),d.end()); } };
