cmake_minimum_required(VERSION 3.18)
project(CubiomesProfile VERSION 1.0 LANGUAGES C)

set(CUBIOMES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cubiomes" CACHE PATH "Path to the pinned cubiomes source tree")
option(CUBIOMES_PROFILE_BUILD_TESTS "Build CPU engine and biome table checks" OFF)
if(MSVC)
    message(FATAL_ERROR "Use a GNU-compatible C compiler for cubiomes, such as MinGW-w64 GCC.")
endif()
if(NOT EXISTS "${CUBIOMES_DIR}/generator.c")
    message(FATAL_ERROR "Initialize the cubiomes submodule or set CUBIOMES_DIR.")
endif()

add_library(CubiomesProfile SHARED
    native/cubiomes_profile.c native/biome_table.c native/climate_sampler.c
    ${CUBIOMES_DIR}/noise.c ${CUBIOMES_DIR}/biomes.c ${CUBIOMES_DIR}/layers.c
    ${CUBIOMES_DIR}/biomenoise.c ${CUBIOMES_DIR}/generator.c ${CUBIOMES_DIR}/finders.c
    ${CUBIOMES_DIR}/terrainnoise.c ${CUBIOMES_DIR}/carver.c ${CUBIOMES_DIR}/util.c
    ${CUBIOMES_DIR}/features/abandoned_camp.c ${CUBIOMES_DIR}/features/end_city.c
    ${CUBIOMES_DIR}/features/fortress.c ${CUBIOMES_DIR}/features/stronghold.c)
target_include_directories(CubiomesProfile PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/native>"
    "$<INSTALL_INTERFACE:include>" PRIVATE "${CUBIOMES_DIR}")
target_compile_features(CubiomesProfile PRIVATE c_std_11)
target_compile_definitions(CubiomesProfile PRIVATE CV_BUILD_DLL)
target_compile_options(CubiomesProfile PRIVATE -fwrapv)
set_source_files_properties(native/climate_sampler.c PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
target_link_libraries(CubiomesProfile PRIVATE m)
set_target_properties(CubiomesProfile PROPERTIES C_VISIBILITY_PRESET hidden)
if(MINGW)
    set_target_properties(CubiomesProfile PROPERTIES PREFIX "")
    target_link_options(CubiomesProfile PRIVATE -static-libgcc)
endif()
install(TARGETS CubiomesProfile RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(FILES native/cubiomes_profile.h DESTINATION include)
install(FILES LICENSE DESTINATION share/licenses/cubiomes-p)
install(FILES "${CUBIOMES_DIR}/LICENSE" DESTINATION share/licenses/cubiomes-p RENAME cubiomes-MIT.txt)

if(CUBIOMES_PROFILE_BUILD_TESTS)
    enable_testing()
    add_executable(profile_checks native/tests.c)
    target_include_directories(profile_checks PRIVATE "${CUBIOMES_DIR}")
    target_link_libraries(profile_checks PRIVATE CubiomesProfile)
    add_test(NAME profile_native_checks COMMAND profile_checks)
endif()
