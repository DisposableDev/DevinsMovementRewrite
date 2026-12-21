#ifndef MARIO_BODY_GRAPH_H
#define MARIO_BODY_GRAPH_H

#include "engine/graph_node.h"
#include "platform_info.h"

// Maximum counts across the six palette/detail layouts; checked against the assets.
#define MARIO_BODY_GRAPH_SWITCH_CASES 18
#define MARIO_BODY_GRAPH_ANIMATED_PARTS 112
#define MARIO_BODY_GRAPH_GENERATED_NODES 32
#define MARIO_BODY_GRAPH_ROTATIONS 16
#define MARIO_BODY_GRAPH_DISPLAY_LISTS 60
#define MARIO_BODY_GRAPH_TRANSLATE_ROTATES 8
#define MARIO_BODY_GRAPH_SCALES 12
#define MARIO_BODY_GRAPH_HELD_OBJECTS 8
#define MARIO_BODY_GRAPH_HEAD_ROTATIONS 4
#define MARIO_BODY_GRAPH_VARIANTS 5
#define MARIO_BODY_GRAPH_BYTES DOUBLE_SIZE_ON_64_BIT(8192)

_Static_assert(MARIO_BODY_GRAPH_SWITCH_CASES * sizeof(struct GraphNodeSwitchCase)
                       + MARIO_BODY_GRAPH_ANIMATED_PARTS * sizeof(struct GraphNodeAnimatedPart)
                       + MARIO_BODY_GRAPH_GENERATED_NODES * sizeof(struct GraphNodeGenerated)
                       + MARIO_BODY_GRAPH_ROTATIONS * sizeof(struct GraphNodeRotation)
                       + MARIO_BODY_GRAPH_DISPLAY_LISTS * sizeof(struct GraphNodeDisplayList)
                       + MARIO_BODY_GRAPH_TRANSLATE_ROTATES
                             * sizeof(struct GraphNodeTranslationRotation)
                       + MARIO_BODY_GRAPH_SCALES * sizeof(struct GraphNodeScale)
                       + MARIO_BODY_GRAPH_HELD_OBJECTS * sizeof(struct GraphNodeHeldObject)
                   <= MARIO_BODY_GRAPH_BYTES,
               "Mario body graph exceeds its cache");

extern const GeoLayout new_brother_mario_geo_load_body[];
extern const GeoLayout new_brother_mario_geo_load_medium_poly_body[];
extern const GeoLayout new_brother_mario_geo_load_low_poly_body[];

#endif
