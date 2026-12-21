#define COURSE_TABLE seg2_course_name_table
#include "define_courses.inc.c"
#undef COURSE_TABLE

// Store six acts per course in a single table, followed by the extra text.
#define COURSE_ACTS(id, name, a, b, c, d, e, f)                                                        \
    static const u8 act_name_##id##_1[] = { a };                                                       \
    static const u8 act_name_##id##_2[] = { b };                                                       \
    static const u8 act_name_##id##_3[] = { c };                                                       \
    static const u8 act_name_##id##_4[] = { d };                                                       \
    static const u8 act_name_##id##_5[] = { e };                                                       \
    static const u8 act_name_##id##_6[] = { f };

#define SECRET_STAR(id, name)
#define CASTLE_SECRET_STARS(str)

#define EXTRA_TEXT(id, str) static const u8 extra_text_##id[] = { str };

#include "courses.h"

#undef COURSE_ACTS
#undef EXTRA_TEXT

#define COURSE_ACTS(id, name, a, b, c, d, e, f)                                                        \
    act_name_##id##_1, act_name_##id##_2, act_name_##id##_3, act_name_##id##_4, act_name_##id##_5,     \
        act_name_##id##_6,
#define EXTRA_TEXT(id, str) extra_text_##id,

const u8 *const seg2_act_name_table[] = {
#include "courses.h"
    NULL
};

#undef COURSE_ACTS
#undef SECRET_STAR
#undef CASTLE_SECRET_STARS
#undef EXTRA_TEXT
