// Bot en el PC: el adaptador 1.7 REAL contra un servidor 1.7.10 real. Vuelca lo que el cliente recibiria
// (id nativo + bytes) y manda paquetes nativos. bot17 host puerto segundos salida [ordenes.txt]
#include <winsock2.h>
#include <ws2tcpip.h>
#include "protocol/PreFlatteningAdapter.h"
#include "protocol/WireCodec.h"
#include "Packet.h"
#include "Packet2ClientProtocol.h"
#include "Packet205ClientCommand.h"
#include "Packet51MapChunk.h"
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <thread>
#include <fstream>
#include <sstream>
#include <chrono>
#include <utility>
using namespace protocol;
struct SB: std::streambuf { SOCKET s; char b[65536]; SB(SOCKET x):s(x){} int underflow() override { int n=recv(s,b,sizeof b,0); if(n<=0) return EOF; setg(b,b,b+n); return (unsigned char)b[0]; }
 std::streamsize xsputn(const char*p,std::streamsize n) override { return send(s,p,(int)n,0); } int overflow(int c) override { char ch=(char)c; send(s,&ch,1,0); return c; } };
int main(int c,char**v){ setvbuf(stdout,0,_IONBF,0); WSADATA w; WSAStartup(0x202,&w); SOCKET s=socket(AF_INET,SOCK_STREAM,0); sockaddr_in a{}; a.sin_family=AF_INET; a.sin_port=htons(atoi(v[2])); inet_pton(AF_INET,v[1],&a.sin_addr); if(connect(s,(sockaddr*)&a,sizeof a)){puts("no conecta");return 1;}
 SB buf(s); std::istream is(&buf); std::ostream os(&buf); std::mutex m; PreFlatteningAdapter ad(5,v[1],atoi(v[2]));
 printf("dialecto %d\n",ad.wireDialect());
 { Packet2ClientProtocol p; p.id=2; p.username=c>6?v[6]:"xeobox"; ad.writeTranslated(&p,os); }
 static uint8_t vil[4]={0}; FILE*f=fopen(v[4],"w"); bool fin=false; int n=0;
 std::thread rd([&]{ try{ for(;;){ auto p=ad.readTranslated(is,os); if(!p) break; n++; if(p->id==24&&p->data.size()>5&&p->data[4]==120) memcpy(vil,p->data.data(),4); auto*k=dynamic_cast<Packet51MapChunk*>(p.get());
   if(k) fprintf(f,"51 %d %d %d %d %d %zu\n",k->xCh,k->zCh,(int)k->includeInitialize,k->yChMin,k->yChMax,k->data.size());
   else { fprintf(f,"%d ",p->id); for(auto b:p->data) fprintf(f,"%02x",b); fputc('\n',f);} fflush(f);
   if(p->id==13&&p->data.size()>=41){ std::lock_guard<std::mutex> g(m); Packet r; r.id=13; r.data=p->data; for(int i=0;i<8;i++) std::swap(r.data[8+i],r.data[16+i]); ad.writeTranslated(&r,os);}
   if(p->id==0){ std::lock_guard<std::mutex> g(m); Packet r; r.id=0; r.data=p->data; ad.writeTranslated(&r,os);} } }catch(std::exception&e){ printf("excepcion %s\n",e.what()); } fin=true; });
 auto t0=std::chrono::steady_clock::now(); auto t=[&]{return std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();};
 std::vector<std::pair<double,Packet>> q; if(c>5){ std::ifstream in(v[5]); std::string l; while(std::getline(in,l)){ std::istringstream i(l); double at; int id; std::string h; if(!(i>>at>>id)) continue; i>>h; Packet p; p.id=id; if(h[0]=='V') { q.push_back({at,p}); continue; } for(size_t k=0;k+1<h.size();k+=2) p.data.push_back((uint8_t)strtol(h.substr(k,2).c_str(),0,16)); q.push_back({at,p}); } }
 size_t qi=0; while(!fin && t()<atof(v[3])){ if(qi<q.size()&&t()>=q[qi].first){ std::lock_guard<std::mutex> g(m); Packet&o=q[qi].second; if(o.id==7&&o.data.empty()){ o.data.assign(4,0); o.data.insert(o.data.end(),vil,vil+4); o.data.push_back(0);} ad.writeTranslated(&o,os); qi++; } else Sleep(20); }
 printf("%s tras %.1f s, %d paquetes, %zu enviados\n",fin?"CORTADO":"en pie",t(),n,qi); closesocket(s); rd.join(); fclose(f); return 0; }
