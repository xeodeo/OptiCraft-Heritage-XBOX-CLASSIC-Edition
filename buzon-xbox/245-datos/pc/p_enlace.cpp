// Solo comprueba que las clases reales enlazan.
#include "Packet.h"
#include "protocol/ProtocolAdapter.h"
#include <cstdio>
int main(){ for(int i=0;i<256;i++){ auto p=Packet::getNewPacket(i); if(p) printf("%d ",i);} puts(""); }
