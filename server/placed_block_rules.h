#pragma once

// Where blocks can be placed on the solo maps, and from where they can be taken back. These are the
// rules of the Rust game (crates/sim/src/server/blocks.rs); tests/test_placed_blocks.cpp plays its
// scenes again. The solo server decides with them and the client shows the place in advance.
// Online servers keep the rules of SvrPlaceOwnedItemFromPlayer.

#include <math.h>
#include <stdint.h>

#include "actor_visual_catalog_source.h"
#include "protocol/protocol_common.h"

static const int PLACED_BLOCK_MAX_PARTS = 4;
// Space between the player and the block.
static const float PLACED_BLOCK_GAP = 0.5f;
// How far from its side a standing block can be taken back.
static const float PLACED_BLOCK_TAKE_REACH = 4.0f;
// Raw height that players and NPCs need.
static const float PLACED_BLOCK_BODY_HEIGHT = 32.0f;

struct PlacedBlock
{
	uint16_t item_id;
	const AppearanceCatalogBlockShape* shape;
	float pos[3];
	uint8_t turn; // quarter turns, counterclockwise
};

struct PlacedBlockBox
{
	float low[3];
	float high[3];
};

struct PlacedBlockBody
{
	float pos[3];
	float radius;
};

static inline const AppearanceCatalogBlockShape* FindPlacedBlockShape(uint16_t item_definition_id)
{
	for (const AppearanceCatalogBlockShape& shape : kAppearanceCatalogBlockShapes)
	{
		if (shape.item_definition_id == item_definition_id)
			return &shape;
	}
	return 0;
}

// Which way a block is turned that a player with this direction places.
static inline uint8_t PlacedBlockTurn(const AppearanceCatalogBlockShape* shape, float dir)
{
	if (!shape || !shape->directed || !isfinite(dir))
		return 0;
	const int quarters = (int)roundf(dir / 90.0f) % 4;
	return (uint8_t)(quarters < 0 ? quarters + 4 : quarters);
}

static inline uint8_t PlacedBlockTurnFromStateFlags(uint16_t state_flags)
{
	return (uint8_t)((state_flags & APPEARANCE_ITEM_STATE_TURN_MASK) >> APPEARANCE_ITEM_STATE_TURN_SHIFT);
}

static inline PlacedBlockBox PlacedBlockPart(const PlacedBlock& block, int index)
{
	const AppearanceCatalogBlockShape& shape = *block.shape;
	float low[3], high[3];
	for (int i = 0; i < 3; i++)
	{
		low[i] = shape.parts[index][0][i];
		high[i] = shape.parts[index][1][i];
	}
	for (int quarter = 0; quarter < block.turn; quarter++)
	{
		const float x0 = low[0], x1 = high[0];
		low[0] = -high[1];
		high[0] = -low[1];
		low[1] = x0;
		high[1] = x1;
	}
	PlacedBlockBox box;
	for (int i = 0; i < 3; i++)
	{
		const double scale = i == 2 ? shape.height : shape.half_width;
		box.low[i] = (float)((double)block.pos[i] + scale * (double)low[i]);
		box.high[i] = (float)((double)block.pos[i] + scale * (double)high[i]);
	}
	return box;
}

static inline bool PlacedBlockInReach(const PlacedBlock& block, const float player[3])
{
	for (int part = 0; part < block.shape->part_count; part++)
	{
		const PlacedBlockBox box = PlacedBlockPart(block, part);
		float gap[2];
		for (int i = 0; i < 2; i++)
			gap[i] = fmaxf(fmaxf(box.low[i] - player[i], player[i] - box.high[i]), 0.0f);
		if (hypotf(gap[0], gap[1]) <= PLACED_BLOCK_TAKE_REACH)
			return true;
	}
	return false;
}

static inline bool PlacedBlockIsNear(const PlacedBlock& block, const float other[3], float radius)
{
	const float reach = block.shape->half_width + radius;
	const float dx = other[0] - block.pos[0];
	const float dy = other[1] - block.pos[1];
	return dx * dx + dy * dy < reach * reach;
}

static inline bool PlacedBlockHitsBlock(const PlacedBlock& block, const PlacedBlock* blocks, int count)
{
	for (int k = 0; k < count; k++)
	{
		if (!PlacedBlockIsNear(block, blocks[k].pos, blocks[k].shape->half_width))
			continue;
		for (int a = 0; a < block.shape->part_count; a++)
		{
			const PlacedBlockBox one = PlacedBlockPart(block, a);
			for (int b = 0; b < blocks[k].shape->part_count; b++)
			{
				const PlacedBlockBox other = PlacedBlockPart(blocks[k], b);
				bool overlaps = true;
				for (int i = 0; i < 3; i++)
					overlaps = overlaps && one.low[i] < other.high[i] && other.low[i] < one.high[i];
				if (overlaps)
					return true;
			}
		}
	}
	return false;
}

static inline bool PlacedBlockHitsBody(const PlacedBlock& block, const PlacedBlockBody* bodies, int count)
{
	const float bottom = block.pos[2];
	const float top = bottom + block.shape->height;
	for (int i = 0; i < count; i++)
	{
		if (PlacedBlockIsNear(block, bodies[i].pos, bodies[i].radius) &&
			top >= bodies[i].pos[2] && bottom <= bodies[i].pos[2] + PLACED_BLOCK_BODY_HEIGHT)
			return true;
	}
	return false;
}

// Whether two blocks fill the same part of their space. The flat block and the slab do.
static inline bool PlacedBlockIsAlike(const AppearanceCatalogBlockShape* a, const AppearanceCatalogBlockShape* b)
{
	if (a == b)
		return true;
	if (a->height != b->height || a->part_count != b->part_count)
		return false;
	for (int part = 0; part < a->part_count; part++)
		for (int corner = 0; corner < 2; corner++)
			for (int i = 0; i < 3; i++)
				if (a->parts[part][corner][i] != b->parts[part][corner][i])
					return false;
	return true;
}

// Aligns a place with the nearest block: on it, or right beside it. With `like` only blocks of that
// shape count. False if none is near.
static inline bool PlacedBlockSnap(float at[2], float half, const PlacedBlock* blocks, int count,
	const AppearanceCatalogBlockShape* like)
{
	const PlacedBlock* nearest = 0;
	float best = INFINITY;
	for (int i = 0; i < count; i++)
	{
		const PlacedBlock& block = blocks[i];
		if (like && !PlacedBlockIsAlike(block.shape, like))
			continue;
		const float dx = at[0] - block.pos[0];
		const float dy = at[1] - block.pos[1];
		const float distance = dx * dx + dy * dy;
		const float reach = half + block.shape->half_width + 1.0f;
		if (distance <= best && distance <= reach * reach)
		{
			best = distance;
			nearest = &block;
			if (fabsf(dx) <= block.shape->half_width && fabsf(dy) <= block.shape->half_width)
				break;
		}
	}
	if (!nearest)
		return false;
	const float dx = at[0] - nearest->pos[0];
	const float dy = at[1] - nearest->pos[1];
	const float beside = nearest->shape->half_width + half;
	at[0] = nearest->pos[0];
	at[1] = nearest->pos[1];
	if (fabsf(dx) <= nearest->shape->half_width && fabsf(dy) <= nearest->shape->half_width)
		return true;
	if (fabsf(dx) >= fabsf(dy))
		at[0] += dx >= 0.0f ? beside : -beside;
	else
		at[1] += dy >= 0.0f ? beside : -beside;
	return true;
}

// Aligns a deck with others like it, so that they make a floor, or else with the nearest block that
// is under it.
static inline void PlacedBlockSnapDeck(float at[2], const AppearanceCatalogBlockShape* shape,
	const PlacedBlock* blocks, int count)
{
	if (PlacedBlockSnap(at, shape->half_width, blocks, count, shape))
		return;
	const PlacedBlock* nearest = 0;
	float best = INFINITY;
	for (int i = 0; i < count; i++)
	{
		const float reach = shape->half_width + blocks[i].shape->half_width;
		const float dx = at[0] - blocks[i].pos[0];
		const float dy = at[1] - blocks[i].pos[1];
		const float distance = dx * dx + dy * dy;
		if (fabsf(dx) < reach && fabsf(dy) < reach && distance < best)
		{
			best = distance;
			nearest = &blocks[i];
		}
	}
	if (nearest)
	{
		at[0] = nearest->pos[0];
		at[1] = nearest->pos[1];
	}
}

// Where the block would stand if a player at `player` placed it, `lift` higher than it fits. False
// if there is no room. `blocks` are the standing ones in the order of the item list, `bodies`
// everybody who can be in the way, and `terrain_height(x, y, fallback)` the ground.
template <typename TerrainHeight>
static inline bool PlacedBlockFindPlace(const AppearanceCatalogBlockShape* shape, uint16_t item_id,
	const float player[3], float player_radius, float dir, float lift,
	const PlacedBlock* blocks, int block_count,
	const PlacedBlockBody* bodies, int body_count,
	TerrainHeight terrain_height, PlacedBlock* out)
{
	// How much farther than usual and how many degrees to the side it can go if somebody is in the
	// way, such as a companion.
	static const float ASIDE[][2] = {
		{0.0f, 0.0f}, {1.0f, 0.0f}, {2.0f, 0.0f}, {3.0f, 0.0f}, {4.5f, 0.0f}, {0.0f, 45.0f},
		{0.0f, -45.0f}, {2.0f, 45.0f}, {2.0f, -45.0f}, {0.0f, 90.0f}, {0.0f, -90.0f},
	};
	if (!shape || !out || !isfinite(dir))
		return false;
	const int tries = (int)(sizeof(ASIDE) / sizeof(ASIDE[0]));
	for (int attempt = 0; attempt < tries; attempt++)
	{
		const float least = player_radius + shape->half_width + PLACED_BLOCK_GAP;
		const float distance = fmaxf(shape->place_distance, least) + ASIDE[attempt][0];
		// 0 degrees are south.
		const float angle = (dir + ASIDE[attempt][1] - 90.0f) * (float)(M_PI / 180.0);
		float at[2] = {
			floorf(player[0] + cosf(angle) * distance) + 0.5f,
			floorf(player[1] + sinf(angle) * distance) + 0.5f,
		};
		if (shape->deck)
			PlacedBlockSnapDeck(at, shape, blocks, block_count);
		else
			PlacedBlockSnap(at, shape->half_width, blocks, block_count, 0);

		const float highest = player[2] + shape->reach;
		float z = terrain_height(at[0], at[1], player[2]);
		for (int i = 0; i < block_count; i++)
		{
			const PlacedBlock& below = blocks[i];
			const float half = below.shape->half_width;
			if (!shape->deck &&
				(fabsf(below.pos[0] - at[0]) > half || fabsf(below.pos[1] - at[1]) > half))
				continue;
			for (int part = 0; part < below.shape->part_count; part++)
			{
				const PlacedBlockBox box = PlacedBlockPart(below, part);
				bool is_below = true;
				for (int axis = 0; axis < 2; axis++)
					is_below = is_below && at[axis] + shape->half_width > box.low[axis] &&
						at[axis] - shape->half_width < box.high[axis];
				if (is_below && box.high[2] > z && box.high[2] <= highest)
					z = box.high[2];
			}
		}

		PlacedBlock block = {};
		block.item_id = item_id;
		block.shape = shape;
		block.pos[0] = at[0];
		block.pos[1] = at[1];
		block.pos[2] = z + lift;
		block.turn = PlacedBlockTurn(shape, dir);
		const bool hits_block = PlacedBlockHitsBlock(block, blocks, block_count);
		// On a stack as high as the player reaches there is no room: it does not go beside it.
		if (attempt == 0 && hits_block)
			return false;
		if (!hits_block && !PlacedBlockHitsBody(block, bodies, body_count))
		{
			*out = block;
			return true;
		}
	}
	return false;
}

// Column-major transform of the mesh of a block, whose space is that of the parts.
static inline void PlacedBlockMeshTM(const AppearanceCatalogBlockShape* shape, const float pos[3],
	uint8_t turn, double tm[16])
{
	static const double COS[4] = {1.0, 0.0, -1.0, 0.0};
	static const double SIN[4] = {0.0, 1.0, 0.0, -1.0};
	const double half = shape->half_width;
	for (int i = 0; i < 16; i++)
		tm[i] = 0.0;
	tm[0] = half * COS[turn & 3];
	tm[1] = half * SIN[turn & 3];
	tm[4] = -tm[1];
	tm[5] = tm[0];
	tm[10] = shape->height;
	tm[12] = pos[0];
	tm[13] = pos[1];
	tm[14] = pos[2];
	tm[15] = 1.0;
}

// The sprite direction that shows a block as its mesh stands: the first angle of the sheets is
// turned by 135 degrees.
static inline float PlacedBlockSpriteYaw(uint8_t turn)
{
	return 90.0f * (float)(turn & 3) - 135.0f;
}
