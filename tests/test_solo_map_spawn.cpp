// Compile: clang++ -std=c++20 tests/test_solo_map_spawn.cpp -o /tmp/test_solo_map_spawn
#include <cassert>
#include <cstdlib>
#include <cstring>
#include "../server/solo_map_spawn.h"

int main()
{
    unsetenv("ASCIICKER_SPAWN_X");
    unsetenv("ASCIICKER_SPAWN_Y");
    SoloSetMapSpawnDefaults("assets/a3d/game_map_y8.a3d");
    SoloSetMapSpawnDefaults("assets/a3d/sculpture_garden.a3d");
    assert(!getenv("ASCIICKER_SPAWN_X") && !getenv("ASCIICKER_SPAWN_Y"));
    SoloSetMapSpawnDefaults("assets/a3d/sbu_work.a3d");
    assert(strcmp(getenv("ASCIICKER_SPAWN_X"), "978.86") == 0);
    assert(strcmp(getenv("ASCIICKER_SPAWN_Y"), "986.82") == 0);
    setenv("ASCIICKER_SPAWN_X", "12", 1);
    unsetenv("ASCIICKER_SPAWN_Y");
    SoloSetMapSpawnDefaults("assets/a3d/sbu_work.a3d");
    assert(strcmp(getenv("ASCIICKER_SPAWN_X"), "12") == 0);
    assert(strcmp(getenv("ASCIICKER_SPAWN_Y"), "986.82") == 0);
}
