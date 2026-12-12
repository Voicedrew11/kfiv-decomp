/* Prepare the lights, fog and visible map records for one frame. */
#include "map/map.h"
#include "map/map_scroll.h"
#include "entity/entity.h"
#include "enemy/enemy.h"
#include "player/player.h"
#include "core/game.h"
#include "core/file.h"
#include "core/memory.h"
#include "collision/collision.h"
#include "math/camera.h"
#include "math/vu0.h"
#include "model/model_matrix.h"
#include <libvu0.h>
#include <math.h>

#define MAP_FADE_FRAMES 30
#define AMBIENT_BOOST 1.3f
#define DISTANCE_MAJOR_WEIGHT 0.9604f
#define DISTANCE_MINOR_WEIGHT 0.3978f

#define MAP_FOG_INDEX(record) ((u8)((record).record_flags >> 24) & 3)
#define TRANSITIONS map_draw_state.transitions
// match: a pointer lets ee-gcc reuse the base address for green and blue.
#define FOG_RGB(block) (&(block).color.rgb)
#define CURRENT_RGB ((u8 *)&map_draw_state.current_fog_color)
#define SOURCE_RGB map_draw_state.current_fog_color.fade_from
#define TARGET_RGB map_draw_state.current_fog_color.fade_to
#define COLOR_CHANGED(rgb, other) ((rgb)[0] != (other)[0] || (rgb)[1] != (other)[1] || (rgb)[2] != (other)[2])

#define BOUNDS(record) ((MapRecordBounds *)(record))

#define CLAMP_UNIT(value) \
    if ((value) < 0.0f) { \
        (value) = 0.0f; \
    } else if ((value) > 1.0f) { \
        (value) = 1.0f; \
    }

#define ROW_DIFFERS(left, right, row) \
    ((left)[row][0] != (right)[row][0] || (left)[row][1] != (right)[row][1] || \
     (left)[row][2] != (right)[row][2] || (left)[row][3] != (right)[row][3])
#define MATRIX_DIFFERS(left, right) \
    (ROW_DIFFERS(left, right, 0) || ROW_DIFFERS(left, right, 1) || \
     ROW_DIFFERS(left, right, 2) || ROW_DIFFERS(left, right, 3))
#define LIGHTS_DIFFER(left, right) \
    (MATRIX_DIFFERS((left).matrix.directions, (right)->matrix.directions) || \
     MATRIX_DIFFERS((left).matrix.colors, (right)->matrix.colors))
#define FOG_DIFFERS(left, right) \
    ((left).values.fog_base_value != (right)->values.fog_base_value || \
     (left).values.fog_inverse_depth_scale != (right)->values.fog_inverse_depth_scale || \
     (left).values.fog_colour != (right)->values.fog_colour)

/* Approximate the distance in the horizontal plane using the longer and shorter axes. */
#define CORNER_DISTANCE(x, z) \
    delta_x = (x) - camera_state.position[0]; \
    delta_z = (z) - camera_state.position[2]; \
    delta_x = ABS(delta_x); \
    delta_z = ABS(delta_z); \
    if (delta_x > delta_z) { \
        distance = delta_x * DISTANCE_MAJOR_WEIGHT + delta_z * DISTANCE_MINOR_WEIGHT; \
    } else { \
        distance = delta_z * DISTANCE_MAJOR_WEIGHT + delta_x * DISTANCE_MINOR_WEIGHT; \
    }

#define UPDATE_MODEL_MATRIX(record) \
    sceVu0CopyMatrix((record)->model->model_matrix, identity_matrix); \
    MODEL_MATRIX((record)->model)[0][0] *= (record)->model->scale_x; \
    MODEL_MATRIX((record)->model)[1][1] *= (record)->model->scale_y; \
    MODEL_MATRIX((record)->model)[2][2] *= (record)->model->scale_z; \
    sceVu0RotMatrixX((f32 *)(record)->model->model_matrix, (f32 *)(record)->model->model_matrix, (record)->model->rotation.x); \
    sceVu0RotMatrixY((f32 *)(record)->model->model_matrix, (f32 *)(record)->model->model_matrix, (record)->model->rotation.y); \
    sceVu0RotMatrixZ((f32 *)(record)->model->model_matrix, (f32 *)(record)->model->model_matrix, (record)->model->rotation.z); \
    sceVu0TransMatrix((f32 *)(record)->model->model_matrix, (f32 *)(record)->model->model_matrix, &(record)->model->position.x); \
    Matrix_Multiply((record)->model, world_screen_matrix, (record)->model->model_matrix); \
    for (k = 0; k < (record)->model->part_count; k++) { \
        ModelMatrix_BuildPartLocal((record)->model, &(record)->model->parts[k], &(record)->model->parts[k]); \
    } \
    sceVu0CopyMatrix((record)->model->collision_matrix, (record)->model->model_matrix)

// match: file scope reserves these registers so ee-gcc uses $f11 to convert red.
/* All three values live only inside the fog blend. No call crosses their lifetime. */
register f32 fog_scale_from asm("$f7");
register f32 fog_base_to asm("$f9");
register f32 fog_scale_to asm("$f10");

/* Fade to the player's map record, then build both draw lists in record order. */
void Map_UpdateDrawState(void) {
    // match: retain the unused vector and matrix to keep the stack layout.
    f32 unused_vector[4];
    f32 unused_matrix[32];
    MapSlot *slot;
    MapDrawRecord *record;
    MapLightBlock *lights;
    MapFogBlock *fog_block;
    u8 *fog;
    f32 cos_heading;
    f32 sin_heading;
    // match: keep the lower corner through the distance tests for the facing test below.
    register f32 min_x asm("$f7");
    f32 corner_x;
    register f32 min_z asm("$f6");
    f32 corner_z;
    register f32 relative_x asm("$f0");
    f32 player_x;
    f32 player_z;
    f32 color_out;
    f32 color_in;
    f32 light_out;
    f32 light_in;
    f32 delta_x;
    f32 delta_z;
    f32 distance;
    f32 side_x0;
    f32 side_x1;
    register f32 side_z0 asm("$f1");
    f32 side_z1;
    int i;
    int j;
    int k;
    int value;

    memset(unused_vector, 0, sizeof(unused_vector));
    unused_vector[2] = -1.0f;
    MapScroll_PrepareCopy();
    MapScroll_PrepareDraw();

    slot = &map_slots[current_map_slot];
    fog = slot->header->fog_colors[MAP_FOG_INDEX(((MapRecord *)slot->records)[player_state.map_index])];
    if ((map_draw_state.color_frames == 0 && COLOR_CHANGED(fog, CURRENT_RGB)) ||
        (map_draw_state.color_frames != 0 && COLOR_CHANGED(fog, TARGET_RGB))) {
        SOURCE_RGB[0] = CURRENT_RGB[0];
        SOURCE_RGB[1] = CURRENT_RGB[1];
        SOURCE_RGB[2] = CURRENT_RGB[2];
        TARGET_RGB[0] = fog[0];
        TARGET_RGB[1] = fog[1];
        TARGET_RGB[2] = fog[2];
        map_draw_state.color_frames = MAP_FADE_FRAMES;
    }
    /* The color timer stops on the last interpolated value without a final copy. */
    if (map_draw_state.color_frames != 0 && --map_draw_state.color_frames != 0) {
        color_out = map_draw_state.color_frames;
        color_in = MAP_FADE_FRAMES - map_draw_state.color_frames;
        color_out /= (f32)MAP_FADE_FRAMES;
        color_in /= (f32)MAP_FADE_FRAMES;
        for (i = 0; i < 3; i++) {
            value = (int)(SOURCE_RGB[i] * color_out + TARGET_RGB[i] * color_in);
            CURRENT_RGB[i] = value > 0xFF ? 0xFF : value;
        }
    }

    /* Refresh the loaded slots before applying the ambient light adjustments. */
    if (map_slots[0].loaded != 0) {
        Memory_CopyWords((s32 *)map_draw_state.fog_blocks[0], (s32 *)map_slots[0].fog_blocks,
                         sizeof(map_draw_state.fog_blocks[0]) / sizeof(s32));
    }
    if (map_slots[1].loaded != 0) {
        Memory_CopyWords((s32 *)map_draw_state.fog_blocks[1], (s32 *)map_slots[1].fog_blocks,
                         sizeof(map_draw_state.fog_blocks[1]) / sizeof(s32));
    }
    for (i = 0, slot = map_slots; i < 2; i++, slot++) {
        if (slot->loaded != 0) {
            lights = map_draw_state.light_blocks[i];
            *(MapLightRow *)lights = *(MapLightRow *)slot->light_blocks;
            for (j = 0; j < MAP_DRAW_BLOCKS; j++, lights++) {
                switch (slot->tag) {
                case MAP_TAG_VILLAGE_RUINS:
                case MAP_TAG_MINERS_CEMETERY:
                case MAP_TAG_EAST_VALLEY:
                case MAP_TAG_HOLY_FOREST:
                case MAP_TAG_OCEAN_FORTRESS:
                case MAP_TAG_OCEAN_SHORE:
                case MAP_TAG_PASSAGE_OF_LIGHT:
                case MAP_TAG_SANCTUARY_OF_LIGHT:
                case MAP_TAG_PALACE_OF_OATH_INTERIOR:
                case MAP_TAG_PALACE_OF_OATH_EXTERIOR:
                    break;
                default:
                    lights->matrix.colors[3][0] *= AMBIENT_BOOST;
                    lights->matrix.colors[3][1] *= AMBIENT_BOOST;
                    lights->matrix.colors[3][2] *= AMBIENT_BOOST;
                    break;
                }
                switch (slot->tag) {
                case MAP_TAG_VILLAGE_RUINS:
                case MAP_TAG_MINERS_CEMETERY:
                case MAP_TAG_EAST_VALLEY:
                case MAP_TAG_HOLY_FOREST:
                case MAP_TAG_PASSAGE_OF_LIGHT:
                case MAP_TAG_SANCTUARY_OF_LIGHT:
                case MAP_TAG_PALACE_OF_OATH_INTERIOR:
                case MAP_TAG_PALACE_OF_OATH_EXTERIOR:
                    break;
                default:
                    lights->matrix.colors[3][0] += map_draw_state.screen_tint_amount;
                    lights->matrix.colors[3][1] += map_draw_state.screen_tint_amount_copy;
                    lights->matrix.colors[3][2] += map_draw_state.screen_tint_amount_copy2;
                    break;
                }
                CLAMP_UNIT(lights->matrix.colors[3][0]);
                CLAMP_UNIT(lights->matrix.colors[3][1]);
                CLAMP_UNIT(lights->matrix.colors[3][2]);
            }
        }
    }

    /* A new target starts from the current blend, even partway through a fade. */
    slot = &map_slots[current_map_slot];
    record = (MapDrawRecord *)slot->records + player_state.map_index;
    fog_block = &map_draw_state.fog_blocks[current_map_slot][record->fog_block_index];
    if ((map_draw_state.fog_frames == 0 && FOG_DIFFERS(map_draw_state.current_fog_block, fog_block)) ||
        (map_draw_state.fog_frames != 0 && FOG_DIFFERS(TRANSITIONS.fog_to, fog_block))) {
        map_draw_state.fog_frames = MAP_FADE_FRAMES;
        TRANSITIONS.fog_from = map_draw_state.current_fog_block;
        TRANSITIONS.fog_to = *fog_block;
    }
    if (map_draw_state.fog_frames != 0) {
        if (--map_draw_state.fog_frames != 0) {
            // match: keep the byte loads and float conversions in their retail registers.
            register f32 fade_out;
            f32 fade_in;
            f32 red_from;
            register f32 green_from asm("$f4");
            register f32 blue_to asm("$f0");
            f32 base_from;
            f32 red_sum;
            f32 blue_out;
            f32 blue_in;
            register int channel asm("$3");
            register int source_green asm("$4");
            register int target_green asm("$5");
            int blended;
            int source_blue;

            fade_out = map_draw_state.fog_frames;
            fade_in = MAP_FADE_FRAMES - map_draw_state.fog_frames;
            fade_out /= (f32)MAP_FADE_FRAMES;
            fade_in /= (f32)MAP_FADE_FRAMES;

            channel = FOG_RGB(TRANSITIONS.fog_from)->red;
            red_from = channel;
            source_green = FOG_RGB(TRANSITIONS.fog_from)->green;
            green_from = source_green;
            target_green = FOG_RGB(TRANSITIONS.fog_to)->green;
            channel = FOG_RGB(TRANSITIONS.fog_to)->blue;
            source_blue = FOG_RGB(TRANSITIONS.fog_from)->blue;

            green_from *= fade_out;
            red_sum = red_from * fade_out + FOG_RGB(TRANSITIONS.fog_to)->red * fade_in;
            blue_to = channel;

            // match: keep the green byte live and start the curve loads after the red sum.
            asm("" : "+f"(fade_out) : "r"(source_green));
            asm("" : "+m"(TRANSITIONS.fog_from), "+m"(TRANSITIONS.fog_to) : "f"(red_sum));
            base_from = TRANSITIONS.fog_from.values.fog_base_value;
            blended = (int)red_sum;
            fog_base_to = TRANSITIONS.fog_to.values.fog_base_value;
            green_from += target_green * fade_in;
            fog_scale_from = TRANSITIONS.fog_from.values.fog_inverse_depth_scale;
            blue_in = blue_to * fade_in;
            fog_scale_to = TRANSITIONS.fog_to.values.fog_inverse_depth_scale;
            blue_out = source_blue * fade_out;
            map_draw_state.current_fog_block.color.rgb.red = blended;
            blended = (int)green_from;
            base_from *= fade_out;
            fog_base_to *= fade_in;

            // match: form the destination color address after both base products.
            asm volatile("");
            fog_scale_from *= fade_out;
            FOG_RGB(map_draw_state.current_fog_block)->green = blended;
            fog_scale_to *= fade_in;
            blended = (int)(blue_out + blue_in);
            fog_scale_from += fog_scale_to;
            map_draw_state.current_fog_block.values.fog_base_value = base_from + fog_base_to;
            FOG_RGB(map_draw_state.current_fog_block)->blue = blended;
            map_draw_state.current_fog_block.values.fog_inverse_depth_scale = fog_scale_from;
        } else {
            map_draw_state.current_fog_block = TRANSITIONS.fog_to;
        }
    }

    slot = &map_slots[current_map_slot];
    record = (MapDrawRecord *)slot->records + player_state.map_index;
    lights = &map_draw_state.light_blocks[current_map_slot][record->light_block_index];
    if ((map_draw_state.light_frames == 0 && LIGHTS_DIFFER(map_draw_state.current_light_block, lights)) ||
        (map_draw_state.light_frames != 0 && LIGHTS_DIFFER(TRANSITIONS.lights_to, lights))) {
        map_draw_state.light_frames = MAP_FADE_FRAMES;
        TRANSITIONS.lights_from = map_draw_state.current_light_block;
        TRANSITIONS.lights_to = *lights;
    }
    if (map_draw_state.light_frames != 0) {
        if (--map_draw_state.light_frames != 0) {
            light_out = map_draw_state.light_frames;
            light_in = MAP_FADE_FRAMES - map_draw_state.light_frames;
            light_out /= (f32)MAP_FADE_FRAMES;
            light_in /= (f32)MAP_FADE_FRAMES;
            for (i = 0; i < 4; i++) {
                for (j = 0; j < 4; j++) {
                    map_draw_state.current_light_block.matrix.directions[i][j] =
                        TRANSITIONS.lights_from.matrix.directions[i][j] * light_out +
                        TRANSITIONS.lights_to.matrix.directions[i][j] * light_in;
                    map_draw_state.current_light_block.matrix.colors[i][j] =
                        TRANSITIONS.lights_from.matrix.colors[i][j] * light_out +
                        TRANSITIONS.lights_to.matrix.colors[i][j] * light_in;
                }
            }
        } else {
            map_draw_state.current_light_block = TRANSITIONS.lights_to;
        }
    }

    /* Prepend visible records in reverse index order to draw them in file order. */
    MAP_DRAW_VIEW->mode = MAP_DRAW_PLAIN;
    record_draw_lists[0] = record_draw_lists[1] = NULL;
    late_record_draw_lists[0] = late_record_draw_lists[1] = NULL;
    cos_heading = cosf(player_state.rotation.y);
    sin_heading = sinf(player_state.rotation.y);
    player_x = player_state.position.x;
    player_z = player_state.position.z;
    for (i = 0; i < 2; i++) {
        slot = &map_slots[i];
        if (slot->loaded != 0) {
            record = (MapDrawRecord *)slot->records + (slot->header->record_count - 1);
            for (j = slot->header->record_count - 1; j >= 0; j--, record--) {
                if (record->flags & MAP_RECORD_UPDATE_FIRST) {
                    UPDATE_MODEL_MATRIX(record);
                }
                MAP_RECORD_BITS(record)->in_view = FALSE;
                if (record->flags & MAP_RECORD_HIDDEN) {
                    continue;
                }
                if (BOUNDS(record)->model_index == 0xFFFF) {
                    continue;
                }
                if (slot->header->draw_distance > 0.0f) {
                    min_x = BOUNDS(record)->box_lowest[0];
                    min_z = BOUNDS(record)->box_lowest[2];
                    corner_x = min_x;
                    corner_z = min_z;
                    CORNER_DISTANCE(min_x, min_z);
                    if (distance > slot->header->draw_distance) {
                        CORNER_DISTANCE(corner_x, BOUNDS(record)->box_highest[2]);
                        if (distance > slot->header->draw_distance) {
                            CORNER_DISTANCE(BOUNDS(record)->box_highest[0], corner_z);
                            if (distance > slot->header->draw_distance) {
                                CORNER_DISTANCE(BOUNDS(record)->box_highest[0], BOUNDS(record)->box_highest[2]);
                                if (distance > slot->header->draw_distance) {
                                    continue;
                                }
                            }
                        }
                    }
                } else {
                    min_x = BOUNDS(record)->box_lowest[0];
                    min_z = BOUNDS(record)->box_lowest[2];
                }

                /* Reject boxes with all four corners behind the player. */
                relative_x = min_x - player_x;
                side_x0 = relative_x * sin_heading;
                side_z0 = (min_z - player_z) * cos_heading;
                if (!(side_x0 + side_z0 >= 0.0f)) {
                    side_x1 = (BOUNDS(record)->box_highest[0] - player_x) * sin_heading;
                    if (!(side_x1 + side_z0 >= 0.0f)) {
                        side_z1 = (BOUNDS(record)->box_highest[2] - player_z) * cos_heading;
                        if (!(side_x1 + side_z1 >= 0.0f)) {
                            if (!(side_x0 + side_z1 >= 0.0f)) {
                                continue;
                            }
                        }
                    }
                }
                if (Map_TestFlagBlockBit(current_map_slot, player_state.record_flag_block, i, BOUNDS(record)->flag_block_bit) == 0) {
                    continue;
                }
                MAP_RECORD_BITS(record)->in_view = TRUE;
                if (MAP_DRAW_VIEW->mode == MAP_DRAW_PLAIN) {
                    if (record->flags & MAP_RECORD_SCREEN_ONLY) {
                        MAP_DRAW_VIEW->mode = MAP_DRAW_MIRROR_FIRST;
                        MAP_DRAW_VIEW->mirror_height = BOUNDS(record)->position[1];
                    } else if (record->flags & MAP_RECORD_RIPPLED) {
                        MAP_DRAW_VIEW->mode = MAP_DRAW_OFFSCREEN_FIRST;
                        MAP_DRAW_VIEW->mirror_height = BOUNDS(record)->position[1];
                    }
                }
                if (!(record->flags & MAP_RECORD_LATE)) {
                    record->next = record_draw_lists[i];
                    record_draw_lists[i] = record;
                } else {
                    record->next = late_record_draw_lists[i];
                    late_record_draw_lists[i] = record;
                }
                if (record->flags & MAP_RECORD_BACKDROP) {
                    Vector_Copy(&record->model->position, &player_state.position);
                }
                if (!(record->flags & MAP_RECORD_UPDATE_FIRST)) {
                    UPDATE_MODEL_MATRIX(record);
                }
                if (record->flags & MAP_RECORD_WAVE_UVS) {
                    Wobble_ApplyWaveUvs(record->model);
                }
            }
        }
    }
}
