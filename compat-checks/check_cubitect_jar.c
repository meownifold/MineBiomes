#include "generator.h"
#include "util.h"
#include <string.h>
#include <stdlib.h>
__attribute__((visibility("default"))) int version(const char *v){
    if (!strcmp(v,"1.14.4")) return MC_1_14_4;
    if (!strcmp(v,"1.15.2")) return MC_1_15_2;
    if (!strcmp(v,"1.16.1")) return MC_1_16_1;
    if (!strcmp(v,"1.16.5")) return MC_1_16_5;
    if (!strcmp(v,"1.17.1")) return MC_1_17_1;
    if (!strcmp(v,"1.18.2")) return MC_1_18_2;
    if (!strcmp(v,"1.19.2")) return MC_1_19_2;
    if (!strcmp(v,"1.19.4")) return MC_1_19_4;
    if (!strcmp(v,"1.20.6")) return MC_1_20_6;
    if (!strcmp(v,"1.21.1")) return MC_1_21_1;
    if (!strcmp(v,"1.21.4")) return MC_1_21_WD;
    if (!strcmp(v,"1.21.3")) return MC_1_21_3;
    return 0;
}
__attribute__((visibility("default"))) const char *name(int v,int id){
    return biome2str(v,id);
}
__attribute__((visibility("default"))) int sample(int v, uint64_t seed, int scale,
    int x, int y, int z, int w, int h, int mode, int *out){
    Generator g;
    setupGenerator(&g,v,0); applySeed(&g,DIM_OVERWORLD,seed);
    if(mode==0 || mode==3) {
        int sh=mode==3?2:0;
        Range r={scale,x+sh,z+sh,w,h,y,1};
        int *cache=allocCache(&g,r);
        if(!cache) return 2;
        int rc=genBiomes(&g,cache,r);
        if(!rc) memcpy(out,cache,(size_t)w*h*sizeof(int));
        free(cache);
        return rc;
    }
    if(mode==1) {
        for(int k=0;k<h;k++)for(int i=0;i<w;i++)
            out[k*w+i]=getBiomeAt(&g,scale,x+i,y,z+k);
        return 0;
    }
    for(int k=0;k<h;k++)for(int i=0;i<w;i++){
        int qx,qz;
        voronoiAccess3D(g.sha,x+i,0,z+k,&qx,NULL,&qz);
        out[k*w+i]=getBiomeAt(&g,4,qx,0,qz);
    }
    return 0;
}
