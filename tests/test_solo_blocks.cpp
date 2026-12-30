// Run: tests/run_solo_blocks.sh [map]
// Plays the solo server as the page does, with packets: every kind of block is picked up, held,
// placed, walked into and taken back on a map of the demo.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>
#include <map>
#include <vector>

#include "../server/solo_web.cpp"
#include "../server/multiplayer_protocol.h"
#include "../server/placed_block_rules.h"
#include "../server/solo_blocks.h"
#include "../server/mp_step.h"
#include "../engine/physics_commands.h"
#include "../server/terrain_height_sample.h"

#include "../engine/authoritative_world_item_appearance.h"
#include "../engine/authoritative_world_item_pickup_strip.h"
#include "../engine/render/render.h"
#include "../engine/render/render_frame_input.h"
#include "../engine/world.h"

extern Terrain* terrain; // game_svr.cpp
extern World* world;

int SoloMain(int argc, char* argv[]); // main of game_svr.cpp
extern bool g_solo_block_rules; // server_tick.cpp

#define CHECK(what, ...) \
	do { if (!(what)) { fprintf(stderr, "%s:%d: %s: ", __FILE__, __LINE__, #what); \
		fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); exit(1); } } while (0)

static std::map<int, STRUCT_BRC_ITEM_CHANGE_V2> told; // the last that the client heard of an item

void solo_deliver(int, const uint8_t* data, int size)
{
	if (size == (int)sizeof(STRUCT_BRC_ITEM_CHANGE_V2) && data[0] == 'i')
	{
		STRUCT_BRC_ITEM_CHANGE_V2 change;
		memcpy(&change, data, sizeof(change));
		told[change.item_id] = change;
	}
}

static SvrPlayerState& Me() { return solo_state->players[0]; }

static void Send(const void* data, size_t size) { SoloReceive(2, (const uint8_t*)data, (int)size); }

static void Run(int ms)
{
	for (int i = 0; i < ms; i += 4)
	{
		if (Me().active)
			Me().hp = Me().max_hp; // whoever attacks
		SoloStep();
		usleep(4000);
	}
}

static void Walk(int ms, int x, int y)
{
	static uint16_t seq = 0;
	for (int i = 0; i < ms; i += 16)
	{
		STRUCT_REQ_INPUT_MOVE move = {};
		move.token = 'M';
		move.move_x = (int8_t)x;
		move.move_y = (int8_t)y;
		move.input_seq = ++seq;
		Send(&move, sizeof(move));
		Run(16);
	}
}

static void Stand(float x, float y, float z, float dir)
{
	Me().pos[0] = x;
	Me().pos[1] = y;
	Me().pos[2] = z;
	memset(Me().vel, 0, sizeof(Me().vel));
	Me().dir = dir;
	if (Me().physics)
	{
		SetPhysicsPos(Me().physics, Me().pos, Me().vel);
		SetPhysicsDir(Me().physics, dir);
	}
}

static void Act(uint8_t kind, uint16_t id)
{
	STRUCT_REQ_ITEM_ACTION action = {};
	action.token = 'I';
	action.kind = kind;
	action.item_id = id;
	memcpy(action.pos, Me().pos, sizeof(action.pos));
	Send(&action, sizeof(action));
	Run(60);
}

static SvrItemState& Item(uint16_t id)
{
	for (SvrItemState& item : solo_state->items)
		if (item.active && item.item_id == id)
			return item;
	CHECK(false, "no item %d", id);
	abort();
}

static int CountInsts()
{
	int count = 0;
	for (const ServerWorldEntity& entity : solo_state->world_entities.entities)
	{
		count += entity.mesh_inst != 0;
		for (void* inst : entity.part_inst)
			count += inst != 0;
	}
	return count;
}

static void Join()
{
	CHECK(SoloConnect(), "no connection");
	Run(50);
	STRUCT_REQ_JOIN_V2 join = {};
	join.token = 'G';
	const SvrAppearanceContractState& contract = solo_state->appearance_contract;
	join.appearance_contract_version = contract.contract_version;
	memcpy(join.bundle_hash, contract.bundle_hash, sizeof(join.bundle_hash));
	memcpy(join.ids_lock_hash, contract.ids_lock_hash, sizeof(join.ids_lock_hash));
	memcpy(join.glyph_manifest_hash, contract.glyph_manifest_hash, sizeof(join.glyph_manifest_hash));
	memcpy(join.content_pack_id, contract.content_pack_id, sizeof(join.content_pack_id));
	memcpy(join.lut_hash, contract.lut_hash, sizeof(join.lut_hash));
	memcpy(join.page_atlas_chain_hash, contract.page_atlas_chain_hash, sizeof(join.page_atlas_chain_hash));
	strcpy(join.name, "blocks");
	Send(&join, sizeof(join));
	for (int i = 0; i < 40 && !(Me().active && Me().phase == CPHASE_ALIVE); i++)
		Run(50);
	CHECK(Me().active && Me().phase == CPHASE_ALIVE, "not in the game: phase %d", Me().phase);
	Run(400);
}

// What the client draws. It uses the world of the server here, so nothing may be placed there.
struct ClientView
{
	Game* game = (Game*)calloc(1, sizeof(Game));
	Renderer* renderer = CreateRenderer(0);
	AuthoritativeWorldItemAppearanceFrame* frame = new AuthoritativeWorldItemAppearanceFrame;
	std::vector<AnsiCell> cells;
	static const int width = 200, height = 110;

	ClientView()
	{
		server = (Server*)calloc(1, sizeof(Server));
		server->connection.local_id = 0;
		int count = 0;
		for (const auto& [id, change] : told)
		{
			AuthoritativeItemState& item = Items()[count++];
			item.item_id = change.item_id;
			item.owner_id = change.owner_id;
			item.equip_slot_kind_id = change.equip_slot_kind_id;
			item.item_definition_id = change.item_definition_id;
			item.visual_style_id = change.visual_style_id;
			item.v2_state_flags = change.state_flags;
			item.v2_valid = item.valid = 1;
			memcpy(item.pos, change.pos, sizeof(item.pos));
		}
		server->authority.auth_item.item_count = (uint16_t)count;
		cells.resize(width * height);
	}
	~ClientView()
	{
		server->authority.auth_item.item_count = 0;
		Update(); // takes its things out of the world
		DeleteRenderer(renderer);
		free((void*)server);
		server = 0;
		free(game);
		delete frame;
	}
	AuthoritativeItemState* Items() { return server->authority.auth_item.items; }
	AuthoritativeItemServerState::ItemVisual& Visual(const AuthoritativeItemState* item)
	{
		return server->authority.auth_item.item_visuals[item - Items()];
	}
	void Update() { UpdateAuthoritativeWorldItemAppearance(game, world, renderer, 0, width, height, frame); }
	// Cells as they are, 4 bytes each, behind width and height. Only drawn without a file.
	void Draw(const std::string& file)
	{
		const float light[4] = { 0.5f, 0.0f, 0.5f, 0.5f }; // that of the game
		const RenderFrameInput input = {};
		const int shift[2] = {};
		for (int i = 0; i < 2; i++) // things that are out of the last picture are not updated
		{
			::Render(renderer, 1, terrain, world, SVR_WATER_LEVEL, 1.0f, 45.0f, game->player.pos, light,
				width, height, cells.data(), 0, shift, true, &input);
			Update();
		}
		Save(file);
	}
	void Save(const std::string& file)
	{
		if (file.empty())
			return;
		FILE* f = fopen(file.c_str(), "wb");
		CHECK(f, "%s", file.c_str());
		const int size[2] = { width, height };
		fwrite(size, sizeof(size), 1, f);
		fwrite(cells.data(), sizeof(AnsiCell), cells.size(), f);
		fclose(f);
	}
};

// Every sheet and mesh of the blocks of this map loads and stands where the server says. The
// pictures go to the folder in BLOCK_PICTURES, if there is one.
static void CheckClient(const std::vector<const SvrItemState*>& first, const char* map)
{
	ClientView view;
	const char* folder = getenv("BLOCK_PICTURES");
	std::string name = map;
	for (char& c : name)
		if (c == '/' || c == '.')
			c = '_';
	const auto draw = [&](const char* what) {
		view.Draw(folder ? std::string(folder) + "/" + name + "-" + what + ".cells" : "");
	};
	memcpy(view.game->player.pos, first[0]->pos, sizeof(float) * 3);
	draw("piles");
	for (int i = 0; i < (int)told.size(); i++)
	{
		const AuthoritativeItemState* item = &view.Items()[i];
		const AuthoritativeItemServerState::ItemVisual& visual = view.Visual(item);
		// Without a sheet, or with one that does not stand on its place, there is no instance.
		CHECK(visual.inst && (GetInstFlags(visual.inst) & INST_VISIBLE), "%d in style %d is not drawn: %d",
			item->item_definition_id, item->visual_style_id, visual.visual_failure_reason);
	}
	CHECK(view.frame->visible_row_count >= 6, "%d are in the picture", view.frame->visible_row_count);

	// One of each kind stands in a row, one lies before it.
	const float* at = first[0]->pos;
	const auto ground = [&](float x, float y) { return SampleTerrainHeight(terrain, x, y, at[2], SVR_WATER_LEVEL); };
	for (size_t kind = 0; kind < first.size(); kind++)
	{
		for (int k = 0; k < 2; k++)
		{
			AuthoritativeItemState* item = view.Items();
			while (item->item_id != first[kind]->item_id + k)
				item++;
			CHECK(item->item_definition_id == first[kind]->item_definition_id, "%d", item->item_id);
			const float along = ((float)kind - 3.0f) * 11.0f, before = k ? -7.0f : 5.0f;
			// Along the picture, which is turned by 45 degrees.
			item->pos[0] = at[0] + (along - before) * 0.7071f;
			item->pos[1] = at[1] + (along + before) * 0.7071f;
			item->pos[2] = ground(item->pos[0], item->pos[1]);
			if (k == 0)
				item->v2_state_flags |= APPEARANCE_ITEM_STATE_PLACED | APPEARANCE_ITEM_STATE_COLLIDABLE;
		}
	}
	view.Update();
	for (const SvrItemState* pile : first)
	{
		const AppearanceCatalogBlockShape* shape = FindPlacedBlockShape(pile->item_definition_id);
		AuthoritativeItemState* item = view.Items();
		while (item->item_id != pile->item_id)
			item++;
		Inst* inst = view.Visual(item).mesh_inst;
		CHECK(inst, "%d has no mesh", pile->item_definition_id);
		char mesh[256] = {};
		GetMeshName(GetInstMesh(inst), mesh, sizeof(mesh));
		CHECK((strstr(mesh, "_cheese_") != 0) == (pile->visual_style_id == APPEARANCE_VISUAL_STYLE_CHEESE), "%s", mesh);
		double box[6];
		GetInstBBox(inst, box);
		CHECK(fabs(box[4] - item->pos[2]) < 0.1 && fabs(box[5] - item->pos[2] - shape->height) < 0.1,
			"%s from %f to %f", mesh, box[4], box[5]);
	}
	draw("kinds");
}

static bool IsHeld(uint16_t id) { return Item(id).equip_slot_kind_id == APPEARANCE_SLOT_KIND_HELD_ITEM; }

static void Hold(uint16_t id)
{
	for (SvrItemState& item : solo_state->items)
		if (item.active && item.owner_id == 0 && item.item_id != id && IsHeld(item.item_id))
			Act(ITEM_ACTION_REQ_USE, item.item_id); // puts it away
	if (!IsHeld(id))
		Act(ITEM_ACTION_REQ_USE, id);
	CHECK(IsHeld(id), "%d", id);
}

// What the player can take, in the order of the keys.
static std::vector<uint16_t> Strip(const char* file = "")
{
	ClientView view;
	memcpy(view.game->player.pos, Me().pos, sizeof(float) * 3);
	view.game->player.dir = Me().dir;
	view.Draw("");
	RenderAuthoritativeWorldItemPickupStrip(view.game, view.cells.data(), view.width, view.height, 0, 0, view.frame);
	view.Save(file);
	std::vector<uint16_t> ids;
	for (int i = 0; i < view.frame->pickup_row_count; i++)
		ids.push_back(view.frame->pickup_rows[i].item_id);
	return ids;
}

// The hand and the strip, as in the Rust game. Leaves both blocks where they were taken.
static void CheckHand(const SvrItemState* pile, const char* map)
{
	const uint16_t a = pile->item_id, b = a + 1, c = a + 2;
	Stand(pile->pos[0] + 2.0f, pile->pos[1], pile->pos[2] + 2.0f, 0.0f);
	CHECK(Strip().size() == 1, "%d of a pile are in the strip", (int)Strip().size());
	Act(ITEM_ACTION_REQ_PICKUP, a);
	CHECK(IsHeld(a), "what was taken is not in the hand");
	Act(ITEM_ACTION_REQ_PICKUP, b);
	CHECK(IsHeld(a) && Item(b).owner_id == 0 && !IsHeld(b), "the second is not in the bag");
	Act(ITEM_ACTION_REQ_PLACE, b);
	CHECK(IsHeld(a) && Item(b).owner_id == 0, "a block from the bag was placed");
	Act(ITEM_ACTION_REQ_PLACE, a);
	CHECK(Item(a).owner_id == 0xffff && IsHeld(b), "the next one is not in the hand");
	// The rest of the pile comes before the one that stands.
	const char* folder = getenv("BLOCK_PICTURES");
	std::string name = map;
	for (char& letter : name)
		if (letter == '/' || letter == '.')
			letter = '_';
	const std::vector<uint16_t> strip = Strip(folder ? (std::string(folder) + "/" + name + "-strip.cells").c_str() : "");
	CHECK(strip.size() == 2 && strip[0] >= c && strip[1] == a, "%d in the strip", (int)strip.size());
	Act(ITEM_ACTION_REQ_PICKUP, a);
	CHECK(Item(a).owner_id == 0 && IsHeld(b) && CountInsts() == 0, "not taken back");
}

// How the block in the hands of the player will stand, as the client shows it.
static bool PreviewTM(uint16_t id, double tm[16])
{
	ClientView view;
	memcpy(view.game->player.pos, Me().pos, sizeof(float) * 3);
	view.game->player.dir = Me().dir;
	view.Draw("");
	const AuthoritativeItemState* item = view.Items();
	while (item->item_id != id)
		item++;
	// A finger on the block places it.
	const AuthoritativeHeldPreviewMobileContact& tap = view.frame->held_preview_mobile_contact;
	CHECK(tap.valid && tap.item_id == id && tap.cell_x1 - tap.cell_x0 == 8 && tap.cell_y1 - tap.cell_y0 == 8,
		"%d cannot be tapped", id);
	const AuthoritativeItemServerState::ItemVisual& visual = view.Visual(item);
	return visual.mesh_inst && !(GetInstFlags(visual.inst) & INST_VISIBLE) && GetInstTM(visual.mesh_inst, tm);
}

int main(int argc, char* argv[])
{
	const char* map = argc > 1 ? argv[1] : "assets/a3d/game_map_y8.a3d";
	const char* file = argc > 2 ? argv[2] : map; // Numabe is not where the page has it
	const bool is_other = !strcmp(map, "other"); // a server that is not for the demo
	if (!is_other)
		setenv(SOLO_BLOCK_MAP_ENV, map, 1);
	char name[] = "server";
	std::string path = file;
	char* args[] = { name, path.data(), 0 };
	SoloMain(2, args);
	CHECK(solo_state, "the server did not start");

	int authored = 0, laid = 0;
	std::vector<const SvrItemState*> first; // of each pile
	for (const SvrItemState& item : solo_state->items)
	{
		if (!item.active)
			continue;
		if (!FindPlacedBlockShape(item.item_definition_id))
			authored++;
		else if (laid++ % 6 == 0)
			first.push_back(&item);
	}
	if (is_other)
	{
		CHECK(laid == 0, "%d blocks", laid);
		CHECK(!g_solo_block_rules, "the rules of the demo");
		printf("other maps: no blocks, no rules of the demo\n");
		return 0;
	}
	CHECK(laid == 42 && first.size() == 7, "%d blocks", laid);
	Join();
	// Nobody else is in the way.
	for (SvrNpcState& npc : solo_state->npcs)
		npc.active = false;
	CHECK(authored + laid <= 128, "the client keeps 128 items, not %d", authored + laid);
	int heard = 0;
	for (const auto& [id, change] : told)
	{
		if (!FindPlacedBlockShape(change.item_definition_id))
			continue;
		heard++;
		CHECK(change.state_flags & APPEARANCE_ITEM_STATE_SOLO_BLOCK, "item %d", id);
		CHECK(change.state_flags & APPEARANCE_ITEM_STATE_EXPLICIT_PICKUP_ONLY, "item %d", id);
		CHECK(change.visual_style_id == Item((uint16_t)id).visual_style_id, "item %d", id);
	}
	CHECK(heard == 42, "%d", heard);
	const bool is_moon = strstr(map, "game_map_y8") != 0;
	CheckClient(first, map);

	// The first pile lies on level ground near the start.
	float at[3];
	memcpy(at, first[0]->pos, sizeof(at));
	const auto ground = [&](float x, float y) { return SampleTerrainHeight(solo_state->terrain, x, y, at[2], SVR_WATER_LEVEL); };
	CheckHand(first[0], map);
	for (const SvrItemState* pile : first)
	{
		const uint16_t id = pile->item_id;
		const AppearanceCatalogBlockShape* shape = FindPlacedBlockShape(pile->item_definition_id);
		const char* slug = FindAppearanceCatalogItemById(pile->item_definition_id)->slug;
		CHECK(pile->visual_style_id == (is_moon ? 512 : 500), "%s", slug);

		if (pile != first[0]) // which CheckHand has taken
		{
			Stand(pile->pos[0] + 2.0f, pile->pos[1], pile->pos[2] + 2.0f, 0.0f);
			Act(ITEM_ACTION_REQ_PICKUP, id);
		}
		CHECK(Item(id).owner_id == 0, "%s is not picked up", slug);
		Hold(id);
		CHECK(told[id].visual_style_id == pile->visual_style_id, "%s", slug);

		// North of the player, who looks there. 180 degrees are two quarter turns.
		const float x = at[0], y = at[1] - 8.0f;
		Stand(x, y, ground(x, y) + 1.0f, 180.0f);
		double preview[16], placed[16];
		CHECK(PreviewTM(id, preview), "%s has no preview", slug);
		Act(ITEM_ACTION_REQ_PLACE, id);
		const SvrItemState& item = Item(id);
		PlacedBlockMeshTM(shape, item.pos, PlacedBlockTurnFromStateFlags(told[id].state_flags), placed);
		for (int i = 0; i < 16; i++)
			CHECK(fabs(preview[i] - placed[i]) < 0.01, "%s: %d is %f, not %f as in the preview", slug, i, placed[i], preview[i]);
		CHECK(item.owner_id == 0xFFFF && (item.placed_flags & SVR_PLACED_ITEM_COLLIDABLE), "%s is not placed", slug);
		CHECK(fabsf(item.pos[0] - x) <= 1.0f && item.pos[1] - y >= 3.0f && item.pos[1] - y <= 7.0f,
			"%s at %f %f is not ahead of %f %f", slug, item.pos[0], item.pos[1], x, y);
		CHECK(CountInsts() == shape->part_count, "%s: %d parts", slug, CountInsts());
		const STRUCT_BRC_ITEM_CHANGE_V2& change = told[id];
		CHECK(change.kind == ITEM_CHANGE_KIND_PLACE && !memcmp(change.pos, item.pos, sizeof(item.pos)), "%s", slug);
		CHECK(PlacedBlockTurnFromStateFlags(change.state_flags) == (shape->directed ? 2 : 0), "%s", slug);

		// Straight at it from the south, along the world and not along what the player sees.
		Stand(item.pos[0], item.pos[1] - 9.0f, ground(item.pos[0], item.pos[1] - 9.0f) + 1.0f, 180.0f);
		Me().input_yaw = 0.0f;
		float highest = -1e9f, clearance = 0.0f;
		for (int i = 0; i < 14; i++)
		{
			Walk(96, 0, 127);
			highest = fmaxf(highest, Me().pos[2]);
			const float floor_z = ground(Me().pos[0], Me().pos[1]);
			clearance = fmaxf(clearance, Me().pos[2] - fmaxf(item.pos[2] + shape->height, floor_z));
		}
		const float way = Me().pos[1] - item.pos[1];
		const float top = item.pos[2] + shape->height;
		const bool is_barrier = !strcmp(slug, "tall_yy_block") || !strcmp(slug, "yy_wall") || !strcmp(slug, "yy_pillar");
		printf("%s: way %.1f, highest %.0f, top %.0f\n", slug, way, highest, top);
		if (is_barrier)
			CHECK(way < 0.0f, "%s does not block the way: %f", slug, way);
		else
			CHECK(way > 1.5f, "%s blocks the way: %f", slug, way);
		if (!strcmp(slug, "yy_doorway"))
			CHECK(highest < top - 64.0f, "%s: over it", slug);
		if (!strcmp(slug, "yy_steps") || !strcmp(slug, "yy_slab") || !strcmp(slug, "legacy_yy_block"))
		{
			CHECK(highest > top - 4.0f, "%s: not on it: %f below", slug, top - highest);
			// Numabe rises beyond the block. Measure above both the top and the
			// terrain, allowing at most one implicit step and the support epsilon.
			CHECK(clearance <= 25.0f, "%s: launched %f above support", slug, clearance);
		}

		// From a corner, which is too far from the middle for things that lie around.
		Stand(item.pos[0] + shape->half_width + 2.0f, item.pos[1] + (shape->half_width == 4.0f && strcmp(slug, "yy_wall") && strcmp(slug, "yy_doorway") ? 6.0f : 1.0f), item.pos[2] + 2.0f, 0.0f);
		Act(ITEM_ACTION_REQ_PICKUP, id);
		CHECK(Item(id).owner_id == 0, "%s is not taken back", slug);
		CHECK(CountInsts() == 0, "%s: %d parts are left", slug, CountInsts());
		CHECK(Item(id).visual_style_id == (is_moon ? 512 : 500), "%s", slug);
	}

	// A deck lies on a pillar, although it is higher than the player.
	for (int kind : { 423, 426 })
	{
		uint16_t id = 0;
		for (const SvrItemState& item : solo_state->items)
			if (item.active && item.owner_id == 0 && item.item_definition_id == kind)
				id = item.item_id;
		CHECK(id, "no %d", kind);
		Hold(id);
		Stand(at[0], at[1] - 8.0f, ground(at[0], at[1] - 8.0f) + 1.0f, 180.0f);
		Act(ITEM_ACTION_REQ_PLACE, id);
		CHECK(Item(id).placed_flags & SVR_PLACED_ITEM_COLLIDABLE, "%d is not placed", kind);
		static float top;
		if (kind == 426)
			CHECK(Item(id).pos[2] == top, "the deck is at %f, not at %f", Item(id).pos[2], top);
		top = Item(id).pos[2] + FindPlacedBlockShape((uint16_t)kind)->height;
	}
	CHECK(CountInsts() == 3, "%d parts", CountInsts());

	printf("%s: %d authored items, 42 blocks, all kinds placed and taken back\n", map, authored);
	return 0;
}
