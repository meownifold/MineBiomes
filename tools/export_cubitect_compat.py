#!/usr/bin/env python3
"""Build a source-level Cubiomes substitution from the exact upstream pin."""
import argparse
from pathlib import Path
import shutil
import subprocess

PIN = "e61f90580cbdd883214a8054670dacae655e59c0"
ROOT = Path(__file__).resolve().parents[1]

LEGACY = '''/* Exact column zoom on a normal, unmodified Overworld layer stack. */
static int mb_compat_legacy_plane(const Generator *g, int *cache, Range r)
{
    r.y = 0;
    Range source = getVoronoiSrcRange(r);
    source.y = 0;
    source.sy = 1;
    int *quarts = allocCache(g, source);
    if (!quarts) return -1;
    int rc = genArea(g->ls.entry_4, quarts, source.x, source.z, source.sx, source.sz);
    if (!rc) {
        mb_legacy_zoom_plane(g->sha, r, source, quarts, cache);
        size_t plane = (size_t)r.sx * r.sz;
        for (int y = 1; y < r.sy; ++y)
            memcpy(cache + y*plane, cache, plane * sizeof(*cache));
    }
    free(quarts);
    return rc;
}

'''

HOOK = '''    if (g->dim == DIM_OVERWORLD && g->mc >= MC_1_15 && g->mc <= MC_1_17 &&
        r.scale == 1 && r.sx > 0 && r.sz > 0 && !(g->flags & LARGE_BIOMES) &&
        !g->entry && g->ls.entry_1 == &g->ls.layers[L_VORONOI_1] &&
        g->ls.entry_1->getMap == mapVoronoi &&
        g->ls.entry_1->p == g->ls.entry_4) {
        return mb_compat_legacy_plane(g, cache, r);
    }
'''

MODERN = '''    if (!sample_flags && bn->nptype < 0) {
        int64_t values[NP_MAX];
        MbDepthArithmetic depth = bn->mc == MC_1_18_2 ? MB_DEPTH_1182 : MB_DEPTH_F64;
        int64_t *climate = np ? np : values;
        sample_modern(bn, sampleDoublePerlin, depth, x, y, z, 1, 0, climate);
        return climateToBiome(bn->mc, (const uint64_t *)climate, dat);
    }
'''

def replace_once(path, before, after):
    text = path.read_text()
    if text.count(before) != 1:
        raise RuntimeError(f"Unexpected source layout: {path.name}")
    path.write_text(text.replace(before, after, 1))

def command(upstream, *args):
    return subprocess.check_output(["git", "-C", str(upstream), *args], text=True).strip()

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("upstream", type=Path, help=f"clean Cubitect/cubiomes checkout at {PIN}")
    p.add_argument("output", type=Path, help="new standalone cubiomes source directory")
    a = p.parse_args()
    if command(a.upstream,"rev-parse","HEAD") != PIN or command(a.upstream,"status","--porcelain"):
        p.error(f"expected a clean Cubitect checkout at {PIN}")
    if a.output.exists():
        p.error("output already exists; supply an unused path")
    listing = command(a.upstream,"ls-files","-z").split("\0")
    for n in listing:
        if not n: continue
        target = a.output/n
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(a.upstream/n,target)
    (a.output / "UPSTREAM_COMMIT").write_text(PIN+"\n")
    for name in ("legacy_zoom", "climate_sample"):
        shutil.copyfile(ROOT/"core"/(name+".h"), a.output/("mb_"+name+".h"))
    g = a.output/"generator.c"
    replace_once(g,'#include "generator.h"\n','#include "generator.h"\n#include "mb_legacy_zoom.h"\n')
    entry = 'int genBiomes(const Generator *g, int *cache, Range r)\n{\n'
    replace_once(g,entry,LEGACY+entry+HOOK)
    b = a.output/"biomenoise.c"
    replace_once(b,'#include "biomenoise.h"\n','#include "biomenoise.h"\n#include "mb_climate_sample.h"\n')
    sample = '''int sampleBiomeNoise(const BiomeNoise *bn, int64_t *np, int x, int y, int z,
    uint64_t *dat, uint32_t sample_flags)
{
'''
    replace_once(b,sample,sample+MODERN)
    make = a.output/"makefile"
    for n,extra in (("generator","mb_legacy_zoom.h"),("biomenoise","mb_climate_sample.h")):
        suffix = " generator.h" if n=="generator" else ""
        line=f"{n}.o: {n}.c{suffix}\n"
        replace_once(make,line,
            f"{n}.o: override CFLAGS += -fno-fast-math -ffp-contract=off\n"
            f"{n}.o: {n}.c{suffix} {extra}\n")
    cm = a.output/"CMakeLists.txt"
    replace_once(cm,"cmake_minimum_required(VERSION 2.8)","cmake_minimum_required(VERSION 3.10)")
    replace_once(cm,"add_library(objects OBJECT ${SOURCES})",
        "set_source_files_properties(generator.c biomenoise.c PROPERTIES\n"
        "    COMPILE_OPTIONS \"-fwrapv;-fno-fast-math;-ffp-contract=off\")\n"
        "add_library(objects OBJECT ${SOURCES})")
    replace_once(cm,"install(TARGETS cubiomes cubiomes_static DESTINATION lib)",
        "if(UNIX)\n"
        "  target_link_libraries(cubiomes PUBLIC m)\n"
        "  target_link_libraries(cubiomes_static PUBLIC m)\n"
        "endif()\n"
        "if(WIN32)\n"
        "  set_target_properties(cubiomes PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)\n"
        "endif()\n"
        "install(TARGETS cubiomes cubiomes_static DESTINATION lib)")

if __name__ == "__main__":
    main()
