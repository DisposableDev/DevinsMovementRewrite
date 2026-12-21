#include <PR/ultratypes.h>

#include "sm64.h"
#include "area.h"
#include "behavior_data.h"
#include "memory.h"
#include "debug.h"
#include "level_table.h"
#include "interaction.h"
#include "mario.h"
#include "object_list_processor.h"
#include "spawn_object.h"
#include "engine/math_util.h"

UNUSED struct Object *debug_print_obj_collision(struct Object *a) {
    struct Object *currCollidedObj;
    s32 i;

    for (i = 0; i < a->numCollidedObjs; i++) {
        print_debug_top_down_objectinfo("ON", 0);
        currCollidedObj = a->collidedObjs[i];
        if (currCollidedObj != gMarioObject) {
            return currCollidedObj;
        }
    }
    return NULL;
}

// Accepted overlap appends contacts to both objects and accumulates interaction masks.
// A full four-contact list rejects the pair, so FALSE need not mean geometric separation.
// Horizontal tangency is excluded; touching vertical extents count as overlap.
s32 detect_object_hitbox_overlap(struct Object *a, struct Object *b) {
    f32 dya_bottom = a->oPosY - a->hitboxDownOffset;
    f32 dyb_bottom = b->oPosY - b->hitboxDownOffset;
    // A separated vertical interval cannot append a contact. Keep inclusive edges.
    if (dya_bottom > b->hitboxHeight + dyb_bottom || a->hitboxHeight + dya_bottom < dyb_bottom) {
        return FALSE;
    }
    f32 dx = a->oPosX - b->oPosX;
    f32 dz = a->oPosZ - b->oPosZ;
    f32 collisionRadius = a->hitboxRadius + b->hitboxRadius;

    // Extend Mario's dialog reach without enlarging the objects' physical hitboxes.
    struct Object *dialogObj = NULL;
    if (a == gMarioObject) {
        dialogObj = b;
    } else if (b == gMarioObject) {
        dialogObj = a;
    }
    if (dialogObj != NULL && (dialogObj->oInteractType & INTERACT_TEXT)) {
        if (dialogObj->oInteractionSubtype & INT_SUBTYPE_SIGN) {
            collisionRadius *= 1.25f;
        } else if (dialogObj->oInteractionSubtype & INT_SUBTYPE_NPC) {
            collisionRadius *= 2.0f;
        }
    }

    // A separated axis cannot pass the circular test, including tangency.
    if (collisionRadius >= 0.0f && (absf(dx) >= collisionRadius || absf(dz) >= collisionRadius)) {
        return FALSE;
    }

    if (sqr(collisionRadius) > sqr(dx) + sqr(dz)) {
        if (a->numCollidedObjs >= 4 || b->numCollidedObjs >= 4) {
            return FALSE;
        }
        a->collidedObjs[a->numCollidedObjs] = b;
        b->collidedObjs[b->numCollidedObjs] = a;
        a->collidedObjInteractTypes |= b->oInteractType;
        b->collidedObjInteractTypes |= a->oInteractType;
        a->numCollidedObjs++;
        b->numCollidedObjs++;
        return TRUE;
    }

    return FALSE;
}

// For Mario in slot a, set b's delay-invincibility flag before testing, even on a miss;
// an overlap clears it. The first object uses hitbox height, the second hurtbox height.
s32 detect_object_hurtbox_overlap(struct Object *a, struct Object *b) {
    f32 dya_bottom = a->oPosY - a->hitboxDownOffset;
    f32 dyb_bottom = b->oPosY - b->hitboxDownOffset;
    f32 dx = a->oPosX - b->oPosX;
    f32 dz = a->oPosZ - b->oPosZ;
    f32 collisionRadius = a->hurtboxRadius + b->hurtboxRadius;
    f32 distance = sqr(dx) + sqr(dz);

    if (a == gMarioObject) {
        b->oInteractionSubtype |= INT_SUBTYPE_DELAY_INVINCIBILITY;
    }

    if (sqr(collisionRadius) > distance) {
        f32 dya_top = a->hitboxHeight + dya_bottom;
        f32 dyb_top = b->hurtboxHeight + dyb_bottom;

        if (dya_bottom > dyb_top || dya_top < dyb_bottom) {
            return FALSE;
        }
        if (a == gMarioObject) {
            b->oInteractionSubtype &= ~INT_SUBTYPE_DELAY_INVINCIBILITY;
        }
        return TRUE;
    }

    return FALSE;
}

#define ACTOR_CELL_BUCKETS 64
#define ACTOR_CELL_LIMIT 16384.0f
#define ACTOR_CELL_SIZE 512
#define ACTOR_CELL_RADIUS 255.0f
#define ACTOR_GRID_WORDS ((OBJECT_POOL_CAPACITY + 31) / 32)

static struct ActorGridEntry {
    struct Object *obj;
    s16 next;
    u8 x, z;
} sActorGrid[OBJECT_POOL_CAPACITY];

static s16 sActorGridHeads[ACTOR_CELL_BUCKETS + 1];
static u16 sActorGridRank[OBJECT_POOL_CAPACITY];
static u16 sActorGridEnd[16];
static s32 sActorGridReady;

static s32 actor_grid_can_index(struct Object *obj) {
    return obj->oPosX >= -ACTOR_CELL_LIMIT && obj->oPosX < ACTOR_CELL_LIMIT
           && obj->oPosZ >= -ACTOR_CELL_LIMIT && obj->oPosZ < ACTOR_CELL_LIMIT
           && obj->hitboxRadius >= 0.0f && obj->hitboxRadius <= ACTOR_CELL_RADIUS
           && obj != gMarioObject;
}

static s32 actor_grid_cell(f32 pos) {
    return (s32) (pos + ACTOR_CELL_LIMIT) / ACTOR_CELL_SIZE;
}

static u32 actor_grid_bucket(s32 x, s32 z) {
    return (x + z * 13) & (ACTOR_CELL_BUCKETS - 1);
}

static void actor_grid_prepare(void) {
    static const u8 lists[] = { OBJ_LIST_DESTRUCTIVE, OBJ_LIST_GENACTOR, OBJ_LIST_PUSHABLE,
                                OBJ_LIST_SURFACE };
    s32 rank = 0;
    for (s32 i = 0; i <= ACTOR_CELL_BUCKETS; i++) {
        sActorGridHeads[i] = -1;
    }
    for (u32 i = 0; i < ARRAY_COUNT(lists); i++) {
        struct ObjectNode *head = &gObjectLists[lists[i]];
        for (struct ObjectNode *node = head->next; node != head; node = node->next) {
            struct Object *obj = (struct Object *) node;
            struct ActorGridEntry *entry = &sActorGrid[rank];
            u32 bucket = ACTOR_CELL_BUCKETS;
            entry->obj = obj;
            if (actor_grid_can_index(obj)) {
                entry->x = actor_grid_cell(obj->oPosX);
                entry->z = actor_grid_cell(obj->oPosZ);
                bucket = actor_grid_bucket(entry->x, entry->z);
            }
            entry->next = sActorGridHeads[bucket];
            sActorGridHeads[bucket] = rank;
            sActorGridRank[obj - gObjectPool] = rank++;
        }
        sActorGridEnd[lists[i]] = rank;
    }
    sActorGridReady = TRUE;
}

static void actor_grid_add(u32 *bits, s32 rank, s32 start, s32 end) {
    if (rank >= start && rank < end) {
        bits[rank >> 5] |= 1u << (rank & 31);
    }
}

// Grid candidates are ordered by their original list rank. Contact capacity is
// shared across scans, so both candidate and source ordering are observable.
static s32 actor_grid_try_query(struct Object *obj, struct Object *first, struct Object *endHead) {
    if (!sActorGridReady || !actor_grid_can_index(obj)) {
        return FALSE;
    }
    if (first == endHead || obj->oIntangibleTimer != 0) {
        return TRUE;
    }
    s32 list = (struct ObjectNode *) endHead - gObjectLists;
    s32 start = sActorGridRank[first - gObjectPool];
    s32 end = sActorGridEnd[list];
    if (start >= end) {
        return FALSE;
    }
    u32 bits[ACTOR_GRID_WORDS] = { 0 };
    s32 x = actor_grid_cell(obj->oPosX);
    s32 z = actor_grid_cell(obj->oPosZ);
    for (s32 dz = z - 1; dz <= z + 1; dz++) {
        for (s32 dx = x - 1; dx <= x + 1; dx++) {
            for (s32 rank = sActorGridHeads[actor_grid_bucket(dx, dz)]; rank >= 0;
                 rank = sActorGrid[rank].next) {
                if (sActorGrid[rank].x == dx && sActorGrid[rank].z == dz) {
                    actor_grid_add(bits, rank, start, end);
                }
            }
        }
    }
    for (s32 rank = sActorGridHeads[ACTOR_CELL_BUCKETS]; rank >= 0; rank = sActorGrid[rank].next) {
        actor_grid_add(bits, rank, start, end);
    }
    for (s32 word = start >> 5; word <= ((end - 1) >> 5); word++) {
        u32 available = bits[word];
        while (available) {
            s32 rank = word * 32 + __builtin_ctz(available);
            struct Object *candidate = sActorGrid[rank].obj;
            available &= available - 1;
            if (candidate->oIntangibleTimer == 0 && detect_object_hitbox_overlap(obj, candidate)
                && candidate->hurtboxRadius != 0.0f) {
                detect_object_hurtbox_overlap(obj, candidate);
            }
        }
    }
    return TRUE;
}

// Reset circular list members, not its sentinel. Contact pointers remain; the count defines validity.
// Positive intangibility timers decrement unless the object is dormant.
void clear_object_collision(struct Object *listHead) {
    struct Object *nextObj = (struct Object *) listHead->header.next;
    s32 checkDormancy = gCurrLevelNum == LEVEL_BBH;

    while (nextObj != listHead) {
        if (nextObj->numCollidedObjs != 0) {
            nextObj->numCollidedObjs = 0;
        }
        if (nextObj->collidedObjInteractTypes != 0) {
            nextObj->collidedObjInteractTypes = 0;
        }
        if (nextObj->oIntangibleTimer > 0
            && (!checkDormancy || !bbh_merry_go_round_object_is_dormant(nextObj))) {
            nextObj->oIntangibleTimer--;
        }
        nextObj = (struct Object *) nextObj->header.next;
    }
}

// Two cells apart leaves at least 511 units between positions after truncation.
// A large hitbox still gets the full test, as do all contacts in adjacent cells.
struct CoinOverlapGrid {
    s32 x, z;
};

static s32 coin_grid_can_overlap(struct Object *player, struct Object *coin,
                                 const struct CoinOverlapGrid *grid) {
    s32 cellX = COIN_GRID_CELL(coin->oPosX);
    s32 cellZ = COIN_GRID_CELL(coin->oPosZ);
    coin->coinGridX = cellX;
    coin->coinGridZ = cellZ;
    coin->coinGridValid = TRUE;
    if (player->hitboxRadius + coin->hitboxRadius > 500.0f) {
        return TRUE;
    }
    s32 dx = grid->x - cellX;
    s32 dz = grid->z - cellZ;
    return dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1;
}

// Level script parameter 2 numbers the seven stationary diamonds starting at 1.
// Mark every 512-unit cell within the combined 128 + 70 unit hitbox radius on
// each axis. Moved diamonds and nonstandard hitboxes use the exact test.
#define WDW_DIAMOND_GRID_STEP 512
#define WDW_DIAMOND_GRID_MIN (-4096)
#define WDW_DIAMOND_GRID_MAX 4096
static const s16 sWdwDiamondCenters[][2] = {
    { 1920, -3583 }, { 3328, 2918 },   { 2048, 2176 }, { 640, 3712 },
    { 1810, -3118 }, { -3583, -2047 }, { -767, 1792 },
};

static u32 wdw_distant_diamonds(const struct Object *player, const struct Object *end) {
    static const u8 xCells[16] = {
        [0] = 0x20, [1] = 0x20,  [6] = 0x40,  [8] = 0x08,
        [9] = 0x08, [11] = 0x15, [12] = 0x05, [14] = 0x02,
    };
    static const u8 zCells[16] = {
        [0] = 0x01,  [1] = 0x11,  [2] = 0x10,  [3] = 0x20,  [4] = 0x20,
        [11] = 0x44, [12] = 0x04, [13] = 0x02, [14] = 0x0a, [15] = 0x08,
    };
    if (player != gMarioObject || end != (struct Object *) &gObjectLists[OBJ_LIST_SURFACE]
        || gCurrAreaIndex < 1 || gCurrAreaIndex > 2
        || !(player->hitboxRadius >= 0.0f && player->hitboxRadius <= 128.0f
             && player->oPosX >= WDW_DIAMOND_GRID_MIN && player->oPosX < WDW_DIAMOND_GRID_MAX
             && player->oPosZ >= WDW_DIAMOND_GRID_MIN && player->oPosZ < WDW_DIAMOND_GRID_MAX)) {
        return 0;
    }
    u32 x = (u32) (player->oPosX - WDW_DIAMOND_GRID_MIN) / WDW_DIAMOND_GRID_STEP;
    u32 z = (u32) (player->oPosZ - WDW_DIAMOND_GRID_MIN) / WDW_DIAMOND_GRID_STEP;
    u32 areaMask = gCurrAreaIndex == 1 ? 0x1f : 0x60;
    return areaMask & ~(xCells[MIN(x, 15u)] & zCells[MIN(z, 15u)]);
}

static s32 wdw_diamond_cannot_overlap(const struct Object *candidate, u32 distant) {
    u32 slot = candidate->oBehParams2ndByte - 1u;
    return slot < ARRAY_COUNT(sWdwDiamondCenters) && (distant & (1u << slot))
           && candidate->behavior == segmented_to_virtual(bhvWaterLevelDiamond)
           && candidate->header.gfx.areaIndex == gCurrAreaIndex && candidate->hitboxRadius >= 0.0f
           && candidate->hitboxRadius <= 70.0f && candidate->oPosX == sWdwDiamondCenters[slot][0]
           && candidate->oPosZ == sWdwDiamondCenters[slot][1];
}

// Visit candidates up to the exclusive list end, preserving contact insertion order.
static void check_collision_in_list_with_grid(struct Object *obj, struct Object *candidate,
                                              struct Object *listEnd,
                                              const struct CoinOverlapGrid *grid) {
    s32 checkDormancy = gCurrLevelNum == LEVEL_BBH;
    u32 distant = gCurrLevelNum == LEVEL_WDW ? wdw_distant_diamonds(obj, listEnd) : 0;
    if (obj->oIntangibleTimer == 0 && (!checkDormancy || !bbh_merry_go_round_object_is_dormant(obj))) {
        while (candidate != listEnd) {
            if (candidate->oIntangibleTimer == 0
                && (!distant || !wdw_diamond_cannot_overlap(candidate, distant))
                && (!checkDormancy || !bbh_merry_go_round_object_is_dormant(candidate))) {
                if ((grid == NULL || candidate->oInteractType != INTERACT_COIN
                     || coin_grid_can_overlap(obj, candidate, grid))
                    && detect_object_hitbox_overlap(obj, candidate)
                    && candidate->hurtboxRadius != 0.0f) {
                    detect_object_hurtbox_overlap(obj, candidate);
                }
            }
            candidate = (struct Object *) candidate->header.next;
        }
    }
}

void check_collision_in_list(struct Object *obj, struct Object *candidate, struct Object *listEnd) {
    if (actor_grid_try_query(obj, candidate, listEnd)) {
        return;
    }
    struct CoinOverlapGrid grid;
    if (obj == gMarioObject) {
        grid.x = COIN_GRID_CELL(obj->oPosX);
        grid.z = COIN_GRID_CELL(obj->oPosZ);
        check_collision_in_list_with_grid(obj, candidate, listEnd, &grid);
    } else {
        check_collision_in_list_with_grid(obj, candidate, listEnd, NULL);
    }
}

#define PUSHABLE_COLLISION_GROUP_SIZE 8
struct PushableCollisionGroup {
    struct Object *first, *end;
    f32 minX, maxX, minZ, maxZ;
};

static s32 cache_pushable_collision_groups(struct Object *first, struct Object *end,
                                           struct PushableCollisionGroup *groups) {
    s32 count = 0;
    while (first != end) {
        struct Object *obj = first;
        struct PushableCollisionGroup group = { first, end, 32768.0f, -32768.0f, 32768.0f, -32768.0f };
        s32 valid = TRUE;
        for (s32 i = 0; i < PUSHABLE_COLLISION_GROUP_SIZE; i++) {
            if (obj == end) {
                return count;
            }
            f32 x = obj->oPosX, z = obj->oPosZ, radius = obj->hitboxRadius;
            if (obj == gMarioObject
                || !(radius >= 0.0f && radius <= 4096.0f && absf(x) <= 16384.0f
                     && absf(z) <= 16384.0f)) {
                valid = FALSE;
            }
            group.minX = MIN(group.minX, x - radius);
            group.maxX = MAX(group.maxX, x + radius);
            group.minZ = MIN(group.minZ, z - radius);
            group.maxZ = MAX(group.maxZ, z + radius);
            obj = (struct Object *) obj->header.next;
        }
        if (valid) {
            group.end = obj;
            groups[count++] = group;
        }
        first = obj;
    }
    return count;
}

// Same-list scans start after the source object, avoiding self-pairs and duplicate pairs.
void check_player_object_collision(void) {
    struct Object *playerListHead = (struct Object *) &gObjectLists[OBJ_LIST_PLAYER];
    struct Object *nextObj = (struct Object *) playerListHead->header.next;

    while (nextObj != playerListHead) {
        struct CoinOverlapGrid grid;
        const struct CoinOverlapGrid *playerGrid = NULL;
        if (nextObj == gMarioObject) {
            grid.x = COIN_GRID_CELL(nextObj->oPosX);
            grid.z = COIN_GRID_CELL(nextObj->oPosZ);
            playerGrid = &grid;
        }
        check_collision_in_list_with_grid(nextObj, (struct Object *) nextObj->header.next,
                                          playerListHead, playerGrid);
        check_collision_in_list_with_grid(
            nextObj, (struct Object *) gObjectLists[OBJ_LIST_POLELIKE].next,
            (struct Object *) &gObjectLists[OBJ_LIST_POLELIKE], playerGrid);
        check_collision_in_list_with_grid(nextObj, (struct Object *) gObjectLists[OBJ_LIST_LEVEL].next,
                                          (struct Object *) &gObjectLists[OBJ_LIST_LEVEL], playerGrid);
        check_collision_in_list_with_grid(
            nextObj, (struct Object *) gObjectLists[OBJ_LIST_GENACTOR].next,
            (struct Object *) &gObjectLists[OBJ_LIST_GENACTOR], playerGrid);
        check_collision_in_list_with_grid(
            nextObj, (struct Object *) gObjectLists[OBJ_LIST_PUSHABLE].next,
            (struct Object *) &gObjectLists[OBJ_LIST_PUSHABLE], playerGrid);
        check_collision_in_list_with_grid(
            nextObj, (struct Object *) gObjectLists[OBJ_LIST_SURFACE].next,
            (struct Object *) &gObjectLists[OBJ_LIST_SURFACE], playerGrid);
        check_collision_in_list_with_grid(
            nextObj, (struct Object *) gObjectLists[OBJ_LIST_DESTRUCTIVE].next,
            (struct Object *) &gObjectLists[OBJ_LIST_DESTRUCTIVE], playerGrid);
        nextObj = (struct Object *) nextObj->header.next;
    }
}

void check_pushable_object_collision(void) {
    struct Object *pushableListHead = (struct Object *) &gObjectLists[OBJ_LIST_PUSHABLE];
    struct Object *nextObj = (struct Object *) pushableListHead->header.next;
    struct PushableCollisionGroup groups[OBJECT_POOL_CAPACITY / PUSHABLE_COLLISION_GROUP_SIZE];
    // Grid queries require list sentinels. Group boundaries are ordinary objects.
    s32 groupCount =
        sActorGridReady ? 0 : cache_pushable_collision_groups(nextObj, pushableListHead, groups);
    s32 firstGroup = 0;

    while (nextObj != pushableListHead) {
        if (firstGroup < groupCount && groups[firstGroup].first == nextObj) {
            firstGroup++;
        }
        struct Object *candidate = (struct Object *) nextObj->header.next;
        f32 x = nextObj->oPosX, z = nextObj->oPosZ, radius = nextObj->hitboxRadius;
        if (!groupCount || nextObj == gMarioObject
            || !(radius >= 0.0f && radius <= 4096.0f && absf(x) <= 16384.0f && absf(z) <= 16384.0f)) {
            check_collision_in_list(nextObj, candidate, pushableListHead);
        } else {
            for (s32 i = firstGroup; i < groupCount; i++) {
                const struct PushableCollisionGroup *group = &groups[i];
                // One unit of padding covers the rounding of position/radius sums.
                if (x + radius + 1.0f < group->minX || x - radius - 1.0f > group->maxX
                    || z + radius + 1.0f < group->minZ || z - radius - 1.0f > group->maxZ) {
                    check_collision_in_list(nextObj, candidate, group->first);
                    candidate = group->end;
                }
            }
            check_collision_in_list(nextObj, candidate, pushableListHead);
        }
        nextObj = (struct Object *) nextObj->header.next;
    }
}

// The distance/flag filter gates this object as a destructive scan source.
// Other scans may still record contact with it.
void check_destructive_object_collision(void) {
    struct Object *destructiveListHead = (struct Object *) &gObjectLists[OBJ_LIST_DESTRUCTIVE];
    struct Object *nextObj = (struct Object *) destructiveListHead->header.next;

    while (nextObj != destructiveListHead) {
        if (nextObj->oDistanceToMario < 2000.0f
            && !(nextObj->activeFlags & ACTIVE_FLAG_DESTRUCTIVE_OBJ_DONT_DESTROY)) {
            check_collision_in_list(nextObj, (struct Object *) nextObj->header.next,
                                    destructiveListHead);
            check_collision_in_list(nextObj, (struct Object *) gObjectLists[OBJ_LIST_GENACTOR].next,
                                    (struct Object *) &gObjectLists[OBJ_LIST_GENACTOR]);
            check_collision_in_list(nextObj, (struct Object *) gObjectLists[OBJ_LIST_PUSHABLE].next,
                                    (struct Object *) &gObjectLists[OBJ_LIST_PUSHABLE]);
            check_collision_in_list(nextObj, (struct Object *) gObjectLists[OBJ_LIST_SURFACE].next,
                                    (struct Object *) &gObjectLists[OBJ_LIST_SURFACE]);
        }
        nextObj = (struct Object *) nextObj->header.next;
    }
}

void detect_object_collisions(void) {
    clear_object_collision((struct Object *) &gObjectLists[OBJ_LIST_POLELIKE]);
    clear_object_collision((struct Object *) &gObjectLists[OBJ_LIST_PLAYER]);
    clear_object_collision((struct Object *) &gObjectLists[OBJ_LIST_PUSHABLE]);
    clear_object_collision((struct Object *) &gObjectLists[OBJ_LIST_GENACTOR]);
    clear_object_collision((struct Object *) &gObjectLists[OBJ_LIST_LEVEL]);
    clear_object_collision((struct Object *) &gObjectLists[OBJ_LIST_SURFACE]);
    clear_object_collision((struct Object *) &gObjectLists[OBJ_LIST_DESTRUCTIVE]);
    // Four-entry contact lists can fill; pass order affects which later pairs are recorded.
    check_player_object_collision();
    if (gCurrLevelNum == LEVEL_BOWSER_3 || gCurrLevelNum == LEVEL_WDW) {
        actor_grid_prepare();
    }
    check_destructive_object_collision();
    check_pushable_object_collision();
    sActorGridReady = FALSE;
}
