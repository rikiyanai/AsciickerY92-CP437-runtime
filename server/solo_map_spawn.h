// Default spawn for the selected solo map, when the map has no authored start.
#pragma once
#include <stdlib.h>
#include <string.h>

inline void SoloSetMapSpawnDefaults(const char* map_path)
{
    if (map_path && strcmp(map_path, "assets/a3d/sbu_work.a3d") == 0)
    {
        // Match the campus start used by the Rust port. Explicit operator values win.
        setenv("ASCIICKER_SPAWN_X", "978.86", 0);
        setenv("ASCIICKER_SPAWN_Y", "986.82", 0);
    }
}
