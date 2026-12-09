# cubiomes-p

Source and license details are in [NOTICE.md](NOTICE.md).

This CPU library samples Minecraft Java Edition biomes using a built-in cubiomes generator and a JSON version profile. All built-in Overworld versions from 1.18 use the same profile sampling pipeline. Profiles can choose the sampling rules and classifier independently, override noise parameters, load an external climate-to-biome tree, and apply ordered biome rules. The built-in 26.3 profile uses the release's FP32 sampling rules and biome tree. See the [profile format and examples](PROFILES.md).

The native C interface is declared in [cubiomes_profile.h](native/cubiomes_profile.h). Applications using .NET 8 can reference [Cubiomes.Profile.csproj](managed/Cubiomes.Profile.csproj) for JSON loading, validation and sampling. The library runs independently of both Viewer frontends.

## Build and verify

Use CMake 3.18+, a GNU-compatible C compiler, Ninja, and the .NET 8 SDK. On Windows use x64 MinGW-w64. Run from the recursively cloned repository, or supply `-DCUBIOMES_DIR=/path/to/cubiomes` to use a checkout of the pinned dependency.

```sh
git submodule update --init --recursive
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCUBIOMES_PROFILE_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
dotnet run --project tests/ProfileChecks.csproj
```

Make the native shared library available to the .NET process. On Windows PowerShell run `$env:PATH = (Resolve-Path build).Path + ";" + $env:PATH`. On Linux run `export LD_LIBRARY_PATH="$PWD/build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"`.

```sh
dotnet run --project sample/ProfileQuery.csproj -- examples/map-26.3-from-26.2.json -3829811542736183482 68148 77 80990
```

This sample reads the 26.3 table profile and prints `188 minecraft:dappled_forest`. To sample a rectangle, load a single file with `ProfileCatalog.LoadFile(ProfileGenerator.Versions, path)`, check its diagnostics, select the custom profile, and call `ProfileGenerator.Biomes(ProfileRegion.FromProfile(profile, seed, dimension, blockX, blockZ, width, height))`. Width and height count cells at the selected scale. Results are row-major. `ClimateValues` returns the requested climate layer in units of 1/10000.
