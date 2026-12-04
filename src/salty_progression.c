/**************************************************************************
 * File: salty_progression.c
 * Usage: Endgame ranks, metagaming (HP/Mana/Move), and stat/regen training.
 **************************************************************************/

#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "interpreter.h"
#include "db.h"
#include "constants.h"
#include "class.h"
#include "salty.h"

#define EXP_MAX_MORT 364750000L

#define HITP_REGEN_EXP(ch) ((long)GET_HITP_REGEN_TRAINS(ch) * 1000000L)
#define MANA_REGEN_EXP(ch) ((long)GET_MANA_REGEN_TRAINS(ch) * 1000000L)
#define MOVE_REGEN_EXP(ch) ((long)GET_MOVE_REGEN_TRAINS(ch) * 1000000L)
#define AFF_EXP(ch)        ((long)GET_SPELLS_AFFECTS_TRAINS(ch) * 1000000L)
#define DAM_EXP(ch)        ((long)GET_SPELLS_DAMAGE_TRAINS(ch) * 1000000L)
#define HEAL_EXP(ch)       ((long)GET_SPELLS_HEALING_TRAINS(ch) * 1000000L)

#define STR_EXP(ch)        ((long)GET_REAL_STR(ch) * 1000000L)
#define INT_EXP(ch)        ((long)GET_REAL_INT(ch) * 1000000L)
#define WIS_EXP(ch)        ((long)GET_REAL_WIS(ch) * 1000000L)
#define DEX_EXP(ch)        ((long)GET_REAL_DEX(ch) * 1000000L)
#define CON_EXP(ch)        ((long)GET_REAL_CON(ch) * 1000000L)
#define LUCK_EXP(ch)       ((long)GET_REAL_LUCK(ch) * 1000000L)
#define CPOW_LO(ch)        ((long)(GET_COMBAT_POWER_TRAINS(ch) + 1) * 10000000L)
#define CPOW_HI(ch)        ((long)(GET_COMBAT_POWER_TRAINS(ch) + 1) * 100000000L)

static const char *const rank_titles[][2] = {
  /* { male, female/neutral } */
  { "Sir",       "Dame"         }, /* Rank 1  */
  { "Lord",      "Lady"         }, /* Rank 2  */
  { "Baron",     "Baroness"     }, /* Rank 3  */
  { "Count",     "Countess"     }, /* Rank 4  */
  { "Marquis",   "Marquise"     }, /* Rank 5  */
  { "Duke",      "Duchess"      }, /* Rank 6  */
  { "Prince",    "Princess"     }, /* Rank 7  */
  { "Arch Duke", "Arch Duchess" }, /* Rank 8  */
  { "King",      "Queen"        }, /* Rank 9  */
  { "Emperor",   "Empress"      }  /* Rank 10+ */
};

static const long rank_thresholds[] = {
  RANK1,  RANK2,  RANK3,  RANK4,  RANK5,
  RANK6,  RANK7,  RANK8,  RANK9,  RANK10,
  RANK11, RANK12, RANK13, RANK14, RANK15,
  RANK16, RANK17, RANK18, RANK19, RANK20
};

#define NUM_RANK_TITLES ((int)(sizeof(rank_titles) / sizeof(rank_titles[0])))
#define NUM_RANKS       ((int)(sizeof(rank_thresholds) / sizeof(rank_thresholds[0])))

const char *rank_name(struct char_data *ch)
{
  int rank;

  if (IS_NPC(ch))
    return "";

  rank = GET_RANK(ch);
  if (rank <= 0)
    return "";
  if (rank > NUM_RANK_TITLES)
    rank = NUM_RANK_TITLES;

  return rank_titles[rank - 1][GET_SEX(ch) == SEX_MALE ? 0 : 1];
}

bool rank_display(struct char_data *ch, char *arg)
{
  GET_RANK(ch) = rank_level(ch, GET_TOTAL_EXP(ch));
  if (GET_RANK(ch) > 0)
  {
    sprintf(arg, "[R: %3d] ", GET_RANK(ch));
    return TRUE;
  }

  arg[0] = '\0';
  return FALSE;
}

void rank_exp(struct char_data *ch, long exp)
{
  int new_rank;

  if (IS_NPC(ch) || ch->points.exp < exp)
    return;

  GET_EXP(ch) -= exp;
  GET_TOTAL_EXP(ch) += exp;

  new_rank = rank_level(ch, GET_TOTAL_EXP(ch));
  if (new_rank > GET_RANK(ch))
  {
    GET_RANK(ch) = new_rank;
    GET_TRAINS(ch) += dice(1, MIN(10, GET_RANK(ch)));
  }

  if (GET_RANK(ch) > 0)
  {
    GET_COND(ch, THIRST) = -1;
    GET_COND(ch, HUNGER) = -1;
    GET_COND(ch, DRUNK) = -1;
  }
  if (GET_RANK(ch) >= 2)
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_TRUESIGHT))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_TRUESIGHT);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_TRUESIGHT);
  }
  if (GET_RANK(ch) >= 3 && !PLR_FLAGGED(ch, PLR_RANK_RECALL))
    SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_RECALL);

  if (GET_RANK(ch) >= 4 && !PLR_FLAGGED(ch, PLR_RANK_IDENTIFY))
    SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_IDENTIFY);

  if (GET_RANK(ch) >= 5 && !PLR_FLAGGED(ch, PLR_RANK_REGENS))
    SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_REGENS);

  if (GET_RANK(ch) >= 6 && !PLR_FLAGGED(ch, PLR_RANK_SPELLS))
    SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_SPELLS);

  if (GET_RANK(ch) >= 7 && !PLR_FLAGGED(ch, PLR_RANK_RESIST))
  {
    GET_RESISTS(ch, RESIST_UNARMED) += 10;
    GET_RESISTS(ch, RESIST_SLASH) += 10;
    GET_RESISTS(ch, RESIST_PIERCE) += 10;
    GET_RESISTS(ch, RESIST_BLUNT) += 10;
    GET_RESISTS(ch, RESIST_EXOTIC) += 10;
    GET_RESISTS(ch, RESIST_MAGIC) += 10;
    SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_RESIST);
  }
  if (GET_RANK(ch) >= 8)
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_SANC))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_SANC);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_SANC);
  }
  if (GET_RANK(ch) >= 9)
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_HASTE))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_HASTE);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_HASTE);

    if (!PLR_FLAGGED(ch, PLR_RANK_QUICKCAST))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_QUICKCAST);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_QUICKCAST);
  }
  if (GET_RANK(ch) >= 10)
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_FURY))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_FURY);
    if (!PLR_FLAGGED(ch, PLR_RANK_RELOC))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_RELOC);
  }

  save_char(ch);
}

int rank_level(struct char_data *ch, long total)
{
  long working = total - EXP_MAX_MORT;
  int rank = 0;
  int i;

  for (i = NUM_RANKS - 1; i >= 0; i--)
  {
    if (working >= rank_thresholds[i])
    {
      rank = i + 1;
      break;
    }
  }

  GET_RANK(ch) = rank;
  return rank;
}

long rank_remaining(struct char_data *ch, long total)
{
  long working = total - EXP_MAX_MORT;
  int i;

  for (i = 0; i < NUM_RANKS; i++)
  {
    if (working < rank_thresholds[i])
      return rank_thresholds[i] - working;
  }

  return 0;
}

ACMD(do_listrank)
{
  long lvl100 = 0;
  int i, l;

  for (l = 1; l <= LVL_MAX_MORTAL; l++)
    lvl100 += (long)level_exp(l);

  for (i = 0; i < NUM_RANKS; i++)
    send_to_char(ch, "Rank:[%2d]  Total Exp:[%25s]\n\r", i + 1, add_commas(rank_thresholds[i] + lvl100));
}

/* Metagaming */

int smeta_hitp_roll(struct char_data *ch)
{
  return con_app[GET_CON(ch)].meta_hp;
}

int meta_hitp_roll(struct char_data *ch)
{
  return dice(1, smeta_hitp_roll(ch));
}

long meta_hitp_exp(struct char_data *ch)
{
  static const int hitp_mult[NUM_CLASSES] = {
    [CLASS_WIZARD]  = 1250,
    [CLASS_PRIEST]  = 1250,
    [CLASS_ROGUE]   = 1000,
    [CLASS_FIGHTER] = 875,
    [CLASS_KNIGHT]      = 500,
    [CLASS_BARD]        = 1250,
    [CLASS_NECROMANCER] = 1250
  };
  int cls = GET_CLASS(ch);
  int mult = (cls >= 0 && cls < NUM_CLASSES) ? hitp_mult[cls] : 1000;

  return (long)GET_MAX_HIT(ch) * mult;
}

long meta_mana_exp(struct char_data *ch)
{
  static const int mana_mult[NUM_CLASSES] = {
    [CLASS_WIZARD]  = 500,
    [CLASS_PRIEST]  = 625,
    [CLASS_ROGUE]   = 1000,
    [CLASS_FIGHTER] = 1000,
    [CLASS_KNIGHT]      = 1000,
    [CLASS_BARD]        = 750,
    [CLASS_NECROMANCER] = 550
  };
  int cls = GET_CLASS(ch);
  int mult = (cls >= 0 && cls < NUM_CLASSES) ? mana_mult[cls] : 1000;

  return (long)GET_MAX_MANA(ch) * mult;
}

int smeta_mana_roll(struct char_data *ch)
{
  switch (GET_CLASS(ch))
  {
  case CLASS_PRIEST:
  case CLASS_KNIGHT:
  case CLASS_BARD:
    return wis_app[GET_WIS(ch)].meta_mana;
  default:
    return int_app[GET_INT(ch)].meta_mana;
  }
}

int meta_mana_roll(struct char_data *ch)
{
  return dice(1, smeta_mana_roll(ch));
}

void list_meta(struct char_data *ch)
{
  long hitp_exp = meta_hitp_exp(ch);
  long mana_exp = meta_mana_exp(ch);
  long move_exp = (long)GET_MAX_MOVE(ch) * 100;
  long s_meta_exp = (hitp_exp + mana_exp) * 2;

  send_to_char(ch, "\n\r");
  send_to_char(ch, "You have %s experience points.\n\r", add_commas(GET_EXP(ch)));
  send_to_char(ch, "You can metagame the following:\r\n\n\r");
  send_to_char(ch, "[1] Increase hitpoints:   %12s exp.\n\r", add_commas(hitp_exp));
  send_to_char(ch, "[2] Increase mana:        %12s exp.\n\r", add_commas(mana_exp));
  send_to_char(ch, "[3] Increase movement:    %12s exp.\n\r", add_commas(move_exp));
  send_to_char(ch, "\n\r\n");
  send_to_char(ch, "[4] Super Meta:           %12s exp.\n\r", add_commas(s_meta_exp));
  send_to_char(ch, "\n\r    Syntax: metagame <number>\n\r");
  send_to_char(ch, "\n\r    You may also 'train' to increase stats.\n\r");
}

ACMD(do_metagame)
{
  long hitp_exp, mana_exp, move_exp, s_meta_exp;
  int hroll, mroll;

  if (IS_NPC(ch))
    return;

  skip_spaces(&argument);

  if (!*argument)
  {
    list_meta(ch);
    rank_exp(ch, 0);
    return;
  }

  switch (atoi(argument))
  {
  case 1:
    hitp_exp = meta_hitp_exp(ch);
    if (GET_EXP(ch) < hitp_exp)
    {
      send_to_char(ch, "You need %s more experience points to metagame your HP.\n\r", add_commas(hitp_exp - GET_EXP(ch)));
      return;
    }
    hroll = meta_hitp_roll(ch);
    send_to_char(ch, "You metagame and increase your HP by %d!\n\r", hroll);
    GET_HIT(ch) += hroll;
    GET_MAX_HIT(ch) += hroll;
    rank_exp(ch, hitp_exp);
    return;

  case 2:
    mana_exp = meta_mana_exp(ch);
    if (GET_EXP(ch) < mana_exp)
    {
      send_to_char(ch, "You need %s more experience points to metagame your Mana.\n\r", add_commas(mana_exp - GET_EXP(ch)));
      return;
    }
    mroll = meta_mana_roll(ch);
    send_to_char(ch, "You metagame and increase your Mana by %d!\n\r", mroll);
    GET_MANA(ch) += mroll;
    GET_MAX_MANA(ch) += mroll;
    rank_exp(ch, mana_exp);
    return;

  case 3:
    move_exp = (long)GET_MAX_MOVE(ch) * 100;
    if (GET_EXP(ch) < move_exp)
    {
      send_to_char(ch, "You need %s more experience points to metagame your Move.\n\r", add_commas(move_exp - GET_EXP(ch)));
      return;
    }
    send_to_char(ch, "You metagame and increase your Move by %d!\n\r", 1000);
    GET_MOVE(ch) += 1000;
    GET_MAX_MOVE(ch) += 1000;
    rank_exp(ch, move_exp);
    return;

  case 4:
    s_meta_exp = (meta_hitp_exp(ch) + meta_mana_exp(ch)) * 2;
    if (GET_EXP(ch) < s_meta_exp)
    {
      send_to_char(ch, "You need %s more experience points in order to Super Meta!\n\r", add_commas(s_meta_exp - GET_EXP(ch)));
      return;
    }
    hroll = smeta_hitp_roll(ch);
    mroll = smeta_mana_roll(ch);
    send_to_char(ch, "Your superior metagame increases your Hitpoints by %d and Mana by %d!\n\r", hroll, mroll);
    GET_HIT(ch) += hroll;
    GET_MAX_HIT(ch) += hroll;
    GET_MANA(ch) += mroll;
    GET_MAX_MANA(ch) += mroll;
    rank_exp(ch, s_meta_exp);
    return;
  }
}

/* Stat & Regen Training */

static void train_ability(struct char_data *ch, sh_int *stat, int max_val, long cost, const char *label)
{
  if (*stat >= max_val)
  {
    send_to_char(ch, "You have completed the %s training.\n\r", label);
    return;
  }
  if (GET_EXP(ch) < cost)
  {
    send_to_char(ch, "You need %s more experience points to train your %s.\n\r", add_commas(cost - GET_EXP(ch)), label);
    return;
  }

  send_to_char(ch, "You train and increase your %s by 1!\n\r", label);
  (*stat)++;
  rank_exp(ch, cost);
}

static void train_counter(struct char_data *ch, int *counter, int max_val, long cost, const char *label, bool potency)
{
  if (*counter >= max_val)
  {
    if (potency)
      send_to_char(ch, "You have completed increasing the potency of your %s!\n\r", label);
    else
      send_to_char(ch, "You have completed %s training.\n\r", label);
    return;
  }
  if (GET_EXP(ch) < cost)
  {
    send_to_char(ch, "You need %s more experience points to train your %s.\n\r", add_commas(cost - GET_EXP(ch)), label);
    return;
  }

  if (potency)
    send_to_char(ch, "You train and increase the potency of your %s by 1!\n\r", label);
  else
    send_to_char(ch, "You train and increase your %s by 1!\n\r", label);
  (*counter)++;
  rank_exp(ch, cost);
}

void list_train(struct char_data *ch)
{
  if (IS_NPC(ch))
    return;

  if (GET_LEVEL(ch) < 100)
  {
    send_to_char(ch, "You must be level 100 in order to train\r\n");
    return;
  }

  send_to_char(ch, "\n\r");
  send_to_char(ch, "You have %s experience points.\n\r", add_commas(GET_EXP(ch)));
  send_to_char(ch, "You can train the following:\r\n\n\r");

  if (GET_REAL_STR(ch) < MAX_META_ATT + race_str(ch) + class_str(ch))
    send_to_char(ch, "[A] Permanently increase STR by 1:  %15s exp.\n\r", add_commas(STR_EXP(ch)));
  if (GET_REAL_INT(ch) < MAX_META_ATT + race_int(ch) + class_int(ch))
    send_to_char(ch, "[B] Permanently increase INT by 1:  %15s exp.\n\r", add_commas(INT_EXP(ch)));
  if (GET_REAL_WIS(ch) < MAX_META_ATT + race_wis(ch) + class_wis(ch))
    send_to_char(ch, "[C] Permanently increase WIS by 1:  %15s exp.\n\r", add_commas(WIS_EXP(ch)));
  if (GET_REAL_DEX(ch) < MAX_META_ATT + race_dex(ch) + class_dex(ch))
    send_to_char(ch, "[D] Permanently increase DEX by 1:  %15s exp.\n\r", add_commas(DEX_EXP(ch)));
  if (GET_REAL_CON(ch) < MAX_META_ATT + race_con(ch) + class_con(ch))
    send_to_char(ch, "[E] Permanently increase CON by 1:  %15s exp.\n\r", add_commas(CON_EXP(ch)));
  if (GET_REAL_LUCK(ch) < MAX_META_ATT + race_luck(ch) + class_luck(ch))
    send_to_char(ch, "[F] Permanently increase LUCK by 1: %15s exp.\n\r", add_commas(LUCK_EXP(ch)));

  if (GET_COMBAT_POWER_TRAINS(ch) < 100)
  {
    send_to_char(ch, "\n\r");
    send_to_char(ch, "[G] Increase Combat Power by 1:       %15s exp.\n\r", add_commas(CPOW_LO(ch)));
  }
  else if (GET_COMBAT_POWER_TRAINS(ch) < 200)
  {
    send_to_char(ch, "\n\r");
    send_to_char(ch, "[G] Increase Combat Power by 1:       %15s exp.\n\r", add_commas(CPOW_HI(ch)));
  }

  if (GET_SPELLS_AFFECTS_TRAINS(ch) < 100)
    send_to_char(ch, "[H] Increase Affect Spells by 1:      %15s exp.\n\r", add_commas(AFF_EXP(ch)));
  if (GET_SPELLS_DAMAGE_TRAINS(ch) < 100)
    send_to_char(ch, "[I] Increase Damage Spells by 1:      %15s exp.\n\r", add_commas(DAM_EXP(ch)));
  if (GET_SPELLS_HEALING_TRAINS(ch) < 100)
    send_to_char(ch, "[J] Increase Healing Spells by 1:     %15s exp.\n\r", add_commas(HEAL_EXP(ch)));
  if (GET_HITP_REGEN_TRAINS(ch) < 100)
    send_to_char(ch, "[K] Increase Hitpoint Regen by 1:     %15s exp.\n\r", add_commas(HITP_REGEN_EXP(ch)));
  if (GET_MANA_REGEN_TRAINS(ch) < 100)
    send_to_char(ch, "[L] Increase Mana Regen by 1:         %15s exp.\n\r", add_commas(MANA_REGEN_EXP(ch)));
  if (GET_MOVE_REGEN_TRAINS(ch) < 100)
    send_to_char(ch, "[M] Increase Move Regen by 1:         %15s exp.\n\r", add_commas(MOVE_REGEN_EXP(ch)));

  send_to_char(ch, "\n\r    Syntax: train <letter>\n\r");
  send_to_char(ch, "\n\r    You may also 'meta' to increase your hitpoints, mana and movement.\n\r");
}

ACMD(do_train)
{
  char arg[MAX_INPUT_LENGTH];

  if (IS_NPC(ch))
    return;

  one_argument(argument, arg);

  if (GET_LEVEL(ch) < 100)
  {
    send_to_char(ch, "You must be level 100 in order to train\r\n");
    return;
  }

  if (!*arg)
  {
    list_train(ch);
    rank_exp(ch, 0);
    return;
  }

  switch (LOWER(*arg))
  {
  case 'a':
    train_ability(ch, &GET_REAL_STR(ch), MAX_META_ATT + race_str(ch) + class_str(ch), STR_EXP(ch), "+STR");
    break;
  case 'b':
    train_ability(ch, &GET_REAL_INT(ch), MAX_META_ATT + race_int(ch) + class_int(ch), INT_EXP(ch), "+INT");
    break;
  case 'c':
    train_ability(ch, &GET_REAL_WIS(ch), MAX_META_ATT + race_wis(ch) + class_wis(ch), WIS_EXP(ch), "+WIS");
    break;
  case 'd':
    train_ability(ch, &GET_REAL_DEX(ch), MAX_META_ATT + race_dex(ch) + class_dex(ch), DEX_EXP(ch), "+DEX");
    break;
  case 'e':
    train_ability(ch, &GET_REAL_CON(ch), MAX_META_ATT + race_con(ch) + class_con(ch), CON_EXP(ch), "+CON");
    break;
  case 'f':
    train_ability(ch, &GET_REAL_LUCK(ch), MAX_META_ATT + race_luck(ch) + class_luck(ch), LUCK_EXP(ch), "+LUCK");
    break;
  case 'g':
    train_counter(ch, &GET_COMBAT_POWER_TRAINS(ch), 200,
                  GET_COMBAT_POWER_TRAINS(ch) < 100 ? CPOW_LO(ch) : CPOW_HI(ch),
                  "Combat Power", FALSE);
    break;
  case 'h':
    train_counter(ch, &GET_SPELLS_AFFECTS_TRAINS(ch), 100, AFF_EXP(ch), "Affect Spells", TRUE);
    break;
  case 'i':
    train_counter(ch, &GET_SPELLS_DAMAGE_TRAINS(ch), 100, DAM_EXP(ch), "Damage Spells", TRUE);
    break;
  case 'j':
    train_counter(ch, &GET_SPELLS_HEALING_TRAINS(ch), 100, HEAL_EXP(ch), "Healing Spells", TRUE);
    break;
  case 'k':
    train_counter(ch, &GET_HITP_REGEN_TRAINS(ch), 100, HITP_REGEN_EXP(ch), "Hitpoint Regeneration", TRUE);
    break;
  case 'l':
    train_counter(ch, &GET_MANA_REGEN_TRAINS(ch), 100, MANA_REGEN_EXP(ch), "Mana Regeneration", TRUE);
    break;
  case 'm':
    train_counter(ch, &GET_MOVE_REGEN_TRAINS(ch), 100, MOVE_REGEN_EXP(ch), "Movement Regeneration", TRUE);
    break;
  default:
    send_to_char(ch, "There is nothing like that to train!\n\r");
    break;
  }
}
