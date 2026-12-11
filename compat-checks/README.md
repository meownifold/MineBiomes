# Reproduction (Linux)
Run these commands at the bundle root (or in a disposable staging directory) with upstream
`Cubitect/cubiomes` e61f905 already checked out in `stock/`.
For a Git checkout, copy this entire `compat-checks/` directory to the staging
directory, generate its `cubiomes/` tree as described in the compatibility guide,
and replace `MineBiomes/compat-evidence` below with the checkout’s absolute
`compat-evidence/` path. Keep the native `vendor/cubiomes` snapshot separate.
Using a compiler and build settings common to both runs makes binary ABI
claims meaningful.

```bash
gcc -shared -fPIC -O3 -fwrapv -fno-fast-math -ffp-contract=off \
    stock/{noise,biomes,layers,biomenoise,generator,finders,util,quadbase}.c \
    -lm -o stock/libcubiomes.so
cmake -S cubiomes -B compat-build -DCMAKE_BUILD_TYPE=Release
cmake --build compat-build
for hdr in stock/*.h; do cmp "$hdr" "cubiomes/${hdr##*/}"; done
diff -u <(nm -D --defined-only stock/libcubiomes.so | awk '{print $3}' | sort) \
        <(nm -D --defined-only compat-build/libcubiomes.so | awk '{print $3}' | sort)
g++ -std=c++17 -Istock compat-checks/api_client.cpp -Lstock -lcubiomes -o client
LD_LIBRARY_PATH="$PWD/stock" ./client
LD_LIBRARY_PATH="$PWD/compat-build" ./client corrected
g++ -std=c++17 -Istock compat-checks/api_client.cpp compat-build/libcubiomes_static.a -lm -o client-static
./client-static corrected
gcc -shared -fPIC -fvisibility=hidden -Istock compat-checks/check_cubitect_jar.c \
    -Lstock -lcubiomes -o fixture-adapter.so
LD_LIBRARY_PATH="$PWD/compat-build" python3 compat-checks/check_cubitect_jar.py \
    fixture-adapter.so MineBiomes/compat-evidence
```
