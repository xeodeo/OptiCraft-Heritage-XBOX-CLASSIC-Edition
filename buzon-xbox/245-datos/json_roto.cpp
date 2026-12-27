// Chat JSON roto y cortado: ninguna cadena puede colgar ni tumbar el lector. Un hilo vigila: 2 s en una cadena = fallo.
#include "protocol/WireCodec.h"
#include "AuthJson.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <thread>
#include <vector>
std::atomic<long> g_n{0}; std::string g_actual;
void una(const std::string &s){ g_actual=s; ++g_n; std::string t(s); (void)protocol::chatJsonToLegacy(t); AuthJson::Value v; (void)AuthJson::parse(t,v); }
int main(){
 std::thread([]{ long a=-1; for(;;){ std::this_thread::sleep_for(std::chrono::seconds(2)); long b=g_n; if(a==b){ printf("COLGADO en la cadena %ld: %.120s\n",b,g_actual.c_str()); fflush(stdout); _Exit(1);} a=b; } }).detach();
 const std::vector<std::string> buenas={ "{\"text\":\"hola\",\"color\":\"red\",\"bold\":true,\"extra\":[{\"text\":\"a\"},\"b\",[1,2,{\"x\":[]}]]}", "{\"translate\":\"chat.type.text\",\"with\":[{\"text\":\"xeo\",\"clickEvent\":{\"action\":\"run_command\",\"value\":\"/help\"}},\"hola\"]}", "[\"a\",{\"text\":\"b\"},[\"c\"]]", "\"solo \\u00a7c texto\"", "{\"translate\":\"death.attack.mob\",\"using\":[\"a\",\"b\"]}" };
 long casos=0; auto p=[&](const std::string&s){ una(s); ++casos; };
 if(protocol::chatJsonToLegacy("[\"a\",{\"text\":\"b\"},[\"c\"]]")!="abc"){ puts("MAL: lista valida"); return 1; }
 if(protocol::chatJsonToLegacy(buenas[0])!="\xC2\xA7""c\xC2\xA7lholaab12"){ printf("MAL: objeto valido: %s\n",protocol::chatJsonToLegacy(buenas[0]).c_str()); return 1; }
 for(auto s:{"[}","[|","[]]","{\"extra\":[}","{\"with\":[}]","{\"x\":[}","[","{","\"","[{","[,","[:]","{\"a\"","{\"a\":","{\"text\":[}}","\"\\u12","\"\\"}) p(s);
 for(auto&b:buenas) for(size_t i=0;i<=b.size();++i){ p(b.substr(0,i)); p(b.substr(i)); for(char c:std::string("[]{}\",:\\ x")){ std::string s=b; if(i<s.size()) s[i]=c; p(s); s=b; s.insert(i,1,c); p(s);} if(i<b.size()){ std::string s=b; s.erase(i,1); p(s);} }
 for(char c:{'[','{','"','\\',','}) for(int n:{17,21,100,32767}) p(std::string(n,c));
 { std::string s; for(int i=0;i<8000;i++) s+="{\"a\":"; p(s); s.clear(); for(int i=0;i<3000;i++) s+="{\"extra\":["; p(s); }
 std::mt19937 r(245); const std::string al="[]{}\",:\\u0 atextrwihsn1"; for(int n=0;n<300000;n++){ std::string s(1,"[{\""[r()%3]); int l=r()%40; while(l--) s+=al[r()%al.size()]; p(s); }
 printf("%ld cadenas, ninguna colgada\n",casos); }
