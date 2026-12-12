/* The haze layers the maps are drawn with, and the map draw state. */
#define MAP_DRAW_STATE_DEFINITION
#include "map/map.h"

/* 0x38A158 the distances of the haze layers, nearest last */
u32 haze_layer_distances[8] = { 0x800, 0x600, 0x400, 0, 0, 0, 0, 0 };

/* 0x38A178 the screen depth of each haze layer, written as they are projected */
int haze_layer_depths[8] = { 0 };

/* 0x38A198 six words the game's code never refers to */
int haze_unused_words[6] = { 0x20, 0x18, 0x10, 0x8, 0x4, 0 };

/* 0x38A1B0 the map draw state (MapDrawState): this unit's objects from here on are its fields */
MapDrawStateMirror map_draw_state = { 0 };

/* 0x38A218 MapDrawState.hud_shown on: the HUD is drawn (ui/hud.c) */
s32 hud_visible[0xE] = { 0 };

/* 0x38A250 MapDrawState.current_fog_block: the current map's first block (player/held_weapon.c) */
MapFogBlock current_fog_block = { { 0 } };

/* 0x38A270 MapDrawState.current_light_block: the block as the eight vectors it holds, in two halves */
MapLightBlockHalf current_light_block = { { 0 } };
MapLightBlockHalf current_map_light_colors = { { 0 } };     /* its second half: the colours of the lights */

/* 0x38A2F0 fog and light blocks at the start and end of the fades */
MapDrawTransitions map_draw_transitions = { 0 };

/* 0x38A430 MapDrawState.current_fog_color: the current map's fog colour */
MapFogColor current_map_fog_color = { 0 };

/* 0x38A440 MapDrawState.fog_blocks: each map slot's 0x20 blocks (a model's fog_block points at one) */
MapFogBlock map_draw_slot_blocks[2][0x20] = { 0 };

/* 0x38AC40 MapDrawState.light_blocks: each map slot's 0x20 0x80-byte blocks (a model's light_block) */
MapLightBlock map_draw_slot_draw_blocks[2][0x20] = { 0 };

/* 0x38CC40 MapDrawState.screen_tint_amount to screen_tint_amount_copy2: the screen tint, 0 to 0.25, and its padding */
f32 map_draw_screen_tint[4] = { 0 };
