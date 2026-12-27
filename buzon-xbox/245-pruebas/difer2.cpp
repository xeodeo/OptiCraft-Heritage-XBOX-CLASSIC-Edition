// Mismas tramas al azar al adaptador viejo y al nuevo (protocolos 1.9-1.12.1). Vuelca lo que sale por los dos lados.
#include "protocol/PreFlatteningAdapter.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/WireCodec.h"
#include "Packet.h"
#include "Packet2ClientProtocol.h"
#include "Packet205ClientCommand.h"
#include "Packet51MapChunk.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <sstream>
using namespace protocol;
int main(int,char**v){ int proto=atoi(v[1]); std::mt19937 r(proto); PreFlatteningAdapter ad(proto,"h",1); std::ostringstream os0; { Packet2ClientProtocol p; p.id=2; p.username="a"; ad.writeTranslated(&p,os0);} 
 auto rd=[&](uint32_t id,const std::vector<uint8_t>&b){ std::ostringstream f; writeNettyFrame(f,-1,id,b.data(),b.size()); std::istringstream is(f.str()); std::ostringstream os; try{ for(;;){ auto p=ad.readTranslated(is,os); if(!p) break; auto*k=dynamic_cast<Packet51MapChunk*>(p.get()); printf("S %x %d ",id,p->id); if(k) printf("%d %d %d ",k->xCh,k->zCh,k->yChMin); for(auto x:p->data) printf("%02x",x); puts(""); } }catch(std::exception&e){ printf("S %x EXC\n",id); } for(unsigned char x:os.str()) printf("%02x",x); };
 { ByteWriter w; w.utf8String("u"); w.utf8String("a"); rd(2,w.buf); }
 for(int n=0;n<60000;n++){ uint32_t id=r()%0x50; std::vector<uint8_t> b(r()%90); int m=r()%3; for(auto&x:b) x= m==0? r() : m==1? r()%16 : (r()%4? 0: r()%64); if(getenv("TRAZA")){FILE*f=fopen("ult.txt","w"); fprintf(f,"ronda %d id %x len %zu: ",n,id,b.size()); for(auto x:b) fprintf(f,"%02x",x); fclose(f);} if(n==(getenv("SALTA")?atoi(getenv("SALTA")):-1)) continue; rd(id,b);
  int c=r()%256; if(c==2||c==252||c==205||c==1) continue; Packet p; p.id=c; p.data.resize(r()%60); for(auto&x:p.data) x=r()%3?0:r(); std::ostringstream o; try{ ad.writeTranslated(&p,o);}catch(std::exception&){printf("X ");} printf("C %d ",c); for(unsigned char x:o.str()) printf("%02x",x); puts(""); } }
