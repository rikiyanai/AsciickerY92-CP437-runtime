#pragma once

// Blocks to build with on the four maps of the solo demo. The maps have none themselves, so the
// solo server lays a pile of each kind where the Rust game lays it. Online servers never do: only
// game_svr.cpp names the map, and only when it is built for the page.

#include <stdlib.h>
#include <string.h>

#include "solo_block_piles.generated.h"

#define SOLO_BLOCK_MAP_ENV "ASCIICKER_SOLO_BLOCK_MAP"

static inline bool SoloMapHasBlocks(const char* map_path)
{
	if (!map_path)
		return false;
	for (const SoloBlockPile& pile : kSoloBlockPiles)
	{
		if (strcmp(pile.map_path, map_path) == 0)
			return true;
	}
	return false;
}

static inline void SoloSetMapBlockDefaults(const char* map_path)
{
	if (SoloMapHasBlocks(map_path))
		setenv(SOLO_BLOCK_MAP_ENV, map_path, 0);
}

// The map whose piles this server lays, or 0. Then the rules of placed_block_rules.h hold too.
static inline const char* SoloBlockMap()
{
	const char* map_path = getenv(SOLO_BLOCK_MAP_ENV);
	return SoloMapHasBlocks(map_path) ? map_path : 0;
}
