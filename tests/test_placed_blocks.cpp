// Compile: clang++ -std=c++20 tests/test_placed_blocks.cpp -o /tmp/test_placed_blocks
// Blocks have to go where the Rust game puts them, which wrote the scenes, and lie on the solo maps
// where they lie there.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "../server/placed_block_rules.h"
#include "../server/solo_blocks.h"

#define CHECK(what) \
	do { if (!(what)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #what); exit(1); } } while (0)

// The ground of the scenes: terraces, with nothing east of them.
static float Terraces(float x, float y, float fallback)
{
	if (!(x < 60.0f))
		return fmaxf(fallback, 55.0f);
	return 100.0f + 8.0f * floorf(x / 16.0f) + 4.0f * floorf(y / 24.0f);
}

static void ScenesEndAsInRust()
{
	FILE* file = fopen("tests/fixtures/placed_blocks.txt", "r");
	CHECK(file);
	std::vector<PlacedBlock> blocks;
	char what[16];
	int line = 0, placed = 0, refused = 0, taken = 0;
	while (fscanf(file, "%15s", what) == 1)
	{
		line++;
		if (!strcmp(what, "new"))
		{
			blocks.clear();
			continue;
		}
		if (!strcmp(what, "take"))
		{
			int index, expected;
			float at[3] = {};
			CHECK(fscanf(file, "%d %f %f %d", &index, at, at + 1, &expected) == 4);
			if (PlacedBlockInReach(blocks[(size_t)index], at) != (expected == 1))
			{
				fprintf(stderr, "line %d: take\n", line);
				exit(1);
			}
			taken += expected;
			continue;
		}
		int id, count;
		float dir, lift;
		CHECK(fscanf(file, "%d %f %f %d", &id, &dir, &lift, &count) == 4);
		std::vector<PlacedBlockBody> bodies((size_t)count);
		for (PlacedBlockBody& body : bodies)
		{
			int riding;
			CHECK(fscanf(file, "%f %f %f %d", body.pos, body.pos + 1, body.pos + 2, &riding) == 4);
			body.radius = (riding ? 3.0f : 2.0f) / 12.0f * 8.0f;
		}
		int expected, turn;
		float pos[3];
		CHECK(fscanf(file, "%d %f %f %f %d", &expected, pos, pos + 1, pos + 2, &turn) == 5);
		PlacedBlock block = {};
		const bool found = PlacedBlockFindPlace(FindPlacedBlockShape((uint16_t)id), 1, bodies[0].pos,
			bodies[0].radius, dir, lift, blocks.data(), (int)blocks.size(), bodies.data(), count,
			Terraces, &block);
		const bool same = found == (expected == 1) &&
			(!found || (!memcmp(block.pos, pos, sizeof(pos)) && block.turn == turn));
		if (!same)
		{
			fprintf(stderr, "line %d: %d instead of %d, at %f %f %f instead of %f %f %f\n", line, found,
				expected, block.pos[0], block.pos[1], block.pos[2], pos[0], pos[1], pos[2]);
			exit(1);
		}
		if (found)
			blocks.push_back(block);
		(found ? placed : refused)++;
	}
	fclose(file);
	CHECK(placed > 2000 && refused > 200 && taken > 1000);
	printf("%d placed, %d refused, %d in reach\n", placed, refused, taken);
}

static bool Exists(const char* path)
{
	FILE* file = fopen(path, "rb");
	if (file)
		fclose(file);
	return file != 0;
}

static void EveryBlockHasItsShapeAndFiles()
{
	int blocks = 0;
	for (const AppearanceCatalogItemDef& item : kAppearanceCatalogItems)
	{
		const AppearanceCatalogBlockShape* shape = FindPlacedBlockShape(item.id);
		CHECK((shape != 0) == (item.placeable != 0));
		if (!shape)
			continue;
		blocks++;
		CHECK(shape->half_width == item.collision_radius_units);
		CHECK(shape->height == item.collision_height_units);
		CHECK(shape->part_count > 0 && shape->part_count <= PLACED_BLOCK_MAX_PARTS);
		for (uint16_t style : { (uint16_t)APPEARANCE_VISUAL_STYLE_DEFAULT, (uint16_t)APPEARANCE_VISUAL_STYLE_CHEESE })
		{
			CHECK(Exists(AppearanceCatalogItemWorldSprite(&item, style)));
			CHECK(Exists(AppearanceCatalogItemInventorySprite(&item, style)));
			CHECK(Exists(AppearanceCatalogItemWorldMesh(&item, style)));
		}
		const char* plain = AppearanceCatalogItemWorldMesh(&item, APPEARANCE_VISUAL_STYLE_DEFAULT);
		CHECK(!strcmp(plain, item.world_mesh_path));
		CHECK(strcmp(plain, AppearanceCatalogItemWorldMesh(&item, APPEARANCE_VISUAL_STYLE_CHEESE)));
	}
	CHECK(blocks == 7);
}

static void OnlyTheSoloMapsHavePiles()
{
	const char* maps[] = { "assets/a3d/game_map_y8.a3d", "assets/a3d/sbu_work.a3d",
		"assets/a3d/numabe_town/output.a3d", "assets/a3d/sculpture_garden.a3d" };
	for (const char* map : maps)
	{
		CHECK(SoloMapHasBlocks(map));
		std::set<int> kinds;
		int count = 0;
		for (const SoloBlockPile& pile : kSoloBlockPiles)
		{
			if (strcmp(pile.map_path, map))
				continue;
			CHECK(FindPlacedBlockShape(pile.item_definition_id));
			CHECK(pile.visual_style_id == (map == maps[0] ? APPEARANCE_VISUAL_STYLE_CHEESE : APPEARANCE_VISUAL_STYLE_DEFAULT));
			kinds.insert(pile.item_definition_id);
			count += pile.count;
		}
		CHECK(kinds.size() == 7 && count == 42);
	}
	CHECK(!SoloMapHasBlocks(0) && !SoloMapHasBlocks("") && !SoloMapHasBlocks("assets/a3d/other.a3d"));
}

int main()
{
	ScenesEndAsInRust();
	EveryBlockHasItsShapeAndFiles();
	OnlyTheSoloMapsHavePiles();
	return 0;
}
