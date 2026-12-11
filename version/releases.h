#pragma once

enum MbOverworldMode {
    MB_OW_LAYER_2D, MB_OW_CONSTANT_COLUMN, MB_OW_CLIMATE_UNCLAMPED, MB_OW_CLIMATE_CLAMPED
};

typedef struct {
    const char *name;
    const char *recipe;
    const char *server_sha1;
    int era;
    enum MbOverworldMode overworld_mode;
} MbReleaseEntry;

enum { MB_RELEASE_BASE = 4096 };

const MbReleaseEntry *mb_find_release_id(int id);
