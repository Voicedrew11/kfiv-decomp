/* Screen effects: fades, alpha-blended overlays and the screen wobble table. */
#ifndef KF_SCREEN_H
#define KF_SCREEN_H

#include "common.h"
#include "model/model.h"

/* the model ModelTexture_SendForModel draws; the older name for ModelInstance */
typedef ModelInstance OverlaySprite;

/* one 0x70-byte element PoolSlot_Draw draws (PoolSlot_DrawAll, PoolSlot_DrawAllBut15 and
   PoolSlot_DrawFirst20But15 run it over an array of them) */
typedef struct {
    Vector4 rows[4];                /* 0x00 a matrix, loaded whole */
    char pad40[0x30];
} RenderSlot;

/* PoolSlot_Draw's second argument: eight bytes passed in one register, only spilled */
typedef struct {
    s32 pad00;                      /* 0x00 */
    s32 pad04;                      /* 0x04 */
} RenderSlotArg;

/* screen_fade: the screen fade */
typedef struct {
    Vector4 position;               /* 0x00 where the player goes in the new map */
    s32 kind;                       /* 0x10 1: MapChange_StartToPosition started it, 2: MapChange_StartPassage */
    s32 target_object_id;           /* 0x14 object id the passage starts from */
    s32 step;                       /* 0x18 index into screen_fade_steps, 0: no map change running */
    s32 map;                        /* 0x1C the map to change to */
    s32 file_handle;                /* 0x20 */
    s32 draw_step;                  /* 0x24 index into screen_fade_draw_steps */
    int timer;                      /* 0x28 frames left */
    int unk2C;                      /* 0x2C */
} ScreenFade;

extern ScreenFade screen_fade;
extern void (*screen_fade_steps[8])(void);
extern void (*screen_fade_draw_steps[4])(void);

/* one screen wobble oscillator (gfx/wobble.c keeps 16); its sine wave moves the screen */
typedef struct {
    f32 amp_x;                      /* 0x00 */
    f32 amp_y;                      /* 0x04 */
    s16 x;                          /* 0x08 amp_x * sin(phase), 4.12 fixed point */
    s16 y;                          /* 0x0A */
    f32 phase;                      /* 0x0C */
} WaveOscillator;

/* what held_item_model_ptr points at */
typedef struct {
    char pad00[0x82];
    u16 blend_speed;                /* 0x82 speed passed to ModelMotion_BlendInto */
} DisplaySettings;

typedef struct {
    char pad00[0xFC];
    DisplaySettings *settings;      /* 0xFC */
} DisplayContext;

/* the nodes Map_InsertRecordBySize sorts into the lists record_boxes and backdrop_record_boxes by box area */
typedef struct AreaNode {
    char pad00[0x3C];
    s32 flags;                      /* 0x3C bit 25 skips insertion, bit 31 picks the second list */
    f32 left;                       /* 0x40 */
    f32 lowest_y;                   /* 0x44 the box's lowest y */
    f32 top;                        /* 0x48 */
    char pad4C[0x04];
    f32 right;                      /* 0x50 */
    f32 highest_y;                  /* 0x54 the box's highest y */
    f32 bottom;                     /* 0x58 */
    struct AreaNode *next;          /* 0x5C */
} AreaNode;

/* an AreaNode with the doubleword its flags are the high half of; bit 27 is the map slot it belongs to */
typedef struct {
    char pad00[0x38];
    u64 flags_doubleword;           /* 0x38 flags doubleword; bit 27 is the map slot */
} AreaNodeWords;

#define AREA_NODE_WORD(node) (((AreaNodeWords *)(node))->flags_doubleword)
/* the map slot an AreaNode's record belongs to: bit 27 of its doubleword (MAP_RECORD_MAP) */
#define AREA_NODE_MAP(node) ((u8)(AREA_NODE_WORD(node) >> 27) & 1)

/* gfx/wobble.c */
void Wobble_AdvanceSines(void);
void Wobble_DrawRippledModel(ModelInstance *model, int unk1, int unk2, int unk3, int unk4);
int Wobble_ModelUsesTextures(ModelInstance *model, int first, int last);
void Wobble_ResetOscillators(void);
void Wobble_StepOscillators(void);
void Wobble_BuildWaveUvs(ModelInstance *model, u32 *alloc);
void Wobble_ApplyWaveUvs(ModelInstance *model);

/* data still in asm */
extern const float wobble_phase_step;  /* 2 pi / 30: a full turn of the base phase takes 30 steps */
extern const float wobble_phase_period;  /* 2 pi */
extern const float wobble_sine_spacing;  /* pi / 8 between neighbouring sines */

#endif
