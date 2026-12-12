/* Maps: the per-map slot table and the map's event triggers. */
#ifndef KF_MAP_H
#define KF_MAP_H

#include "common.h"
#include "model/model.h"
#include "collision/collision.h"
#include "gfx/screen.h"
#include "gfx/texture.h"

/* a map's flag block, MapSlot.flag_blocks[n] */
typedef struct {
    u8 bits[0x20];                  /* 0x00 one bit per flag of this map */
    u8 tags[0x10];                  /* 0x20 other maps' tags... */
    u8 values[0x10];                /* 0x30 ...and the flag set for each */
} MapFlagBlock;

/* a map record with the doubleword of its flags (MapRecord.record_flags) as bit-fields */
typedef struct {
    char pad00[0x38];
    u64 pad38_0 : 26;
    u64 in_view : 1;                /* linked into one of the two draw lists this frame */
    u64 map : 1;                    /* which of the two map slots it belongs to (Map_BuildModels) */
    u64 pad38_28 : 36;
} MapRecordBits;

#define MAP_RECORD_BITS(record) ((MapRecordBits *)(record))

/* Four header colors copied together. The draw state reuses the middle two for the fade. */
typedef struct {
    u8 red;                         /* 0x00 */
    u8 green;                       /* 0x01 */
    u8 blue;                        /* 0x02 */
    char pad03[0x01];
    u8 fade_from[4];                /* 0x04 saved when the target changes */
    u8 fade_to[4];                  /* 0x08 */
    s32 pad0C;
} MapFogColor;

/* Fog parameters filled in by the per-map setup functions. */
typedef struct {
    f32 always_zero_a;              /* 0x00 float that fog setup always writes as 0.0 */
    f32 always_zero_b;              /* 0x04 float that fog setup always writes as 0.0 */
    f32 fog_base_value;             /* 0x08 constant term of the fog curve */
    f32 fog_inverse_depth_scale;    /* 0x0C 1/depth term of the fog curve */
    s64 fog_colour;                 /* 0x10 fog colour, sent as a GS fog word */
    char pad18[0x08];
} MapFogBlockValues;

typedef struct {
    u8 red;
    u8 green;
    u8 blue;
} MapFogRgb;

/* One of the 32 blocks in MapSlot.fog_blocks. The GS fog word is blended one byte at a time. */
typedef union {
    u64 words[4];
    MapFogBlockValues values;
    struct {
        char pad00[0x10];
        MapFogRgb rgb;
    } color;
} MapFogBlock;

/* Each light block holds a direction matrix and four colors. The last color is ambient. */
typedef union {
    u64 words[16];
    struct {
        f32 directions[4][4];
        f32 colors[4][4];
    } matrix;
} MapLightBlock;

#define MAP_DRAW_BLOCKS 32

typedef struct {
    MapLightBlock blocks[MAP_DRAW_BLOCKS];
} MapLightRow;

/* the first half of such a block: what the held item's models are lit by (held_item_light_blocks, Player_UpdateArmModels) */
typedef struct {
    u64 unk00[8];                   /* 0x00 */
} MapLightBlockHalf;

/* a MapLightBlock block as the eight vectors it holds; MapObject_DrawAll blends the last four
   towards map_object_glow_colors */
typedef struct {
    Vector4 directions[4];          /* 0x00 the light directions (MapLightBlockLights) */
    Vector4 colors[4];              /* 0x40 the light colours (MapLightBlockLights) */
} MapLightBlockVectors;

/* a MapLightBlock block as three lights: their directions are the columns of a matrix, their
   colours (0 to 1) the vectors after it (ScriptCmd_SetMapLight) */
typedef struct {
    f32 directions[4][4];           /* 0x00 [axis][light] */
    Vector4 colors[4];              /* 0x40 */
} MapLightBlockLights;

/* map_draw_state as GameLoop_SetCameraMatrices reads it: the first word of MapDrawState.draw_flags as a float */
typedef struct {
    char pad00[0x60];
    f32 mirror_height;              /* 0x60 the mirrored view is flipped about this height */
} MapDrawStateMirror;

#define MAP_DRAW_PLAIN              0
#define MAP_DRAW_MIRROR_FIRST       1       /* the mirrored view, then the picture */
#define MAP_DRAW_OFFSCREEN_FIRST    2       /* the picture into the offscreen target, then the screen */

/* MapDrawState.draw_flags when building the draw lists. */
typedef struct {
    char pad00[0x60];
    f32 mirror_height;              /* 0x60 */
    u8 mode;                        /* 0x64 MAP_DRAW_* for the first visible mirror or rippled surface */
} MapDrawView;

#define MAP_DRAW_VIEW ((MapDrawView *)&map_draw_state)

/* Start and target values for the fades, with offsets in MapDrawState. */
typedef struct {
    MapFogBlock fog_from;           /* 0x140 */
    MapFogBlock fog_to;             /* 0x160 */
    MapLightBlock lights_from;      /* 0x180 */
    MapLightBlock lights_to;        /* 0x200 */
} MapDrawTransitions;

/* map_draw_state: what the maps are drawn with */
typedef struct {
    char pad00[0x60];
    s64 draw_flags;                 /* 0x60 the overlay mode byte and the bits for the drawn overlays */
    s32 hud_shown;                  /* 0x68 nonzero: Hud_Draw draws the HUD */
    s32 screen_fill_red;            /* 0x6C red of the colour GsDraw_FillScreen covers the screen with */
    s32 screen_fill_green;          /* 0x70 green of that colour */
    s32 screen_fill_blue;           /* 0x74 blue of that colour */
    s32 screen_fill_alpha;          /* 0x78 alpha of that colour; 0: the screen is not covered */
    char pad7C[0x04];
    s64 screen_fill_blend;          /* 0x80 the GS ALPHA register GsDraw_FillScreen is handed */
    s32 previous_frame_alpha;       /* 0x88 alpha Game_BlendPreviousFrame blends the last frame with */
    char pad8C[0x0E];
    u8 fog_frames;                  /* 0x9A frames left in the fog block transition */
    u8 light_frames;                /* 0x9B frames left in the lighting transition */
    u8 color_frames;                /* 0x9C frames left in the fog color transition */
    char pad9D[0x03];
    MapFogBlock current_fog_block;  /* 0xA0 */
    MapLightBlock current_light_block; /* 0xC0 */
    MapDrawTransitions transitions; /* 0x140 */
    MapFogColor current_fog_color;  /* 0x280 */
    MapFogBlock fog_blocks[2][MAP_DRAW_BLOCKS]; /* 0x290 each map slot's blocks */
    MapLightBlock light_blocks[2][MAP_DRAW_BLOCKS]; /* 0xA90 each map slot's blocks */
    f32 screen_tint_amount;         /* 0x2A90 0 to 0.25: rises while PlayerState.light_spell_timer or PlayerState.ring_of_sight_active is set (Player_UpdateScreenTints) */
    f32 screen_tint_amount_copy;    /* 0x2A94 copy of screen_tint_amount */
    f32 screen_tint_amount_copy2;   /* 0x2A98 copy of screen_tint_amount */
    char pad2A9C[0x04];
} MapDrawState;

/* MapDrawState.draw_flags as bit-fields */
typedef struct {
    u64 pad00 : 46;
    u32 bit46 : 1;                  /* set: Map_ClassifyRecordOnScreen tests map records against the screen */
    u64 pad47 : 17;
} MapDrawFlagBits;

#define MAP_DRAW_FLAG_BITS(state) ((MapDrawFlagBits *)&(state)->draw_flags)

/* map_draw_state as GameLoop_DrawFrame reads it: MapDrawState.draw_flags as bit-fields inside the block, so that
   they are addressed from the block's start like the fields after them */
typedef struct {
    char pad00[0x60];
    u64 pad60 : 32;
    u32 mode : 8;                   /* 0x64 how the frame is drawn: 0 plain, 1 and 2 with a second view first */
    u32 bit40 : 1;                  /* set: Game_BlendPreviousFrame(previous_frame_alpha) is drawn */
    u32 bit41 : 1;                  /* set: Game_DrawDepthTestSprite is drawn */
    u32 bit42 : 1;                  /* set: Game_BlendScreenOffsetDown is drawn */
    u32 bit43 : 1;                  /* set: Game_BlendScreenOffsetUpDown is drawn */
    u32 bit44 : 1;                  /* set: Game_DrawHazeLayers is drawn */
    u32 bit45 : 1;                  /* set: Game_ShiftScreenByViewTurn is drawn (only on the main loop's call) */
    u32 pad46 : 18;
    s32 hud_shown;                  /* 0x68 nonzero: Hud_Draw draws the HUD */
    s32 screen_fill_red;            /* 0x6C a colour GsDraw_FillScreen covers the screen with */
    s32 screen_fill_green;          /* 0x70 green of that colour */
    s32 screen_fill_blue;           /* 0x74 blue of that colour */
    s32 screen_fill_alpha;          /* 0x78 its alpha, above 0: drawn */
    char pad7C[0x04];
    s64 screen_fill_blend;          /* 0x80 its blend mode */
    s32 previous_frame_alpha;       /* 0x88 alpha Game_BlendPreviousFrame blends the last frame with */
} MapDrawStateOverlays;

#define MAP_DRAW_OVERLAYS ((MapDrawStateOverlays *)&map_draw_state)

/* a map record (MapRecord in entity/entity.h) as the code that draws the maps reads it */
typedef struct MapDrawRecord {
    char pad00[0x34];
    u8 fog_block_index;             /* 0x34 which MapFogBlock block it is drawn with */
    u8 light_block_index;           /* 0x35 which MapLightBlock block it is drawn with */
    char pad36[0x02];
    u8 linked_point_owner;          /* 0x38 low byte of MapRecord.linked_point_owner: compared with LinkedPoint.owner_id (LinkedPoint_FindHitsForMapDraw) */
    char pad39[0x03];
    s32 flags;                      /* 0x3C high half of MapRecord.record_flags */
    f32 box_min[4];                 /* 0x40 lowest x, y, z of the box linked points are tested against (LinkedPoint_FindHitsForMapDraw) */
    f32 box_max[4];                 /* 0x50 highest x, y, z of that box */
    char pad60[0x0C];
    struct MapDrawRecord *next;     /* 0x6C next in its draw list (record_draw_lists, late_record_draw_lists) */
    char pad70[0x0C];
    ModelInstance *model;           /* 0x7C */
} MapDrawRecord;

/* map_scroll_copy_pairs and map_scroll_draw_pairs in map/map_scroll.c: 16 pairs per map slot */
typedef struct {
    s16 scroll_x;                   /* 0x00 scroll offset in x, wrapped at the texture width */
    s16 scroll_y;                   /* 0x02 scroll offset in y, wrapped at the texture height */
} MapSlotPair;

/* one of the 16 0xC-byte entries MapSlot.scroll_copy_textures points at: a texture that MapScroll_UpdateCopy scrolls in
   place by copying it through a spare buffer, as far as the matching copy pair says */
typedef struct {
    u16 base;                       /* 0x00 0: the entry is unused */
    u16 format;                     /* 0x02 */
    u16 width;                      /* 0x04 */
    u16 height;                     /* 0x06 */
    u8 step_x;                      /* 0x08 signed; added to the pair each time */
    u8 step_y;                      /* 0x09 signed */
    u8 period;                      /* 0x0A it moves every this many frames; 0: every frame */
    u8 mode;                        /* 0x0B which call of MapScroll_UpdateCopy moves it */
} MapScrollCopy;

/* one of the 16 0x28-byte entries MapSlot.scroll_draw_textures points at: a texture that MapScroll_UpdateDraw draws into
   another one, moved along by the matching draw pair */
typedef struct {
    u16 width;                      /* 0x00 */
    u16 height;                     /* 0x02 */
    u16 format;                     /* 0x04 */
    u16 base;                       /* 0x06 */
    u16 clut_format;                /* 0x08 */
    u16 clut_base;                  /* 0x0A */
    f32 scale_x;                    /* 0x0C */
    f32 scale_y;                    /* 0x10 */
    u16 target_width;               /* 0x14 */
    u16 target_height;              /* 0x16 */
    u16 target_format;              /* 0x18 */
    u16 target_base;                /* 0x1A in words; 0: the entry is unused */
    u8 red;                         /* 0x1C */
    u8 green;                       /* 0x1D */
    u8 blue;                        /* 0x1E */
    u8 alpha;                       /* 0x1F */
    u8 blend;                       /* 0x20 the GS ALPHA register's A, B, C and D, two bits each */
    u8 blend_fix;                   /* 0x21 and its FIX */
    u8 period;                      /* 0x22 it moves every this many frames; 0: every frame */
    u8 mode;                        /* 0x23 which call of MapScroll_UpdateDraw draws it */
    s16 step_x;                     /* 0x24 added to the pair each time */
    s16 step_y;                     /* 0x26 */
} MapScrollTexture;

/* MapScrollTexture.blend as bit-fields of the word it starts */
typedef struct {
    u32 a : 2;
    u32 b : 2;
    u32 c : 2;
    u32 d : 2;
    u32 pad8 : 24;
} MapScrollBlendBits;

#define MAP_SCROLL_BLEND_BITS(texture) ((MapScrollBlendBits *)&(texture)->blend)
#define MAP_SCROLL_BLEND_A_MASK 0x3 /* the A field, bits 0-1, read from the byte (MapScroll_Draw) */

/* MapSlot+0x40: prebuilt packets, each a tag word and 0x10 further on its data */
typedef struct {
    u32 *items[7];                  /* 0x00 */
} MapSlotPackets;

/* what MapSlot.header points at: the loaded map's header, as Sound_ReadMapBankFileStep reads it */
typedef struct {
    char pad00[0x20];
    s32 item_models_offset;         /* 0x20 from the header to the item models: sized blocks, a model then its texture per kind */
    char pad24[0x18];
    u16 record_count;               /* 0x3C how many MapSlot.records there are */
    char pad3E[0x06];
    u16 item_count;                 /* 0x44 how many fixed items (MapItemDef) the map has */
    char pad46[0x0A];
    u8 fog_colors[4][4];            /* 0x50 selected by bits 24 and 25 of the record */
    char pad60[0x10];
    s8 file_index;                  /* 0x70 passed to sprintf as the file-name index */
    u8 light_block;                 /* 0x71 which block of MapDrawState.light_blocks the items lying in the map are drawn with */
    char pad72[0x0A];
    f32 draw_distance;              /* 0x7C positive values enable distance culling */
} MapHeader;

/* one 0x60-byte entry of map_slots, indexed by the current map/slot current_map_slot */
typedef struct MapSlot {
    u8 loaded;                      /* 0x00 nonzero: the slot holds a loaded map */
    u8 tag;                         /* 0x01 matched against MapFlagBlock.tags */
    u8 has_flag_80000000_record;    /* 0x02 nonzero: the slot's map is being drawn */
    char pad03[0x01];
    s32 rounded_file_size;          /* 0x04 the map file's size, rounded up to 0x40000 */
    MapHeader *header;              /* 0x08 */
    MapFogBlock *fog_blocks;       /* 0x0C 32 blocks */
    void *light_blocks;             /* 0x10 the map's 32 light blocks (MapSlotUnk10), picked per record */
    char *records;                  /* 0x14 0x80-byte records, by PlayerState.map_index */
    MapFlagBlock *flag_blocks;      /* 0x18 */
    Vector4 *origins;               /* 0x1C by EntityController.entity_group_index */
    char pad20[0x04];
    char *record_model_table;       /* 0x24 room for MapSlotUnk08.record_model_count words */
    char *record_model_spare_bytes; /* 0x28 room for MapSlotUnk08.record_model_count bytes */
    char pad2C[0x04];
    char *packet_data;              /* 0x30 the file at MapSlotUnk08.record_model_table: the first of the packets */
    struct SoundSpecSource *sound_bank; /* 0x34 the file at MapSlotUnk08.record_model_spare_bytes: the map's sound bank */
    char *scroll_copy_textures;     /* 0x38 the file at 0x1480 */
    char *scroll_draw_textures;     /* 0x3C the file at 0x1540 */
    MapSlotPackets packets;         /* 0x40 the map slot's packets */
    s32 script;                     /* 0x5C passed to Script_Init when the map becomes current */
} MapSlot;

/* MapSlot.tag: the map's file number (NNN.map), named as in docs/GAME_DATA.md */
#define MAP_TAG_VILLAGE_RUINS                    0x00
#define MAP_TAG_MINERS_CEMETERY                  0x02
#define MAP_TAG_EAST_VALLEY                      0x04
#define MAP_TAG_UPPER_MINES                      0x08
#define MAP_TAG_LOWER_MINES                      0x09
#define MAP_TAG_ARMORY                           0x0B
#define MAP_TAG_ANCIENT_CITY_EXTERIOR            0x0C
#define MAP_TAG_HOLY_FOREST                      0x0D
#define MAP_TAG_ANCIENT_CITY_L3_WEST             0x0F
#define MAP_TAG_SOUTH_CLIFFS                     0x10
#define MAP_TAG_FORGE_017                        0x11
#define MAP_TAG_FORGE_018                        0x12
#define MAP_TAG_FORGE_019                        0x13
#define MAP_TAG_EARTH_FOLKS_VILLAGE              0x14
#define MAP_TAG_OCEAN_FORTRESS                   0x15
#define MAP_TAG_CAVERN_OF_LAVA                   0x18
#define MAP_TAG_FIRE_LORDS_DOMAIN                0x19
#define MAP_TAG_CLIFF_PASSAGE                    0x1A
#define MAP_TAG_OCEAN_SHORE                      0x1B
#define MAP_TAG_UNDERGROUND_CANAL                0x1D
#define MAP_TAG_PASSAGE_OF_LIGHT                 0x1E
#define MAP_TAG_NORTH_CLIFFS                     0x1F
#define MAP_TAG_GUARDIANS_ROOM                   0x23
#define MAP_TAG_DARK_SANCTUARY                   0x26
#define MAP_TAG_KINGS_THRONE_ALCOVES             0x29
#define MAP_TAG_SANCTUARY_OF_LIGHT               0x2A
#define MAP_TAG_UNDERGROUND_GRAVEYARD            0x5F
#define MAP_TAG_SHOP                             0x60
#define MAP_TAG_ICON_OF_HEALING                  0x61
#define MAP_TAG_PALACE_OF_OATH_INTERIOR          0x62
#define MAP_TAG_PALACE_OF_OATH_EXTERIOR          0x63
#define MAP_TAG_ANCIENT_CITY_L3_CENTRAL_TOWER    0x64
#define MAP_TAG_ANCIENT_CITY_L3_NORTH            0x65
#define MAP_TAG_ANCIENT_CITY_L3_EAST             0x66
#define MAP_TAG_ANCIENT_CITY_L3_EAST_CATACOMBS   0x67
#define MAP_TAG_ANCIENT_CITY_L3_CRAFTSMANS_ROOM  0x68
#define MAP_TAG_ANCIENT_CITY_L3_SOUTH            0x69
#define MAP_TAG_ANCIENT_CITY_L3_SOUTH_WIDDA_AREAS 0x6A
#define MAP_TAG_ANCIENT_CITY_L2_CENTRAL_TOWER    0x6B
#define MAP_TAG_ANCIENT_CITY_L2_SOUTH            0x6C
#define MAP_TAG_ANCIENT_CITY_L2_WEST             0x6D
#define MAP_TAG_ANCIENT_CITY_L2_SORCERERS_AREA   0x6E
#define MAP_TAG_ANCIENT_CITY_L2_NORTH            0x6F
#define MAP_TAG_ANCIENT_CITY_L1_CENTRAL_TOWER    0x70
#define MAP_TAG_ANCIENT_CITY_L1_WEST             0x71
#define MAP_TAG_ANCIENT_CITY_L1_AND_2_EAST       0x73
#define MAP_TAG_TREASURY                         0x74

/* what MapSlot.header points at */
typedef struct {
    s32 file_size;                  /* 0x00 how long the map file's first part is */
    s32 record_models_offset;       /* 0x04 offset in the file of the record models (ModelFile, back to back) */
    s32 record_collision_offset;    /* 0x08 offset of the record collision meshes */
    s32 object_model_offset;        /* 0x0C offset of the plain object models */
    s32 skinned_object_model_offset; /* 0x10 offset of the jointed object models (Model_SetUpSkinned) */
    s32 object_collision_offset;    /* 0x14 offset of the object collision meshes */
    s32 object_motion_offset;       /* 0x18 offset of the object motions (ModelMotion_LoadFile) */
    char pad1C[0x08];
    s32 packet_table_offset;        /* 0x24 offset in the file of what MapSlot.packet_data points at */
    s32 sound_bank_offset;          /* 0x28 offset in the file of what MapSlot.sound_bank points at */
    u16 record_model_count;         /* 0x2C how many entries MapSlot.record_model_table and sound_bank_offset have */
    char pad2E[0x02];
    u16 plain_object_model_count;   /* 0x30 how many plain object models there are */
    u16 skinned_object_model_count; /* 0x32 how many jointed object models */
    u16 object_collision_count;     /* 0x34 how many object collision meshes */
    u16 object_motion_count;        /* 0x36 how many object motions */
    char pad38[0x02];
    u16 extra_model_count;          /* 0x3A how many models MapSlotMemory.extra_models has room for */
    u16 record_count;               /* 0x3C how many MapSlot.records there are */
    u16 flag_block_count;           /* 0x3E how many MapSlot.flag_blocks there are */
    u16 object_count;               /* 0x40 how many map objects (and object records) the map has */
    u16 spawn_count;                /* 0x42 how many entity spawn records (EntitySpawnInfo) the map has */
    u16 item_count;                 /* 0x44 how many fixed items (MapItemDef) the map has */
    char pad46[0x06];
    s32 script_offset;              /* 0x4C offset in the file of what MapSlot.script points at */
    MapFogColor fog_color;          /* 0x50 becomes MapDrawState.current_fog_color when the map becomes current */
    f32 player_start_x;             /* 0x60 where the player starts: x */
    f32 player_start_y;             /* 0x64 y */
    f32 player_start_z;             /* 0x68 z */
    f32 player_start_heading;       /* 0x6C and the heading */
    s8 sound_bank_file_index;       /* 0x70 becomes SoundLoadQueue.bgm_id */
    char pad71[0x07];
    u8 screen_tint_red;             /* 0x78 passed to Wobble_DrawRippledModel with the three after it */
    u8 screen_tint_green;           /* 0x79 green of that colour */
    u8 screen_tint_blue;            /* 0x7A blue of that colour */
    u8 screen_tint_alpha;           /* 0x7B alpha of that colour; Wobble takes all four as one colour */
} MapSlotUnk08;

/* a MapRecord (entity/entity.h) as the map code reads it */
typedef struct {
    char pad00[0x34];
    u8 draw_block_index;            /* 0x34 which block of the map's draw state its models use */
    u8 pad35;                       /* 0x35 */
    char pad36[0x02];
    u8 flag_block_bit;              /* 0x38 its bit in the map's flag block: are its objects in use */
    u8 needs_neighbour_map;         /* 0x39 nonzero: the neighbouring map must be loaded before going on */
    u8 neighbour_origin_index;      /* 0x3A which of MapSlot.origins leads to the neighbouring map, 0xFF: none */
    char pad3B[0x01];
    s32 flags;                      /* 0x3C */
    char pad40[0x3C];
    ModelInstance *model;           /* 0x7C */
} MapRecordInfo;

/* where a map change leads: a position in the new map and the map's number. map_load_request is one. */
typedef struct {
    f32 x;                          /* 0x00 */
    f32 y;                          /* 0x04 */
    f32 z;                          /* 0x08 */
    u16 map;                        /* 0x0C the low byte becomes MapSlot.tag */
} MapLoadRequest;

/* map_load_state: the background load of a neighbouring map into the slot that is not current */
typedef struct {
    Vector4 position;               /* 0x00 the request's, kept once the load is done */
    s32 step;                       /* 0x10 index into the step handlers */
    MapLoadRequest *request;        /* 0x14 */
    MapLoadRequest *next_request;   /* 0x18 asked for while a load was running */
    s32 file_handle;                /* 0x1C -1 when closed */
    union {
        u64 raw;
        struct {
            u64 bit0 : 1;
            u64 held : 1;           /* MAP_LOAD_HELD */
            u64 hold_requested : 1; /* MAP_LOAD_HOLD_REQUESTED */
        } f;
    } flags;                        /* 0x20 */
    s32 timer;                      /* 0x28 frames to wait */
    char pad2C[0x04];
} MapLoadState;

/* MapLoadState.step: an index into the step handlers */
#define MAP_LOAD_STEP_IDLE                  0   /* waits for a request */
#define MAP_LOAD_STEP_OPEN_FILE             2   /* opens the requested map file */
#define MAP_LOAD_STEP_READ_CHUNK            3   /* reads the next piece of the file */
#define MAP_LOAD_STEP_WAIT_FOR_CHUNK        4   /* waits for the read in flight */
#define MAP_LOAD_STEP_WAIT_FOR_SET_UP       5   /* the file is loaded, waiting to be set up */
#define MAP_LOAD_STEP_SET_UP_MAP            6   /* sets the map up in the other slot */

/* MapLoadState.flags.raw bits: the background load is held off at a safe step; a hold has been asked for */
#define MAP_LOAD_HELD           0x2
#define MAP_LOAD_HOLD_REQUESTED 0x4
#define MAP_LOAD_HELD_BIT       1
#define MAP_LOAD_HOLD_MASK      (MAP_LOAD_HELD | MAP_LOAD_HOLD_REQUESTED)

/* map_slot_memory[2]: the memory each map slot is loaded into */
typedef struct {
    char pad00[0x14];
    char *file_read_cursor;         /* 0x14 where the next read goes */
    char *work_cursor;              /* 0x18 next free byte of the slot's work area (models and tables) */
    char *file_base;                /* 0x1C the start of the map file */
    char *work_base;                /* 0x20 the start of the slot's half of the work area, cleared on load */
    char pad24[0x10];
    char *record_models;            /* 0x34 room for a model (0x1C0 bytes) per record */
    char pad38[0x04];
    char *object_models;            /* 0x3C room for MapSlotUnk08.object_count models */
    char pad40[0x04];
    ModelInstance *entity_models;   /* 0x44 the models of the map's entities, one each */
    char *extra_models;             /* 0x48 room for MapSlotUnk08.extra_model_count models */
    char pad4C[0x0C];
} MapSlotMemory;

/* the trigger's one-shot state, MapTrigger+0x40 */
typedef struct {
    int shot_state[6];              /* 0x00 six ints; element 0 flags a started ambient sound */
    int fired;                      /* 0x18 the type it fired for, 0 before */
} MapTriggerShot;

/* MapTrigger.shot as MapObject_StartSinkingPlatform (start) and MapObject_UpdateSinkingPlatform (update) use it */
typedef struct {
    f32 speed;                      /* 0x00 a speed, added to the model's y */
    s32 frames_to_wait;             /* 0x04 frames to wait */
    s32 player_on;                  /* 0x08 1 while object_under_player is this trigger */
    s32 player_was_on;              /* 0x0C player_on of the frame before */
} MapTriggerShotKind121660;

/* what MapTrigger.source points at, as MapObject_StopAmbientSound reads it */
typedef struct {
    char pad00[0x44];
    u16 sound_tag;                  /* 0x44 the sound tag, Sound_StopTagged stops it */
} TriggerSource;

/* a map event trigger (MapObject_PlaceStoneOnMarker) */
typedef struct {
    ModelInstance *model;           /* 0x00 */
    u8 *stop_block_flag;            /* 0x04 pointer to a byte; nonzero blocks the stop */
    char *source;                   /* 0x08 TriggerSource; byte 0x3A is passed to Game_AddTriggerItem */
    char pad0C[0x04];
    u8 flags;                       /* 0x10 bit 0 picks the MapSlot */
    u8 type;                        /* 0x11 */
    char pad12[0x2E];
    MapTriggerShot shot;            /* 0x40 */
} MapTrigger;

#define MAP_TRIGGER_SOURCE(trigger) ((TriggerSource *)(trigger)->source)

/* the word at MapTrigger+0x10 (flags, type and flag bits) as the game reads it whole */
typedef union {
    u32 word;                       /* MAP_TRIGGER_FLAG_20000 in bit 17 */
    struct {
        u32 pad10 : 8;
        u32 type : 8;
        u32 pad16 : 1;
        u32 flag_20000 : 1;         /* MAP_TRIGGER_FLAG_20000 */
        u32 pad18 : 14;
    } bits;
} MapTriggerFlags;

#define MAP_TRIGGER_FLAGS(trigger) ((MapTriggerFlags *)&(trigger)->flags)
#define MAP_TRIGGER_FLAG_20000  0x20000

/* MapTrigger.shot as the kind started by MapObject_StartPulse uses it (MapObject_UpdatePulse steps it) */
typedef struct {
    s32 phase;                      /* 0x00 */
    s32 period;                     /* 0x04 */
} MapTriggerShotKind122E88;

/* MapTrigger.shot as the kind started by MapObject_StartFadeObject uses it */
typedef struct {
    f32 fade_vector[4];             /* 0x00 a vector handed to Model_FadeVertexColoursNear */
    f32 fade_progress;              /* 0x10 grows while it moves */
} MapTriggerShotKind122BE8;

/* trigger_items[5]: which item was placed on which trigger (Game_AddTriggerItem records, Game_GetTriggerItem looks up) */
typedef struct {
    u8 map_tag;                     /* 0x00 MapSlot.tag; 0x11-0x13 are stored as 0x11 */
    u8 trigger_id;                  /* 0x01 byte 0x3A of the trigger's source */
    u16 item;                       /* 0x02 0: free */
} TriggerItemRecord;

#define TRIGGER_ITEM_RECORD_COUNT 5

/* ItemCommonDef.timed_flags bits: bit n starts PlayerState.timed_flags[n] (ailment slot n) for 60 frames */
#define ITEM_TIMED_FLAG_0 0x1
#define ITEM_TIMED_FLAG_1 0x2
#define ITEM_TIMED_FLAG_2 0x4
#define ITEM_TIMED_FLAG_3 0x8
#define ITEM_TIMED_FLAG_4 0x10
#define ITEM_TIMED_FLAG_5 0x20

/* item_common_defs[150]: param/item_cmn.prm, a row for each item below ITEM_WEAPON_FIRST; type says what using it
   does (Player_UseItem): 0 heals (the Herb...), 1 and 5 are used on a map object, 2 on the map object the player
   stands on (the wands), 3 are the keys, 6 the maps, 8 "Nothing happened" */
typedef struct {
    u8 type;                        /* 0x00 */
    u16 unk01_0 : 4;                /* 0x01 */
    u16 use_mode : 4;               /* using one: 0 takes it, 2 takes it and gives one of item (Player_UseItem) */
    u16 item;                       /* 0x02 an item (item_counts) */
    u16 hp_heal;                    /* 0x04 added to PlayerState.hp_now when a type 0 one is used */
    u16 mp_heal;                    /* 0x06 added to PlayerState.mp_now */
    u16 timed_flags;                /* 0x08 bit n set: starts PlayerState.timed_flags[n] for 60 frames */
    char pad0A[0x04];
    u16 flags;                      /* 0x0E bit 1 */
    char pad10[0x10];
} ItemCommonDef;

/* ItemCommonDef.flags as bit-fields, where retail reads the low byte alone (Menu_BuildItemRings) */
typedef struct {
    char pad00[0x0E];
    u8 unlisted : 1;                /* 0x0E set: the item is left out of the menu's list of things to use */
    u8 bit1 : 1;
    u8 bits2 : 6;
    char pad0F[0x11];
} ItemCommonDefBits;

#define ITEM_COMMON_DEF_BITS(def) ((ItemCommonDefBits *)(def))

/* map_actors[map slot][16] in item/gold.c: a map actor (0x2C bytes); flags bit 2 is the map slot */
typedef struct MapActor {
    u32 flags;                      /* 0x00 bit 0: in use, bit 1: near enough to pick up, bit 2: the map slot; the high half is MapActorWords.amount */
    s8 step;                        /* 0x04 0: fading in, 1: lying there, 2: fading out */
    u8 fade_timer;                  /* 0x05 frames left of the fade */
    char pad06[0x02];
    f32 drop_unmeasured_distance;   /* 0x08 distance when this gold was dropped */
    u32 serial;                     /* 0x0C the slot's count of drops when it was dropped: the lowest is the oldest */
    ModelInstance *body;            /* 0x10 */
    f32 position_y;                 /* 0x14 the y position */
    struct MapActor *prev;          /* 0x18 */
    struct MapActor *next;          /* 0x1C the list of the ones in use starts at map_actors_in_use */
    char pad20[0x04];
    u8 object_id;                   /* 0x24 map object that dropped the gold */
    char pad25[0x07];
} MapActor;

/* a MapActor where the code reads the high half of flags and the word at 0x24 whole */
typedef struct {
    u16 flags_low;                  /* 0x00 */
    u16 amount;                     /* 0x02 how much gold it is worth */
    char pad04[0x20];
    s32 object_id;                  /* 0x24 the map object that dropped it (MapObject_MarkEmptiedById), 0: none */
    char pad28[0x04];
} MapActorWords;

#define MAP_ACTOR_WORDS(actor) ((MapActorWords *)(actor))

/* MapActor.flags as bit-fields */
typedef struct {
    u32 in_use : 1;
    u32 in_reach : 1;               /* the nearest one to the player, when it is close enough to pick up */
    u32 map : 1;                    /* which of the two loaded maps it lies in */
    u32 bits3 : 13;
    u32 amount : 16;
} MapActorBits;

#define MAP_ACTOR_BITS(actor) ((MapActorBits *)&(actor)->flags)
#define MAP_ACTOR_FLAG_IN_REACH 0x2  /* the nearest one, close enough to pick up */
#define MAP_ACTOR_COUNT 16

/* map_object_marks[MapSlot.tag][16]: where a map object is marked (0xA bytes) */
typedef struct {
    s16 x;                          /* 0x00 */
    s16 y;                          /* 0x02 */
    s16 z;                          /* 0x04 */
    char radius;                    /* 0x06 */
    u8 object_id;                   /* 0x07 the map object the mark belongs to, passed to Gold_Drop */
    u16 amount;                     /* 0x08 the amount of gold, passed to Gold_Drop */
} ObjectMark;

/* a map's 16 marks, as Gold_InitMap copies them whole */
typedef struct {
    ObjectMark marks[16];
} ObjectMarkRow;

/* core/game_state.c */
#define MAP_SLOT_COUNT 2
extern MapSlot map_slots[];  // match: MAP_SLOT_COUNT of them; a sized declaration changes the code of its users
extern MapHeader *map_slot0_header[];

/* map/MapLoad_AfterUnloadHook.c */
void MapLoad_AfterUnloadHook(void);

/* map/MapLoad_BeforeObjectInitHook.c */
void MapLoad_BeforeObjectInitHook(void);

/* map/map.c */
void Map_SetOffscreenTarget(void);
u32 *Map_GetSlotPacket(int slot, int index);
AreaNode *Map_FindRecordAt(f32 *point, f32 margin);
MapRecordInfo *Map_FindRecordAtInSlot(f32 *point, f32 margin, int map);
void Map_OffsetRecord(MapRecordBounds *record, f32 *offset);
void Map_OffsetRecords(int map, f32 *offset);
void Map_PlaceRecordModels(int map);
int Map_TestFlagBlockBit(int slot, int index, int other_slot, int bit);
void Map_DrawRecords(int mode);
void Map_DrawLateRecords(int mode);
void Map_ParseFile(int map);
void Map_BuildModels(int map);
void Map_MakeCurrent(int map);
void Map_UnlinkSlotRecords(int map);
int Map_IsPointInRecord(f32 *point, AreaNode *node, f32 margin);
void Map_RunFreeCamera(void);
void Map_CoverScreenWithMapTint(void);
void Map_QueuePacket(int *packet);
void Map_QueueSlotPacket(int slot, int index);
int Map_ClassifyRecordOnScreen(MapDrawRecord *draw_record, ModelInstance *model);
void Map_InsertRecordBySize(AreaNode *node);
void Map_DrawFreeCameraView(void);

/* map/map_change.c */
void MapChange_StartToMap(int new_value);
int MapChange_StartPassage(int entry);
void MapChange_RunToEnd(void);
void MapChange_FadeOutCapture(void);
void MapChange_DrawBlack(void);
void MapChange_FadeMapToBlack(void);
void MapChange_Idle(void);
void MapChange_WaitForIdle(void);
void MapChange_UnloadAll(void);
void MapChange_OpenFile(void);
void MapChange_WaitForRead(void);
void MapChange_SetUpMap(void);
void MapChange_EndWhenTimerDone(void);
void MapChange_CaptureFrame(void);

/* map/map_draw_state.c */
extern u32 haze_layer_distances[8];
extern int haze_layer_depths[8];
extern s32 hud_visible[];
extern MapFogBlock current_fog_block;
extern MapLightBlockHalf current_light_block;

/* map/map_init.c */
void Map_LoadParamFiles(void);
void Map_ResetGameState(void);
void Map_ClearSlots(void);
void Map_LoadAtOnce(int map);

/* map/map_load.c */
void MapLoad_Release(void);
void MapLoad_Reset(void);
void MapLoad_Update(void);
/* the step handlers (map/map_load.c and map/map_change.c) */
void MapLoad_StartRequest(void);
void MapLoad_WaitTimer(void);
void MapLoad_OpenFile(void);
void MapLoad_ReadChunk(void);
void MapLoad_WaitForChunk(void);
void MapLoad_WaitForSetUp(void);
void MapLoad_SetUpMap(void);
void MapLoad_SkipStep(void);
void MapLoad_ActivateMap(void);
void MapLoad_RequestHold(void);
int MapLoad_IsHeld(void);
void MapLoad_FinishAndEnter(void);

/* map/map_load_tables.c */
extern MapLoadState map_load_state;
extern MapLoadRequest map_load_request;

/* map/map_setup.c */
void MapSetup_RunForMap(int slot);
void MapSetup_Armory(int map);
void MapSetup_Forge017(int map);
void MapSetup_Forge018(int map);
void MapSetup_Forge019(int map);
void MapSetup_EarthFolksVillage(int map);
void MapSetup_CavernOfLava(int map);
void MapSetup_FireLordsDomain(int map);
void MapSetup_OceanShore(int map);
void MapSetup_UndergroundCanal(int map);
void MapSetup_GuardiansRoom(int map);
void MapSetup_DarkSanctuary(int map);
void MapSetup_KingsThroneAlcoves(int map);
void MapSetup_SanctuaryOfLight(int map);
void MapSetup_CentralTowerLevel3(int map_slot);
void MapSetup_CraftsmansRoom(int map);
void MapSetup_CentralTowerLevel2(int map);
void MapSetup_PlaceItemLowered(int map);
void MapSetup_OceanShoreFrame(int map);
void MapSetup_Map252(int map);

/* data still in asm */
extern MapSlotMemory map_slot_memory[2];
extern char obj_prm_path[];
extern char chr_prm_path[];
extern char item_nam_prm_path[];
extern char item_cmn_prm_path[];
extern char item_wpn_prm_path[];
extern char item_pct_prm_path[];
extern char map_file_name_format[];
extern char map_load_file_name_format[];
extern char map_change_file_name_format[];
extern f32 largest_float_record_best_distance[];  /* the largest float */
extern f32 largest_float_record_slot_best_distance[];  /* the largest float */
extern MapDrawRecord *record_draw_lists[2];
extern MapDrawRecord *late_record_draw_lists[2];
extern AreaNode *record_boxes;
extern AreaNode *backdrop_record_boxes;
extern TextureTableHeader *free_camera_texture_table;
extern int map_load_committed;
extern u32 map_work_area_size;
extern int map_file_area_size;  /* the size it is given for that heap */
extern char *map_file_area;  /* the memory area the movie player is given as its heap */
extern char *map_work_area;

/* core/game_state.c */
extern MapLightBlockLights map_object_default_lights;

/* map/map.c */
void *Map_GetRecordById(int slot, int prop_id);

/* map/map_draw_state.c; it defines only the block's first 0x64 bytes (MapDrawStateMirror), the fields after them
   are objects of their own */
#ifndef MAP_DRAW_STATE_DEFINITION
extern MapDrawState map_draw_state;
#endif
extern MapFogBlock map_draw_slot_blocks[2][0x20];

#endif
