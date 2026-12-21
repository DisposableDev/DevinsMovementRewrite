// Every sign read uses the same two-line box and
// screen position.
#define DEFINE_SIMPLEFLIPS_SIGN_DIALOG(id, text) DEFINE_DIALOG(id, 1, 2, 30, 200, _(text))

DEFINE_SIMPLEFLIPS_SIGN_DIALOG(DIALOG_SIMPLEFLIPS_SIGN, "Shout-outs to\nSimpleFlips")

// One line per page gives every word its own box and
// advance press.
DEFINE_DIALOG(DIALOG_SIMPLEFLIPS_TOAD, 1, 1, 95, 130,
              _("Now\n"
                "You\n"
                "Done\n"
                "Messed\n"
                "Up\n"
                "I\n"
                "Will\n"
                "Count\n"
                "To\n"
                "One\n"
                "Hundred\n"
                "And\n"
                "When\n"
                "I\n"
                "End\n"
                "I\n"
                "Will\n"
                "Count\n"
                "To\n"
                "One\n"
                "Hundred\n"
                "More\n"
                "Are\n"
                "You\n"
                "Ready\n"
                "One\n"
                "Two\n"
                "Oatmeal."))

DEFINE_DIALOG(DIALOG_SIMPLEFLIPS_MIPS, 1, 3, 30, 200,
              _("I have no paws, but\n"
                "I must game."))

// Three lines per page keep each sentence in its own
// box, including continuation lines.
DEFINE_DIALOG(DIALOG_SIMPLEFLIPS_MOTOS, 1, 3, 30, 200,
              _("Mario! You found me!\n\n\n"
                "You got rid of your Cap\n"
                "of Anti-visibility.\n\n"
                "Who am I?\n\n\n"
                "I'm the AI, Mario!\n\n\n"
                "I was personalizing you,\n"
                "all along!\n\n"
                "I don't have much time.\n"
                "I must be quick!\n\n"
                "There are too many SO\n"
                "RETRO discoveries -\n\n"
                "No! I can feel it!\n\n\n"
                "It's the phantom of\n"
                "BETA hacks!\n\n"
                "It's taking me back to\n"
                "the LARP zone!\n\n"
                "Must... resist...\n"
                "LIMINAL...\n\n"
                "YEARRRGGGGGGGGGGGGHH\n"
                "HHHHHHHHHHHHHHHHHHHH"))

#define SIMPLEFLIPS_MESSAGE(read, text)                                                                \
    DEFINE_SIMPLEFLIPS_SIGN_DIALOG(DIALOG_SIMPLEFLIPS_READ_##read, text)
#include "simpleflips_messages.inc.h"
#undef SIMPLEFLIPS_MESSAGE

#undef DEFINE_SIMPLEFLIPS_SIGN_DIALOG

DEFINE_DIALOG(DIALOG_YOSHI_CREDIT, 1, 2, 30, 200,
              _("Sorry, Mario. I can't\n"
                "give credit.\n"
                "Come back when you're\n"
                "a little...\n"
                "Mmmmm...\n\n"
                "Richer!"))

DEFINE_DIALOG(DIALOG_CASTLE_SECRET_HOME, 1, 2, 30, 200,
              _("Please don't tell anyone\n"
                "how I live."))
DEFINE_DIALOG(DIALOG_CASTLE_SECRET_OW, 1, 2, 30, 200, _("Ow."))
DEFINE_DIALOG(DIALOG_CASTLE_SECRET_WHY, 1, 2, 30, 200, _("Why?"))

DEFINE_DIALOG(DIALOG_CASTLE_SECRET_AWAY, 1, 2, 30, 200,
              _("Stepped out for a bit!\n"
                "- Ms. Board"))

DEFINE_DIALOG(DIALOG_CASTLE_SECRET_COMPLETE, 1, 4, 30, 200,
              _("Wow, I've been waiting\n"
                "here for a long time.\n\n\n"
                "You must be really good\n"
                "at this game.\n\n\n"
                "You might even be...\n"
                "a SUPER PLAYER!\n\n\n"
                "I'd give you a reward...\n"
                "if I had one!\n\n\n"
                "There are still more\n"
                "easter eggs to be found.\n\n\n"
                "(Unless you've found\n"
                "them all, of course.)\n\n\n"
                "Hop in the painting to\n"
                "access the secret level.\n\n\n"
                "As for your friend,\n"
                "Lil Board...\n\n\n"
                "See if you can find me\n"
                "in the next game!"))

DEFINE_DIALOG(DIALOG_PHYSICS_LAB_WELCOME_COMPLETE, 1, 4, 30, 200,
              _("Welcome to the Physics\n"
                "Lab!\n\n\n"
                "It's a secret to\n"
                "everybody.\n\n\n"
                "If you've made it here,\n"
                "you've finished the\n"
                "game.\n\n"
                "This level was made\n"
                "entirely by GPT-6.1\n"
                "Sol.\n\n"
                "(I'm sure it's hard to\n"
                "believe.)\n\n\n"
                "Since you've made it\n"
                "this far, I have one\n"
                "last mission...\n\n"
                "Have fun!"))

DEFINE_DIALOG(DIALOG_PHYSICS_LAB_WELCOME_EARLY, 1, 4, 30, 200,
              _("Welcome to the Physics\n"
                "Lab!\n\n\n"
                "Of course, you cheated\n"
                "to get here.\n\n\n"
                "(Or you're a developer.)\n\n\n\n"
                "This level was made\n"
                "by GPT-6.1 Sol.\n\n\n"
                "There's a legitimate\n"
                "way to get here, of\n"
                "course.\n\n"
                "If you find it, don't be\n"
                "a sneaky snitch!\n\n\n"
                "I'd put in developer\n"
                "comments, but it'd be\n"
                "way too long.\n\n"
                "Be sure to try and\n"
                "break the game.\n\n\n"
                "One day work will end.\n\n\n\n"
                "But play is forever!"))

DEFINE_DIALOG(DIALOG_PHYSICS_LAB_HIDDEN_SIGN, 1, 2, 30, 200,
              _("You really checked\n"
                "down here?"))

DEFINE_DIALOG(DIALOG_CASTLE_BOARD_INTRUDER, 1, 4, 30, 200,
              _("Sorry, Mario. I can't -\n\n\n\n"
                "Did you just break into\n"
                "my house?\n\n\n"
                "Do you have any idea\n"
                "how much that cost?\n\n\n"
                "Oh man, my landlord is\n"
                "going to KILL me!\n\n\n"
                "And my beautiful wife,\n"
                "too!\n\n\n"
                "No, she's not just a\n"
                "painting, shut up.\n\n\n"
                "This is worse than\n"
                "when Bowser...\n\n\n"
                "Never mind! I gotta\n"
                "get that door fixed up!\n\n\n"
                "And you're supposed\n"
                "to be the hero?\n\n\n"
                "You're more like\n"
                "a ZERO!"))
