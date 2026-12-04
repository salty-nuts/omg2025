/**************************************************************************
 *  File: class.c                                           Part of tbaMUD *
 *  Usage: Source file for class-specific code.                            *
 *                                                                         *
 *  All rights reserved.  See license for complete information.            *
 *                                                                         *
 *  Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University *
 *  CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.               *
 **************************************************************************/

/* This file attempts to concentrate most of the code which must be changed
 * in order for new classes to be added.  If you're adding a new class, you
 * should go through this entire file from beginning to end and add the
 * appropriate new special cases for your new class. */

#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "db.h"
#include "spells.h"
#include "interpreter.h"
#include "constants.h"
#include "act.h"
#include "class.h"

/* Names first */
const char *class_abbrevs[] = {
    "Wi",
    "Pr",
    "Ro",
    "Fi",
    "Kn",
    "Ba",
    "Ne",
    "\n"};

const char *pc_class_types[] = {
    "Wizard",
    "Priest",
    "Rogue",
    "Fighter",
    "Knight",
    "Bard",
    "Necromancer",
    "\n"};

const char *pc_race_types[] = {
    "Human",
    "Dwarf",
    "Elf",
    "Hobbit",
    "Orc",
    "Goblin",
    "Gnome",
    "Drow",
    "Fairy",
    "\n"};

/* The menu for choosing a class in interpreter.c: */
const char *class_menu =
    "\r\n"
    "Select a class:\r\n"
    " (B)ard\r\n"
    " (F)ighter\r\n"
    " (K)night\r\n"
    " (N)ecromancer\r\n"
    " (P)riest\r\n"
    " (R)ogue\r\n"
    " (W)izard\r\n";

const char *reroll_menu =
    "\n\r"
    " (K)eep these stats.\n\r"
    " (R)eroll these stats.\n\r";

/* Menu for choosing race in interpreter.c */
const char *race_menu =
    "\r\n"
    "Select a race:\r\n"
    " (D)row\r\n"
    " (E)lf\r\n"
    " (F)airy\r\n"
    " (G)oblin\r\n"
    " (H)obbit\r\n"
    " (O)rc\r\n"
    " H(u)man\r\n"
    " G(n)ome\r\n"
    " D(w)arf\r\n";

int parse_reroll(char arg)
{
  arg = LOWER(arg);

  switch (arg)
  {
  case 'k':
    return FALSE;
  case 'r':
    return TRUE;
  default:
    return -1;
  }
}
/* The code to interpret a class letter -- used in interpreter.c when a new
 * character is selecting a class and by 'set class' in act.wizard.c. */
int parse_class(char arg)
{
  arg = LOWER(arg);

  switch (arg)
  {
  case 'w':
    return CLASS_WIZARD;
  case 'p':
    return CLASS_PRIEST;
  case 'f':
    return CLASS_FIGHTER;
  case 'r':
    return CLASS_ROGUE;
  case 'k':
    return CLASS_KNIGHT;
  case 'b':
    return CLASS_BARD;
  case 'n':
    return CLASS_NECROMANCER;
  default:
    return CLASS_UNDEFINED;
  }
}
int parse_race(char arg)
{
  arg = LOWER(arg);

  switch (arg)
  {
  case 'w':
    return RACE_DWARF;
  case 'e':
    return RACE_ELF;
  case 'g':
    return RACE_GOBLIN;
  case 'h':
    return RACE_HOBBIT;
  case 'u':
    return RACE_HUMAN;
  case 'o':
    return RACE_ORC;
  case 'n':
    return RACE_GNOME;
  case 'f':
    return RACE_FAIRY;
  case 'd':
    return RACE_DROW;
  default:
    return RACE_UNDEFINED;
  }
}

/* bitvectors (i.e., powers of two) for each class, mainly for use in do_who
 * and do_users.  Add new classes at the end so that all classes use sequential
 * powers of two (1 << 0, 1 << 1, 1 << 2, 1 << 3, 1 << 4, 1 << 5, etc.) up to
 * the limit of your bitvector_t, typically 0-31. */
bitvector_t find_class_bitvector(const char *arg)
{
  size_t rpos, ret = 0;

  for (rpos = 0; rpos < strlen(arg); rpos++)
    ret |= (1 << parse_class(arg[rpos]));

  return (ret);
}

/* These are definitions which control the guildmasters for each class.
 * The  first field (top line) controls the highest percentage skill level a
 * character of the class is allowed to attain in any skill.  (After this
 * level, attempts to practice will say "You are already learned in this area."
 *
 * The second line controls the maximum percent gain in learnedness a character
 * is allowed per practice -- in other words, if the random die throw comes out
 * higher than this number, the gain will only be this number instead.
 *
 * The third line controls the minimu percent gain in learnedness a character
 * is allowed per practice -- in other words, if the random die throw comes
 * out below this number, the gain will be set up to this number.
 *
 * The fourth line simply sets whether the character knows 'spells' or 'skills'.
 * This does not affect anything except the message given to the character when
 * trying to practice (i.e. "You know of the following spells" vs. "You know of
 * the following skills" */

#define SPELL 0
#define SKILL 1

int prac_params[4][NUM_CLASSES] = {
    /* 	Wi    Pr  Ro  Fi  Kn Ba Ne			*/
    {70, 70, 70, 70, 70, 70, 70},                          /* learned level */
    {15, 15, 10, 10, 10, 10, 15},                          /* max per practice */
    {1, 1, 1, 1, 1, 1, 1},                                 /* min per practice */
    {SPELL, SPELL, SKILL, SKILL, SKILL, SKILL, SPELL},     /* prac name */
};

/* The appropriate rooms for each guildmaster/guildguard; controls which types
 * of people the various guildguards let through.  i.e., the first line shows
 * that from room 3017, only MAGIC_USERS are allowed to go south. Don't forget
 * to visit spec_assign.c if you create any new mobiles that should be a guild
 * master or guard so they can act appropriately. If you "recycle" the
 * existing mobs that are used in other guilds for your new guild, then you
 * don't have to change that file, only here. Guildguards are now implemented
 * via triggers. This code remains as an example. */
struct guild_info_type guild_info[] = {

    /* Midgaard */
    {CLASS_WIZARD, 3017, SOUTH},
    {CLASS_PRIEST, 3004, NORTH},
    {CLASS_ROGUE, 3027, EAST},
    {CLASS_FIGHTER, 3021, EAST},

    /* Brass Dragon */
    {-999 /* all */, 5065, WEST},

    /* this must go last -- add new guards above! */
    {-1, NOWHERE, -1}};

/* Saving throws for : MCTW : PARA, ROD, PETRI, BREATH, SPELL. Levels 0-40. Do
 * not forget to change extern declaration in magic.c if you add to this. */
int saving_throws(struct char_data *ch, int type, int level)
{
  int result = 100;
  if (!IS_NPC(ch))
  {
    if (GET_CLASS(ch) > -1)
    {
      switch (type)
      {
      case SAVING_PARA:
      case SAVING_ROD:
      case SAVING_PETRI:
      case SAVING_BREATH:
      case SAVING_SPELL:
        return result - level;
      default:
        return result - level;
      }
    }
    else
      return result;
  }
  else
  {
    result = 100;
    result -= level;
    return result;
  }
}

/* THAC0 for classes and levels.  (To Hit Armor Class 0)

Depreciated, unused as of 07 FEB 2024
Salty
*/
int thaco(int class_num, int level)
{
  int mod;
  switch (level)
  {
  default:
    mod = 1;
    log("SYSERR: Missing level in thac0 chart.");
    break;
  }
  switch (class_num)
  {
  case CLASS_WIZARD:
    return mod;
  case CLASS_PRIEST:
    return mod;
  case CLASS_ROGUE:
    return (mod - 2);
  case CLASS_FIGHTER:
    return (mod - 3);
  case CLASS_KNIGHT:
    return (mod - 2);
  case CLASS_BARD:
    return mod;
  case CLASS_NECROMANCER:
    return mod;
  default:
    log("SYSERR: Unknown class in thac0 chart.");
  }
  return mod;
}
int class_str(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  if (IS_WIZARD(ch))
    return (0);
  else if (IS_PRIEST(ch))
    return (0);
  else if (IS_ROGUE(ch))
    return (0);
  else if (IS_FIGHTER(ch))
    return (5);
  else if (IS_KNIGHT(ch))
    return (0);
  else if (IS_BARD(ch))
    return (0);
  else
    return (0);
}
int class_int(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  if (IS_WIZARD(ch))
    return (10);
  else if (IS_PRIEST(ch))
    return (0);
  else if (IS_ROGUE(ch))
    return (0);
  else if (IS_FIGHTER(ch))
    return (0);
  else if (IS_KNIGHT(ch))
    return (0);
  else if (IS_BARD(ch))
    return (0);
  else if (IS_NECROMANCER(ch))
    return (5);
  else
    return (0);
}
int class_wis(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  if (IS_WIZARD(ch))
    return (0);
  else if (IS_PRIEST(ch))
    return (5);
  else if (IS_ROGUE(ch))
    return (0);
  else if (IS_FIGHTER(ch))
    return (0);
  else if (IS_KNIGHT(ch))
    return (0);
  else if (IS_BARD(ch))
    return (5);
  else if (IS_NECROMANCER(ch))
    return (5);
  else
    return (0);
}
int class_dex(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  if (IS_WIZARD(ch))
    return (0);
  else if (IS_PRIEST(ch))
    return (0);
  else if (IS_ROGUE(ch))
    return (5);
  else if (IS_FIGHTER(ch))
    return (0);
  else if (IS_KNIGHT(ch))
    return (5);
  else if (IS_BARD(ch))
    return (0);
  else
    return (0);
}
int class_con(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  if (IS_WIZARD(ch))
    return (0);
  else if (IS_PRIEST(ch))
    return (5);
  else if (IS_ROGUE(ch))
    return (0);
  else if (IS_FIGHTER(ch))
    return (0);
  else if (IS_KNIGHT(ch))
    return (5);
  else if (IS_BARD(ch))
    return (0);
  else
    return (0);
}
int class_luck(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  if (IS_WIZARD(ch))
    return (0);
  else if (IS_PRIEST(ch))
    return (0);
  else if (IS_ROGUE(ch))
    return (5);
  else if (IS_FIGHTER(ch))
    return (5);
  else if (IS_KNIGHT(ch))
    return (0);
  else if (IS_BARD(ch))
    return (5);
  else
    return (0);
}

int race_str(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  switch (GET_RACE(ch))
  {
  case RACE_DWARF:
    return (2);
  case RACE_ELF:
    return (-1);
  case RACE_GOBLIN:
    return (-1);
  case RACE_HOBBIT:
    return (-4);
  case RACE_HUMAN:
    return (1);
  case RACE_ORC:
    return (4);
  case RACE_GNOME:
    return (-2);
  case RACE_DROW:
    return (-1);
  case RACE_FAIRY:
    return (-2);
  default:
    return (0);
  }
}
int race_dex(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  switch (GET_RACE(ch))
  {
  case RACE_DWARF:
    return (-2);
  case RACE_ELF:
    return (2);
  case RACE_GOBLIN:
    return (2);
  case RACE_HOBBIT:
    return (4);
  case RACE_HUMAN:
    return (0);
  case RACE_ORC:
    return (1);
  case RACE_GNOME:
    return (1);
  case RACE_DROW:
    return (3);
  case RACE_FAIRY:
    return (0);
  default:
    return (0);
  }
}
int race_con(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  switch (GET_RACE(ch))
  {
  case RACE_DWARF:
    return (4);
  case RACE_ELF:
    return (-2);
  case RACE_GOBLIN:
    return (-2);
  case RACE_HOBBIT:
    return (-1);
  case RACE_HUMAN:
    return (1);
  case RACE_ORC:
    return (3);
  case RACE_GNOME:
    return (-1);
  case RACE_DROW:
    return (-1);
  case RACE_FAIRY:
    return (-2);
  default:
    return (0);
  }
}
int race_wis(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  switch (GET_RACE(ch))
  {
  case RACE_DWARF:
    return (1);
  case RACE_ELF:
    return (1);
  case RACE_GOBLIN:
    return (-2);
  case RACE_HOBBIT:
    return (1);
  case RACE_HUMAN:
    return (0);
  case RACE_ORC:
    return (-2);
  case RACE_GNOME:
    return (2);
  case RACE_DROW:
    return (0);
  case RACE_FAIRY:
    return (4);
  default:
    return (0);
  }
}
int race_int(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  switch (GET_RACE(ch))
  {
  case RACE_DWARF:
    return (-1);
  case RACE_ELF:
    return (2);
  case RACE_GOBLIN:
    return (2);
  case RACE_HOBBIT:
    return (1);
  case RACE_HUMAN:
    return (1);
  case RACE_ORC:
    return (-2);
  case RACE_GNOME:
    return (4);
  case RACE_DROW:
    return (2);
  case RACE_FAIRY:
    return (4);
  default:
    return (0);
  }
}
int race_luck(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  switch (GET_RACE(ch))
  {
  case RACE_DWARF:
    return (0);
  case RACE_ELF:
    return (2);
  case RACE_GOBLIN:
    return (1);
  case RACE_HOBBIT:
    return (4);
  case RACE_HUMAN:
    return (1);
  case RACE_ORC:
    return (0);
  case RACE_GNOME:
    return (0);
  case RACE_DROW:
    return (1);
  case RACE_FAIRY:
    return (0);
  default:
    return (0);
  }
}
void add_race_abils(struct char_data *ch)
{
  if (IS_NPC(ch))
    return;

  switch (GET_RACE(ch))
  {
  case RACE_DWARF: // Con focus
    ch->real_abils.str += 2;
    ch->real_abils.dex -= 2;
    ch->real_abils.con += 4;
    ch->real_abils.wis += 1;
    ch->real_abils.intel -= 1;
    ch->real_abils.luck += 0;
    break;
  case RACE_ELF: // Dex, Int, Luck
    ch->real_abils.str -= 1;
    ch->real_abils.dex += 2;
    ch->real_abils.con -= 2;
    ch->real_abils.wis += 1;
    ch->real_abils.intel += 2;
    ch->real_abils.luck += 2;
    break;
  case RACE_GOBLIN: // Dex, Wis , Int
    ch->real_abils.str -= 2;
    ch->real_abils.dex += 2;
    ch->real_abils.con -= 3;
    ch->real_abils.wis += 3;
    ch->real_abils.intel += 3;
    ch->real_abils.luck += 1;
    break;
  case RACE_HOBBIT: // Dex, Luck, Con
    ch->real_abils.str -= 3;
    ch->real_abils.dex += 4;
    ch->real_abils.con += 1;
    ch->real_abils.wis -= 1;
    ch->real_abils.intel -= 1;
    ch->real_abils.luck += 4;
    break;
  case RACE_HUMAN: // Rounded
    ch->real_abils.str += 1;
    ch->real_abils.dex += 0;
    ch->real_abils.con += 1;
    ch->real_abils.wis += 1;
    ch->real_abils.intel += 1;
    ch->real_abils.luck += 0;
    break;
  case RACE_ORC: // Str, Con
    ch->real_abils.str += 4;
    ch->real_abils.dex += 1;
    ch->real_abils.con += 3;
    ch->real_abils.wis -= 2;
    ch->real_abils.intel -= 2;
    ch->real_abils.luck += 0;
    break;
  case RACE_GNOME: // Int, Wis
    ch->real_abils.str -= 2;
    ch->real_abils.dex += 1;
    ch->real_abils.con -= 1;
    ch->real_abils.wis += 2;
    ch->real_abils.intel += 4;
    ch->real_abils.luck += 0;
    break;
  case RACE_DROW: // Dex, Intel
    ch->real_abils.str -= 1;
    ch->real_abils.dex += 3;
    ch->real_abils.con -= 1;
    ch->real_abils.wis += 0;
    ch->real_abils.intel += 2;
    ch->real_abils.luck += 1;
    break;
  case RACE_FAIRY: // Wis, Intel
    ch->real_abils.str -= 2;
    ch->real_abils.dex += 0;
    ch->real_abils.con -= 2;
    ch->real_abils.wis += 4;
    ch->real_abils.intel += 4;
    ch->real_abils.luck += 0;
    break;
  default:
    ch->real_abils.str += 0;
    ch->real_abils.dex += 0;
    ch->real_abils.con += 0;
    ch->real_abils.wis += 0;
    ch->real_abils.intel += 0;
    ch->real_abils.luck += 0;
    break;
  }
  ch->aff_abils = ch->real_abils;
}

// Changed to 4d6+7, 10-25 range
// Salty 04 JAN 2019

/* Roll the 6 stats for a character... each stat is made of the sum of the best
 * 3 out of 4 rolls of a 6-sided die.  Each class then decides which priority
 * will be given for the best to worst stats. */
void roll_real_abils(struct char_data *ch)
{
  int i, j, k, temp;
  ubyte table[6];
  ubyte rolls[4];

  if (IS_NPC(ch))
    return;

  for (i = 0; i < 6; i++)
    table[i] = 0;

  for (i = 0; i < 6; i++)
  {
    for (j = 0; j < 4; j++)
      rolls[j] = dice(1, 6);

    temp = rolls[0] + rolls[1] + rolls[2] + rolls[3] - MIN(rolls[0], MIN(rolls[1], MIN(rolls[2], rolls[3])));

    for (k = 0; k < 6; k++)
      if (table[k] < temp)
      {
        temp ^= table[k];
        table[k] ^= temp;
        temp ^= table[k];
      }
  }

  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    ch->real_abils.intel = table[0];
    ch->real_abils.wis = table[1];
    ch->real_abils.dex = table[2];
    ch->real_abils.con = table[3];
    ch->real_abils.str = table[4];
    ch->real_abils.luck = table[5];
    break;
  case CLASS_PRIEST:
    ch->real_abils.wis = table[0];
    ch->real_abils.con = table[1];
    ch->real_abils.str = table[2];
    ch->real_abils.intel = table[3];
    ch->real_abils.dex = table[4];
    ch->real_abils.luck = table[5];
    break;
  case CLASS_ROGUE:
    ch->real_abils.dex = table[0];
    ch->real_abils.luck = table[1];
    ch->real_abils.con = table[2];
    ch->real_abils.str = table[3];
    ch->real_abils.intel = table[4];
    ch->real_abils.wis = table[5];
    break;
  case CLASS_FIGHTER:
    ch->real_abils.str = table[0];
    ch->real_abils.con = table[1];
    ch->real_abils.dex = table[2];
    ch->real_abils.luck = table[3];
    ch->real_abils.wis = table[4];
    ch->real_abils.intel = table[5];
    break;
  case CLASS_KNIGHT:
    ch->real_abils.con = table[0];
    ch->real_abils.dex = table[1];
    ch->real_abils.str = table[2];
    ch->real_abils.wis = table[3];
    ch->real_abils.intel = table[4];
    ch->real_abils.luck = table[5];
    break;
  case CLASS_BARD:
    ch->real_abils.dex = table[0];
    ch->real_abils.luck = table[1];
    ch->real_abils.wis = table[2];
    ch->real_abils.con = table[3];
    ch->real_abils.intel = table[4];
    ch->real_abils.str = table[5];
    break;
  case CLASS_NECROMANCER:
    ch->real_abils.intel = table[0];
    ch->real_abils.wis = table[1];
    ch->real_abils.con = table[2];
    ch->real_abils.dex = table[3];
    ch->real_abils.luck = table[4];
    ch->real_abils.str = table[5];
    break;
  default:
    ch->real_abils.str = table[0];
    ch->real_abils.dex = table[1];
    ch->real_abils.con = table[2];
    ch->real_abils.wis = table[3];
    ch->real_abils.intel = table[4];
    ch->real_abils.luck = table[5];
    break;
  }
  ch->aff_abils = ch->real_abils;
}

/* Some initializations for characters, including initial skills */
void do_start(struct char_data *ch)
{
  if (IS_NPC(ch))
    return;

  int skill_gain = 80;

  GET_LEVEL(ch) = 1;
  GET_EXP(ch) = 1;
  GET_TRAINS(ch) = 1;
  GET_PRACTICES(ch) = 5;

  GET_MAX_HIT(ch) = 100;
  GET_MAX_MANA(ch) = 100;
  GET_MAX_MOVE(ch) = 100;

  if (GET_CLASS(ch) == CLASS_PRIEST)
  {
    GET_MAX_HIT(ch) = 500;
    GET_MAX_MANA(ch) = 1000;
    GET_MAX_MOVE(ch) = 100;
  }
  else if (GET_CLASS(ch) == CLASS_WIZARD)
  {
    GET_MAX_HIT(ch) = 500;
    GET_MAX_MANA(ch) = 1500;
    GET_MAX_MOVE(ch) = 100;
  }
  else if (GET_CLASS(ch) == CLASS_ROGUE)
  {
    GET_MAX_HIT(ch) = 750;
    GET_MAX_MANA(ch) = 100;
    GET_MAX_MOVE(ch) = 100;
  }
  else if (GET_CLASS(ch) == CLASS_BARD)
  {
    GET_MAX_HIT(ch) = 500;
    GET_MAX_MANA(ch) = 750;
    GET_MAX_MOVE(ch) = 100;
  }
  else if (GET_CLASS(ch) == CLASS_FIGHTER)
  {
    GET_MAX_HIT(ch) = 1000;
    GET_MAX_MANA(ch) = 100;
    GET_MAX_MOVE(ch) = 100;
  }
  else if (GET_CLASS(ch) == CLASS_KNIGHT)
  {
    GET_MAX_HIT(ch) = 1500;
    GET_MAX_MANA(ch) = 100;
    GET_MAX_MOVE(ch) = 100;
  }
  else if (GET_CLASS(ch) == CLASS_NECROMANCER)
  {
    GET_MAX_HIT(ch) = 500;
    GET_MAX_MANA(ch) = 1250;
    GET_MAX_MOVE(ch) = 100;
  }
  GET_HIT(ch) = GET_MAX_HIT(ch);
  GET_MANA(ch) = GET_MAX_MANA(ch);
  GET_MOVE(ch) = GET_MAX_MOVE(ch);

  for (int i = 1; i <= NUM_SPELLS; i++)
  {
    if (((GET_LEVEL(ch) >= spell_info[i].min_level[(int)GET_CLASS(ch)])) &&
        (GET_SKILL(ch, i) == 0))
      SET_SKILL(ch, i, skill_gain);
  }

  for (int i = ZERO_SONGS; i <= ZERO_SONGS + NUM_SONGS; i++)
  {
    if (((GET_LEVEL(ch) >= spell_info[i].min_level[(int)GET_CLASS(ch)])) &&
        (GET_SKILL(ch, i) == 0))
      SET_SKILL(ch, i, skill_gain);
  }

  for (int j = ZERO_SKILLS; j <= ZERO_SKILLS + NUM_SKILLS + 1; j++)
  {
    if (((GET_LEVEL(ch) >= spell_info[j].min_level[(int)GET_CLASS(ch)])) &&
        (GET_SKILL(ch, j) == 0))
      SET_SKILL(ch, j, skill_gain);
  }

  if (CONFIG_SITEOK_ALL)
    SET_BIT_AR(PLR_FLAGS(ch), PLR_SITEOK);

  set_title(ch, NULL);
}

/* This function controls the change to maxmove, maxmana, and maxhp for each
 * class every time they gain a level. */
void advance_level(struct char_data *ch)
{
  int skill_gain = 80, add_hp = 0, add_mana = 0, add_move = dice(1, 20);

  if (IS_NPC(ch))
    return;

  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    add_mana = dice(4, int_app[GET_INT(ch)].mana_gain);
    add_hp = dice(1, con_app[GET_CON(ch)].hitp);
    break;

  case CLASS_PRIEST:
    add_mana = dice(3, wis_app[GET_WIS(ch)].mana_gain);
    add_hp = dice(2, con_app[GET_CON(ch)].hitp);
    break;

  case CLASS_ROGUE:
    add_mana = dice(2, int_app[GET_INT(ch)].mana_gain);
    add_hp = dice(3, con_app[GET_CON(ch)].hitp);
    break;

  case CLASS_FIGHTER:
    add_mana = dice(2, int_app[GET_INT(ch)].mana_gain);
    add_hp = dice(3, con_app[GET_CON(ch)].hitp);
    break;

  case CLASS_KNIGHT:
    add_mana = dice(1, int_app[GET_INT(ch)].mana_gain);
    add_hp = dice(4, con_app[GET_CON(ch)].hitp);
    break;

  case CLASS_BARD:
    add_mana = dice(2, wis_app[GET_WIS(ch)].mana_gain);
    add_hp = dice(3, con_app[GET_CON(ch)].hitp);
    break;

  case CLASS_NECROMANCER:
    add_mana = dice(3, int_app[GET_INT(ch)].mana_gain);
    add_hp = dice(2, con_app[GET_CON(ch)].hitp);
    break;

  default:
    add_mana = int_app[GET_INT(ch)].mana_gain;
    add_hp = con_app[GET_CON(ch)].hitp;
    break;
  }

  ch->points.max_hit += MAX(1, add_hp);
  ch->points.max_mana += MAX(1, add_mana);
  ch->points.max_move += MAX(1, add_move);

  GET_PRACTICES(ch) += 3 + wis_app[GET_WIS(ch)].bonus;
  GET_TRAINS(ch) += 10 + dice(1, int_app[GET_INT(ch)].meta_mana);

  for (int i = 1; i <= NUM_SPELLS; i++)
  {
    if (((GET_LEVEL(ch) >= spell_info[i].min_level[(int)GET_CLASS(ch)])) &&
        (GET_SKILL(ch, i) == 0))
      SET_SKILL(ch, i, skill_gain);
  }

  for (int i = ZERO_SONGS; i <= ZERO_SONGS + NUM_SONGS; i++)
  {
    if (((GET_LEVEL(ch) >= spell_info[i].min_level[(int)GET_CLASS(ch)])) &&
        (GET_SKILL(ch, i) == 0))
      SET_SKILL(ch, i, skill_gain);
  }
  for (int j = ZERO_SKILLS; j <= ZERO_SKILLS + NUM_SKILLS + 1; j++)
  {
    if (((GET_LEVEL(ch) >= spell_info[j].min_level[(int)GET_CLASS(ch)])) &&
        (GET_SKILL(ch, j) == 0))
      SET_SKILL(ch, j, skill_gain);
  }

  if (GET_LEVEL(ch) >= LVL_IMMORT)
  {
    for (int i = 0; i < 3; i++)
      GET_COND(ch, i) = (char)-1;
    SET_BIT_AR(PRF_FLAGS(ch), PRF_HOLYLIGHT);
  }
  send_to_char(ch, "You gain %d hp, %d mana and %d movement upon leveling up!\n\r", add_hp, add_mana, add_move);
  snoop_check(ch);
  save_char(ch);
}

/* invalid_class is used by handler.c to determine if a piece of equipment is
 * usable by a particular class, based on the ITEM_ANTI_{class} bitvectors. */
int invalid_class(struct char_data *ch, struct obj_data *obj)
{
  if (OBJ_FLAGGED(obj, ITEM_ANTI_WIZARD) && IS_WIZARD(ch))
    return TRUE;

  if (OBJ_FLAGGED(obj, ITEM_ANTI_PRIEST) && IS_PRIEST(ch))
    return TRUE;

  if (OBJ_FLAGGED(obj, ITEM_ANTI_FIGHTER) && IS_FIGHTER(ch))
    return TRUE;

  if (OBJ_FLAGGED(obj, ITEM_ANTI_ROGUE) && IS_ROGUE(ch))
    return TRUE;

  if (OBJ_FLAGGED(obj, ITEM_ANTI_KNIGHT) && IS_KNIGHT(ch))
    return TRUE;

  if (OBJ_FLAGGED(obj, ITEM_ANTI_BARD) && IS_BARD(ch))
    return TRUE;

  if (OBJ_FLAGGED(obj, ITEM_ANTI_NECROMANCER) && IS_NECROMANCER(ch))
    return TRUE;

  if (OBJ_FLAGGED(obj, ITEM_ANTI_MORTAL) && IS_MORTAL(ch))
    return TRUE;

  return FALSE;
}

/*
 * SPELLS AND SKILLS.
 * This area defines which spells are assigned to which classes,
 * and the minimum level the character must be to use the spell or
 * skill.
 *
 */
void init_wizard(void)
{
  /* WIZARD UTILITY */
  spell_level(SPELL_WORD_OF_RECALL, CLASS_WIZARD, 1);
  spell_level(SPELL_REAPPEAR, CLASS_WIZARD, 5);
  spell_level(SPELL_IDENTIFY, CLASS_WIZARD, 5);
  spell_level(SPELL_LOCATE_OBJECT, CLASS_WIZARD, 10);
  spell_level(SPELL_LOCATE_CHARACTER, CLASS_WIZARD, 10);
  spell_level(SPELL_MANA_TRANSFER, CLASS_WIZARD, 30);
  spell_level(SPELL_ASTRAL_WALK, CLASS_WIZARD, 30);
  spell_level(SPELL_BLOOD_MANA, CLASS_WIZARD, 90);
  spell_level(SPELL_ENCHANT_WEAPON, CLASS_WIZARD, 100);
  spell_level(SPELL_ENCHANT_ARMOR, CLASS_WIZARD, 100);
  spell_level(SPELL_PORTAL, CLASS_WIZARD, 50);
  spell_level(SPELL_CLONE_OBJECT, CLASS_WIZARD, 100);

  /* WIZARD BUFFS */
  spell_level(SPELL_ARMOR, CLASS_WIZARD, 1);
  spell_level(SPELL_INVISIBLE, CLASS_WIZARD, 5);
  spell_level(SPELL_MAGE_ARMOR, CLASS_WIZARD, 5);
  spell_level(SPELL_STRENGTH, CLASS_WIZARD, 10);
  spell_level(SPELL_FLY, CLASS_WIZARD, 20);
  spell_level(SPELL_GROUP_PASS_DOOR, CLASS_WIZARD, 20);
  spell_level(SPELL_PASS_DOOR, CLASS_WIZARD, 20);
  spell_level(SPELL_IMPROVED_INVIS, CLASS_WIZARD, 21);
  spell_level(SPELL_IMP_PASS_DOOR, CLASS_WIZARD, 30);
  spell_level(SPELL_STONE_SKIN, CLASS_WIZARD, 40);
  spell_level(SPELL_STEEL_SKIN, CLASS_WIZARD, 40);
  spell_level(SPELL_MIRROR_IMAGE, CLASS_WIZARD, 50);
  spell_level(SPELL_HASTE, CLASS_WIZARD, 50);
  spell_level(SPELL_QUICKCAST, CLASS_WIZARD, 50);
  spell_level(SPELL_FIRESHIELD, CLASS_WIZARD, 20);
  spell_level(SPELL_GROUP_FIRESHIELD, CLASS_WIZARD, 100);
  spell_level(SPELL_MANASHIELD, CLASS_WIZARD, 10);
  spell_level(SPELL_SUPERIOR_INTELLECT, CLASS_WIZARD, 10);

  /* WIZARD SKILLS */
  spell_level(SKILL_MAGIC_RECOVERY, CLASS_WIZARD, 1);
  spell_level(SKILL_BLAST_TWINNING, CLASS_WIZARD, 75);
  spell_level(SKILL_BLAST_TRIPLING, CLASS_WIZARD, 100);
  spell_level(SKILL_SPELL_CRITICAL, CLASS_WIZARD, 50);
  spell_level(SKILL_SPELL_PENETRATION, CLASS_WIZARD, 100);
  spell_level(SKILL_BLAST, CLASS_WIZARD, 100);

  /* WIZARD DAMAGE */
  spell_level(SPELL_MAGIC_MISSILE, CLASS_WIZARD, 1);
  spell_level(SPELL_FIREBALL, CLASS_WIZARD, 20);
  spell_level(SPELL_FIREBLAST, CLASS_WIZARD, 20);
  spell_level(SPELL_MISSILE_SPRAY, CLASS_WIZARD, 30);
  spell_level(SPELL_ELDRITCH_BLAST, CLASS_WIZARD, 30);
  spell_level(SPELL_NOVA, CLASS_WIZARD, 50);
  spell_level(SPELL_DISRUPT, CLASS_WIZARD, 50);
}

void init_priest(void)
{
  /* PRIEST DEBUFFS */
  spell_level(SPELL_CALM, CLASS_PRIEST, 30);
  spell_level(SPELL_FEEBLE, CLASS_PRIEST, 100);

  /* PRIEST BUFFS */
  spell_level(SPELL_BLESS, CLASS_PRIEST, 1);
  spell_level(SPELL_ARMOR, CLASS_PRIEST, 5);
  spell_level(SPELL_SANCTUARY, CLASS_PRIEST, 5);
  spell_level(SPELL_FURY, CLASS_PRIEST, 20);
  spell_level(SPELL_RESIST_GOOD, CLASS_PRIEST, 20);
  spell_level(SPELL_RESIST_EVIL, CLASS_PRIEST, 20);
  spell_level(SPELL_GROUP_BLESS, CLASS_PRIEST, 10);

  /* PRIEST DAMAGE */
  spell_level(SPELL_HARM, CLASS_PRIEST, 5);
  spell_level(SPELL_NIGHTMARE, CLASS_PRIEST, 20);
  spell_level(SPELL_SYMBOL_OF_PAIN, CLASS_PRIEST, 30);

  /* PRIEST HEALS & CURES */
  spell_level(SPELL_CURE_BLIND, CLASS_PRIEST, 1);
  spell_level(SPELL_REMOVE_POISON, CLASS_PRIEST, 1);
  spell_level(SPELL_REMOVE_CURSE, CLASS_PRIEST, 1);
  spell_level(SPELL_HEAL, CLASS_PRIEST, 5);
  spell_level(SPELL_REGENERATION, CLASS_PRIEST, 20);
  spell_level(SPELL_POWERHEAL, CLASS_PRIEST, 25);
  spell_level(SPELL_MIRACLE, CLASS_PRIEST, 30);
  spell_level(SPELL_HAND_OF_GOD, CLASS_PRIEST, 100);
  spell_level(SPELL_HEAL_THE_WORLD, CLASS_PRIEST, 100);
  spell_level(SPELL_CURE_PARA, CLASS_PRIEST, 50);
  spell_level(SPELL_CURE_SLOW, CLASS_PRIEST, 50);
  spell_level(SPELL_CURE_WITHER, CLASS_PRIEST, 50);

  /* PRIEST UTILITY */
  spell_level(SPELL_WORD_OF_RECALL, CLASS_PRIEST, 1);
  spell_level(SPELL_SATIATE, CLASS_PRIEST, 5);
  spell_level(SPELL_SUMMON, CLASS_PRIEST, 10);
  spell_level(SPELL_LOCATE_OBJECT, CLASS_PRIEST, 15);
  spell_level(SPELL_LOCATE_CHARACTER, CLASS_PRIEST, 15);
  spell_level(SPELL_CANCELLATION, CLASS_PRIEST, 25);
  spell_level(SPELL_GROUP_SUMMON, CLASS_PRIEST, 50);
  spell_level(SPELL_RELOCATION, CLASS_PRIEST, 50);
  spell_level(SPELL_CONSECRATE, CLASS_PRIEST, 100);
  spell_level(SPELL_DESECRATE, CLASS_PRIEST, 100);
  spell_level(SPELL_GROUP_CANCEL, CLASS_PRIEST, 100);

  /* PRIEST SKILLS */
  spell_level(SKILL_MAGIC_RECOVERY, CLASS_PRIEST, 1);
  spell_level(SKILL_SECOND_ATTACK, CLASS_PRIEST, 10);
  spell_level(SKILL_BEDSIDE_MANNER, CLASS_PRIEST, 50);
  spell_level(SKILL_THIRD_ATTACK, CLASS_PRIEST, 100);
  spell_level(SKILL_SHEPHERD, CLASS_PRIEST, 75);
}
void init_rogue(void)
{
  // ROGUE UTILITY
  spell_level(SKILL_HEALTH_RECOVERY, CLASS_ROGUE, 1);
  spell_level(SKILL_SNEAK, CLASS_ROGUE, 1);
  spell_level(SKILL_HIDE, CLASS_ROGUE, 1);
  spell_level(SKILL_PICK_LOCK, CLASS_ROGUE, 1);
  spell_level(SKILL_TRACK, CLASS_ROGUE, 5);
  spell_level(SKILL_HUNT, CLASS_ROGUE, 25);
  // ROGUE DEFENSE
  spell_level(SKILL_DODGE, CLASS_ROGUE, 10);
  // ROGUE OFFENSE ACTIVE
  spell_level(SKILL_DIRT_KICK, CLASS_ROGUE, 1);
  spell_level(SKILL_BACKSTAB, CLASS_ROGUE, 1);
  spell_level(SKILL_TUMBLE, CLASS_ROGUE, 10);
  spell_level(SKILL_CIRCLE, CLASS_ROGUE, 20);
  spell_level(SKILL_GARROTTE, CLASS_ROGUE, 50);

  // ROGUE OFFENSE PASSIVE
  spell_level(SKILL_SECOND_ATTACK, CLASS_ROGUE, 5);
  spell_level(SKILL_DUAL_WIELD, CLASS_ROGUE, 25);
  spell_level(SKILL_CRITICAL_HIT, CLASS_ROGUE, 25);
  spell_level(SKILL_ACROBATICS, CLASS_ROGUE, 25);
  spell_level(SKILL_LUCKY_STRIKE, CLASS_ROGUE, 25);
  spell_level(SKILL_IMPALE, CLASS_ROGUE, 30);
  spell_level(SKILL_REND, CLASS_ROGUE, 30);
  spell_level(SKILL_MINCE, CLASS_ROGUE, 30);
  spell_level(SKILL_THRUST, CLASS_ROGUE, 30);
  spell_level(SKILL_TWIST_OF_FATE, CLASS_ROGUE, 50);
  spell_level(SKILL_ANATOMY_LESSONS, CLASS_ROGUE, 50);
  spell_level(SKILL_THIRD_ATTACK, CLASS_ROGUE, 100);
  spell_level(SKILL_DOUBLE_BACKSTAB, CLASS_ROGUE, 100);
  spell_level(SKILL_DISEMBOWEL, CLASS_ROGUE, 100);
}

void init_fighter(void)
{
  /* FIGHTER OFFENSE */
  spell_level(SKILL_KICK, CLASS_FIGHTER, 1);
  spell_level(SKILL_PUNCH, CLASS_FIGHTER, 1);
  spell_level(SKILL_SECOND_ATTACK, CLASS_FIGHTER, 1);
  spell_level(SKILL_HEADBUTT, CLASS_FIGHTER, 1);
  spell_level(SKILL_THIRD_ATTACK, CLASS_FIGHTER, 1);
  spell_level(SKILL_FOURTH_ATTACK, CLASS_FIGHTER, 10);
  spell_level(SKILL_FIFTH_ATTACK, CLASS_FIGHTER, 25);
  spell_level(SKILL_SIXTH_ATTACK, CLASS_FIGHTER, 50);
  spell_level(SKILL_SEVENTH_ATTACK, CLASS_FIGHTER, 100);
  spell_level(SKILL_UNARMED_COMBAT, CLASS_FIGHTER, 25);
  spell_level(SKILL_L_HOOK, CLASS_FIGHTER, 25);
  spell_level(SKILL_R_HOOK, CLASS_FIGHTER, 25);
  spell_level(SKILL_ELBOW, CLASS_FIGHTER, 25);
  spell_level(SKILL_CHOP, CLASS_FIGHTER, 30);
  spell_level(SKILL_SUCKER_PUNCH, CLASS_FIGHTER, 30);
  spell_level(SKILL_UPPERCUT, CLASS_FIGHTER, 30);
  spell_level(SKILL_HAYMAKER, CLASS_FIGHTER, 30);
  spell_level(SKILL_KNEE, CLASS_FIGHTER, 30);
  spell_level(SKILL_CLOTHESLINE, CLASS_FIGHTER, 40);
  spell_level(SKILL_PILEDRIVER, CLASS_FIGHTER, 50);
  spell_level(SKILL_TRIP, CLASS_FIGHTER, 40);
  spell_level(SKILL_ROUNDHOUSE, CLASS_FIGHTER, 50);
  spell_level(SKILL_PALM_STRIKE, CLASS_FIGHTER, 50);
  spell_level(SKILL_SPIN_KICK, CLASS_FIGHTER, 75);

  /* FIGHTER UTILITY */
  spell_level(SKILL_HEALTH_RECOVERY, CLASS_FIGHTER, 1);
  spell_level(SKILL_FOCUS, CLASS_FIGHTER, 15);
  spell_level(SKILL_ENHANCED_DAMAGE, CLASS_FIGHTER, 20);
  spell_level(SKILL_OFFENSIVE_STANCE, CLASS_FIGHTER, 5);
  spell_level(SKILL_RAGE, CLASS_FIGHTER, 15);
}
void init_knight(void)
{
  /* KNIGHT OFFENSE */
  spell_level(SKILL_BASH, CLASS_KNIGHT, 1);
  spell_level(SKILL_SECOND_ATTACK, CLASS_KNIGHT, 1);
  spell_level(SKILL_DEFENSIVE_STANCE, CLASS_KNIGHT, 5);
  spell_level(SKILL_ASSAULT, CLASS_KNIGHT, 10);
  spell_level(SKILL_SHIELD_MASTER, CLASS_KNIGHT, 20);
  spell_level(SKILL_WEAPON_PUNCH, CLASS_KNIGHT, 50);
  spell_level(SKILL_SHIELD_SLAM, CLASS_KNIGHT, 50);
  spell_level(SKILL_ENHANCED_PARRY, CLASS_KNIGHT, 75);
  spell_level(SKILL_RAMPAGE, CLASS_KNIGHT, 100);
  spell_level(SKILL_SWORD_AND_BOARD, CLASS_KNIGHT, 20);
  spell_level(SKILL_RIPOSTE, CLASS_KNIGHT, 25);

  /* KNIGHT DEFENSE */
  spell_level(SKILL_PARRY, CLASS_KNIGHT, 1);
  spell_level(SKILL_DAMAGE_REDUCTION, CLASS_KNIGHT, 5);
  spell_level(SKILL_SHIELD_BLOCK, CLASS_KNIGHT, 25);

  /* KNIGHT UTILITY */
  spell_level(SKILL_FOCUS, CLASS_KNIGHT, 1);
  spell_level(SKILL_RESCUE, CLASS_KNIGHT, 1);
  spell_level(SKILL_HEALTH_RECOVERY, CLASS_KNIGHT, 1);
  spell_level(SKILL_TAUNT, CLASS_KNIGHT, 25);
  spell_level(SKILL_GUARD, CLASS_KNIGHT, 20);
  spell_level(SKILL_BOLSTER_ALLIES, CLASS_KNIGHT, 100);
}
void init_bard(void)
{
  /* BARD BUFF */
  spell_level(SPELL_BARD_BLESS, CLASS_BARD, 1);
  spell_level(SPELL_BARD_ARMOR, CLASS_BARD, 10);
  spell_level(SPELL_BARD_RESISTS, CLASS_BARD, 25);
  spell_level(SPELL_BARD_REGEN, CLASS_BARD, 25);
  spell_level(SPELL_BARD_SANC, CLASS_BARD, 30);
  spell_level(SPELL_BARD_HASTE, CLASS_BARD, 50);
  spell_level(SPELL_BARD_FURY, CLASS_BARD, 60);
  spell_level(SPELL_BARD_RALLY, CLASS_BARD, 50);
  spell_level(SPELL_BARD_FLY, CLASS_BARD, 20);
  spell_level(SPELL_BARD_SPELLS_H, CLASS_BARD, 10);
  spell_level(SPELL_BARD_SPELLS_D, CLASS_BARD, 10);

  /* BARD HEAL */
  spell_level(SPELL_BARD_HEAL, CLASS_BARD, 5);
  spell_level(SPELL_BARD_HEAL2, CLASS_BARD, 25);
  spell_level(SPELL_BARD_HEAL3, CLASS_BARD, 50);

  /* BARD UTILITY */
  spell_level(SPELL_BARD_FEAST, CLASS_BARD, 10);
  spell_level(SPELL_BARD_RECALL, CLASS_BARD, 15);

  /* BARD SKILL */

  spell_level(SKILL_WAR_DANCE, CLASS_BARD, 30);
  spell_level(SKILL_SLOW_DANCE, CLASS_BARD, 30);
  spell_level(SKILL_BARD_RITUAL, CLASS_BARD, 75);
  spell_level(SKILL_MAGIC_RECOVERY, CLASS_BARD, 1);
  spell_level(SKILL_DODGE, CLASS_BARD, 1);
  spell_level(SKILL_TRACK, CLASS_BARD, 5);
  spell_level(SKILL_TUMBLE, CLASS_BARD, 10);
  spell_level(SKILL_SECOND_ATTACK, CLASS_BARD, 15);
  spell_level(SKILL_THIRD_ATTACK, CLASS_BARD, 25);
  spell_level(SKILL_BATTLE_RYTHM, CLASS_BARD, 50);
  spell_level(SKILL_MAGICAL_MELODY, CLASS_BARD, 50);
  spell_level(SKILL_CHANT, CLASS_BARD, 75);
  spell_level(SKILL_SCORN, CLASS_BARD, 10);
  spell_level(SKILL_TONE_MASTERY, CLASS_BARD, 50);

  /* BARD DAMAGE */
  spell_level(SPELL_BARD_STORM, CLASS_BARD, 30);
}
void init_necromancer(void)
{
  /* NECROMANCER SUMMONS & PET COMMANDS (zero-obsolescence role pets) */
  spell_level(SPELL_SUMMON_REAPER, CLASS_NECROMANCER, 1);
  spell_level(SPELL_MEND_UNDEAD, CLASS_NECROMANCER, 5);
  spell_level(SPELL_SUMMON_GOLEM, CLASS_NECROMANCER, 10);
  spell_level(SPELL_SUMMON_WRAITH, CLASS_NECROMANCER, 20);
  spell_level(SPELL_UNHOLY_FRENZY, CLASS_NECROMANCER, 30);
  spell_level(SPELL_DARK_PACT, CLASS_NECROMANCER, 40);
  spell_level(SPELL_CORPSE_EXPLOSION, CLASS_NECROMANCER, 60);

  /* NECROMANCER DEBUFFS (moved from Wizard) */
  spell_level(SPELL_BLINDNESS, CLASS_NECROMANCER, 5);
  spell_level(SPELL_CURSE, CLASS_NECROMANCER, 10);
  spell_level(SPELL_PARALYZE, CLASS_NECROMANCER, 25);
  spell_level(SPELL_SLOW, CLASS_NECROMANCER, 50);
  spell_level(SPELL_WITHER, CLASS_NECROMANCER, 75);
  spell_level(SPELL_SILENCE, CLASS_NECROMANCER, 100);
  spell_level(SPELL_BETRAYAL, CLASS_NECROMANCER, 100);

  /* NECROMANCER DAMAGE & CONTROL */
  spell_level(SPELL_ENERGY_DRAIN, CLASS_NECROMANCER, 10);
  spell_level(SPELL_CHARM, CLASS_NECROMANCER, 50);

  /* NECROMANCER UTILITY & SURVIVAL */
  spell_level(SPELL_WORD_OF_RECALL, CLASS_NECROMANCER, 1);
  spell_level(SPELL_ARMOR, CLASS_NECROMANCER, 1);
  spell_level(SPELL_IDENTIFY, CLASS_NECROMANCER, 5);
  spell_level(SPELL_INVISIBLE, CLASS_NECROMANCER, 5);
  spell_level(SPELL_LOCATE_CHARACTER, CLASS_NECROMANCER, 10);
  spell_level(SPELL_FLY, CLASS_NECROMANCER, 20);
  spell_level(SPELL_STONE_SKIN, CLASS_NECROMANCER, 40);
  spell_level(SPELL_QUICKCAST, CLASS_NECROMANCER, 50);
  spell_level(SPELL_DESECRATE, CLASS_NECROMANCER, 100);

  /* NECROMANCER SKILLS */
  spell_level(SKILL_MAGIC_RECOVERY, CLASS_NECROMANCER, 1);
  spell_level(SKILL_UNDEAD_MASTERY, CLASS_NECROMANCER, 25);
  spell_level(SKILL_SPELL_PENETRATION, CLASS_NECROMANCER, 75);
}
void init_spell_levels(void)
{
  init_wizard();
  init_priest();
  init_rogue();
  init_fighter();
  init_knight();
  init_bard();
  init_necromancer();
}

/* This is the exp given to implementors -- it must always be greater than the
 * exp required for immortality, plus at least 20,000 or so. */
#define EXP_MAX 2000000000000000000
#define BASE_EXP 1000
/* Function to return the exp required for each class/level */
int level_exp(int level)
{
  long tnl;

  if (level > LVL_IMPL || level < 0)
  {
    log("SYSERR: Requesting exp for invalid level %d!", level);
    return 0;
  }

  /* Gods have exp close to EXP_MAX.  This statement should never have to
   * changed, regardless of how many mortal or immortal levels exist. */
  if (level > LVL_IMMORT)
  {
    return EXP_MAX - ((LVL_IMPL - level) * 1000);
  }

  /* Exp required for normal mortals is below */

  /*    switch (level)
      {
          case 0:
              return 0;
          case 1:
              return 1000;
          case 2:
              return 10000;
          case 3:
              return 15000;
          case 4:
              return 20000;
          case 5:
              return 30000;
          case 6:
              return 50000;
          case 7:
              return 75000;
          case 8:
              return 100000;
          case 9:
              return 133333;
          case 10:
              return 166666;
          case 11:
              return 200000;
          case 12:
              return 233333;
          case 13:
              return 266666;
          case 14:
              return 300000;
          case 15:
              return 366666;
          case 16:
              return 433333;
          case 17:
              return 500000;
          case 18:
              return 566666;
          case 19:
              return 633333;
          case 20:
              return 700000;
          case 21:
              return 800000;
          case 22:
              return 900000;
          case 23:
              return 1000000;
          case 24:
              return 1200000;
          case 25:
              return 1400000;
          case 26:
              return 1600000;
          case 27:
              return 1800000;
          case 28:
              return 2000000;
          case 29:
              return 2400000;
          case 30:
              return 2800000;
          case 31:
              return 3200000;
          case 32:
              return 3600000;
          case 33:
              return 4000000;
          case 34:
              return 4500000;
          case 35:
              return 5000000;
          case 36:
              return 5500000;
          case 37:
              return 6000000;
          case 38:
              return 6500000;
          case 39:
              return 7000000;
          case 40:
              return 7750000;
          case 41:
              return 8500000;
          case 42:
              return 9250000;
          case 43:
              return 10000000;
          case 44:
              return 11000000;
          case 45:
              return 12000000;
          case 46:
              return 13000000;
          case 47:
              return 14000000;
          case 48:
              return 15000000;
          case 49:
              return 17500000;
          case 50:
              return 20000000;
          case 51:
              return 22500000;
          case 52:
              return 25000000;
          case 53:
              return 27500000;
          case 54:
              return 30000000;
          case 55:
              return 35000000;
          case 56:
              return 37500000;
          case 57:
              return 40000000;
          case 58:
              return 45000000;
          case 59:
              return 50000000;

          case 60:
          case 61:
          case 62:
          case 63:
          case 64:
          case 65:
          case 66:
          case 67:
          case 68:
          case 69:
              return 60000000;

          case 70:
          case 71:
          case 72:
          case 73:
          case 74:
          case 75:
          case 76:
          case 77:
          case 78:
          case 79:
              return 70000000;

          case 80:
          case 81:
          case 82:
          case 83:
          case 84:
          case 85:
          case 86:
          case 87:
          case 88:
          case 89:
              return 80000000;

          case 90:
          case 91:
          case 92:
          case 93:
          case 94:
          case 95:
          case 96:
          case 97:
          case 98:
          case 99:
              return 90000000;
          case 100:
              return 100000000;
      } */
  if (level < 10)
    tnl = 10000 * level;
  else if (level < 20)
    tnl = 20000 * level;
  else if (level < 30)
    tnl = 30000 * level;
  else if (level < 40)
    tnl = 40000 * level;
  else if (level < 50)
    tnl = 50000 * level;
  else if (level < 60)
    tnl = 60000 * level;
  else if (level < 70)
    tnl = 70000 * level;
  else if (level < 80)
    tnl = 80000 * level;
  else if (level < 90)
    tnl = 90000 * level;
  else
    tnl = 100000 * level;

  return tnl;

  /* This statement should never be reached if the exp tables in this function
   * are set up properly.  If you see exp of 123456 then the tables above are
   * incomplete. */
  log("SYSERR: XP tables not set up correctly in class.c!");
  return 123456;
}

/* Default titles of male characters. */
const char *title_male(int chclass, int level)
{
  if (level <= 0 || level > LVL_IMPL)
    return "the Man";
  if (level == LVL_IMPL)
    return "the Implementor";

  switch (chclass)
  {

  case CLASS_WIZARD:
    switch (level)
    {
    case LVL_IMMORT:
      return "the Immortal Wizard";
    case LVL_GOD:
      return "the Avatar of Magic";
    case LVL_GRGOD:
      return "the God of Magic";
    default:
      return "the Wizard";
    }

  case CLASS_PRIEST:
    switch (level)
    {

    /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Cardinal";
    case LVL_GOD:
      return "the Inquisitor";
    case LVL_GRGOD:
      return "the God of Good and Evil";
    default:
      return "the Priest";
    }

  case CLASS_ROGUE:
    switch (level)
    {
    /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Assassin";
    case LVL_GOD:
      return "the Demi God of Thieves";
    case LVL_GRGOD:
      return "the God of Thieves and Tradesmen";
    default:
      return "the Rogue";
    }

  case CLASS_FIGHTER:
    switch (level)
    {

    /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Warlord";
    case LVL_GOD:
      return "the Extirpator";
    case LVL_GRGOD:
      return "the God of War";
    default:
      return "the Fighter";
    }
  case CLASS_KNIGHT:
    switch (level)
    {
      /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Knight";
    case LVL_GOD:
      return "the Lord of Thanes";
    case LVL_GRGOD:
      return "the God of Arms and Armor";
    default:
      return "the Knight";
    }
  case CLASS_BARD:
    switch (level)
    {
      /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Bard";
    case LVL_GOD:
      return "the Demi God of Music";
    case LVL_GRGOD:
      return "the God of Skaldic Poetry";
    default:
      return "the Bard";
    }
  case CLASS_NECROMANCER:
    switch (level)
    {
    case LVL_IMMORT:
      return "the Immortal Lich";
    case LVL_GOD:
      return "the Lord of Undeath";
    case LVL_GRGOD:
      return "the God of the Grave";
    default:
      return "the Necromancer";
    }
  }

  /* Default title for classes which do not have titles defined */
  return "the Classless";
}

/* Default titles of female characters. */
const char *title_female(int chclass, int level)
{
  if (level <= 0 || level > LVL_IMPL)
    return "the Woman";
  if (level == LVL_IMPL)
    return "the Implementress";

  switch (chclass)
  {

  case CLASS_WIZARD:
    switch (level)
    {
    case LVL_IMMORT:
      return "the Immortal Enchantress";
    case LVL_GOD:
      return "the Empress of Magic";
    case LVL_GRGOD:
      return "the Goddess of Magic";
    default:
      return "the Witch";
    }

  case CLASS_PRIEST:
    switch (level)
    {
    /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Priestess";
    case LVL_GOD:
      return "the Inquisitress";
    case LVL_GRGOD:
      return "the Goddess of Good and Evil";
    default:
      return "the Priestess";
    }

  case CLASS_ROGUE:
    switch (level)
    {
    /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Assassin";
    case LVL_GOD:
      return "the Demi Goddess of Thieves";
    case LVL_GRGOD:
      return "the Goddess of Thieves and Tradesmen";
    default:
      return "the Rogue";
    }

  case CLASS_FIGHTER:
    switch (level)
    {
    /* no one ever thought up these titles 21-30 */
    case LVL_IMMORT:
      return "the Immortal Lady of War";
    case LVL_GOD:
      return "the Queen of Destruction";
    case LVL_GRGOD:
      return "the Goddess of War";
    default:
      return "the Fighter";
    }
  case CLASS_KNIGHT:
    switch (level)
    {
    default:
      return "The Knight";
    }
  case CLASS_BARD:
    switch (level)
    {
    default:
      return "the Bard";
    }
  case CLASS_NECROMANCER:
    switch (level)
    {
    case LVL_IMMORT:
      return "the Immortal Lich";
    case LVL_GOD:
      return "the Lady of Undeath";
    case LVL_GRGOD:
      return "the Goddess of the Grave";
    default:
      return "the Necromancer";
    }
  }

  /* Default title for classes which do not have titles defined */
  return "the Classless";
}
