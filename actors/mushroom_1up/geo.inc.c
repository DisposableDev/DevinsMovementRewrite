// Geo commands encode a node tree; preserve its indentation.
// clang-format off
// 0x16000E84
const GeoLayout mushroom_1up_geo[] = {
   GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0xB4, 80),
   GEO_OPEN_NODE(),
      GEO_DISPLAY_LIST(LAYER_OCCLUDE_SILHOUETTE_ALPHA, mushroom_1up_seg3_dl_0302A660),
   GEO_CLOSE_NODE(),
   GEO_END(),
};

const GeoLayout poison_mushroom_geo[] = {
    GEO_SHADOW(SHADOW_CIRCLE_4_VERTS, 0xB4, 80),
    GEO_OPEN_NODE(),
        GEO_DISPLAY_LIST(LAYER_OCCLUDE_SILHOUETTE_ALPHA, poison_mushroom_dl),
    GEO_CLOSE_NODE(),
    GEO_END(),
};
// clang-format on
