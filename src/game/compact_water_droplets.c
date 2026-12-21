#include "compact_water_droplets.h"

#include "area.h"
#include "audio/external.h"
#include "behavior_data.h"
#include "engine/geo_layout.h"
#include "engine/graph_node.h"
#include "engine/math_util.h"
#include "engine/surface_collision.h"
#include "game_init.h"
#include "level_table.h"
#include "level_update.h"
#include "liquid_particles.h"
#include "mario.h"
#include "model_ids.h"
#include "object_helpers.h"
#include "object_list_processor.h"
#include "particle_budget.h"
#include "rendering_graph_node.h"
#include "sounds.h"

#define COMPACT_EFFECT_CAPACITY 64
#define COMPACT_EFFECT_SLOT_WORD_BITS 32
#define COMPACT_EFFECT_BURST_MIN 12
#define COMPACT_EFFECT_RESERVE_US 6000
#define PLUNGE_SCALE 1.65f

enum CompactEffectKind {
    COMPACT_DROP,
    COMPACT_SPLASH,
    COMPACT_MIST,
    COMPACT_STAR,
    COMPACT_BREATH,
    COMPACT_BREATH_POP,
    COMPACT_PLUNGE_POP,
};

struct CompactWaterDroplet {
    struct GraphNodeGenerated graph;
    Vec3f pos;
    Vec3f vel;
    f32 scale;
    f32 sampledWater;
    u32 birthOrder;
    s16 areaIndex;
    u8 age;
    u8 kind;
    u8 direction; // Mist direction, star pair or breath bubble's vanish flag.
    u8 prevSlot;
    u8 nextSlot;
    s16 pitch, yaw, spin, anim;
};

static struct CompactWaterDroplet sDroplets[COMPACT_EFFECT_CAPACITY];
static Vec3f sWdwBreathAudioPosition[COMPACT_EFFECT_CAPACITY];
static struct CompactWaterDroplet *sBreathPopSource;
static struct CompactWaterDroplet *sFirstDroplet;
static struct CompactWaterDroplet *sLastDroplet;
static s32 sDropletCount;
static u32 sFreeDropletSlots[] = { 0xffffffffu, 0xffffffffu };
_Static_assert(COMPACT_EFFECT_CAPACITY
                   == ARRAY_COUNT(sFreeDropletSlots) * COMPACT_EFFECT_SLOT_WORD_BITS,
               "Compact effect capacity must match the free masks");
enum { COMPACT_NO_SLOT = 0xff };
_Static_assert(COMPACT_EFFECT_CAPACITY < COMPACT_NO_SLOT, "Compact links must fit in a byte");

static struct CompactWaterDroplet *compact_link(u8 slot) {
    return slot == COMPACT_NO_SLOT ? NULL : &sDroplets[slot];
}

static u8 compact_slot(const struct CompactWaterDroplet *drop) {
    return drop == NULL ? COMPACT_NO_SLOT : drop - sDroplets;
}

static s32 compact_slot_in_use(const struct CompactWaterDroplet *drop) {
    s32 index = drop - sDroplets;
    return !(sFreeDropletSlots[index / COMPACT_EFFECT_SLOT_WORD_BITS]
             & (0x80000000u >> (index % COMPACT_EFFECT_SLOT_WORD_BITS)));
}

static s32 sThinBurst;
static s32 sDrawBudgetDirty;

// This trail never takes slots from gameplay objects or other compact effects.
struct PlungeBubble gPlungeBubbles[PLUNGE_BUBBLE_CAPACITY];
s32 gPlungeBubbleCount;

void compact_plunge_bubble_spawn(struct Object *parent) {
    if (gPlungeBubbleCount == PLUNGE_BUBBLE_CAPACITY
        || particle_budget_free_slots() <= PARTICLE_SLOT_RESERVE) {
        return;
    }
    struct PlungeBubble *bubble = &gPlungeBubbles[gPlungeBubbleCount++];
    vec3f_copy(bubble->pos, &parent->oPosVec);
    bubble->areaIndex = parent->header.gfx.areaIndex;
    bubble->age = 0;
}

static struct CompactWaterDroplet *compact_effect_allocate(struct CompactWaterDroplet *firstSlot,
                                                           s16 areaIndex, u8 kind);

static void compact_plunge_splash(struct PlungeBubble *bubble) {
    if (gMarioObject == NULL) {
        return;
    }
    if (sDropletCount < COMPACT_EFFECT_CAPACITY
        && particle_budget_free_slots() > PARTICLE_SLOT_RESERVE) {
        compact_effect_allocate(sDroplets, bubble->areaIndex, COMPACT_PLUNGE_POP);
        return;
    }
    struct Object *previous = gCurrentObject;
    gCurrentObject = NULL;
    struct Object *splash = try_spawn_particle(gMarioObject, MODEL_SMALL_WATER_SPLASH,
                                               bhvObjectWaterSplash, PARTICLE_PRIORITY_DROPLET);
    gCurrentObject = previous;
    if (splash != NULL) {
        splash->parentObj = splash;
        vec3f_copy(&splash->oPosVec, bubble->pos);
        splash->oPosY += 5.0f;
        splash->header.gfx.areaIndex = bubble->areaIndex;
        splash->header.gfx.activeAreaIndex = bubble->areaIndex;
        obj_scale(splash, 0.0f);
    }
}

void compact_plunge_bubbles_update(void) {
    s32 kept = 0;
    for (s32 i = 0; i < gPlungeBubbleCount; i++) {
        struct PlungeBubble *bubble = &gPlungeBubbles[i];
        if (bubble->age >= PLUNGE_BUBBLE_LIFETIME) {
            continue;
        }
        // Match bhv_particle_init and bhv_particle_loop in birth order, regardless of visibility.
        if (bubble->age == 0) {
            bubble->phaseX = bubble->phaseY = 0;
            bubble->rateX = 0x800 + (s32) (random_float() * 2048.0f);
            bubble->rateY = 0x800 + (s32) (random_float() * 2048.0f);
            bubble->pos[0] += random_f32_around_zero(100.0f);
            bubble->pos[1] += random_f32_around_zero(100.0f);
            bubble->pos[2] += random_f32_around_zero(100.0f);
        }
        bubble->pos[1] += 5.0f;
        bubble->pos[0] += random_f32_around_zero(4.0f);
        bubble->pos[2] += random_f32_around_zero(4.0f);
        bubble->scaleX = (sins(bubble->phaseX) * 0.5f + 2.0f) * PLUNGE_SCALE;
        bubble->scaleY = (sins(bubble->phaseY) * 0.5f + 2.0f) * PLUNGE_SCALE;
        bubble->phaseX += bubble->rateX;
        bubble->phaseY += bubble->rateY;
        if (bubble->age && bubble->pos[1] > find_water_level(bubble->pos[0], bubble->pos[2])) {
            compact_plunge_splash(bubble);
            continue;
        }
        bubble->age++;
        if (i != kept) {
            gPlungeBubbles[kept] = *bubble;
        }
        kept++;
    }
    gPlungeBubbleCount = kept;
}

void compact_effects_update_draw_budget(void) {
    // Reserve additional render time as a dense burst starts filling the pool.
    s32 reserve = COMPACT_EFFECT_RESERVE_US + 85 * MAX(0, sDropletCount - COMPACT_EFFECT_BURST_MIN);
    s32 thin = sDropletCount >= COMPACT_EFFECT_BURST_MIN
               && frame_retrace_budget_low(OS_USEC_TO_CYCLES(reserve));
    if (!thin && !sThinBurst && !sDrawBudgetDirty) {
        return;
    }
    sDrawBudgetDirty = FALSE;
    sThinBurst = thin;
    u32 tick;
    s32 severe = thin && sDropletCount >= 20
                 && frame_retrace_ticks_remaining(&tick) < (s32) OS_USEC_TO_CYCLES(3000);
    // Only change rendering. Hidden effects still update and expire in place.
    for (struct CompactWaterDroplet *drop = sFirstDroplet; drop != NULL;
         drop = compact_link(drop->nextSlot)) {
        if (drop->kind == COMPACT_BREATH || drop->kind == COMPACT_BREATH_POP
            || drop->kind == COMPACT_PLUNGE_POP) {
            continue;
        }
        // Alternate whole star pairs. Slot parity alone can hide every descending star.
        s32 index = drop->kind == COMPACT_STAR ? drop->direction : drop - sDroplets;
        drop->graph.fnNode.node.flags |= GRAPH_RENDER_ACTIVE;
        if (!thin || (!(index & 1) && (!severe || drop->kind == COMPACT_STAR || drop->age < 4))) {
            continue;
        }

        f32 depth =
            MAX(1.0f, -(gCameraTransform[0][2] * drop->pos[0] + gCameraTransform[1][2] * drop->pos[1]
                        + gCameraTransform[2][2] * drop->pos[2] + gCameraTransform[3][2]));
        f32 size = drop->kind == COMPACT_MIST ? 25.0f * drop->scale : 18.0f;
        f32 minPixels = severe ? 6.0f : 5.0f;
        f32 maxPixels = severe ? 18.0f : 21.0f;
        if (size * 290.0f < depth * minPixels || size * 290.0f > depth * maxPixels) {
            drop->graph.fnNode.node.flags &= ~GRAPH_RENDER_ACTIVE;
        }
    }
}

static Gfx *geo_render_compact_water_droplet(s32 callContext, struct GraphNode *node,
                                             UNUSED void *context) {
    struct CompactWaterDroplet *drop = (struct CompactWaterDroplet *) node;
    if (callContext == GEO_CONTEXT_RENDER && drop->age != 0) {
        switch (drop->kind) {
            case COMPACT_DROP:
                geo_draw_water_droplet(drop->pos, drop->scale, drop->areaIndex);
                break;
            case COMPACT_SPLASH: {
                s32 frame = drop->age - 1;
                if (gCurrLevelNum == LEVEL_WDW) {
                    f32 depth =
                        -(drop->pos[0] * gCameraTransform[0][2] + drop->pos[1] * gCameraTransform[1][2]
                          + drop->pos[2] * gCameraTransform[2][2] + gCameraTransform[3][2]);
                    if (depth > 2500.0f) {
                        frame &= ~1;
                    }
                }
                geo_draw_compact_effect(drop->pos, drop->scale, drop->areaIndex,
                                        MODEL_SMALL_WATER_SPLASH, 0, 0, frame, 255);
                break;
            }
            case COMPACT_MIST:
                geo_draw_compact_effect(drop->pos, drop->scale * gWdwMistFade[drop->age - 1],
                                        drop->areaIndex, MODEL_MIST, 0, 0, 0, 254 - 21 * drop->age);
                break;
            case COMPACT_BREATH:
                geo_draw_wdw_breath(drop->pos, drop->vel[0], drop->vel[2], drop->areaIndex);
                break;
            case COMPACT_PLUNGE_POP:
                break;
            case COMPACT_BREATH_POP:
                geo_draw_compact_effect(drop->pos, 1.0f, drop->areaIndex, MODEL_SMALL_WATER_SPLASH, 0,
                                        0, drop->age - 1, 255);
                break;
            case COMPACT_STAR:
                geo_draw_compact_effect(drop->pos, 0.3f, drop->areaIndex, MODEL_CARTOON_STAR,
                                        drop->pitch, drop->yaw, drop->anim, 0);
                break;
        }
    }
    return NULL;
}

static s32 compact_water_has_graph(const struct CompactWaterDroplet *drop) {
    return drop->kind != COMPACT_PLUNGE_POP
           && (gCurrLevelNum != LEVEL_WDW
               || (drop->kind != COMPACT_DROP && drop->kind != COMPACT_SPLASH));
}

void compact_draw_water_pass(void) {
    if (gCurrLevelNum != LEVEL_WDW) {
        return;
    }
    for (struct CompactWaterDroplet *drop = sFirstDroplet; drop != NULL;
         drop = compact_link(drop->nextSlot)) {
        if (drop->kind != COMPACT_PLUNGE_POP && drop->graph.fnNode.node.parent == NULL
            && (drop->graph.fnNode.node.flags & GRAPH_RENDER_ACTIVE)) {
            geo_render_compact_water_droplet(GEO_CONTEXT_RENDER, &drop->graph.fnNode.node, NULL);
        }
    }
}

static void compact_water_droplet_free(struct CompactWaterDroplet *drop) {
    s32 index = drop - sDroplets;
    if (drop->kind == COMPACT_BREATH && drop->age != 0) {
        stop_sounds_from_source(sWdwBreathAudioPosition[index]);
    }
    if (drop->graph.fnNode.node.parent == &gObjParentGraphNode
        && gObjParentGraphNode.children != NULL) {
        geo_remove_child(&drop->graph.fnNode.node);
    }
    struct CompactWaterDroplet *previous = compact_link(drop->prevSlot);
    struct CompactWaterDroplet *next = compact_link(drop->nextSlot);
    if (previous != NULL) {
        previous->nextSlot = drop->nextSlot;
    } else {
        sFirstDroplet = next;
    }
    if (next != NULL) {
        next->prevSlot = drop->prevSlot;
    } else {
        sLastDroplet = previous;
    }
    sFreeDropletSlots[index / COMPACT_EFFECT_SLOT_WORD_BITS] |=
        0x80000000u >> (index % COMPACT_EFFECT_SLOT_WORD_BITS);
    sDropletCount--;
    particle_budget_free_compact_droplet();
}

void compact_water_droplets_reset(void) {
    gPlungeBubbleCount = 0;
    sThinBurst = FALSE;
    sDrawBudgetDirty = FALSE;
    while (sFirstDroplet != NULL) {
        compact_water_droplet_free(sFirstDroplet);
    }
}

void compact_water_droplets_unload_area(s32 areaIndex) {
    s32 kept = 0;
    for (s32 i = 0; i < gPlungeBubbleCount; i++) {
        if (gPlungeBubbles[i].areaIndex != areaIndex) {
            gPlungeBubbles[kept++] = gPlungeBubbles[i];
        }
    }
    gPlungeBubbleCount = kept;
    struct CompactWaterDroplet *drop = sFirstDroplet;
    while (drop != NULL) {
        struct CompactWaterDroplet *next = compact_link(drop->nextSlot);
        if (drop->areaIndex == areaIndex) {
            compact_water_droplet_free(drop);
        }
        drop = next;
    }
}

// Callers reserve the burst before drawing random values. Each allocation takes the lowest
// free slot (most significant set bit), so the next search can start at the previous slot.
static struct CompactWaterDroplet *compact_effect_allocate(struct CompactWaterDroplet *firstSlot,
                                                           s16 areaIndex, u8 kind) {
    s32 index = firstSlot - sDroplets;
    s32 word = index / COMPACT_EFFECT_SLOT_WORD_BITS;
    u32 freeSlots = sFreeDropletSlots[word] & (0xffffffffu >> (index % COMPACT_EFFECT_SLOT_WORD_BITS));
    if (freeSlots == 0) {
        freeSlots = sFreeDropletSlots[++word];
    }
    s32 bit = __builtin_clz(freeSlots);
    sFreeDropletSlots[word] &= ~(0x80000000u >> bit);
    struct CompactWaterDroplet *drop = &sDroplets[word * COMPACT_EFFECT_SLOT_WORD_BITS + bit];
    drop->kind = kind;
    drop->birthOrder = particle_budget_allocate_compact_droplet();
    drop->areaIndex = areaIndex;
    drop->age = 0;
    drop->prevSlot = compact_slot(sLastDroplet);
    drop->nextSlot = COMPACT_NO_SLOT;
    if (sLastDroplet != NULL) {
        sLastDroplet->nextSlot = compact_slot(drop);
    } else {
        sFirstDroplet = drop;
    }
    sLastDroplet = drop;
    sDropletCount++;
    // A newly allocated node starts visible even if the previous frame was thinned.
    sDrawBudgetDirty |= sThinBurst;

    init_graph_node_generated(NULL, &drop->graph, geo_render_compact_water_droplet, 0);
    if (compact_water_has_graph(drop)) {
        geo_add_child(&gObjParentGraphNode, &drop->graph.fnNode.node);
    }
    return drop;
}

s32 compact_water_droplet_spawn(struct Object *parent, const struct WaterDropletParams *params,
                                f32 startY) {
    if ((params->flags & ~WATER_DROPLET_FLAG_SET_Y_TO_WATER_LEVEL) != WATER_DROPLET_FLAG_RAND_ANGLE
        || params->model != MODEL_WHITE_PARTICLE_SMALL || params->behavior != bhvWaterDroplet
        || sDropletCount >= COMPACT_EFFECT_CAPACITY
        || particle_budget_free_slots() <= PARTICLE_SLOT_RESERVE) {
        return FALSE;
    }
    struct CompactWaterDroplet *drop =
        compact_effect_allocate(sDroplets, parent->header.gfx.activeAreaIndex, COMPACT_DROP);
    // Consume the same draws as spawn_water_droplet_with_level.
    s16 yaw = random_u16();
    f32 speed = random_float() * params->randForwardVelScale + params->randForwardVelOffset;
    drop->vel[1] = random_float() * params->randYVelScale + params->randYVelOffset;
    drop->scale = random_float() * params->randSizeScale + params->randSizeOffset;
    drop->vel[0] = speed * sins(yaw);
    drop->vel[2] = speed * coss(yaw);
    vec3f_copy(drop->pos, &parent->oPosVec);
    drop->pos[1] = startY;
    return TRUE;
}

s32 compact_spawn_box_burst(struct Object *box) {
    // The two eight-particle bursts must both pass their normal soft-reserve checks.
    if (sDropletCount + 16 > COMPACT_EFFECT_CAPACITY
        || particle_budget_free_slots() < PARTICLE_SOFT_RESERVE + 16) {
        return FALSE;
    }
    struct CompactWaterDroplet *slot = sDroplets;
    s16 area = box->header.gfx.activeAreaIndex;
    for (s32 i = 0; i < 8; i++) {
        slot = compact_effect_allocate(slot, area, COMPACT_MIST);
        slot->direction = i;
        vec3f_copy(slot->pos, &box->oPosVec);
        slot->pos[0] += 90.0f * gWdwMistDirs[i][0];
        slot->pos[2] += 90.0f * gWdwMistDirs[i][1];
        slot->scale = random_float() * 0.23f + 4.6f;
        (void) random_u16();
        (void) random_float();
        (void) random_float();
    }
    // Match spawn_box_star_burst's four antipodal pairs and random draw order.
    u16 phase = 0;
    for (s32 i = 0; i < 8; i++) {
        slot = compact_effect_allocate(slot, area, COMPACT_STAR);
        u16 first = random_u16();
        if (i == 0) {
            phase = first;
        }
        slot->pitch = random_u16();
        (void) random_f32_around_zero(50.0f);
        slot->spin = 0x80 * (s32) (random_float() + 50.0f);
        slot->anim = box->oAnimState;
        vec3f_copy(slot->pos, &box->oPosVec);
        slot->pos[1] += 100.0f;
        slot->direction = i / 2;
        u16 yaw = phase + slot->direction * 0x4000;
        slot->yaw = yaw + ((i & 1) ? 0x8000 : 0);
        f32 sign = (i & 1) ? -1.0f : 1.0f;
        vec3f_set(slot->vel, sign * 30.0f * sins(yaw), sign * 17.320508f, sign * 30.0f * coss(yaw));
    }
    return TRUE;
}

struct CompactWaterDroplet *compact_water_droplets_first(void) {
    return sFirstDroplet;
}

struct CompactWaterDroplet *compact_water_droplet_skip_freed(struct CompactWaterDroplet *drop) {
    // An ordinary allocation can reclaim a pending effect. Compact splashes
    // are appended only by the compact update, after this cursor is repaired.
    while (drop != NULL && !compact_slot_in_use(drop)) {
        drop = compact_link(drop->nextSlot);
    }
    return drop;
}

s32 compact_effect_reclaim(s32 incomingPriority, const struct Object *objectVictim) {
    // The list is birth ordered. Keep the oldest of the lowest eligible priority.
    struct CompactWaterDroplet *best = NULL;
    s32 priority = incomingPriority;
    for (struct CompactWaterDroplet *p = sFirstDroplet; p != NULL; p = compact_link(p->nextSlot)) {
        s32 candidate;
        switch (p->kind) {
            case COMPACT_STAR:
                candidate = PARTICLE_PRIORITY_DEBRIS;
                break;
            case COMPACT_MIST:
                candidate = PARTICLE_PRIORITY_MIST;
                break;
            case COMPACT_BREATH:
                candidate = PARTICLE_PRIORITY_FEEDBACK;
                break;
            default:
                candidate = PARTICLE_PRIORITY_DROPLET;
                break;
        }
        if (p != sBreathPopSource && candidate < priority) {
            best = p;
            priority = candidate;
            if (priority == PARTICLE_PRIORITY_DEBRIS) {
                break;
            }
        }
    }
    if (best != NULL && particle_budget_prefer_compact(best->birthOrder, priority, objectVictim)) {
        compact_water_droplet_free(best);
        return TRUE;
    }
    return FALSE;
}

s32 compact_water_droplet_precedes(const struct CompactWaterDroplet *drop, const struct Object *obj) {
    return (s32) (particle_budget_object_birth_order(obj) - drop->birthOrder) > 0;
}

static void compact_water_droplet_land(struct CompactWaterDroplet *drop) {
    if (gMarioObject == NULL) {
        return;
    }
    struct Object *previousObject = gCurrentObject;
    gCurrentObject = NULL;
    struct Object *splash = try_spawn_particle(gMarioObject, MODEL_SMALL_WATER_SPLASH,
                                               bhvWaterDropletSplash, PARTICLE_PRIORITY_DROPLET);
    gCurrentObject = previousObject;
    if (splash != NULL) {
        vec3f_copy(&splash->oPosVec, drop->pos);
        splash->header.gfx.areaIndex = drop->areaIndex;
        splash->header.gfx.activeAreaIndex = drop->areaIndex;
    }
}

s32 compact_wdw_breath_spawn(struct Object *parent, s32 vanish) {
    if (gCurrLevelNum != LEVEL_WDW || sDropletCount >= COMPACT_EFFECT_CAPACITY
        || particle_budget_free_slots() <= PARTICLE_SLOT_RESERVE) {
        return FALSE;
    }
    struct CompactWaterDroplet *bubble =
        compact_effect_allocate(sDroplets, parent->header.gfx.areaIndex, COMPACT_BREATH);
    vec3f_copy(bubble->pos, &parent->oPosVec);
    bubble->direction = vanish;
    bubble->vel[0] = bubble->vel[2] = 1.0f;
    return TRUE;
}

static void compact_wdw_breath_motion(struct CompactWaterDroplet *bubble) {
    // The script writes float offsets to the same slots the native loop reads as angle phases.
    union {
        f32 offset;
        s32 phase;
    } x, z;
    bubble->pos[1] += 7.0f;
    x.offset = random_float() * 5.0f - 2.0f;
    z.offset = random_float() * 5.0f - 2.0f;
    bubble->pos[0] += x.offset;
    bubble->pos[2] += z.offset;
    bubble->vel[0] = sins((s16) x.phase) * 0.2f + 1.0f;
    bubble->vel[2] = sins((s16) z.phase) * 0.2f + 1.0f;
}

static struct CompactWaterDroplet *compact_wdw_breath_update(struct CompactWaterDroplet *bubble) {
    struct CompactWaterDroplet *next = compact_link(bubble->nextSlot);
    if (bubble->age >= 60) {
        compact_water_droplet_free(bubble);
        return next;
    }
    if (bubble->age == 0) {
        // The native initialization draws both phase rates before requesting sound.
        (void) random_float();
        (void) random_float();
        f32 *audio = sWdwBreathAudioPosition[bubble - sDroplets];
        linear_mtxf_mul_vec3f_and_translate(gCameraTransform, audio, bubble->pos);
        play_sound(SOUND_GENERAL_QUIET_BUBBLE, audio);
        bubble->pos[0] += random_float() * 100.0f - 50.0f;
        bubble->pos[2] += random_float() * 100.0f - 50.0f;
        bubble->pos[1] += random_float() * 50.0f;
        compact_wdw_breath_motion(bubble);
    }
    compact_wdw_breath_motion(bubble);
    bubble->age++;
    if (bubble->pos[1] <= find_water_level(bubble->pos[0], bubble->pos[2])) {
        return next;
    }

    if (!bubble->direction && gMarioObject != NULL
        && !((gMarioState->flags & MARIO_VANISH_CAP) && mario_is_head_underwater(gMarioState))
        && gFreeObjectList.next != NULL) {
        if (sDropletCount < COMPACT_EFFECT_CAPACITY
            && particle_budget_free_slots() > PARTICLE_SLOT_RESERVE) {
            struct CompactWaterDroplet *pop =
                compact_effect_allocate(sDroplets, bubble->areaIndex, COMPACT_BREATH_POP);
            vec3f_copy(pop->pos, bubble->pos);
            pop->pos[1] += 5.0f;
            next = compact_link(bubble->nextSlot);
        } else {
            // Like the ordinary parent object, the source can't be reclaimed by its own pop.
            sBreathPopSource = bubble;
            struct Object *pop =
                spawn_object(gMarioObject, MODEL_SMALL_WATER_SPLASH, bhvObjectWaterSplash);
            sBreathPopSource = NULL;
            next = compact_water_droplet_skip_freed(next);
            vec3f_copy(&pop->oPosVec, bubble->pos);
            pop->oPosY += 5.0f;
            pop->header.gfx.areaIndex = bubble->areaIndex;
            pop->header.gfx.activeAreaIndex = bubble->areaIndex;
        }
    }
    compact_water_droplet_free(bubble);
    return next;
}

static struct CompactWaterDroplet *compact_land_drop_in_place(struct CompactWaterDroplet *drop) {
    struct CompactWaterDroplet *next = compact_link(drop->nextSlot);
    // Keep the normal newborn splash's birth order, including a possible update this frame.
    if (next != NULL) {
        struct CompactWaterDroplet *previous = compact_link(drop->prevSlot);
        if (previous != NULL) {
            previous->nextSlot = drop->nextSlot;
        } else {
            sFirstDroplet = next;
        }
        next->prevSlot = drop->prevSlot;
        sLastDroplet->nextSlot = compact_slot(drop);
        drop->prevSlot = compact_slot(sLastDroplet);
        drop->nextSlot = COMPACT_NO_SLOT;
        sLastDroplet = drop;
    } else {
        next = drop;
    }
    particle_budget_free_compact_droplet();
    drop->birthOrder = particle_budget_allocate_compact_droplet();
    drop->kind = COMPACT_SPLASH;
    drop->age = 0;
    drop->graph.fnNode.node.flags |= GRAPH_RENDER_ACTIVE;
    sDrawBudgetDirty |= sThinBurst;
    return next;
}

static inline void compact_update_mist(struct CompactWaterDroplet *drop) {
    if (drop->age >= ARRAY_COUNT(gWdwMistFade)
        || (drop->age >= 8
            && -(drop->pos[0] * gCameraTransform[0][2] + drop->pos[1] * gCameraTransform[1][2]
                 + drop->pos[2] * gCameraTransform[2][2] + gCameraTransform[3][2])
                   > 3400.0f)) {
        compact_water_droplet_free(drop);
        return;
    }
    drop->pos[0] += gWdwMistVel[drop->direction][drop->age][0];
    drop->pos[1] += 36.0f - 4.0f * drop->age;
    drop->pos[2] += gWdwMistVel[drop->direction][drop->age][1];
    drop->age++;
}

static inline void compact_update_star(struct CompactWaterDroplet *drop) {
    if (drop->age >= 18) {
        compact_water_droplet_free(drop);
        return;
    }
    drop->pitch += drop->spin;
    vec3f_add(drop->pos, drop->vel);
    drop->age++;
}

struct CompactWaterDroplet *compact_update_box_particle_run(struct CompactWaterDroplet *drop,
                                                            const struct Object *nextObject,
                                                            s32 *updated) {
    u8 kind = drop->kind;
    if (kind != COMPACT_MIST && kind != COMPACT_STAR) {
        return drop;
    }
    u32 boundary = nextObject == NULL ? 0 : particle_budget_object_birth_order(nextObject);
    do {
        struct CompactWaterDroplet *next = compact_link(drop->nextSlot);
        if (kind == COMPACT_MIST) {
            compact_update_mist(drop);
        } else {
            compact_update_star(drop);
        }
        (*updated)++;
        drop = next;
    } while (drop != NULL && drop->kind == kind
             && (nextObject == NULL || (s32) (boundary - drop->birthOrder) > 0));
    return drop;
}

struct CompactWaterDroplet *compact_water_droplet_update(struct CompactWaterDroplet *drop) {
    struct CompactWaterDroplet *next = compact_link(drop->nextSlot);
    switch (drop->kind) {
        case COMPACT_BREATH:
            return compact_wdw_breath_update(drop);
        // The zero-scale plunge pop keeps the ordinary splash lifetime.
        case COMPACT_PLUNGE_POP:
        case COMPACT_BREATH_POP:
            if (drop->age >= 6) {
                compact_water_droplet_free(drop);
            } else {
                drop->age++;
            }
            return next;
        case COMPACT_MIST:
            compact_update_mist(drop);
            return next;
        case COMPACT_STAR:
            compact_update_star(drop);
            return next;
        case COMPACT_SPLASH:
            if (drop->age >= 6) {
                compact_water_droplet_free(drop);
                return next;
            }
            if (drop->age == 0) {
                drop->scale = random_float() + 1.5f;
                drop->pos[1] += 5.0f;
            }
            drop->age++;
            return next;
    }
    if (drop->age == 0) {
        // The ordinary droplet randomizes its face yaw before moving. A billboard never uses it.
        (void) random_u16();
    }
    drop->vel[1] -= 4.0f;
    drop->pos[1] += drop->vel[1];
    s32 descending = drop->vel[1] < 0.0f;
    // Keep the original final check and sample every frame close to the surface.
    s32 needsWater =
        drop->age == 0
        || (descending
            && (!(drop->age & 1) || drop->age > 20 || drop->pos[1] - drop->sampledWater < 60.0f));
    if (needsWater) {
        f32 waterLevel = find_water_level(drop->pos[0], drop->pos[2]);
        drop->sampledWater = waterLevel;
        if (waterLevel < FLOOR_LOWER_LIMIT_MISC) {
            compact_water_droplet_free(drop);
            return next;
        }
        if (drop->vel[1] < 0.0f) {
            if (waterLevel > drop->pos[1]) {
                if (gMarioObject != NULL && sDropletCount < COMPACT_EFFECT_CAPACITY
                    && particle_budget_free_slots() > PARTICLE_SLOT_RESERVE) {
                    if (drop->graph.fnNode.node.parent == NULL) {
                        return compact_land_drop_in_place(drop);
                    }
                    // Append before freeing the drop so the landing runs at its normal birth order.
                    struct CompactWaterDroplet *splash =
                        compact_effect_allocate(sDroplets, drop->areaIndex, COMPACT_SPLASH);
                    vec3f_copy(splash->pos, drop->pos);
                    next = compact_link(drop->nextSlot);
                } else {
                    compact_water_droplet_land(drop);
                    next = compact_water_droplet_skip_freed(next);
                }
                compact_water_droplet_free(drop);
                return next;
            }
            if (drop->age > 20) {
                compact_water_droplet_free(drop);
                return next;
            }
        }
    }
    drop->pos[0] += drop->vel[0];
    drop->pos[2] += drop->vel[2];
    drop->age++;
    return next;
}
