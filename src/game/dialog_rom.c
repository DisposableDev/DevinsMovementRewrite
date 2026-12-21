#include <ultra64.h>

#include "ingame_menu.h"
#include "macros.h"
#include "memory.h"

#define DIALOG_ROM_BUFFER_SIZE 640

struct DialogRomEntry {
    const u8 *textRom;
    u16 textSize;
    s16 leftOffset;
    s16 width;
    s8 linesPerBox;
    u8 unused;
};

#include "text/encoded_dialogs.inc.c"

static ALIGNED16 u8 sDialogText[DIALOG_ROM_BUFFER_SIZE];
static struct DialogEntry sDialogEntry;
static s16 sLoadedDialogId = DIALOG_NONE;

const struct DialogEntry *get_rom_dialog(s16 id) {
    if (id < 0 || id >= DIALOG_COUNT || sDialogEntries[id].textSize == 0) {
        return NULL;
    }

    if (id != sLoadedDialogId) {
        const struct DialogRomEntry *entry = &sDialogEntries[id];
        u8 *rom = (u8 *) entry->textRom;
        dma_read(sDialogText, rom, rom + entry->textSize);
        sDialogEntry = (struct DialogEntry){
            entry->unused, entry->linesPerBox, entry->leftOffset, entry->width, sDialogText,
        };
        sLoadedDialogId = id;
    }
    return &sDialogEntry;
}
