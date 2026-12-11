/* Native-only paired benchmark against the cubiomes-p baseline .so. */
#define _GNU_SOURCE
#include "cubiomes_profile.h"
#include <dlfcn.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef int Point(int, uint64_t, int, int, int, int, int);
typedef int Version(const char *);

static double seconds(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

int main(int argc,char **argv)
{
    if (argc != 2) { fprintf(stderr,"Usage: %s /absolute/path/to/baseline.so\n",argv[0]); return 2; }
    /* A separate link-map prevents old cv_biome_at calling the new cv_biomes. */
    void *old = dlmopen(LM_ID_NEWLM, argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!old) { fprintf(stderr,"%s\n",dlerror()); return 2; }
    Point *point = (Point *)dlsym(old,"cv_biome_at");
    Version *version = (Version *)dlsym(old,"cv_version_id");
    if (!point || !version) return 2;
    int a = version("26.3"), b = mb_release_id("26.3");
    if (!a || !b) return 2;
    enum { N=40000, R=6 };
    uint64_t *seeds = malloc(N*sizeof(*seeds));
    int *ids = malloc(N*sizeof(*ids));
    if (!seeds || !ids) return 2;
    for (int i=0;i<N;i++) seeds[i]=(uint64_t)i;
    if (mb_seed_biomes(b,0,0,64,0,seeds,1024,ids,N)) return 3;
    for (int i=0;i<1024;i++) if (ids[i]!=point(a,seeds[i],0,0,0,64,0)) return 3;
    uint64_t baseline=0;
    for(int r=0;r<R;r++) for(int s=0;s<3;s++) {
        int mode=(s+r)%3;
        double t=seconds();
        if (mode==2) {
            if (mb_seed_biomes(b,0,0,64,0,seeds,N,ids,N)) return 3;
        } else {
            Point *fn = mode==0 ? point : cv_biome_at;
            for (int i=0;i<N;i++) ids[i]=fn(mode==0?a:b,seeds[i],0,0,0,64,0);
        }
        double duration=seconds()-t;
        uint64_t sum=0;
        for(int i=0;i<N;i++) sum=sum*131+(unsigned)ids[i];
        if (!r&&!s) baseline=sum;
        if (sum!=baseline) return 4;
        printf("%d %s %.6f %.0f %016" PRIx64 "\n",r,
            mode==0?"old-point":mode==1?"new-point":"new-batch",duration,N/duration,sum);
        fflush(stdout);
    }
    free(seeds); free(ids);
    dlclose(old);
    return 0;
}
