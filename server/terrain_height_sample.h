#pragma once

// The height of the ground as the server takes it for things that it lays down. The client uses the
// same to show in advance where a block will stand.

#include <math.h>
#include <stdint.h>

#include "../engine/terrain.h"

static inline float SampleTerrainHeight(Terrain* terrain, float world_x, float world_y, float fallback_z, float water_level)
{
    if (!terrain)
        return fallback_z;

    const float patch_world = HEIGHT_CELLS * 2.0f;
    int patch_x = (int)floorf(world_x / patch_world);
    int patch_y = (int)floorf(world_y / patch_world);
    Patch* patch = GetTerrainPatch(terrain, patch_x, patch_y);
    if (!patch)
        return fmaxf(fallback_z, water_level); // off-island floor: clamp diagnostic to water level

    uint16_t* hmap = GetTerrainHeightMap(patch);
    uint16_t* vmap = GetTerrainVisualMap(patch);
    if (!hmap || !vmap)
        return fallback_z;

    float local_x = fmodf(world_x, patch_world);
    float local_y = fmodf(world_y, patch_world);
    if (local_x < 0.0f) local_x += HEIGHT_CELLS * 2.0f;
    if (local_y < 0.0f) local_y += HEIGHT_CELLS * 2.0f;

    const float cell_x = local_x * 0.5f;
    const float cell_y = local_y * 0.5f;
    int hx = (int)floorf(cell_x);
    int hy = (int)floorf(cell_y);
    if (hx < 0) hx = 0;
    if (hy < 0) hy = 0;
    if (hx >= HEIGHT_CELLS) hx = HEIGHT_CELLS - 1;
    if (hy >= HEIGHT_CELLS) hy = HEIGHT_CELLS - 1;

    const float fx = cell_x - hx;
    const float fy = cell_y - hy;
    const float h00 = (float)hmap[hy * (HEIGHT_CELLS + 1) + hx];
    const float h10 = (float)hmap[hy * (HEIGHT_CELLS + 1) + hx + 1];
    const float h01 = (float)hmap[(hy + 1) * (HEIGHT_CELLS + 1) + hx];
    const float h11 = (float)hmap[(hy + 1) * (HEIGHT_CELLS + 1) + hx + 1];
    const int diag_index = hx + hy * HEIGHT_CELLS;
    const bool rot = ((GetTerrainDiag(patch) >> diag_index) & 1) != 0;

    float surface_z = 0.0f;
    if (rot)
    {
        if (fx + fy <= 1.0f)
            surface_z = h00 + fx * (h10 - h00) + fy * (h01 - h00);
        else
            surface_z = h11 + (1.0f - fx) * (h01 - h11) + (1.0f - fy) * (h10 - h11);
    }
    else
    {
        if (fx <= fy)
            surface_z = h00 + fx * (h11 - h01) + fy * (h01 - h00);
        else
            surface_z = h00 + fx * (h10 - h00) + fy * (h11 - h10);
    }

    int vx = (int)floorf(local_x);
    int vy = (int)floorf(local_y);
    if (vx < 0) vx = 0;
    if (vy < 0) vy = 0;
    if (vx >= VISUAL_CELLS) vx = VISUAL_CELLS - 1;
    if (vy >= VISUAL_CELLS) vy = VISUAL_CELLS - 1;

    const uint16_t visual = vmap[vy * VISUAL_CELLS + vx];
    // Mirror the render terrain depth path: visual bit 15 lifts the top surface
    // by one HEIGHT_SCALE step, so the authoritative floor sample must honor it.
    // FL-2957 HYPOTHESIS (untested): if spawn tile has bit 15, SvrSampleTerrainHeight
    // returns z=57 (55+HEIGHT_SCALE) but MpStepOnce collision resolves to z=55 (true
    // collision plane without visual lift). This would create a permanent support_z
    // delta of HEIGHT_SCALE, rejecting idle fast path forever. MpSoupCollector::Build
    // uses QueryWorld (BSP geometry) + QueryTerrain (heightmap), neither of which
    // applies this visual bit 15 lift. Needs verification: check spawn tile visual map.
    if (visual & 0x8000)
        surface_z += HEIGHT_SCALE;

    return surface_z;
}
