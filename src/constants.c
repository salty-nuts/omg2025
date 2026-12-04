/**
 * @file constants.c
 * Numeric and string contants used by the MUD.
 *
 * Part of the core tbaMUD source code distribution, which is a derivative
 * of, and continuation of, CircleMUD.
 *
 * All rights reserved.  See license for complete information.
 * Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University
 * CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.
 *
 * @todo Come up with a standard for descriptive arrays. Either all end with
 * newlines or all of them don not.
 */

#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "interpreter.h" /* alias_data */
#include "constants.h"

/** Current tbaMUD version.
 * @todo cpp_extern isn't needed here (or anywhere) as the extern reserved word
 * works correctly with C compilers (at least in my Experience)
 * Jeremy Osborne 1/28/2008 */
cpp_extern const char *tbamud_version = "OMG MUD v1.0";

/* strings corresponding to ordinals/bitvectors in structs.h */
/* (Note: strings for class definitions in class.c instead of here) */

/** Description of cardinal directions.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *dirs[] =
    {
        "north",
        "east",
        "south",
        "west",
        "up",
        "down",
        "northwest", /* Diagonals only used if CONFIG_DIAGONAL_DIRS is set */
        "northeast",
        "southeast",
        "southwest",
        "\n"};

const char *autoexits[] =
    {
        "n",
        "e",
        "s",
        "w",
        "u",
        "d",
        "nw",
        "ne",
        "se",
        "sw",
        "\n"};

/** Room flag descriptions.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *room_bits[] = {
    "DARK", // 0
    "DEATH",
    "NO_MOB",
    "INDOORS",
    "PEACEFUL",
    "SOUNDPROOF", // 5
    "NO_TRACK",
    "NO_MAGIC",
    "TUNNEL",
    "PRIVATE",
    "GODROOM", // 10
    "HOUSE",
    "HCRSH",
    "ATRIUM",
    "OLC",
    "*", // 15		/* The BFS Mark. */
    "WORLDMAP",
    "DARK",
    "NO_RECALL",
    "NO_TELEPORT",
    "NO_SUMMON", // 20
    "CONFUSING",
    "REGEN",
    "CONSECRATE",
    "MAGIC_DAMPEN",
    "DESECRATE", // 25
    "PURGATORY",
    "AURA_HEALING-DU",
    "BLAZE_INSIGHT_DU",
    "MAGICAL_DARKNESS",
    "\n" // 26
};

/** Room flag descriptions. (ZONE_x)
 * @pre Must be in the same order as the defines in structs.h.
 * Must end array with a single newline. */
const char *zone_bits[] = {
    "CLOSED",
    "NO_IMMORT",
    "QUEST",
    "GRID",
    "NOBUILD",
    "!ASTRAL", // 5
    "WORLDMAP",
    "CONFUSING",
    "NEWBIE",
    "\n" // 9
};

/** Exit bits for doors.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *exit_bits[] = {
    "DOOR",
    "CLOSED",
    "LOCKED",
    "PICKPROOF",
    "\n"};

/** Description of the room sector type.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *sector_types[] = {
    "Inside",
    "City",
    "Field",
    "Forest",
    "Hills",
    "Mountains",
    "Water (Swim)",
    "Water (No Swim)",
    "In Flight",
    "Underwater",
    "Desert",
    "\n"};

/** PC and NPC sex.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *genders[] =
    {
        "neutral",
        "male",
        "female",
        "\n"};

/** Character positions.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *position_types[] = {
    "Dead",
    "Mortally wounded",
    "Incapacitated",
    "Stunned",
    "Sleeping",
    "Resting",
    "Sitting",
    "Fighting",
    "Standing",
    "\n"};

/** Player flags.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *player_bits[] = {
    "KILLER", // 0
    "THIEF",
    "FROZEN",
    "DONTSET",
    "WRITING",
    "MAILING", // 5
    "CSH",
    "SITEOK",
    "NOSHOUT",
    "NOTITLE",
    "DELETED", // 10
    "LOADRM",
    "NO_WIZL",
    "NO_DEL",
    "INVST",
    "CRYO", // 15
    "DEAD", /* You should never see this flag on a character in game. */
    "IBT_BUG",
    "IBT_IDEA",
    "IBT_TYPO",
    "MULTICLASS", // 20
    "RANK_REGENS",
    "RANK_RESIST",
    "RANK_SPELLS",
    "RANK_FURY",
    "RANK_SANC", // 25
    "RANK_HASTE",
    "RANK_RECALL",
    "RANK_RELOC",
    "RANK_QUICKCAST",
    "RANK_TRUESIGHT", // 30
    "RANK_IDENTIFY",
    "\n"
};

/** Mob action flags.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *action_bits[] = {
    "SPEC", // 0
    "SENTINEL",
    "SCAVENGER",
    "ISNPC",
    "AWARE",
    "AGGR", // 5
    "STAY-ZONE",
    "WIMPY",
    "AGGR_EVIL",
    "AGGR_GOOD",
    "AGGR_NEUTRAL", // 10
    "MEMORY",
    "HELPER",
    "NO_CHARM",
    "NO_SUMMN",
    "NO_SLEEP", // 15
    "NO_BASH",
    "NO_BLIND",
    "NO_KILL",
    "DEAD",      /* You should never see this. */
    "NO_DEBUFF", // 20
    "SWITCHES",
    "NO_DISEMBOWEL",
    "DODGE",
    "PARRY",
    "NEWBIE", // 25
    "HEALER",
    "CASTER",
    "MELEE",
    "TANK",
    "BLOCK", // 30
    "EVADE",
    "NO_SILENCE",
    "NO_DAZE",
    "WIZARD",
    "PRIEST",
    "ROGUE",
    "FIGHTER",
    "KNIGHT",
    "BARD",
    "NECROMANCER",
    "SUMMONED",
    "\n"};

/** PC Preference flags.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *preference_bits[] = {
    "BRIEF",
    "COMPACT",
    "NO_SHOUT",
    "NO_TELL",
    "D_HP",
    "D_MANA",
    "D_MOVE",
    "AUTOEX",
    "NO_HASS",
    "QUEST",
    "SUMN",
    "NO_REP",
    "LIGHT",
    "C1",
    "C2",
    "NO_WIZ",
    "L1",
    "L2",
    "NO_AUC",
    "NO_GOS",
    "NO_GTZ",
    "RMFLG",
    "D_AUTO",
    "CLS",
    "BLDWLK",
    "AFK",
    "AUTOLOOT",
    "AUTOGOLD",
    "AUTOSPLIT",
    "AUTOSAC",
    "AUTOASSIST",
    "AUTOMAP",
    "AUTOKEY",
    "AUTODOOR",
    "ZONERESETS",
    "D_MAXHP",
    "D_MAXMANA",
    "D_MAXMOVE",
    "D_TANK",
    "D_VICT",
    "D_NAME",
    "AUTOEXIT_L",
    "SHORT_LOOK",
    "\n"};

/** Affected bits.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *affected_bits[] =
    {
        "\0", /* DO NOT REMOVE!! */
        "BLIND",
        "INVIS",
        "DET-ALIGN",
        "DET-INVIS",
        "DET-MAGIC", // 5
        "SENSE_LIFE",
        "WATWALK",
        "SANCT",
        "DONT-USE",
        "CURSE", // 10
        "INFRAVISION",
        "POISON",
        "RESIST_EVIL",
        "RESIST_GOOD",
        "SLEEP", // 15
        "NO_TRACK",
        "FLY",
        "PASS_DOOR",
        "SNEAK",
        "HIDE", // 20
        "IMPROVED_PASS_DOOR",
        "CHARM",
        "FURY",
        "OFFENSE",
        "DEFENSE", // 25
        "HASTE",
        "REGEN",
        "QUICKCAST",
        "PARALYZE",
        "MIRRORIMAGE", // 30
        "RAGE",
        "IMPROVED_INVIS",
        "SUITE_OF_SERAPHIM",
        "DIRGE_OF_DEVILS",
        "SLOW", // 35
        "RITUAL-DU",
        "WAR_DANCE-DU",  // war dance skill
        "SLOW_DANCE-DU", // slow dance skill
        "WITHER",
        "DISRUPT-DU", // 40,
        "SPELL_SHIELD",
        "DAZED-DU", // Dazed affect
        "GUARD-DU",
        "RALLY-DU",
        "EXPGAIN-DU",
        "RANK_SANC-DU",
        "RANK_HASTE-DU",
        "RANK_QUICKCAST-DU",
        "RANK_TRUESIGHT-DU",
        "RANK_FURY-DU",
        "SILENCE",
        "FOCUSED-DU",
        "PURGATORY-DU",
        "DIVINE_SHIELD-DU",
        "AEGIS-LIGHT-DU",
        "FEEBLE",
        "BOLSTER-DU",
        "SUNDER-SOUL-DU",
        "FLAMES-INSIGHT-DU",
        "FIRESHIELD",
        "MANASHIELD",
        "INTELLECT",
        "\n"};

/** Connection type descriptions.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *connected_types[] = {
    "Playing",
    "Disconnecting",
    "Get name",
    "Confirm name",
    "Get password",
    "Get new PW",
    "Confirm new PW",
    "Select sex",
    "Select class",
    "Reading MOTD",
    "Main Menu",
    "Get descript.",
    "Changing PW 1",
    "Changing PW 2",
    "Changing PW 3",
    "Self-Delete 1",
    "Self-Delete 2",
    "Disconnecting",
    "Object edit",
    "Room edit",
    "Zone edit",
    "Mobile edit",
    "Shop edit",
    "Text edit",
    "Config edit",
    "Social edit",
    "Trigger edit",
    "Help edit",
    "Quest edit",
    "Preference edit",
    "IBT edit",
    "Message edit",
    "Protocol Detection",
    "\n"};

/** Describes the position in the equipment listing.
 * @pre Must be in the same order as the defines.
 * Not used in sprinttype() so no \\n. */
const char *wear_where[] = {
    "Light   ",
    "Finger  ",
    "Finger  ",
    "Neck    ",
    "Neck    ",
    "Body    ",
    "Head    ",
    "Legs    ",
    "Feet    ",
    "Hands   ",
    "Arms    ",
    "Shield  ",
    "Cloak   ",
    "Belt    ",
    "Wrist   ",
    "Wrist   ",
    "Wielded ",
    "Off-hand",
    "Held    ",
    "Floating",
    "Face    ",
    "Keyring "
    };

/* Describes where an item can be worn.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *equipment_types[] = {
    "Used as light",
    "Worn on right finger",
    "Worn on left finger",
    "First worn around Neck",
    "Second worn around Neck",
    "Worn on body",
    "Worn on head",
    "Worn on legs",
    "Worn on feet",
    "Worn on hands",
    "Worn on arms",
    "Worn as shield",
    "Worn about body",
    "Worn around waist",
    "Worn around right wrist",
    "Worn around left wrist",
    "Wielded",
    "Off-hand",
    "Held",
    "Floating nearby",
    "Worn on Face",
    "Used as keyring",
    "\n"};

/** Describes the type of object.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *item_types[] = {
    "UNDEFINED",
    "LIGHT",
    "SCROLL",
    "WAND",
    "STAFF",
    "WEAPON",
    "FURNITURE",
    "QUEST_TOKEN",
    "TREASURE",
    "ARMOR",
    "POTION",
    "WORN",
    "OTHER",
    "TRASH",
    "BARD",
    "CONTAINER",
    "NOTE",
    "LIQ CONTAINER",
    "KEY",
    "FOOD",
    "MONEY",
    "PEN",
    "BOAT",
    "FOUNTAIN",
    "EXPGAIN",
    "\n"};

/** Describes the wear flags set on an item.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *wear_bits[] = {
    "TAKE",
    "FINGER",
    "NECK",
    "BODY",
    "HEAD",
    "LEGS",
    "FEET",
    "HANDS",
    "ARMS",
    "SHIELD",
    "ABOUT",
    "WAIST",
    "WRIST",
    "WIELD",
    "OFF_HAND",
    "HOLD",
    "FLOATING",
    "FACE",
    "KEYRING",
    "\n"};

/** Describes the extra flags applied to an item.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *extra_bits[] = {
    "GLOW",
    "LIMITED",
    "NO_RENT",
    "NO_DONATE",
    "NO_INVIS",
    "INVISIBLE",
    "MAGIC",
    "NO_DROP",
    "BLESS",
    "ANTI_GOOD",
    "ANTI_EVIL",
    "ANTI_NEUTRAL",
    "ANTI_WIZARD",
    "ANTI_PRIEST",
    "ANTI_ROGUE",
    "ANTI_FIGHTER",
    "ANTI_KNIGHT",
    "ANTI_BARD",
    "NO_SELL",
    "QUEST_ITEM",
    "ANTI_MORTAL",
    "FIST_WEAPON",
    "DECAYING",
    "NEWBIE",
    "CLONED",
    "ANTI_NECROMANCER",
    "\n"};

/** Describes the apply types.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *apply_types[] = {
    "NONE", // 0
    "STR",
    "DEX",
    "INT",
    "WIS",
    "CON", // 5
    "LUCK",
    "DONT USE",
    "DONT USE",
    "DONT USE",
    "CHAR_WEIGHT",
    "CHAR_HEIGHT",
    "MAXMANA",
    "MAXHIT",
    "MAXMOVE",
    "DONT USE",
    "DONT USE",
    "ARMOR",
    "HITROLL",
    "DAMROLL",
    "SAVING_PARA",
    "SAVING_ROD",
    "SAVING_PETRI",
    "SAVING_BREATH",
    "SAVING_SPELL",
    "HITP_GAIN",
    "MANA_GAIN",
    "MOVE_GAIN",
    "SPELLS_HEALING",
    "SPELLS_DAMAGE",
    "SPELLS_AFFECTS",
    "MIRRORIMAGE",
    "RESIST_UNARMED",
    "RESIST_EXOTIC",
    "RESIST_BLUNT",
    "RESIST_PIERCE",
    "RESIST_SLASH",
    "RESIST_MAGIC",
    "MANA",
    "HITP",
    "MOVE",
    "\n"};

/** Describes the closure mechanism for a container.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *container_bits[] = {
    "CLOSEABLE",
    "PICKPROOF",
    "CLOSED",
    "LOCKED",
    "KEYRING",
    "\n",
};

/** Describes the liquid description.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *drinks[] =
    {
        "water",
        "beer",
        "wine",
        "ale",
        "dark ale",
        "whisky",
        "lemonade",
        "firebreather",
        "local speciality",
        "slime mold juice",
        "milk",
        "tea",
        "coffee",
        "blood",
        "salt water",
        "clear water",
        "\n"};

/** Describes a one word alias for each type of liquid.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *drinknames[] =
    {
        "water",
        "beer",
        "wine",
        "ale",
        "ale",
        "whisky",
        "lemonade",
        "firebreather",
        "local",
        "juice",
        "milk",
        "tea",
        "coffee",
        "blood",
        "salt",
        "water",
        "\n"};

/** Define the effect of liquids on hunger, thirst, and drunkenness, in that
 * order. See values.doc for more information.
 * @pre Must be in the same order as the defines. */
int drink_aff[][3] = {
    {0, 1, 10},
    {3, 2, 5},
    {5, 2, 5},
    {2, 2, 5},
    {1, 2, 5},
    {6, 1, 4},
    {0, 1, 8},
    {10, 0, 0},
    {3, 3, 3},
    {0, 4, -8},
    {0, 3, 6},
    {0, 1, 6},
    {0, 1, 6},
    {0, 2, -1},
    {0, 1, -2},
    {0, 0, 13}};

/** Describes the color of the various drinks.
 * @pre Must be in the same order as the defines.
 * Must end array with a single newline. */
const char *color_liquid[] =
    {
        "clear",
        "brown",
        "clear",
        "brown",
        "dark",
        "golden",
        "red",
        "green",
        "clear",
        "light green",
        "white",
        "brown",
        "black",
        "red",
        "clear",
        "crystal clear",
        "\n"};

/** Used to describe the level of fullness of a drink container. Not used in
 * sprinttype() so no \\n. */
const char *fullness[] =
    {
        "less than half ",
        "about half ",
        "more than half ",
        ""};

/* Strength attribute affects.
   The fields are
   +hitroll,
   +damroll,
   weight carried mod,
   and max weapon weight */
cpp_extern const struct str_app_type str_app[] = {
    {0, 0, 0, 0}, /* str = 0 */
    {1, 1, 80, 6},
    {1, 1, 90, 7},
    {2, 2, 100, 8},
    {2, 2, 100, 9},
    {3, 3, 115, 10}, /* str = 5 */
    {3, 3, 125, 11},
    {4, 4, 140, 12},
    {4, 4, 150, 13},
    {5, 5, 175, 14},
    {5, 5, 200, 15}, /* str = 10 */
    {6, 6, 250, 16},
    {6, 6, 500, 18},
    {7, 7, 1000, 20},
    {7, 7, 1100, 40},
    {8, 8, 1250, 40}, /* str = 15 */
    {8, 8, 1500, 42},
    {9, 9, 1750, 44},
    {9, 9, 2000, 46},
    {10, 10, 2500, 48},
    {10, 10, 3000, 50}, /* str = 20 */
    {11, 11, 4000, 55},
    {11, 11, 5500, 60},
    {12, 12, 7000, 70},
    {12, 12, 8500, 80},
    {13, 13, 10000, 99}, // 25
    {13, 13, 11500, 99},
    {14, 14, 13000, 99},
    {14, 14, 14500, 99},
    {15, 15, 16000, 99},
    {15, 15, 17500, 99}, // 30
    {16, 16, 19000, 99},
    {16, 16, 20500, 99},
    {17, 17, 22000, 99},
    {17, 17, 23500, 99},
    {18, 18, 25000, 99}, // 35
    {18, 18, 26500, 99},
    {19, 19, 28000, 99},
    {19, 19, 29500, 99},
    {20, 20, 31000, 99},
    {20, 20, 32500, 99}, // 40
    {21, 21, 34000, 99},
    {21, 21, 35500, 99},
    {22, 22, 37000, 99},
    {22, 22, 38500, 99},
    {23, 23, 40000, 99}, // 45
    {23, 23, 41500, 99},
    {24, 24, 43000, 99},
    {24, 24, 44500, 99},
    {25, 25, 46000, 99},
    {25, 25, 50000, 99} // 50
};

/** Dexterity skill modifiers for thieves.
 * The fields are for pick pockets, pick locks, find traps, sneak and hide. */
cpp_extern const struct dex_skill_type dex_app_skill[] = {
    {-99, -99, -90, -99, -60}, /* dex = 0 */
    {-90, -90, -60, -90, -50}, /* dex = 1 */
    {-80, -80, -40, -80, -45},
    {-70, -70, -30, -70, -40},
    {-60, -60, -30, -60, -35},
    {-50, -50, -20, -50, -30}, /* dex = 5 */
    {-40, -40, -20, -40, -25},
    {-30, -30, -15, -30, -20},
    {-20, -20, -15, -20, -15},
    {-15, -10, -10, -20, -10},
    {-10, -5, -10, -15, -5}, /* dex = 10 */
    {-5, 0, -5, -10, 0},
    {0, 0, 0, -5, 0},
    {0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0}, /* dex = 15 */
    {0, 5, 0, 0, 0},
    {5, 10, 0, 5, 5},
    {10, 15, 5, 10, 10}, /* dex = 18 */
    {15, 20, 10, 15, 15},
    {15, 20, 10, 15, 15}, /* dex = 20 */
    {20, 25, 10, 15, 20},
    {20, 25, 15, 20, 20},
    {25, 25, 15, 20, 20},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25}, /* dex = 25 */
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25}, // 30
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25}, // 35
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25}, // 40
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25}, // 45
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25},
    {25, 30, 15, 25, 25} // 50
};

/** Dexterity attribute affects.
 * The fields are reaction, missile attacks, and defensive (armor class). */
cpp_extern const struct dex_app_type dex_app[] = {
    {-7, -7, 0},  /* dex = 0 */
    {-6, -6, -1}, /* dex = 1 */
    {-4, -4, -2},
    {-3, -3, -3},
    {-2, -2, -4},
    {-1, -1, -5}, /* dex = 5 */
    {0, 0, -6},
    {0, 0, -7},
    {0, 0, -9},
    {0, 0, -9},
    {0, 0, -10}, /* dex = 10 */
    {0, 0, -11},
    {0, 0, -12},
    {0, 0, -13},
    {0, 0, -14},
    {0, 0, -15}, /* dex = 15 */
    {1, 1, -16},
    {2, 2, -17},
    {2, 2, -18}, /* dex = 18 */
    {3, 3, -19},
    {3, 3, -20}, /* dex = 20 */
    {4, 4, -21},
    {4, 4, -22},
    {4, 4, -23},
    {5, 5, -24},
    {5, 5, -25}, /* dex = 25 */
    {5, 5, -26},
    {5, 5, -27},
    {5, 5, -29},
    {5, 5, -29},
    {5, 5, -30}, // 30
    {5, 5, -31},
    {5, 5, -32},
    {5, 5, -33},
    {5, 5, -34},
    {5, 5, -35}, // 35
    {5, 5, -36},
    {5, 5, -37},
    {5, 5, -38},
    {5, 5, -39},
    {5, 5, -40}, // 40
    {5, 5, -41},
    {5, 5, -42},
    {5, 5, -43},
    {5, 5, -44},
    {5, 5, -45}, // 45
    {5, 5, -46},
    {5, 5, -47},
    {5, 5, -48},
    {5, 5, -49},
    {5, 5, -50}, // 50

};

/** Constitution attribute affects.
 * The first field for hitpoint bonus on level and regen bonus.
 * The second field is for metagame bonus.
 * */
cpp_extern const struct con_app_type con_app[] = {
    {5, 0}, /* con = 0 */
    {5, 1}, /* con = 1 */
    {5, 2},
    {5, 3},
    {5, 4},
    {5, 5}, /* con = 5 */
    {6, 6},
    {7, 7},
    {8, 8},
    {9, 9},
    {10, 10}, /* con = 10 */
    {11, 11},
    {12, 12},
    {13, 13},
    {14, 14},
    {15, 15}, /* con = 15 */
    {16, 16},
    {17, 17},
    {18, 18}, /* con = 18 */
    {19, 19},
    {20, 20}, // 20
    {21, 21},
    {22, 22},
    {23, 23},
    {24, 24},
    {25, 25}, /* con = 25 */
    {26, 26},
    {27, 27},
    {28, 28},
    {29, 29},
    {30, 30}, // 30
    {31, 31},
    {32, 32},
    {33, 33},
    {34, 34},
    {35, 35}, // 35
    {36, 36},
    {37, 37},
    {38, 38},
    {39, 39},
    {40, 40}, // 40
    {41, 41},
    {42, 42},
    {43, 43},
    {44, 44},
    {45, 45}, // 45
    {46, 46},
    {47, 47},
    {48, 48},
    {49, 49},
    {50, 50}};

/** Intelligence attribute affects.
 * The field shows how much practicing affects a skill/spell.
 * The second field shows how much mana INT casters gain per level and regen bonus
 * The third field is the max mana INT casters get per meta AND max trains per level
 * */

cpp_extern const struct int_app_type int_app[] = {
    {0, 5, 0}, /* int = 0 */
    {4, 5, 1}, /* int = 1 */
    {8, 5, 2},
    {12, 5, 3},
    {16, 5, 4},
    {20, 5, 5}, /* int = 5 */
    {24, 6, 6},
    {28, 7, 7},
    {32, 8, 8},
    {36, 9, 9},
    {40, 10, 10}, /* int = 10 */
    {44, 11, 11},
    {48, 12, 12},
    {52, 13, 13},
    {56, 14, 14},
    {60, 15, 15}, /* int = 15 */
    {64, 16, 16},
    {68, 17, 17},
    {72, 18, 18}, /* int = 18 */
    {76, 19, 19},
    {80, 20, 20}, /* int = 20 */
    {84, 21, 21},
    {88, 22, 22},
    {92, 23, 23},
    {96, 24, 24},
    {100, 25, 25}, /* int = 25 */
    {100, 26, 26},
    {100, 27, 27},
    {100, 28, 28},
    {100, 29, 29},
    {100, 30, 30},
    {100, 31, 31},
    {100, 32, 32},
    {100, 33, 33},
    {100, 34, 34},
    {100, 35, 35},
    {100, 36, 36},
    {100, 37, 37},
    {100, 38, 38},
    {100, 39, 39},
    {100, 40, 40},
    {100, 41, 41},
    {100, 42, 42},
    {100, 43, 43},
    {100, 44, 44},
    {100, 45, 45},
    {100, 46, 46},
    {100, 47, 47},
    {100, 48, 48},
    {100, 49, 49},
    {100, 50, 50}};

/** Wisdom attribute affects.
 * The first field represents how many extra practice points are gained per level.
 * The second field shows how much mana WIS casters gain per level and regen bonus.
 * The third field is the max mana WIS casters get per meta
 * */
cpp_extern const struct wis_app_type wis_app[] = {
    {1, 5, 0}, /* wis = 0 */
    {1, 5, 1}, /* wis = 1 */
    {1, 5, 2},
    {1, 5, 3},
    {1, 5, 4},
    {2, 5, 5}, /* wis = 5 */
    {2, 6, 6},
    {2, 7, 7},
    {2, 8, 8},
    {2, 9, 9},
    {3, 10, 10}, /* wis = 10 */
    {3, 11, 11},
    {3, 12, 12},
    {3, 13, 13},
    {3, 14, 14},
    {4, 15, 15}, /* wis = 15 */
    {4, 16, 16},
    {4, 17, 17},
    {5, 18, 18}, /* wis = 18 */
    {5, 19, 19},
    {6, 20, 20}, /* wis = 20 */
    {6, 21, 21},
    {6, 22, 22},
    {6, 23, 23},
    {6, 24, 24},
    {7, 25, 25}, /* wis = 25 */
    {7, 26, 26},
    {7, 27, 27},
    {7, 28, 28},
    {7, 29, 29},
    {7, 30, 30},
    {7, 31, 31},
    {7, 32, 32},
    {7, 33, 33},
    {7, 34, 34},
    {7, 35, 35},
    {7, 36, 36},
    {7, 37, 37},
    {7, 38, 38},
    {7, 39, 39},
    {7, 40, 40},
    {7, 41, 41},
    {7, 42, 42},
    {7, 43, 43},
    {7, 44, 44},
    {7, 45, 45},
    {7, 46, 46},
    {7, 47, 47},
    {7, 48, 48},
    {7, 49, 49},
    {7, 50, 50}};
/** Define a set of opposite directions from the cardinal directions. */
int rev_dir[] =
    {
        SOUTH,
        WEST,
        NORTH,
        EAST,
        DOWN,
        UP,
        SOUTHEAST,
        SOUTHWEST,
        NORTHWEST,
        NORTHEAST};

/** How much movement is lost moving through a particular sector type. */
int movement_loss[] =
    {
        1,   /* Inside     */
        1,   /* City       */
        2,   /* Field      */
        3,   /* Forest     */
        6,   /* Hills      */
        10,  /* Mountains  */
        10,  /* Swimming   */
        100, /* Unswimable */
        5,   /* Flying     */
        10   /* Underwater */
};

/** The names of the days of the mud week. Not used in sprinttype(). */
const char *weekdays[] = {
    "the Day of the Moon",
    "the Day of the Bull",
    "the Day of the Deception",
    "the Day of Thunder",
    "the Day of Freedom",
    "the Day of the Great Gods",
    "the Day of the Sun"};

/** The names of the mud months. Not used in sprinttype(). */
const char *month_name[] = {
    "Month of Winter", /* 0 */
    "Month of the Winter Wolf",
    "Month of the Frost Giant",
    "Month of the Old Forces",
    "Month of the Grand Struggle",
    "Month of the Spring",
    "Month of Nature",
    "Month of Futility",
    "Month of the Dragon",
    "Month of the Sun",
    "Month of the Heat",
    "Month of the Battle",
    "Month of the Dark Shades",
    "Month of the Shadows",
    "Month of the Long Shadows",
    "Month of the Ancient Darkness",
    "Month of the Great Evil"};

/** Names for mob trigger types. */
const char *trig_types[] = {
    "Global",
    "Random",
    "Command",
    "Speech",
    "Act",
    "Death",
    "Greet",
    "Greet-All",
    "Entry",
    "Receive",
    "Fight",
    "HitPrcnt",
    "Bribe",
    "Load",
    "Memory",
    "Cast",
    "Leave",
    "Door",
    "UNUSED",
    "Time",
    "\n"};

/** Names for object trigger types. */
const char *otrig_types[] = {
    "Global",
    "Random",
    "Command",
    "UNUSED1",
    "UNUSED2",
    "Timer",
    "Get",
    "Drop",
    "Give",
    "Wear",
    "UNUSED3",
    "Remove",
    "UNUSED4",
    "Load",
    "UNUSED5",
    "Cast",
    "Leave",
    "UNUSED6",
    "Consume",
    "Time",
    "\n"};

/** Names for world (room) trigger types. */
const char *wtrig_types[] = {
    "Global",
    "Random",
    "Command",
    "Speech",
    "UNUSED1",
    "Zone Reset",
    "Enter",
    "Drop",
    "UNUSED2",
    "UNUSED3",
    "UNUSED4",
    "UNUSED5",
    "UNUSED6",
    "UNUSED7",
    "UNUSED8",
    "Cast",
    "Leave",
    "Door",
    "Login",
    "Time",
    "\n"};

/** The names of the different channels that history is stored for.
 * @todo Only referenced by do_history at the moment. Should be moved local
 * to that function. */
const char *history_types[] = {
    "all",
    "say",
    "gossip",
    "wiznet",
    "tell",
    "shout",
    "grats",
    "holler",
    "auction",
    "\n"};

/** Flag names for Ideas, Bugs and Typos (defined in ibt.h) */
const char *ibt_bits[] = {
    "Resolved",
    "Important",
    "InProgress",
    "\n"};
/* --- End of constants arrays. --- */

/* Various arrays we count so we can check the world files.  These
 * must be at the bottom of the file so they're pre-declared. */
/** Number of defined room bit descriptions. */
//  size_t	room_bits_count = sizeof(room_bits) / sizeof(room_bits[0]) - 1,
unsigned int room_bits_count = sizeof(room_bits) / sizeof(room_bits[0]) - 1,
             /** Number of defined action bit descriptions. */
    action_bits_count = sizeof(action_bits) / sizeof(action_bits[0]) - 1,
             /** Number of defined affected bit descriptions. */
    affected_bits_count = sizeof(affected_bits) / sizeof(affected_bits[0]) - 1,
             /** Number of defined extra bit descriptions. */
    extra_bits_count = sizeof(extra_bits) / sizeof(extra_bits[0]) - 1,
             /** Number of defined wear bit descriptions. */
    wear_bits_count = sizeof(wear_bits) / sizeof(wear_bits[0]) - 1;
