// 0x0E000F18
const GeoLayout castle_geo_000F18[] = {
    GEO_CULLING_RADIUS(600),
    GEO_OPEN_NODE(),
    GEO_SWITCH_CASE(2, geo_switch_castle_trap_door),
    GEO_OPEN_NODE(),
    GEO_NODE_START(),
    GEO_DISPLAY_LIST(LAYER_OPAQUE, inside_castle_seg7_dl_0703BCB8),
    GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};
