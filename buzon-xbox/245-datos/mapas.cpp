// Prueba en el PC de las tablas de bloques/objetos/biomas (sin el juego).
#include "protocol/PreFlatteningMappings.h"
#include "protocol/OcProtoTable.h"
#include "protocol/ModernItems164.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <map>
using namespace protocol;
static bool blk(int id){ return id>0 && (id<=159||id==160||(id>=161&&id<=164)||(id>=170&&id<=175)||(id>=516&&id<=923&&id!=642&&id!=648&&id!=821&&id!=825&&id!=827&&id!=831&&id!=820&&id!=826)); }
static bool itm(int16_t id){ return blk(id)||(id>=256&&id<=423)||(id>=512&&id<=515)||(id>=2256&&id<=2267); }
static uint16_t remap(uint16_t p){ switch(p>>4){ case 642: return 163<<4|(p&15); case 648: return 164<<4|(p&15); case 821: return 162<<4; case 827: return 162<<4|1; case 825: return 161<<4; case 831: return 161<<4|1; case 820: return 5<<4|4; case 826: return 5<<4|5;} return p; }
static int stair(int id,int d){ return id==512&&d==0?163<<4:id==512&&d==6?164<<4:-1; }
int fails=0,n=0;
#define CK(c) do{ n++; if(!(c)){ fails++; printf("FALLO %s:%d %s\n",__FILE__,__LINE__,#c);} }while(0)
static bool B(int id,int m,int oi,int om){ auto r=mapPreFlatteningBlock(id,m); if(r.id!=oi||r.meta!=om){printf(" %d:%d -> %d:%d\n",id,m,r.id,r.meta);return false;} return true; }
int main(int c,char**v){
  g_nativeBlockExists=blk; g_remapNativePacked=remap; g_nativeStairItemBlock=stair;
  for(int m=0;m<8;m++){ CK(B(163,m,163,m)); CK(B(164,m,164,m)); }
  for(int m=0;m<16;m++){ CK(B(160,m,160,m)); CK(B(161,m,161,m)); CK(B(162,m,162,m)); CK(B(175,m,175,m)); CK(B(17,m,17,m)); }
  for(int m=0;m<9;m++) CK(B(38,m,38,m));
  CK(B(174,0,174,0)); CK(B(6,13,6,13)); CK(B(126,12,126,12)); CK(B(5,5,5,5));
  // ida y vuelta de objetos 1.7: servidor -> cliente -> servidor
  int malos=0;
  for(int id=1;id<=422;id++){ if(id==36||(id>=165&&id<=169)||(id>=176&&id<256)||id==166||(id>=409&&id<=416)) continue;
    int nm = (id==160||id==95||id==159||id==171||id==35)?16:(id==38?9:(id==175||id==6||id==126||id==5)?6:1);
    for(int d=0;d<nm;d++){ auto a=mapPreFlatteningItemToNative(id,d,itm); auto b=mapNativeItemToPreFlattening(a.id,a.damage,5); if(b.id!=id||b.damage!=d){ if(id<256||id>255){printf(" objeto %d:%d -> %d:%d -> %d:%d\n",id,d,a.id,a.damage,b.id,b.damage); malos++;} } } }
  printf("objetos 1.7 que no vuelven igual: %d\n",malos);
  CK(mapNativeItemToPreFlattening(423,0,47).id==328); CK(mapPreFlatteningItemToNative(423,0,itm).id==363);
  for(int b:{0,22,23,24,35,39,129,140,151,158,160,167}) CK(mapBiomeTo125(b)==b); CK(mapBiomeTo125(127)==9);
  // motor viejo: sin 175 no cambia nada
  g_nativeBlockExists=[](int id){return id>0&&id<=158;}; CK(B(174,0,79,0)); CK(B(38,5,38,0)); CK(mapBiomeTo125(35)==1);
  g_nativeBlockExists=blk;
  for(int i=1;i<c;i++){ std::ifstream f(v[i],std::ios::binary); std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)),{}); uint32_t p=d[6]|d[7]<<8|d[8]<<16|d[9]<<24; OcProtoTable t; bool ok=t.loadFromMemory(d.data(),d.size(),p); CK(ok); if(!ok) continue;
    std::map<int,int> metas; for(uint32_t s=0;s<40000;s++){ int k=t.mapBlockState(s); if((k>>4)==163||(k>>4)==164) metas[k]++; }
    int out=0,bad=0; struct{int id,d;} L[]={{163,0},{164,0},{174,0},{175,0},{175,5},{160,3},{38,1},{38,8},{6,4},{126,5},{349,2},{350,1},{422,0}};
    for(auto&l:L){ int w=findModernWireItem164(p,l.id,l.d); auto*r=w>=0?findModernItem164(p,w):nullptr; if(r&&r->nativeId==l.id&&r->damage==l.d) out++; else bad++; }
    CK(metas.size()==16); CK(bad==0); CK(t.findWireItem(328,0)>0);
    printf("%s proto %u: escaleras %zu orientaciones, objetos %d bien %d mal, vagoneta %d\n",v[i]+(sizeof("resources/proto")-1),p,metas.size(),out,bad,t.findWireItem(328,0)); }
  printf("%d comprobaciones, %d fallos\n",n,fails); return fails!=0; }
