// Geo commands encode a node tree; preserve its indentation.
// clang-format off
// 0x0E000978
const GeoLayout jrb_geo_000978[] = {
    GEO_CULLING_RADIUS(5000),
    GEO_OPEN_NODE(),
        GEO_SWITCH_CASE(4, geo_switch_jrb_ship_lod),
        GEO_OPEN_NODE(),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_seg7_dl_07008FD8),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_medium_dl_07008FD8),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_far_dl_07008FD8),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_very_far_dl_07008FD8),
        GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};

// 0x0E000990
const GeoLayout jrb_geo_000990[] = {
    GEO_CULLING_RADIUS(5000),
    GEO_OPEN_NODE(),
        GEO_ASM(GEO_TRANSPARENCY_MODE_NORMAL, geo_update_layer_transparency),
        GEO_SWITCH_CASE(4, geo_switch_jrb_ship_lod),
        GEO_OPEN_NODE(),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_seg7_dl_070090B0),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_ship_medium_dl_070090B0),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_ship_far_dl_070090B0),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_ship_very_far_dl_070090B0),
        GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};

// 0x0E0009B0
const GeoLayout jrb_geo_0009B0[] = {
    GEO_CULLING_RADIUS(5000),
    GEO_OPEN_NODE(),
        GEO_SWITCH_CASE(4, geo_switch_jrb_ship_lod),
        GEO_OPEN_NODE(),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_seg7_dl_07009A58),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_medium_dl_07009A58),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_far_dl_07009A58),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_very_far_dl_07009A58),
        GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};

// 0x0E0009C8
const GeoLayout jrb_geo_0009C8[] = {
    GEO_CULLING_RADIUS(5000),
    GEO_OPEN_NODE(),
        GEO_ASM(GEO_TRANSPARENCY_MODE_NORMAL, geo_update_layer_transparency),
        GEO_SWITCH_CASE(4, geo_switch_jrb_ship_lod),
        GEO_OPEN_NODE(),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_seg7_dl_07009B30),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_ship_medium_dl_07009B30),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_ship_far_dl_07009B30),
            GEO_DISPLAY_LIST(LAYER_TRANSPARENT, jrb_ship_very_far_dl_07009B30),
        GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};

// 0x0E0009E8
const GeoLayout jrb_geo_0009E8[] = {
    GEO_CULLING_RADIUS(5000),
    GEO_OPEN_NODE(),
        GEO_SWITCH_CASE(4, geo_switch_jrb_ship_lod),
        GEO_OPEN_NODE(),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_seg7_dl_0700A608),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_medium_dl_0700A608),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_far_dl_0700A608),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_very_far_dl_0700A608),
        GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};

// 0x0E000A00
const GeoLayout jrb_geo_000A00[] = {
    GEO_CULLING_RADIUS(5000),
    GEO_OPEN_NODE(),
        GEO_SWITCH_CASE(4, geo_switch_jrb_ship_lod),
        GEO_OPEN_NODE(),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_seg7_dl_0700AC68),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_medium_dl_0700AC68),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_far_dl_0700AC68),
            GEO_DISPLAY_LIST(LAYER_OPAQUE, jrb_ship_very_far_dl_0700AC68),
        GEO_CLOSE_NODE(),
    GEO_CLOSE_NODE(),
    GEO_END(),
};
// clang-format on
