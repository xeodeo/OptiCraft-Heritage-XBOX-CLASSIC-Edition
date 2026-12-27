// Todas las traducciones de bloque, objeto y bioma de 1.7-1.12.2 con el cliente 1.7.10. Compilar con la base y con la rama y comparar.
#include "protocol/PreFlatteningMappings.h"
#include <cstdio>
using namespace protocol;
static bool blk(int id){ return id>0 && (id<=164||(id>=170&&id<=175)||(id>=516&&id<=923)); }
static bool itm(int16_t id){ return blk(id)||(id>=256&&id<=423)||(id>=2256&&id<=2267); }
int main(){ g_nativeBlockExists=&blk;
 for(int i=0;i<256;i++) for(int m=0;m<16;m++){ auto b=mapPreFlatteningBlock((uint16_t)i,(uint8_t)m); printf("bloque %d:%d -> %d:%d\n",i,m,b.id,b.meta); }
 for(int i=1;i<2268;i++) for(int m=0;m<16;m++){ auto b=mapPreFlatteningItemToNative((int16_t)i,(int16_t)m,&itm); printf("objeto %d:%d -> %d:%d\n",i,m,b.id,b.damage); }
 for(int i=0;i<256;i++) printf("bioma %d -> %d\n",i,mapBiomeTo125(i)); }
