#include "dialog_ids.h"

#define DEFINE_DIALOG(id, _1, _2, _3, _4, str)                                                         \
    ALIGNED16 static const u8 dialog_text_##id[] __attribute__((section(".dialog_text"))) = { str };   \
    _Static_assert(sizeof(dialog_text_##id) <= DIALOG_ROM_BUFFER_SIZE, "Dialog exceeds DMA buffer");
#include "dialogs.h"
#include "simpleflips_dialogs.h"
#include "castle_lobby_finale_dialogs.h"
#undef DEFINE_DIALOG

#define DEFINE_DIALOG(id, unused, linesPerBox, leftOffset, width, _)                                   \
    [id] = { dialog_text_##id, sizeof(dialog_text_##id), leftOffset, width, linesPerBox, unused },
static const struct DialogRomEntry sDialogEntries[DIALOG_COUNT] = {
#include "dialogs.h"
#include "simpleflips_dialogs.h"
#include "castle_lobby_finale_dialogs.h"
};
#undef DEFINE_DIALOG
