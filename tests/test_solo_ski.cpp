// Run: tests/run_solo_ski.sh [map]
// Skis on the ground of a map of the demo, through the solo server as the page runs it: with packets.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>
#include <vector>

#include "../server/solo_web.cpp"
#include "../server/multiplayer_protocol.h"
#include "../server/mp_ski.h"
#include "../server/terrain_height_sample.h"
#include "../engine/physics_commands.h"
#include "../engine/physics.h"

int SoloMain(int argc, char* argv[]); // main of game_svr.cpp

#define CHECK(what, ...) \
	do { if (!(what)) { fprintf(stderr, "%s:%d: %s: ", __FILE__, __LINE__, #what); \
		fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); exit(1); } } while (0)

void solo_deliver(int, const uint8_t*, int) {}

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

// Keeps the keys as they are for a while. `y` is ahead, along the world and not the picture.
static void Hold(int ms, int x, int y, bool ski)
{
	static uint16_t seq = 0;
	for (int i = 0; i < ms; i += 16)
	{
		STRUCT_REQ_INPUT_MOVE move = {};
		move.token = 'M';
		move.move_x = (int8_t)x;
		move.move_y = (int8_t)y;
		move.flags = ski ? MP_MOVE_FLAG_SKI : 0;
		move.input_seq = ++seq;
		Send(&move, sizeof(move));
		Run(16);
	}
}

static float Ground(float x, float y) { return SampleTerrainHeight(solo_state->terrain, x, y, 0.0f, SVR_WATER_LEVEL); }

static void Stand(float x, float y, float dir = 180.0f)
{
	Me().pos[0] = x;
	Me().pos[1] = y;
	Me().pos[2] = Ground(x, y) + 1.0f;
	memset(Me().vel, 0, sizeof(Me().vel));
	SetPhysicsPos(Me().physics, Me().pos, Me().vel);
	SetPhysicsDir(Me().physics, Me().dir = dir);
	Me().input_yaw = 0.0f;
	Hold(160, 0, 0, false);
}

static float Speed() { return hypotf(Me().vel[0], Me().vel[1]); }
static float Way(const float from[2]) { return hypotf(Me().pos[0] - from[0], Me().pos[1] - from[1]); }

// How far the feet get in a second after the key is let go.
static float Coast(bool ski)
{
	Hold(900, 0, 127, ski);
	if (Speed() < 5.0f)
		return -1.0f; // something is in the way
	const float from[2] = { Me().pos[0], Me().pos[1] };
	Hold(1000, 0, 0, ski);
	return Way(from);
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
	strcpy(join.name, "skis");
	Send(&join, sizeof(join));
	for (int i = 0; i < 40 && !(Me().active && Me().phase == CPHASE_ALIVE); i++)
		Run(50);
	CHECK(Me().active && Me().phase == CPHASE_ALIVE, "not in the game: phase %d", Me().phase);
	Run(400);
}

struct Place { float x, y, slope[2], steep; };

// Dry ground of one slope for `length` to all sides, nearest to the start first.
static std::vector<Place> Places(const float start[2], float least, float most, float length)
{
	std::vector<Place> places;
	for (int ring = 0; ring < 40 && places.size() < 8; ring++)
		for (int i = -ring; i <= ring && places.size() < 8; i++)
			for (int j = -ring; j <= ring && places.size() < 8; j += abs(i) == ring ? 1 : 2 * (ring ? ring : 1))
			{
				const float x = start[0] + i * 12.0f, y = start[1] + j * 12.0f, z = Ground(x, y);
				const float slope[2] = {
					(Ground(x + length, y) - Ground(x - length, y)) / (2 * length * kMpSkiHeightScale),
					(Ground(x, y + length) - Ground(x, y - length)) / (2 * length * kMpSkiHeightScale) };
				const float steep = hypotf(slope[0], slope[1]);
				bool good = steep >= least && steep <= most;
				for (int k = 0; k < 24 && good; k++)
				{
					const float a = k * 0.2618f, dx = cosf(a) * length, dy = sinf(a) * length;
					const float at = Ground(x + dx, y + dy);
					const float want = z + (slope[0] * dx + slope[1] * dy) * kMpSkiHeightScale;
					good = at > SVR_WATER_LEVEL + 8.0f && fabsf(at - want) < 32.0f;
				}
				if (good)
					places.push_back({ x, y, { slope[0], slope[1] }, steep });
			}
	return places;
}

static void EverySkinSkis()
{
	for (int i = 0; i < 4; i++)
	{
		Hold(200, 0, 60, true);
		CHECK(Me().on_skis && Me().presentation_kind_id == APPEARANCE_PRESENTATION_KIND_SKI,
			"skin %d: kind %d", Me().appearance.skin_definition_id, Me().presentation_kind_id);
		printf("skin %d on skis\n", Me().appearance.skin_definition_id);
		const uint16_t before = Me().appearance.skin_definition_id;
		const STRUCT_REQ_SKIN_CYCLE next = { 'S', 0 };
		Hold(400, 0, 0, false);
		CHECK(!Me().on_skis && Me().presentation_kind_id == APPEARANCE_PRESENTATION_KIND_IDLE_WALK, "still on skis");
		Send(&next, sizeof(next));
		Run(100);
		CHECK(Me().appearance.skin_definition_id != before, "the same skin");
	}
}

static void PushesAndBrakes(const Place& open)
{
	// What the others see: legs that push, then somebody who only glides.
	Stand(open.x, open.y);
	Hold(400, 0, 127, true);
	CHECK(Me().locomotion_state == LOCOMOTION_STATE::MOVING, "%d", Me().locomotion_state);
	Hold(250, 0, 0, true);
	CHECK(Speed() > 2.0f && Me().locomotion_state == LOCOMOTION_STATE::IDLE, "%f %d", Speed(), Me().locomotion_state);
	// Pulling back brakes, and faster than letting go.
	Stand(open.x, open.y);
	Hold(900, 0, 127, true);
	const float fast = Speed();
	// Whoever still pulls back after that turns round and pushes the other way.
	float slowest = fast;
	int brakes = 0;
	for (; brakes < 60 && slowest > fast * 0.3f; brakes++)
	{
		Hold(16, 0, -127, true);
		slowest = fminf(slowest, Speed());
	}
	printf("braking: %.1f to %.1f in %d ms\n", fast, slowest, brakes * 16);
	CHECK(slowest <= fast * 0.3f, "%f", slowest);
	Hold(900, 0, -127, true);
	CHECK(Me().vel[1] < -3.0f, "does not go back: %f", Me().vel[1]);
}

// The adventurer has gear, and swings on skis. Skis that come off do not start the swing again.
static void SwingsOnSkis()
{
	SvrAuthoritativeAppearanceState& look = Me().appearance;
	look.skin_definition_id = 101;
	look.appearance_profile_id = 200;
	look.entry_count = 1;
	look.entries[0] = { APPEARANCE_SLOT_KIND_WEAPON, 1, 409, 500, SVR_APPEARANCE_ENTRY_STATE_EQUIPPED };
	Hold(200, 0, 0, true);
	CHECK(Me().presentation_kind_id == APPEARANCE_PRESENTATION_KIND_SKI, "%d", Me().presentation_kind_id);
	Me().last_swing_tick = solo_state->tick;
	Me().last_swing_presentation_kind_id = APPEARANCE_PRESENTATION_KIND_ATTACK;
	Hold(48, 0, 0, true);
	CHECK(Me().presentation_kind_id == APPEARANCE_PRESENTATION_KIND_SKI_ATTACK, "%d", Me().presentation_kind_id);
	const uint32_t started = Me().presentation_started_tick;
	Hold(32, 0, 0, false);
	CHECK(Me().presentation_kind_id == APPEARANCE_PRESENTATION_KIND_ATTACK, "%d", Me().presentation_kind_id);
	CHECK(Me().presentation_started_tick == started, "the swing starts again");
	printf("the adventurer swings a sword on skis\n");
}

int main(int argc, char* argv[])
{
	std::string path = argc > 1 ? argv[1] : "assets/a3d/game_map_y8.a3d";
	char name[] = "server";
	char* args[] = { name, path.data(), 0 };
	SoloMain(2, args);
	CHECK(solo_state, "the server did not start");
	Join();
	// Nobody else is in the way.
	for (SvrNpcState& npc : solo_state->npcs)
		npc.active = false;
	const float start[2] = { Me().pos[0], Me().pos[1] };

	const std::vector<Place> level = Places(start, 0.0f, 0.06f, 14.0f);
	CHECK(!level.empty(), "no level ground");
	int coasts = 0, free_places = 0;
	Place open = level[0]; // where nothing is in the way
	float longest = 0.0f;
	for (const Place& place : level)
	{
		Stand(place.x, place.y);
		const float walked = Coast(false);
		Stand(place.x, place.y);
		const float glided = Coast(true);
		printf("level %.0f %.0f: %.1f after walking, %.1f on skis\n", place.x, place.y, walked, glided);
		if (walked < 0.0f || glided < 0.0f)
			continue;
		free_places++;
		if (glided > longest)
		{
			longest = glided;
			open = place;
		}
		coasts += glided > walked + 3.0f;
	}
	// Rocks end some of the runs.
	CHECK(free_places >= 2 && coasts * 2 > free_places, "skis glide on %d of %d places", coasts, free_places);

	// The garden is level and empty. On the other maps something can be in the way.
	if (path.find("sculpture_garden") != std::string::npos)
		PushesAndBrakes(open);

	Stand(open.x, open.y);
	EverySkinSkis();

	const std::vector<Place> hills = Places(start, 0.15f, 0.9f, 8.0f);
	int slides = 0;
	for (const Place& place : hills)
	{
		// On foot, on skis down the hill, and on skis across it.
		const float down = FacingWorldDirFromWorldVector(-place.slope[0], -place.slope[1]);
		float way[3];
		for (int k = 0; k < 3; k++)
		{
			Stand(place.x, place.y, k == 2 ? down + 90.0f : down);
			const float from[2] = { Me().pos[0], Me().pos[1] };
			Hold(k == 2 ? 300 : 900, 0, 0, k != 0);
			way[k] = -((Me().pos[0] - from[0]) * place.slope[0] + (Me().pos[1] - from[1]) * place.slope[1]) / place.steep;
		}
		printf("hill %.0f %.0f, slope %.2f: %.1f down on foot, %.1f on skis, %.1f across\n", place.x, place.y, place.steep, way[0], way[1], way[2]);
		slides += way[1] > 2.0f && way[1] > way[0] + 2.0f && way[2] < way[1] * 0.3f;
	}
	if (hills.empty())
	{
		float steepest = 0.0f;
		for (int i = -40; i <= 40; i++)
			for (int j = -40; j <= 40; j++)
			{
				const float x = start[0] + i * 12.0f, y = start[1] + j * 12.0f;
				steepest = fmaxf(steepest, hypotf(Ground(x + 8, y) - Ground(x - 8, y), Ground(x, y + 8) - Ground(x, y - 8)) / 256.0f);
			}
		printf("no even hills on this map, steepest %.2f\n", steepest);
	}
	else
		CHECK(slides * 2 > (int)hills.size(), "skis slide on %d of %d hills", slides, (int)hills.size());
	Stand(open.x, open.y);
	SwingsOnSkis();
	printf("%s: skis glide and brake, and slide down %d of %d hills\n", path.c_str(), slides, (int)hills.size());
	return 0;
}
