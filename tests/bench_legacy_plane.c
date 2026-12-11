/* Linux comparison to the pinned, unmodified Cubitect source. See VERIFICATION.md. */
#define _GNU_SOURCE
#include "generator.h"
#include "cubiomes_profile.h"
#include <dlfcn.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef int GetMap(int,uint64_t,int,int,int,int,int,int,int,int,int*,int);
typedef int Version(const char*);
static const char *mode_names[]={"cubitect","cubitect-reuse","mine-previous","mine-tiled"};
static GetMap *previous;
static int versions[4];
static const char *release;
enum { SIDE=256, BLOCKS=SIDE*SIDE };
static void require(int cond,const char *msg) {if(!cond){fprintf(stderr,"%s\n",msg);exit(2);}}
static double secs(clockid_t id){struct timespec t;clock_gettime(id,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static uint64_t digest(const int *p,size_t n){uint64_t h=0xcbf29ce484222325ull;for(size_t i=0;i<n;i++)h=(h^(uint64_t)(unsigned)p[i])*1099511628211ull;return h;}
static void run(int mode,int n,int mixed,int *out){
    Generator g;
    uint64_t seeds[]={8675309,3298291898816394386ull,293,514};
    unsigned which_previous=4;
    Range r={1,0,0,SIDE,SIDE,0,1};
    int *cache=NULL;
    if(mode<=1) setupGenerator(&g,versions[mode],0);
    for(int j=0;j<n;j++){
        unsigned which=mixed?(unsigned)j/(unsigned)(n/4):0;
        require(which<4,"seed group is invalid");
        uint64_t seed=seeds[which];
        r.x=((j%8)-4)*SIDE+(mixed?111*(int)which+1:0);
        r.z=((j/8)-n/16)*SIDE-(mixed?91*(int)which+1:0);
        int *dest=out+(size_t)j*BLOCKS;
        if(mode<=1){
            if(which!=which_previous) {
                applySeed(&g,DIM_OVERWORLD,seed);
                if(mode==1&&!cache) cache=allocCache(&g,r);
                which_previous=which;
            }
            int *buf=mode==0?allocCache(&g,r):cache;
            require(buf&&genBiomes(&g,buf,r)==0,"Cubitect generation failed");
            memcpy(dest,buf,BLOCKS*sizeof(int));
            if(mode==0) free(buf);
        }else{
            GetMap *f=mode==2?previous:cv_biomes;
            require(f(versions[mode],seed,0,0,1,r.x,r.z,0,SIDE,SIDE,dest,BLOCKS)==0,"MineBiomes generation failed");
        }
    }
    free(cache);
}
int main(int argc,char **argv){
    require(argc==6,"bench OLD_SO VERSION TILES ROUNDS regular|mixed");
    void *old=dlmopen(LM_ID_NEWLM,argv[1],RTLD_NOW|RTLD_LOCAL);
    require(old!=NULL,old?"":dlerror());
    previous=(GetMap*)dlsym(old,"cv_biomes");
    Version *old_version=(Version*)dlsym(old,"mb_release_id");
    require(previous&&old_version,"old symbols");
    int n=atoi(argv[3]), rounds=atoi(argv[4]), mixed=!strcmp(argv[5],"mixed");
    require(n>0&&n%16==0&&rounds>0&&(mixed||!strcmp(argv[5],"regular")),"bad workload");
    release=argv[2]; versions[2]=old_version(release); versions[3]=mb_release_id(release);
    versions[0]=versions[1]= !strcmp(release,"1.17.1")?MC_1_17_1:
        !strcmp(release,"1.16.5")?MC_1_16_5:!strcmp(release,"1.15.2")?MC_1_15_2:MC_UNDEF;
    require(versions[0]!=MC_UNDEF&&versions[2]>0&&versions[3]>0,"bad release");
    setvbuf(stdout,NULL,_IOLBF,0);
    size_t total=(size_t)n*BLOCKS;
    int *out=malloc(total*sizeof(int)),*ref=malloc(total*sizeof(int));
    require(out&&ref,"cache allocation");
    run(3,n,mixed,ref);
    for(int m=0;m<4;m++){
        run(m,n,mixed,out);
        size_t diff=0;
        for(size_t j=0;j<total;j++)diff+=out[j]!=ref[j];
        printf("verify,%s,%s,%s,%zu,%zu,%016" PRIx64 "\n",release,argv[5],mode_names[m],total,diff,digest(out,total));
    }
    for(int i=0;i<rounds;i++)for(int j=0;j<4;j++){
        int m=(i%2==0?(i/2+j):(4+i/2-j))%4;
        double w=secs(CLOCK_MONOTONIC_RAW), c=secs(CLOCK_THREAD_CPUTIME_ID);
        run(m,n,mixed,out);
        double cpu=secs(CLOCK_THREAD_CPUTIME_ID)-c, wall=secs(CLOCK_MONOTONIC_RAW)-w;
        printf("timing,%s,%s,%s,%d,%d,%.9f,%.9f,%.2f,%.2f,%016" PRIx64 "\n",
            release,argv[5],mode_names[m],i,n,wall,cpu,n/wall,n/cpu,digest(out,total));
    }
    free(out);free(ref);dlclose(old);
}
