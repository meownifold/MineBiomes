/* Consumer compiled only against the unmodified Cubitect headers. */
#include "generator.h"
#include "finders.h"
#include "util.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
static void check(bool ok,const char *detail) {
    if(!ok) {std::fprintf(stderr,"%s\n",detail);std::exit(2);}
}
int main(int argc,char **argv) {
    bool fixed=argc==2&&!std::strcmp(argv[1],"corrected");
    std::printf("layout,%zu,%zu,%zu; version enums,%d,%d\n",
        sizeof(Generator),sizeof(BiomeNoise),sizeof(Range),MC_1_17_1,MC_1_21_3);
    Generator g;
    setupGenerator(&g,MC_1_17_1,0);
    applySeed(&g,DIM_OVERWORLD,(uint64_t)INT64_C(-2492997386863441599));
    const int tx=-98915,tz=131428;
    int p=getBiomeAt(&g,1,tx,0,tz);
    Range r={1,tx-2,tz-2,5,5,63,3};
    check(getMinCacheSize(&g,r.scale,r.sx,r.sy,r.sz)>=75,"stock allocate contract");
    int *cache=allocCache(&g,r); check(cache!=nullptr&&genBiomes(&g,cache,r)==0,"legacy volume generation");
    check(cache[12]==cache[37]&&cache[37]==cache[62],"legacy column expansion");
    std::printf("legacy,%d,%d\n",p,cache[12]);
    if(fixed)check(p==45&&cache[12]==45,"1.17.1 official tie");
    free(cache);
    /* Existing direct layer entry points remain linkable. */
    check(getLayerForScale(&g,4)==g.ls.entry_4,"custom layer API linkage");
    Pos pos{};
    auto ok=getStructurePos(Village,MC_1_17_1,8675309,0,0,&pos);
    std::printf("village,%d,%d,%d\n",ok,pos.x,pos.z);
    setupGenerator(&g,MC_1_21_3,0);
    applySeed(&g,DIM_OVERWORLD,UINT64_C(3298291898816394386));
    int m=getBiomeAt(&g,1,16422,54,40553);
    std::printf("modern,%d,%s\n",m,biome2str(g.mc,m));
    if(fixed)check(m==4,"1.21.3 official witness");
    setupGenerator(&g,MC_1_17_1,0);applySeed(&g,DIM_NETHER,8675309);
    std::printf("nether,%d\n",getBiomeAt(&g,4,0,20,0));
}
