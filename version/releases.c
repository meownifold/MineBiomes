#include "cubiomes_profile.h"
#include "releases.h"
#include "spec.h"

#include <stddef.h>
#include <string.h>

#include "mb_releases.inc"

int mb_release_count(void)
{
    return (int)(sizeof(releases) / sizeof(*releases));
}

static const MbReleaseEntry *release_at(int index)
{
    return index >= 0 && index < mb_release_count() ? &releases[index] : NULL;
}

const MbReleaseEntry *mb_find_release_id(int id)
{
    return id >= MB_RELEASE_BASE ? release_at(id - MB_RELEASE_BASE) : NULL;
}

const char *mb_release_name(int index)
{
    const MbReleaseEntry *release = release_at(index);
    return release ? release->name : NULL;
}

const char *mb_release_recipe(int index)
{
    const MbReleaseEntry *release = release_at(index);
    return release ? release->recipe : NULL;
}

const char *mb_release_server_sha1(int index)
{
    const MbReleaseEntry *release = release_at(index);
    return release ? release->server_sha1 : NULL;
}

int mb_release_era(int index)
{
    const MbReleaseEntry *release = release_at(index);
    return release ? release->era : MB_RELEASE_UNKNOWN;
}

int mb_release_id(const char *version)
{
    if (!version) return 0;
    for (int i = 0; i < mb_release_count(); ++i) {
        const MbReleaseEntry *release = &releases[i];
        if (strcmp(version, release->name) == 0)
            return mb_version_id(release->recipe) > 0 ? MB_RELEASE_BASE + i : 0;
    }
    return 0;
}
