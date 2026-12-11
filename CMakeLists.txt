cmake_minimum_required(VERSION 3.18)
project(MineBiomes VERSION 1.0 LANGUAGES C)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_compile_releases "${CMAKE_CURRENT_SOURCE_DIR}/tools/compile_releases.py")
set(_release_sources "${CMAKE_CURRENT_SOURCE_DIR}/version/legacy/releases.json"
                     "${CMAKE_CURRENT_SOURCE_DIR}/version/modern/releases.json")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/mb_releases.inc"
    COMMAND "${Python3_EXECUTABLE}" "${_compile_releases}" "${CMAKE_CURRENT_BINARY_DIR}/mb_releases.inc" ${_release_sources}
    DEPENDS "${_compile_releases}" ${_release_sources} VERBATIM)

set(CUBIOMES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/cubiomes" CACHE PATH "Path to the pinned cubiomes source tree")
option(CUBIOMES_PROFILE_BUILD_TESTS "Build CPU engine and biome table checks" OFF)
if(MSVC)
    message(FATAL_ERROR "Use a GNU-compatible C compiler for cubiomes, such as MinGW-w64 GCC.")
endif()
if(NOT EXISTS "${CUBIOMES_DIR}/generator.c")
    message(FATAL_ERROR "Missing vendor/cubiomes/generator.c. Restore the snapshot or set CUBIOMES_DIR.")
endif()

add_library(mb_vendor OBJECT
    ${CUBIOMES_DIR}/noise.c ${CUBIOMES_DIR}/biomes.c ${CUBIOMES_DIR}/layers.c
    ${CUBIOMES_DIR}/biomenoise.c ${CUBIOMES_DIR}/generator.c ${CUBIOMES_DIR}/finders.c
    ${CUBIOMES_DIR}/terrainnoise.c ${CUBIOMES_DIR}/carver.c ${CUBIOMES_DIR}/util.c
    ${CUBIOMES_DIR}/features/abandoned_camp.c ${CUBIOMES_DIR}/features/end_city.c
    ${CUBIOMES_DIR}/features/fortress.c ${CUBIOMES_DIR}/features/stronghold.c)
target_include_directories(mb_vendor PRIVATE "${CUBIOMES_DIR}")
target_compile_features(mb_vendor PRIVATE c_std_11)
target_compile_options(mb_vendor PRIVATE -fwrapv -fno-fast-math -ffp-contract=off)
set_target_properties(mb_vendor PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)

# Low-level generator API used by the CUDA backend and native map viewers.
# Share the compiled generator with the profile engine. Do not expose these
# internal symbols through the stable DLL ABI.
add_library(mb_generator STATIC EXCLUDE_FROM_ALL
    $<TARGET_OBJECTS:mb_vendor> ${CUBIOMES_DIR}/quadbase.c ${CUBIOMES_DIR}/xradv.c)
add_library(MineBiomes::Generator ALIAS mb_generator)
target_include_directories(mb_generator PUBLIC "${CUBIOMES_DIR}")
target_compile_features(mb_generator PRIVATE c_std_11)
target_compile_options(mb_generator PRIVATE -fwrapv -fno-fast-math -ffp-contract=off)
target_link_libraries(mb_generator PUBLIC m)
set_target_properties(mb_generator PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(CubiomesProfile SHARED
    core/cubiomes_profile.c core/generation.c core/sampling.c core/judgment.c
    core/modern.c core/legacy.c core/biome_table.c core/biome_index.c
    version/registry.c version/releases.c "${CMAKE_CURRENT_BINARY_DIR}/mb_releases.inc"
    $<TARGET_OBJECTS:mb_vendor>)
add_library(MineBiomes::MineBiomes ALIAS CubiomesProfile)
target_include_directories(CubiomesProfile PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core>"
    "$<INSTALL_INTERFACE:include>" PRIVATE "${CUBIOMES_DIR}" version "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_features(CubiomesProfile PRIVATE c_std_11)
target_compile_definitions(CubiomesProfile PRIVATE CV_BUILD_DLL)
target_compile_options(CubiomesProfile PRIVATE -fwrapv)
set_source_files_properties(core/generation.c core/sampling.c core/legacy.c PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
target_link_libraries(CubiomesProfile PRIVATE m)
set_target_properties(CubiomesProfile PROPERTIES C_VISIBILITY_PRESET hidden)
if(MINGW)
    set_target_properties(CubiomesProfile PROPERTIES PREFIX "")
    target_link_options(CubiomesProfile PRIVATE -static-libgcc)
endif()
install(TARGETS CubiomesProfile RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
add_executable(minebiomes cli/minebiomes.c)
target_link_libraries(minebiomes PRIVATE CubiomesProfile)
if(APPLE)
    set_target_properties(minebiomes PROPERTIES INSTALL_RPATH "@loader_path/../lib")
elseif(UNIX)
    set_target_properties(minebiomes PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()
install(TARGETS minebiomes RUNTIME DESTINATION bin)
install(FILES core/cubiomes_profile.h DESTINATION include)
install(FILES LICENSE DESTINATION share/licenses/minebiomes)
install(FILES "${CUBIOMES_DIR}/LICENSE" DESTINATION share/licenses/minebiomes RENAME cubiomes-MIT.txt)

if(CUBIOMES_PROFILE_BUILD_TESTS)
    enable_testing()
    add_executable(profile_checks tests/native_checks.c)
    target_include_directories(profile_checks PRIVATE "${CUBIOMES_DIR}")
    target_link_libraries(profile_checks PRIVATE CubiomesProfile)
    add_test(NAME profile_native_checks COMMAND profile_checks)
    add_test(NAME official_edges COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/replay_edges.py" --cpu "$<TARGET_FILE:CubiomesProfile>")
    if(Python3_VERSION VERSION_GREATER_EQUAL "3.10")
        add_test(NAME official_replay COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/replay_compat.py" "$<TARGET_FILE:CubiomesProfile>")
    endif()
    add_executable(generation_checks tests/generation_checks.c core/generation.c core/sampling.c
        $<TARGET_OBJECTS:mb_vendor>)
    target_include_directories(generation_checks PRIVATE core "${CUBIOMES_DIR}")
    target_compile_options(generation_checks PRIVATE -fwrapv -fno-fast-math -ffp-contract=off)
    target_link_libraries(generation_checks PRIVATE m)
    add_test(NAME generation_checks COMMAND generation_checks)
    add_executable(legacy_column_checks tests/legacy_column_checks.c)
    target_link_libraries(legacy_column_checks PRIVATE CubiomesProfile)
    add_test(NAME legacy_column_checks COMMAND legacy_column_checks)
    add_executable(biome_index_checks tests/biome_index_checks.c core/biome_index.c)
    target_include_directories(biome_index_checks PRIVATE core)
    add_test(NAME biome_index_checks COMMAND biome_index_checks)
    add_test(NAME cli_probe COMMAND minebiomes probe 26.4 8675309 1472 0 352)
    set_tests_properties(cli_probe PROPERTIES PASS_REGULAR_EXPRESSION "minecraft:ice_caves")
    add_test(NAME cli_search COMMAND minebiomes search 26.4 8675309 1 1472 0 352 minecraft:ice_caves)
    set_tests_properties(cli_search PROPERTIES PASS_REGULAR_EXPRESSION "1 matches / 1 seeds")
endif()
