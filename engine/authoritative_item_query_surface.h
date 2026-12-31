#pragma once

#include <stdint.h>

#include "game.h"

struct Game;

struct AuthoritativeInventoryPanelLayout
{
	int panel_x;
	int panel_y;
	int panel_w;
	int list_y;
	int list_h;
	int total_rows;
	int visible_rows;
	int visible_start;
};

const ::AuthoritativeItemState* FindAuthoritativeItemStateById(
	const Server* server_state,
	uint16_t item_id);
inline int NearbySkis(const Game* game, const Server* srv)
{
    if (!game || !srv) return -1;
    for (int i = 0; i < game->authoritative.world_pickup_rows_count; ++i)
    {
        const auto* item = FindAuthoritativeItemStateById(srv, game->authoritative.world_pickup_item_ids[i]);
        if (item && item->item_definition_id == 418) return i;
    }
    return -1;
}
inline bool CanWearSkis(const Server* srv)
{
#ifdef __EMSCRIPTEN__
    if (!srv) return false;
    const auto& inv = srv->authority.auth_item;
    for (int i = 0; i < inv.item_local_owned_count && i < AuthoritativeItemServerState::MAX_AUTHORITATIVE_ITEMS; ++i)
    {
        const auto* item = FindAuthoritativeItemStateById(srv, inv.item_local_ids[i]);
        if (item && item->item_definition_id == 418) return true;
    }
    return false;
#else
    return true;
#endif
}
const char* GetAuthoritativeItemLabel(
	const ::AuthoritativeItemState* ai);
bool IsAuthoritativeMountItem(
	const ::AuthoritativeItemState* ai);
bool UseAuthoritativeInventoryPanel(Game* game);
bool GetAuthoritativeInventoryPanelLayout(
	Game* game,
	AuthoritativeInventoryPanelLayout* out);
void ClampAuthoritativeInventoryFocus(Game* game);
bool MoveAuthoritativeInventoryFocus(Game* game, int delta);
bool HitAuthoritativeInventoryPanelRow(Game* game, const int cp[2], int* out_row);
