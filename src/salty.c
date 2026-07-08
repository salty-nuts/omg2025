/**************************************************************************
File: salty.c

Updated: 08 MAR 2020
Updated: 25 JUN 2021
Updated: 21 JUL 2021
Updated: 22 JUL 2021

**************************************************************************/

#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "interpreter.h"
#include "handler.h"
#include "db.h"
#include "spells.h"
#include "constants.h"
#include "act.h"
#include "screen.h"
#include "spec_procs.h"
#include "class.h"
#include "fight.h"
#include "modify.h"
#include "mud_event.h"
#include "salty.h"
#include "shop.h"
#include "dg_scripts.h"
/*
  Metagame cost

  Salty
  06 JAN 2019
*/
#define HITP_REGEN_EXP(ch) (GET_HITP_REGEN(ch) * 1000000)
#define MANA_REGEN_EXP(ch) (GET_MANA_REGEN(ch) * 1000000)
#define MOVE_REGEN_EXP(ch) (GET_MOVE_REGEN(ch) * 1000000)
#define AFF_EXP(ch) (GET_SPELLS_AFFECTS(ch) * 1000000)
#define DAM_EXP(ch) (GET_SPELLS_DAMAGE(ch) * 1000000)
#define HEAL_EXP(ch) (GET_SPELLS_HEALING(ch) * 1000000)
#define TRAIN_EXP (100000)

#define STR_EXP(ch) (GET_REAL_STR(ch) * 1000000)
#define INT_EXP(ch) (GET_REAL_INT(ch) * 1000000)
#define WIS_EXP(ch) (GET_REAL_WIS(ch) * 1000000)
#define DEX_EXP(ch) (GET_REAL_DEX(ch) * 1000000)
#define CON_EXP(ch) (GET_REAL_CON(ch) * 1000000)
#define LUCK_EXP(ch) (GET_REAL_LUCK(ch) * 1000000)
#define CPOW_EXP(ch) ((long)(GET_COMBAT_POWER(ch) + 1) * (long)10000000)
#define CPOW_LO(ch) ((long)(GET_COMBAT_POWER(ch) + 1) * (long)10000000)
#define CPOW_HI(ch) ((long)(GET_COMBAT_POWER(ch) + 1) * (long)100000000)

#define SINFO spell_info[spellnum]

void assign_wait(struct char_data *ch)
{
  if (IS_NPC(ch))
    return;

  if (IS_AFFECTED(ch, AFF_HASTE) || IS_AFFECTED(ch, AFF_RANK_HASTE))
    GET_WAIT_STATE(ch) = PULSE_VIOLENCE;
  else
    GET_WAIT_STATE(ch) = PULSE_VIOLENCE * 2;
}
ACMD(do_testxp)
{
  int level;
  long tnl = 0;
  long exp = 0;
  for (level = 1; level < 100; level++)
  {
    if (level < 10)
    {
      tnl = 10000 * level;
    }
    else if (level < 20)
    {
      tnl = 25000 * level;
    }
    else if (level < 30)
    {
      tnl = 50000 * level;
    }
    else if (level < 40)
    {
      tnl = 100000 * level;
    }
    else if (level < 50)
    {
      tnl = 250000 * level;
    }
    else
      tnl = 500000 * level;
    exp += tnl;
    send_to_char(ch, "To level from %d to %d needs %s exp\r\n", level, level + 1, add_commas(tnl));
  }
  send_to_char(ch, "Total exp for levels 1 to 100 is: %s\r\n", add_commas(exp));
}

ACMD(do_rent)
{
  send_to_char(ch, "There is no rent here, use 'quit' instead.\r\n");
  return;
}
ACMD(do_testgroup)
{
  char buf[MAX_INPUT_LENGTH], buf2[MAX_INPUT_LENGTH];
  struct char_data *victim1;
  struct char_data *victim2;

  two_arguments(argument, buf, buf2);

  if (!*buf)
    send_to_char(ch, "Who do you wish to test the group of?\r\n");

  if (!(victim1 = get_char_vis(ch, buf, NULL, FIND_CHAR_WORLD)))
    send_to_char(ch, "%s", CONFIG_NOPERSON);
  if (!(victim2 = get_char_vis(ch, buf2, NULL, FIND_CHAR_WORLD)))
    send_to_char(ch, "You need to specify a second person\r\n");
  else
  {
    send_to_char(ch, "Victim1 = %s, Victim2 = %s\r\n", GET_NAME(victim1), GET_NAME(victim2));
    if (GROUP(victim1) && GROUP(victim2))
    {
      if (GROUP_LEADER(GROUP(victim1)) == GROUP_LEADER(GROUP(victim2)))
        send_to_char(ch, "victim1 group leader is %s, victim2 group leader is %s.\r\n",
                     GET_NAME(GROUP_LEADER(GROUP(victim1))), GET_NAME(GROUP_LEADER(GROUP(victim2))));
      else
        send_to_char(ch, "victim1 and victim2 are not in the same group.\r\n");
    }
    else
      send_to_char(ch, "victim1 or victim2 are not in a group.\r\n");
    if (!GROUP(victim1) || !GROUP(victim2))
    {
      if (!GROUP(victim1))
        send_to_char(ch, "Victim1 is not in a group.\r\n");
      if (!GROUP(victim2))
        send_to_char(ch, "Victim2 is not in a group.\r\n");
    }
  }
}

const char *rank_name(struct char_data *ch)
{
  if (IS_NPC(ch))
    return "";
  if (GET_RANK(ch) >= 10)
    return NAME_RANK_10(ch);
  else if (GET_RANK(ch) == 9)
    return NAME_RANK_9(ch);
  else if (GET_RANK(ch) == 8)
    return NAME_RANK_8(ch);
  else if (GET_RANK(ch) == 7)
    return NAME_RANK_7(ch);
  else if (GET_RANK(ch) == 6)
    return NAME_RANK_6(ch);
  else if (GET_RANK(ch) == 5)
    return NAME_RANK_5(ch);
  else if (GET_RANK(ch) == 4)
    return NAME_RANK_4(ch);
  else if (GET_RANK(ch) == 3)
    return NAME_RANK_3(ch);
  else if (GET_RANK(ch) == 2)
    return NAME_RANK_2(ch);
  else if (GET_RANK(ch) == 1)
    return NAME_RANK_1(ch);
  else
    return "";
}

bool rank_display(struct char_data *ch, char *arg)
{
  char buf[MAX_STRING_LENGTH];
  GET_RANK(ch) = rank_level(ch, GET_TOTAL_EXP(ch));
  if (GET_RANK(ch) > 0)
  {
    sprintf(buf, "[R: %3d]", GET_RANK(ch));
    strcat(buf, " ");
    strcpy(arg, buf);
    return TRUE;
  }
  else
    strcpy(arg, "");
  return FALSE;
}
/*
 * Rewrite of rank_exp()
   Salty
   08 JAN 2019
 */
void rank_exp(struct char_data *ch, long exp)
{
  if (IS_NPC(ch))
    return;
  if (ch->points.exp < exp)
    return;

  GET_EXP(ch) -= exp;
  GET_TOTAL_EXP(ch) += exp;

  if (rank_level(ch, GET_TOTAL_EXP(ch)) > GET_RANK(ch))
  {
    GET_RANK(ch) = rank_level(ch, GET_TOTAL_EXP(ch));
    GET_TRAINS(ch) += dice(1, MIN(10, GET_RANK(ch)));
  }
  if (GET_RANK(ch) > 0) /* This is good */
  {
    GET_COND(ch, THIRST) = -1;
    GET_COND(ch, HUNGER) = -1;
    GET_COND(ch, DRUNK) = -1;
  }
  if (GET_RANK(ch) >= 2) /* Fixed */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_TRUESIGHT))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_TRUESIGHT);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_TRUESIGHT);
  }
  if (GET_RANK(ch) >= 3) /* Fixed */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_RECALL))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_RECALL);
  }

  if (GET_RANK(ch) >= 4) /* Fixed */
    if (!PLR_FLAGGED(ch, PLR_RANK_IDENTIFY))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_IDENTIFY);

  if (GET_RANK(ch) >= 5) /* Fixed */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_REGENS))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_REGENS);
  }
  if (GET_RANK(ch) >= 6) /* Fixed */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_SPELLS))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_SPELLS);
  }
  if (GET_RANK(ch) >= 7) /* Fix this */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_RESIST))
    {
      GET_RESISTS(ch, RESIST_UNARMED) += 10;
      GET_RESISTS(ch, RESIST_SLASH) += 10;
      GET_RESISTS(ch, RESIST_PIERCE) += 10;
      GET_RESISTS(ch, RESIST_BLUNT) += 10;
      GET_RESISTS(ch, RESIST_EXOTIC) += 10;
      GET_RESISTS(ch, RESIST_MAGIC) += 10;
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_RESIST);
    }
  }
  if (GET_RANK(ch) >= 8) /* This is good */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_SANC))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_SANC);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_SANC);
  }
  if (GET_RANK(ch) >= 9) /* This is good */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_HASTE))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_HASTE);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_HASTE);

    if (/* IS_WIZARD(ch) &&  */ !PLR_FLAGGED(ch, PLR_RANK_QUICKCAST))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_QUICKCAST);
    else
      SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_QUICKCAST);
  }
  if (GET_RANK(ch) >= 10) /* This may be ok */
  {
    if (!PLR_FLAGGED(ch, PLR_RANK_FURY))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_FURY);

    if (!PLR_FLAGGED(ch, PLR_RANK_RELOC))
      SET_BIT_AR(PLR_FLAGS(ch), PLR_RANK_RELOC);
  }
  save_char(ch);
}

#define EXP_MAX_MORT 364750000

/*
 * Here we figure out the ranks
 * Salty
 * 21 NOV 2019
 *
 */
int rank_level(struct char_data *ch, long total)
{
  int rank;
  if (total - EXP_MAX_MORT >= RANK20)
    rank = 20;
  else if (total - EXP_MAX_MORT >= RANK19)
    rank = 19;
  else if (total - EXP_MAX_MORT >= RANK18)
    rank = 18;
  else if (total - EXP_MAX_MORT >= RANK17)
    rank = 17;
  else if (total - EXP_MAX_MORT >= RANK16)
    rank = 16;
  else if (total - EXP_MAX_MORT >= RANK15)
    rank = 15;
  else if (total - EXP_MAX_MORT >= RANK14)
    rank = 14;
  else if (total - EXP_MAX_MORT >= RANK13)
    rank = 13;
  else if (total - EXP_MAX_MORT >= RANK12)
    rank = 12;
  else if (total - EXP_MAX_MORT >= RANK11)
    rank = 11;
  else if (total - EXP_MAX_MORT >= RANK10)
    rank = 10;
  else if (total - EXP_MAX_MORT >= RANK9)
    rank = 9;
  else if (total - EXP_MAX_MORT >= RANK8)
    rank = 8;
  else if (total - EXP_MAX_MORT >= RANK7)
    rank = 7;
  else if (total - EXP_MAX_MORT >= RANK6)
    rank = 6;
  else if (total - EXP_MAX_MORT >= RANK5)
    rank = 5;
  else if (total - EXP_MAX_MORT >= RANK4)
    rank = 4;
  else if (total - EXP_MAX_MORT >= RANK3)
    rank = 3;
  else if (total - EXP_MAX_MORT >= RANK2)
    rank = 2;
  else if (total - EXP_MAX_MORT >= RANK1)
    rank = 1;
  else
    rank = 0; // Corrected to else, as the last condition.

  GET_RANK(ch) = rank;
  return (rank);
}

long rank_remaining(struct char_data *ch, long total)
{
  long working = total - EXP_MAX_MORT;
  long need = 0;

  if (working < RANK1)
    need = RANK1 - working;
  else if (working < RANK2)
    need = RANK2 - working;
  else if (working < RANK3)
    need = RANK3 - working;
  else if (working < RANK4)
    need = RANK4 - working;
  else if (working < RANK5)
    need = RANK5 - working;
  else if (working < RANK6)
    need = RANK6 - working;
  else if (working < RANK7)
    need = RANK7 - working;
  else if (working < RANK8)
    need = RANK8 - working;
  else if (working < RANK9)
    need = RANK9 - working;
  else if (working < RANK10)
    need = RANK10 - working;
  else if (working < RANK11)
    need = RANK11 - working;
  else if (working < RANK12)
    need = RANK12 - working;
  else if (working < RANK13)
    need = RANK13 - working;
  else if (working < RANK14)
    need = RANK14 - working;
  else if (working < RANK15)
    need = RANK15 - working;
  else if (working < RANK16)
    need = RANK16 - working;
  else if (working < RANK17)
    need = RANK17 - working;
  else if (working < RANK18)
    need = RANK18 - working;
  else if (working < RANK19)
    need = RANK19 - working;
  else if (working < RANK20)
    need = RANK20 - working;
  else
    need = 0; // If working >= RANK20, no need is required

  return (need);
}
ACMD(do_listrank)
{
  long lvl100 = 0;
  long rank_cost = RANK1;
  int i = 1;
  int l;

  for (l = 1; l < LVL_MAX_MORTAL + 1; l++)
    lvl100 += (long)level_exp(l);

  while (i <= 20)
  {
    send_to_char(ch, "Rank:[%2d]  Total Exp:[%25s]\n\r", i, add_commas(rank_cost + lvl100));
    rank_cost *= 2;
    i++;
  }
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

int smeta_hitp_roll(struct char_data *ch)
{
  int hroll;
  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    hroll = con_app[GET_CON(ch)].meta_hp;
    break;
  case CLASS_PRIEST:
    hroll = con_app[GET_CON(ch)].meta_hp;
    break;
  case CLASS_ROGUE:
    hroll = con_app[GET_CON(ch)].meta_hp;
    break;
  case CLASS_FIGHTER:
    hroll = con_app[GET_CON(ch)].meta_hp;
    break;
  case CLASS_KNIGHT:
    hroll = con_app[GET_CON(ch)].meta_hp;
    break;
  case CLASS_BARD:
    hroll = con_app[GET_CON(ch)].meta_hp;
    break;
  default:
    hroll = con_app[GET_CON(ch)].meta_hp;
    break;
  }
  return hroll;
}
int meta_hitp_roll(struct char_data *ch)
{
  int hroll;
  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    hroll = dice(1, con_app[GET_CON(ch)].meta_hp);
    break;
  case CLASS_PRIEST:
    hroll = dice(1, con_app[GET_CON(ch)].meta_hp);
    break;
  case CLASS_ROGUE:
    hroll = dice(1, con_app[GET_CON(ch)].meta_hp);
    break;
  case CLASS_FIGHTER:
    hroll = dice(1, con_app[GET_CON(ch)].meta_hp);
    break;
  case CLASS_KNIGHT:
    hroll = dice(1, con_app[GET_CON(ch)].meta_hp);
    break;
  case CLASS_BARD:
    hroll = dice(1, con_app[GET_CON(ch)].meta_hp);
    break;
  default:
    hroll = dice(1, con_app[GET_CON(ch)].meta_hp);
    break;
  }
  return hroll;
}
long meta_hitp_exp(struct char_data *ch)
{
  long hitp_exp;
  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    hitp_exp = (long)GET_MAX_HIT(ch) * 1250;
    break;
  case CLASS_PRIEST:
    hitp_exp = (long)GET_MAX_HIT(ch) * 1250;
    break;
  case CLASS_ROGUE:
    hitp_exp = (long)GET_MAX_HIT(ch) * 1000;
    break;
  case CLASS_FIGHTER:
    hitp_exp = (long)GET_MAX_HIT(ch) * 875;
    break;
  case CLASS_KNIGHT:
    hitp_exp = (long)GET_MAX_HIT(ch) * 500;
    break;
  case CLASS_BARD:
    hitp_exp = (long)GET_MAX_HIT(ch) * 1250;
    break;
  default:
    hitp_exp = (long)GET_MAX_HIT(ch) * 1000;
    break;
  }
  return hitp_exp;
}
long meta_mana_exp(struct char_data *ch)
{
  long mana_exp;
  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    mana_exp = (long)GET_MAX_MANA(ch) * 500;
    break;
  case CLASS_PRIEST:
    mana_exp = (long)GET_MAX_MANA(ch) * 625;
    break;
  case CLASS_ROGUE:
    mana_exp = (long)GET_MAX_MANA(ch) * 1000;
    break;
  case CLASS_FIGHTER:
    mana_exp = (long)GET_MAX_MANA(ch) * 1000;
    break;
  case CLASS_KNIGHT:
    mana_exp = (long)GET_MAX_MANA(ch) * 1000;
    break;
  case CLASS_BARD:
    mana_exp = (long)GET_MAX_MANA(ch) * 750;
    break;
  default:
    mana_exp = (long)GET_MAX_MANA(ch) * 1000;
    break;
  }
  return mana_exp;
}
int meta_mana_roll(struct char_data *ch)
{
  int mroll;
  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    mroll = dice(1, int_app[GET_INT(ch)].meta_mana);
    break;
  case CLASS_PRIEST:
    mroll = dice(1, int_app[GET_WIS(ch)].meta_mana);
    break;
  case CLASS_ROGUE:
    mroll = dice(1, int_app[GET_INT(ch)].meta_mana);
    break;
  case CLASS_FIGHTER:
    mroll = dice(1, int_app[GET_INT(ch)].meta_mana);
    break;
  case CLASS_KNIGHT:
    mroll = dice(1, int_app[GET_WIS(ch)].meta_mana);
    break;
  case CLASS_BARD:
    mroll = dice(1, int_app[GET_WIS(ch)].meta_mana);
    break;
  default:
    mroll = dice(1, int_app[GET_INT(ch)].meta_mana);
    break;
  }
  return mroll;
}
int smeta_mana_roll(struct char_data *ch)
{
  int smroll;
  switch (GET_CLASS(ch))
  {
  case CLASS_WIZARD:
    smroll = int_app[GET_INT(ch)].meta_mana;
    break;
  case CLASS_PRIEST:
    smroll = int_app[GET_WIS(ch)].meta_mana;
    break;
  case CLASS_ROGUE:
    smroll = int_app[GET_INT(ch)].meta_mana;
    break;
  case CLASS_FIGHTER:
    smroll = int_app[GET_INT(ch)].meta_mana;
    break;
  case CLASS_KNIGHT:
    smroll = int_app[GET_WIS(ch)].meta_mana;
    break;
  case CLASS_BARD:
    smroll = int_app[GET_WIS(ch)].meta_mana;
    break;
  default:
    smroll = int_app[GET_INT(ch)].meta_mana;
    break;
  }
  return smroll;
}

ACMD(do_metagame)
{

  int hroll = meta_hitp_roll(ch);
  int mroll = meta_mana_roll(ch);
  long hitp_exp = meta_hitp_exp(ch);
  long mana_exp = meta_mana_exp(ch);

  int mvroll = 1000;
  long move_exp = (long)GET_MAX_MOVE(ch) * 100;

  long s_meta_exp = (hitp_exp + mana_exp) * 2;

  int arg = 0;

  skip_spaces(&argument);

  if (!*argument)
  {
    list_meta(ch);
    rank_exp(ch, 0);
    return;
  }
  arg = atoi(argument);

  switch (arg)
  {
  case 1:
  {
    if (GET_EXP(ch) < hitp_exp)
    {
      send_to_char(ch, "You need %s more experience points to metagame your HP.\n\r", add_commas(hitp_exp - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You metagame and increase your HP by %d!\n\r", hroll);
      GET_HIT(ch) += hroll;
      GET_MAX_HIT(ch) += hroll;
      rank_exp(ch, hitp_exp);
      return;
    }
  }
  case 2:
  {
    if (GET_EXP(ch) < mana_exp)
    {
      send_to_char(ch, "You need %s more experience points to metagame your Mana.\n\r", add_commas(mana_exp - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You metagame and increase your Mana by %d!\n\r", mroll);
      GET_MANA(ch) += mroll;
      GET_MAX_MANA(ch) += mroll;
      rank_exp(ch, mana_exp);
      return;
    }
  }
  case 3:
  {
    if (GET_EXP(ch) < move_exp)
    {
      send_to_char(ch, "You need %s more experience points to metagame your Move.\n\r", add_commas(move_exp - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You metagame and increase your Move by %d!\n\r", mvroll);
      GET_MOVE(ch) += mvroll;
      GET_MAX_MOVE(ch) += mvroll;
      rank_exp(ch, move_exp);
      return;
    }
  }
  case 4:
  {
    hroll = smeta_hitp_roll(ch);
    mroll = smeta_mana_roll(ch);
    if (GET_EXP(ch) < s_meta_exp)
    {
      send_to_char(ch, "You need %s more experience points in order to Super Meta!\n\r", add_commas(s_meta_exp - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "Your superior metagame increases your Hitpoints by %d and Mana by %d!\n\r", hroll, mroll);
      GET_HIT(ch) += hroll;
      GET_MAX_HIT(ch) += hroll;
      GET_MANA(ch) += mroll;
      GET_MAX_MANA(ch) += mroll;
      rank_exp(ch, s_meta_exp);
      return;
    }
  }
  }
  return;
}

void list_train(struct char_data *ch)
{
  if (GET_LEVEL(ch) < 100)
  {
    send_to_char(ch, "You must be level 100 in order to train\r\n");
    return;
  }
  send_to_char(ch, "\n\r");
  send_to_char(ch, "You have %s experience points.\n\r", add_commas(GET_EXP(ch)));
  send_to_char(ch, "You can train the following:\r\n\n\r");

  if (
      (GET_REAL_STR(ch) < MAX_META_ATT + race_str(ch) + class_str(ch)) ||
      (GET_REAL_INT(ch) < MAX_META_ATT + race_int(ch) + class_int(ch)) ||
      (GET_REAL_WIS(ch) < MAX_META_ATT + race_wis(ch) + class_wis(ch)) ||
      (GET_REAL_DEX(ch) < MAX_META_ATT + race_dex(ch) + class_dex(ch)) ||
      (GET_REAL_CON(ch) < MAX_META_ATT + race_con(ch) + class_con(ch)) ||
      (GET_REAL_LUCK(ch) < MAX_META_ATT + race_luck(ch) + class_luck(ch)))
  {
    if (GET_REAL_STR(ch) < MAX_META_ATT + race_str(ch) + class_str(ch))
      send_to_char(ch, "[A] Permanenly increase STR by 1:   %15s exp.\n\r", add_commas(STR_EXP(ch)));
    if (GET_REAL_INT(ch) < MAX_META_ATT + race_int(ch) + class_int(ch))
      send_to_char(ch, "[B] Permanenly increase INT by 1:   %15s exp.\n\r", add_commas(INT_EXP(ch)));
    if (GET_REAL_WIS(ch) < MAX_META_ATT + race_wis(ch) + class_wis(ch))
      send_to_char(ch, "[C] Permanenly increase WIS by 1:   %15s exp.\n\r", add_commas(WIS_EXP(ch)));
    if (GET_REAL_DEX(ch) < MAX_META_ATT + race_dex(ch) + class_dex(ch))
      send_to_char(ch, "[D] Permanenly increase DEX by 1:   %15s exp.\n\r", add_commas(DEX_EXP(ch)));
    if (GET_REAL_CON(ch) < MAX_META_ATT + race_con(ch) + class_con(ch))
      send_to_char(ch, "[E] Permanenly increase CON by 1:   %15s exp.\n\r", add_commas(CON_EXP(ch)));
    if (GET_REAL_LUCK(ch) < MAX_META_ATT + race_luck(ch) + class_luck(ch))
      send_to_char(ch, "[F] Permanenly increase LUCK by 1:  %15s exp.\n\r", add_commas(LUCK_EXP(ch)));
  }
  /*   if (GET_COMBAT_POWER(ch) < 100)
    {
      send_to_char(ch, "\n\r");
      send_to_char(ch, "[G] Increase Combat Power by 1:       %15s exp.\n\r", add_commas(CPOW_EXP(ch)));
    }
   */
  if (GET_COMBAT_POWER(ch) < 100)
  {
    send_to_char(ch, "\n\r");
    send_to_char(ch, "[G] Increase Combat Power by 1:       %15s exp.\n\r", add_commas(CPOW_LO(ch)));
  }
  else if (GET_COMBAT_POWER(ch) >= 100 && GET_COMBAT_POWER(ch) < 200)
  {
    send_to_char(ch, "\n\r");
    send_to_char(ch, "[G] Increase Combat Power by 1:       %15s exp.\n\r", add_commas(CPOW_HI(ch)));
  }
  if (GET_SPELLS_AFFECTS(ch) < 100)
    send_to_char(ch, "[H] Increase Affect Spells by 1:      %15s exp.\n\r", add_commas(AFF_EXP(ch)));
  if (GET_SPELLS_DAMAGE(ch) < 100)
    send_to_char(ch, "[I] Increase Damage Spells by 1:      %15s exp.\n\r", add_commas(DAM_EXP(ch)));
  if (GET_SPELLS_HEALING(ch) < 100)
    send_to_char(ch, "[J] Increase Healing Spells by 1:     %15s exp.\n\r", add_commas(HEAL_EXP(ch)));
  if (GET_HITP_REGEN(ch) < 100)
    send_to_char(ch, "[K] Increase Hitpoint Regen by 1:     %15s exp.\n\r", add_commas(HITP_REGEN_EXP(ch)));
  if (GET_MANA_REGEN(ch) < 100)
    send_to_char(ch, "[L] Increase Mana Regen by 1:         %15s exp.\n\r", add_commas(MANA_REGEN_EXP(ch)));
  if (GET_MOVE_REGEN(ch) < 100)
    send_to_char(ch, "[M] Increase Move Regen by 1:         %15s exp.\n\r", add_commas(MOVE_REGEN_EXP(ch)));

  send_to_char(ch, "\n\r    Syntax: train <number>\n\r");
  send_to_char(ch, "\n\r    You may also 'meta' to increase your hitpoints, mana and movement.\n\r");
}
ACMD(do_train)
{
  char arg[MAX_INPUT_LENGTH];
  int inc = 1;
  one_argument(argument, arg);

  if (GET_LEVEL(ch) < 100)
  {
    send_to_char(ch, "You must be level 100 in order to train\r\n");
    return;
  }
  if (!*argument)
  {
    list_train(ch);
    rank_exp(ch, 0);
    return;
  }
  if (!*argument)
  {
    list_train(ch);
    rank_exp(ch, 0);
    return;
  }
  switch (*arg)
  {
  case 'A':
  case 'a':
  {
    if (GET_REAL_STR(ch) >= MAX_META_ATT + race_str(ch) + class_str(ch))
    {
      send_to_char(ch, "You have completed the +STR training.\n\r");
      return;
    }
    if (GET_EXP(ch) < STR_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your +STR.\n\r", add_commas(STR_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase your +STR by %d!\n\r", inc);
      GET_REAL_STR(ch) += inc;
      rank_exp(ch, STR_EXP(ch));
      return;
    }
  }
  case 'B':
  case 'b':
  {
    if (GET_REAL_INT(ch) >= MAX_META_ATT + race_int(ch) + class_int(ch))
    {
      send_to_char(ch, "You have completed the +INT training.\n\r");
      return;
    }
    if (GET_EXP(ch) < INT_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your +INT.\n\r", add_commas(INT_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase your +INT by %d!\n\r", inc);
      GET_REAL_INT(ch) += inc;
      rank_exp(ch, INT_EXP(ch));
      return;
    }
  }
  case 'C':
  case 'c':
  {
    if (GET_REAL_WIS(ch) >= MAX_META_ATT + race_wis(ch) + class_wis(ch))
    {
      send_to_char(ch, "You have completed the +WIS training.\n\r");
      return;
    }
    if (GET_EXP(ch) < WIS_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your +WIS.\n\r", add_commas(WIS_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase your +WIS by %d!\n\r", inc);
      GET_REAL_WIS(ch) += inc;
      rank_exp(ch, WIS_EXP(ch));
      return;
    }
  }
  case 'D':
  case 'd':
  {
    if (GET_REAL_DEX(ch) >= MAX_META_ATT + race_dex(ch) + class_dex(ch))
    {
      send_to_char(ch, "You have completed the +DEX training.\n\r");
      return;
    }
    if (GET_EXP(ch) < DEX_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your +DEX.\n\r", add_commas(DEX_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase your +DEX by %d!\n\r", inc);
      GET_REAL_DEX(ch) += inc;
      rank_exp(ch, DEX_EXP(ch));
      return;
    }
  }
  case 'E':
  case 'e':
  {
    if (GET_REAL_CON(ch) >= MAX_META_ATT + race_con(ch) + class_con(ch))
    {
      send_to_char(ch, "You have completed the +CON training.\n\r");
      return;
    }
    if (GET_EXP(ch) < CON_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your +CON.\n\r", add_commas(CON_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase your +CON by %d!\n\r", inc);
      GET_REAL_CON(ch) += inc;
      rank_exp(ch, CON_EXP(ch));
      return;
    }
  }
  case 'F':
  case 'f':
  {
    if (GET_REAL_LUCK(ch) >= MAX_META_ATT + race_luck(ch) + class_luck(ch))
    {
      send_to_char(ch, "You have completed the +LUCK training.\n\r");
      return;
    }
    if (GET_EXP(ch) < LUCK_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your +LUCK.\n\r", add_commas(LUCK_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase your +LUCK by %d!\n\r", inc);
      GET_REAL_LUCK(ch) += inc;
      rank_exp(ch, LUCK_EXP(ch));
      return;
    }
  }
  case 'g':
  case 'G':
  {
    /*     if (GET_COMBAT_POWER(ch) > 99)
        {
          send_to_char(ch, "You have completed Combat Power training.\n\r");
          return;
        }
        if (GET_EXP(ch) < CPOW_EXP(ch))
        {
          send_to_char(ch, "You need %s more experience points to train your Combat Power.\n\r", add_commas(CPOW_EXP(ch) - GET_EXP(ch)));
          return;
        }
        else
        {
          send_to_char(ch, "You train and increase your Combat Power by %d!\n\r", inc);
          GET_COMBAT_POWER(ch) += inc;
          rank_exp(ch, CPOW_EXP(ch));
          return;
        } */
    if (GET_COMBAT_POWER(ch) > 199)
    {
      send_to_char(ch, "You have completed Combat Power training.\n\r");
      return;
    }
    if (GET_COMBAT_POWER(ch) < 100)
    {
      if (GET_EXP(ch) < CPOW_LO(ch))
      {
        send_to_char(ch, "You need %s more experience points to train your Combat Power.\n\r", add_commas(CPOW_LO(ch) - GET_EXP(ch)));
        return;
      }
      else
      {
        send_to_char(ch, "You train and increase your Combat Power by %d!\n\r", inc);
        GET_COMBAT_POWER(ch) += inc;
        rank_exp(ch, CPOW_LO(ch));
        return;
      }
    }
    else
    {
      if (GET_EXP(ch) < CPOW_HI(ch))
      {
        send_to_char(ch, "You need %s more experience points to train your Combat Power.\n\r", add_commas(CPOW_HI(ch) - GET_EXP(ch)));
        return;
      }
      else
      {
        send_to_char(ch, "You train and increase your Combat Power by %d!\n\r", inc);
        GET_COMBAT_POWER(ch) += inc;
        rank_exp(ch, CPOW_HI(ch));
        return;
      }
    }
    /*     if (GET_EXP(ch) < CPOW_EXP(ch))
        {
          send_to_char(ch, "You need %s more experience points to train your Combat Power.\n\r", add_commas(CPOW_EXP(ch) - GET_EXP(ch)));
          return;
        }
        else
        {
          send_to_char(ch, "You train and increase your Combat Power by %d!\n\r", inc);
          GET_COMBAT_POWER(ch) += inc;
          rank_exp(ch, CPOW_EXP(ch));
          return;
        } */
  }
  case 'H':
  case 'h':
  {
    if (GET_SPELLS_AFFECTS(ch) > 100)
    {
      send_to_char(ch, "You have completed increasing the potency of your Affect Spells!\n\r");
      return;
    }
    if (GET_EXP(ch) < AFF_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your Affect Spells.\n\r", add_commas(AFF_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase the potency of your Affect Spells by %d!\n\r", inc);
      GET_SPELLS_AFFECTS(ch) += inc;
      rank_exp(ch, AFF_EXP(ch));
      return;
    }
  }
  case 'i':
  case 'I':
  {
    if (GET_SPELLS_DAMAGE(ch) > 100)
    {
      send_to_char(ch, "You have completed increasing the potency of your Damage Spells!\n\r");
      return;
    }
    if (GET_EXP(ch) < DAM_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your Damage Spells.\n\r", add_commas(DAM_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase the potency of your Damage Spells by %d!\n\r", inc);
      GET_SPELLS_DAMAGE(ch) += inc;
      rank_exp(ch, DAM_EXP(ch));
      return;
    }
  }
  case 'j':
  case 'J':
  {
    if (GET_SPELLS_HEALING(ch) > 100)
    {
      send_to_char(ch, "You have completed increasing the potency of your Healing Spells!\n\r");
      return;
    }
    if (GET_EXP(ch) < HEAL_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your Healing Spells.\n\r", add_commas(HEAL_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase the potency of your Healing Spells by %d!\n\r", inc);
      GET_SPELLS_HEALING(ch) += inc;
      rank_exp(ch, HEAL_EXP(ch));
      return;
    }
  }
  case 'k':
  case 'K':
  {
    if (GET_HITP_REGEN(ch) > 100)
    {
      send_to_char(ch, "You have completed increasing the potency of your Hitpoint Regeneration!\n\r");
      return;
    }
    if (GET_EXP(ch) < HITP_REGEN_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your Hitpoint Regeneration!\n\r", add_commas(HITP_REGEN_EXP(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase the potency of your Hitpoint Regeneration by %d!\n\r", inc);
      GET_HITP_REGEN(ch) += inc;
      rank_exp(ch, HITP_REGEN_EXP(ch));
      return;
    }
  }
  case 'l':
  case 'L':
  {
    if (GET_MANA_REGEN(ch) > 100)
    {
      send_to_char(ch, "You have completed increasing the potency of your Mana Regeneration!\n\r");
      return;
    }
    if (GET_EXP(ch) < MANA_REGEN_EXP(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your Mana Regeneration!\n\r", add_commas(GET_MANA_REGEN(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase the potency of your Mana Regeneration by %d!\n\r", inc);
      GET_MANA_REGEN(ch) += inc;
      rank_exp(ch, GET_MANA_REGEN(ch));
      return;
    }
  }
  case 'm':
  case 'M':
  {
    if (GET_MOVE_REGEN(ch) > 100)
    {
      send_to_char(ch, "You have completed increasing the potency of your Movement Regeneration!\n\r");
      return;
    }
    if (GET_EXP(ch) < GET_MOVE_REGEN(ch))
    {
      send_to_char(ch, "You need %s more experience points to train your Movement Regeneration!\n\r", add_commas(GET_MOVE_REGEN(ch) - GET_EXP(ch)));
      return;
    }
    else
    {
      send_to_char(ch, "You train and increase the potency of your Movement Regeneration by %d!\n\r", inc);
      GET_MOVE_REGEN(ch) += inc;
      rank_exp(ch, GET_MOVE_REGEN(ch));
      return;
    }
  }
  default:
  {
    send_to_char(ch, "There is nothing like that to train!\n\r");
    return;
  }
  }

  return;
}
/*
  Salty
  06 JAN 2019
*/
ACMD(do_stalk)
{
  char buf[MAX_STRING_LENGTH];
  struct char_data *victim;
  int location;

  one_argument(argument, buf);

  if (rand_number(0, 101) >= GET_SKILL(ch, SKILL_STALK))
  {
    return;
    check_improve(ch, SKILL_STALK, FALSE);
  }
  if (!*buf)
    send_to_char(ch, "Who do you wish to stalk?\n\r");
  else if (!(victim = get_char_vis(ch, buf, NULL, FIND_CHAR_WORLD)))
    send_to_char(ch, "%s", CONFIG_NOPERSON);
  else
  {
    location = IN_ROOM(victim);
    if (GET_LEVEL(victim) > GET_LEVEL(ch))
    {
      send_to_char(ch, "Don't even think about it.\n\r");
      return;
    }
    if (IS_NPC(victim))
    {
      send_to_char(ch, "You cannot stalk NPC, try track instead.\n\r");
      return;
    }
    if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PRIVATE))
    {

      send_to_char(ch, "Something about this room prevents you from leaving!\r\n");
      return;
    }
    // Rooms we cannot relocate to
    if (ROOM_FLAGGED(location, ROOM_PRIVATE) || ROOM_FLAGGED(location, ROOM_TUNNEL) ||
        ROOM_FLAGGED(location, ROOM_GODROOM) || ROOM_FLAGGED(location, ROOM_NOTRACK) || ROOM_FLAGGED(location, ROOM_PURGATORY))
    {
      send_to_char(ch, "Something prevents you from reaching that player!\r\n");
      return;
    }
    act("$n hurries off..", true, ch, 0, 0, TO_ROOM);

    char_from_room(ch);
    char_to_room(ch, location);

    act("$n enters the room..", true, ch, 0, 0, TO_ROOM);
    send_to_char(ch, "You slide up next to %s!\n\r", GET_NAME(victim));
    look_at_room(ch, 0);
  }
}

ACMD(do_stance)
{
  if (IS_NPC(ch))
    return;
  char arg[MAX_INPUT_LENGTH];
  one_argument(argument, arg);

  if (!*arg)
  {
    send_to_char(ch, "Usage: stance <type>\n\r");
    send_to_char(ch, "Types: offense / defense / none\r\n");
    return;
  }
  if (is_abbrev(arg, "offense"))
  {
    if (!GET_SKILL(ch, SKILL_OFFENSIVE_STANCE))
    {
      send_to_char(ch, "You don't have any skill in offensive stance.");
      return;
    }
    if (!AFF_FLAGGED(ch, AFF_OFFENSE))
    {
      REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_DEFENSE);
      SET_BIT_AR(AFF_FLAGS(ch), AFF_OFFENSE);
      send_to_char(ch, "You shift into an offensive fighting stance!\n\r");
    }
    else if (AFF_FLAGGED(ch, AFF_OFFENSE))
    {
      act("You are already in an offensive fighting stance.", true, ch, 0, 0, TO_CHAR);
      return;
    }
    save_char(ch);
  }
  else if (is_abbrev(arg, "defense"))
  {
    if (!GET_SKILL(ch, SKILL_DEFENSIVE_STANCE))
    {
      send_to_char(ch, "You don't have any skill in defensive stance.");
      return;
    }

    if (!AFF_FLAGGED(ch, AFF_DEFENSE))
    {
      REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_OFFENSE);
      SET_BIT_AR(AFF_FLAGS(ch), AFF_DEFENSE);
      send_to_char(ch, "You shift into an defensive fighting stance!\n\r");
    }
    else if (AFF_FLAGGED(ch, AFF_DEFENSE))
    {
      act("You are already in a defensive fighting stance.", true, ch, 0, 0, TO_CHAR);
      return;
    }
    save_char(ch);
  }
  else if (is_abbrev(arg, "none"))
  {
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_OFFENSE);
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_DEFENSE);
    send_to_char(ch, "You relax from all fighting stances.\n\r");
    act("$n relaxes from $s fighting stance.", true, ch, 0, 0, TO_ROOM);
    save_char(ch);
  }
}

ACMD(do_chant)
{
  struct char_data *groupie;
  struct affected_type *af;
  char arg[MAX_INPUT_LENGTH];
  one_argument(argument, arg);

  if (IS_NPC(ch))
    return;
  else
  {
    send_to_char(ch, "This skill is being reworked.\r\n");
    send_to_char(ch, "harmony has been moved to the song: suite of seraphim\r\n");
    send_to_char(ch, "dissonance has been moved to the song: dirge of devils\r\n");
    return;
  }

  if (!GET_SKILL(ch, SKILL_CHANT))
  {
    send_to_char(ch, "You don't have the ability to chant.\r\n");
    return;
  }

  if (!*arg)
  {
    send_to_char(ch, "Usage: chant <type>\n\r");
    send_to_char(ch, "Types: harmony / dissonance / none\r\n");
    return;
  }
  if (is_abbrev(arg, "harmony"))
  {
    send_to_char(ch, "You begin chanting a harmonic chant!\n\r");
    if (GROUP(ch))
    {
      while ((groupie = (struct char_data *)simple_list(GROUP(ch)->members)) != NULL)
      {
        for (af = groupie->affected; af; af = af->next)
        {
          if (af->spell == spell_type(groupie, SPELL_BARD_SPELLS_D))
            affect_remove(groupie, af);
        }
        REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_SUITE_OF_SERAPHIM);
        REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_DIRGE_OF_DEVILS);
        if (IS_NPC(groupie))
          continue;
        if (!IS_NPC(groupie))
        {
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_SUITE_OF_SERAPHIM);
          act("You take up a harmonic chant.", FALSE, ch, NULL, groupie, TO_VICT);
        }
      }
      cast_spell(ch, groupie, NULL, SPELL_BARD_SPELLS_H);
    }
    else if (AFF_FLAGGED(ch, AFF_SUITE_OF_SERAPHIM))
    {
      act("You are already chanting a harmonic chant!", true, ch, 0, 0, TO_CHAR);
      return;
    }
    save_char(ch);
  }
  else if (is_abbrev(arg, "dissonance"))
  {
    send_to_char(ch, "You begin chanting a dissonant chant!\n\r");
    if (GROUP(ch))
    {
      while ((groupie = (struct char_data *)simple_list(GROUP(ch)->members)) != NULL)
      {
        for (af = groupie->affected; af; af = af->next)
        {
          if (af->spell == spell_type(groupie, SPELL_BARD_SPELLS_H))
            affect_remove(groupie, af);
        }
        REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_SUITE_OF_SERAPHIM);
        REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_DIRGE_OF_DEVILS);
        if (IS_NPC(groupie))
          continue;
        if (ch != groupie)
        {
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_SUITE_OF_SERAPHIM);
          act("You take up a dissonant chant.", FALSE, ch, NULL, groupie, TO_VICT);
        }
      }
      cast_spell(ch, groupie, NULL, SPELL_BARD_SPELLS_D);
    }
    else if (AFF_FLAGGED(ch, AFF_DIRGE_OF_DEVILS))
    {
      act("You are already chanting a dissonant chant!", true, ch, 0, 0, TO_CHAR);
      return;
    }
    save_char(ch);
  }
  else if (is_abbrev(arg, "none"))
  {
    if (GROUP(ch))
    {
      while ((groupie = (struct char_data *)simple_list(GROUP(ch)->members)) != NULL)
      {
        for (af = groupie->affected; af; af = af->next)
        {
          if (af->spell == spell_type(groupie, SPELL_BARD_SPELLS_H))
            affect_remove(groupie, af);
          if (af->spell == spell_type(groupie, SPELL_BARD_SPELLS_D))
            affect_remove(groupie, af);
        }
        if (IS_NPC(groupie))
          continue;
        if (!IS_NPC(groupie))
        {
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_SUITE_OF_SERAPHIM);
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_DIRGE_OF_DEVILS);
        }
      }
    }
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_SUITE_OF_SERAPHIM);
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_DIRGE_OF_DEVILS);
    send_to_char(ch, "You stop chanting.\n\r");
    act("$n is no longert chanting.", true, ch, 0, 0, TO_ROOM);
    save_char(ch);
  }
  else
  {
    send_to_char(ch, "Usage: chant <type>\n\r");
    send_to_char(ch, "Types: harmony / dissonance / none\r\n");
  }
}
ACMD(do_dance)
{
  struct char_data *groupie;
  struct affected_type *af;

  if (IS_NPC(ch))
    return;
  char arg[MAX_INPUT_LENGTH];
  one_argument(argument, arg);

  if (!*arg)
  {
    send_to_char(ch, "Usage: dance <type>\n\r");
    send_to_char(ch, "Types: war / slow / none\r\n");
    return;
  }
  if (!str_cmp("war", arg))
  {
    if (!GET_SKILL(ch, SKILL_WAR_DANCE))
    {
      send_to_char(ch, "You don't know how to do the war dance.");
      return;
    }
    if (!AFF_FLAGGED(ch, AFF_WAR_DANCE))
    {
      REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_SLOW_DANCE);
      SET_BIT_AR(AFF_FLAGS(ch), AFF_WAR_DANCE);
      send_to_char(ch, "You begin the dance of war!\n\r");
    }
    else if (AFF_FLAGGED(ch, AFF_WAR_DANCE))
    {
      act("You are already dancing the war dance.", true, ch, 0, 0, TO_CHAR);
      return;
    }
    save_char(ch);
  }
  else if (!str_cmp("slow", arg))
  {
    if (!GET_SKILL(ch, SKILL_SLOW_DANCE))
    {
      send_to_char(ch, "You don't know how to do the slow dance.");
      return;
    }

    if (!AFF_FLAGGED(ch, AFF_SLOW_DANCE))
    {
      REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_WAR_DANCE);
      SET_BIT_AR(AFF_FLAGS(ch), AFF_SLOW_DANCE);
      send_to_char(ch, "You begin dancing the slow dance!\n\r");
    }
    else if (AFF_FLAGGED(ch, AFF_SLOW_DANCE))
    {
      act("You are already dancing the slow dance.", true, ch, 0, 0, TO_CHAR);
      return;
    }
    save_char(ch);
  }
  else if (!str_cmp("none", arg))
  {
    if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
    {
      struct iterator_data Iterator;

      groupie = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
      for (; groupie; groupie = next_in_list(&Iterator))
      {
        for (af = groupie->affected; af; af = af->next)
        {
          if (af->spell == spell_type(groupie, SPELL_BARD_DANCE_S))
            affect_remove(groupie, af);
          if (af->spell == spell_type(groupie, SPELL_BARD_DANCE_W))
            affect_remove(groupie, af);
        }
        if (IS_NPC(groupie))
          continue;
        if (!IS_NPC(groupie))
        {
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_SLOW_DANCE);
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_WAR_DANCE);
        }
        remove_iterator(&Iterator);
      }
    }
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_SLOW_DANCE);
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_WAR_DANCE);
    send_to_char(ch, "You stop dancing.\n\r");
    act("$n is no longer dancing.", true, ch, 0, 0, TO_ROOM);
    save_char(ch);
  }
}

void circle_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101); /* 101% is a complete failure */
  int prob = GET_SKILL(ch, SKILL_CIRCLE);

  if (!FIGHTING(ch) || !FIGHTING(victim) || !prob)
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  // failed
  if (AWAKE(victim) && (percent > prob))
  {
    damage(ch, victim, 0, SKILL_CIRCLE);
    check_improve(ch, SKILL_CIRCLE, FALSE);
  }
  else // success
  {
    hit(ch, victim, SKILL_CIRCLE);
    check_improve(ch, SKILL_CIRCLE, TRUE);
  }
  assign_wait(ch);
}
ACMD(do_circle)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *victim;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_CIRCLE))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }
  if (!FIGHTING(ch))
  {
    send_to_char(ch, "You must be fighting to do this!\n\r");
    return;
  }

  one_argument(argument, arg);

  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
    {
      victim = FIGHTING(ch);
    }
    else
    {
      send_to_char(ch, "Circle who?\r\n");
      return;
    }
  }
  if (!CONFIG_PK_ALLOWED && !IS_NPC(victim) && !IS_NPC(ch))
  {
    send_to_char(ch, "Not on players!\r\n");
    return;
  }
  if (victim == ch)
  {
    send_to_char(ch, "How can you circle behind yourself?\r\n");
    return;
  }
  if (!GET_EQ(ch, WEAR_WIELD))
  {
    send_to_char(ch, "You need to wield a weapon to make it a success.\r\n");
    return;
  }
  if (!pierce_weapon(ch))
  {
    send_to_char(ch, "Your weapon must pierce, stab, bite, sting, spike or thrust in order to circle.\r\n");
    return;
  }
  /* peaceful rooms */
  if (ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  /* shopkeeper and MOB_NOKILL protection */
  if (!ok_damage_shopkeeper(ch, victim) || MOB_FLAGGED(victim, MOB_NOKILL))
  {
    send_to_char(ch, "This mob is protected.\r\n");
    return;
  }
  if (MOB_FLAGGED(victim, MOB_AWARE) && AWAKE(victim))
  {
    send_to_char(ch, "%s is too alert, you can't sneak up!\n\r", GET_NAME(victim));
    return;
  }
  circle_combat(ch, victim);
}

ACMD(do_backstab)
{
  char buf[MAX_INPUT_LENGTH];
  struct char_data *victim;
  int percent, prob;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_BACKSTAB))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }

  one_argument(argument, buf);

  if (!(victim = get_char_vis(ch, buf, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "Backstab who?\r\n");
    return;
  }
  if (!CONFIG_PK_ALLOWED && !IS_NPC(victim) && !IS_NPC(ch))
    return;

  if (victim == ch)
  {
    send_to_char(ch, "How can you sneak up on yourself?\r\n");
    return;
  }
  if (!GET_EQ(ch, WEAR_WIELD))
  {
    send_to_char(ch, "You need to wield a weapon to make it a success.\r\n");
    return;
  }
  if (!pierce_weapon(ch))
  {
    send_to_char(ch, "Your weapon must pierce, stab, bite, sting, spike or thrust in order to backstab.\r\n");
    return;
  }
  /* peaceful rooms */
  if (ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  /* shopkeeper and MOB_NOKILL protection */
  if (!ok_damage_shopkeeper(ch, victim) || MOB_FLAGGED(victim, MOB_NOKILL))
  {
    send_to_char(ch, "This mob is protected.\r\n");
    return;
  }

  if (FIGHTING(victim))
  {
    send_to_char(ch, "You can't backstab a fighting person -- they're too alert!\r\n");
    return;
  }

  if (MOB_FLAGGED(victim, MOB_AWARE) && AWAKE(victim))
  {
    act("You notice $N lunging at you!", FALSE, victim, 0, ch, TO_CHAR);
    act("$e notices you lunging at $m!", FALSE, victim, 0, ch, TO_VICT);
    act("$n notices $N lunging at $m!", FALSE, victim, 0, ch, TO_NOTVICT);
    hit(victim, ch, TYPE_UNDEFINED);
    set_fighting(ch, victim);
    set_fighting(victim, ch);
    return;
  }

  percent = rand_number(1, 101); /* 101% is a complete failure */
  prob = GET_SKILL(ch, SKILL_BACKSTAB);

  if (AWAKE(victim) && (percent > prob))
  {
    damage(ch, victim, 0, SKILL_BACKSTAB);
    check_improve(ch, SKILL_BACKSTAB, FALSE);
    assign_wait(ch);
    return;
  }
  set_fighting(ch, victim);
  set_fighting(victim, ch);
  hit(ch, victim, SKILL_BACKSTAB);
  act("$n sneaks up behind $N and stabs $S in the back!", false, ch, 0, victim, TO_ROOM);
  check_improve(ch, SKILL_BACKSTAB, TRUE);

  if ((victim && GET_HIT(victim) > 0) && (GET_SKILL(ch, SKILL_DOUBLE_BACKSTAB) > 0))
  {
    percent = rand_number(1, 101); // 101 is complete failure
    prob = GET_SKILL(ch, SKILL_DOUBLE_BACKSTAB);
    if (percent > prob)
    {
      send_to_char(ch, "You failed to execute a double backstab!\n\r");
      check_improve(ch, SKILL_DOUBLE_BACKSTAB, FALSE);
    }
    else
    {
      send_to_char(ch, "You execute a perfect double backstab!\n\r");
      act("$N spasms in pain as and is STUNNED you slam your weapon in $S back.", false, ch, 0, victim, TO_CHAR);
      act("Suddenly $n stabs you in the back, AGAIN!", false, ch, 0, victim, TO_VICT);
      act("$n plunges $s weapon into the back of $N, AGAIN!", false, ch, 0, victim, TO_NOTVICT);
      if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
      hit(ch, victim, SKILL_BACKSTAB);
      check_improve(ch, SKILL_BACKSTAB, TRUE);
      check_improve(ch, SKILL_DOUBLE_BACKSTAB, TRUE);
    }
  }
  assign_wait(ch);
}
ACMD(do_assault)
{
  char buf[MAX_INPUT_LENGTH];
  struct char_data *victim;
  int percent, prob;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_ASSAULT))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }

  one_argument(argument, buf);

  if (!(victim = get_char_vis(ch, buf, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "Assault whom?\r\n");
    return;
  }
  if (victim == ch)
  {
    send_to_char(ch, "How can you sneak up on yourself?\r\n");
    return;
  }
  if (!CONFIG_PK_ALLOWED && !IS_NPC(victim) && !IS_NPC(ch))
    return;

  if (!GET_EQ(ch, WEAR_WIELD))
  {
    send_to_char(ch, "You need to wield a weapon.\r\n");
    return;
  }
  /* peaceful rooms */
  if (ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  /* shopkeeper and MOB_NOKILL protection */
  if (!ok_damage_shopkeeper(ch, victim) || MOB_FLAGGED(victim, MOB_NOKILL))
  {

    send_to_char(ch, "This mob is protected.\r\n");
    return;
  }

  if (MOB_FLAGGED(victim, MOB_AWARE) && AWAKE(victim))
  {
    act("You notice $N lunging at you!", FALSE, victim, 0, ch, TO_CHAR);
    act("$e notices you lunging at $m!", FALSE, victim, 0, ch, TO_VICT);
    act("$n notices $N lunging at $m!", FALSE, victim, 0, ch, TO_NOTVICT);
    hit(victim, ch, TYPE_UNDEFINED);
    return;
  }

  percent = rand_number(1, 101); /* 101% is a complete failure */
  prob = GET_SKILL(ch, SKILL_ASSAULT);

  if (AWAKE(victim) && (percent > prob))
  {
    damage(ch, victim, 0, SKILL_ASSAULT);
    check_improve(ch, SKILL_ASSAULT, FALSE);
  }
  else
  {
    hit(ch, victim, SKILL_ASSAULT);
    check_improve(ch, SKILL_ASSAULT, TRUE);
  }
  assign_wait(ch);
}

/*
 * Hasty rewrite of check_improve
 * Salty
 * 11 NOV 2019
 */
void check_improve(struct char_data *ch, int sn, bool success)
{
  int need, gain, roll_s, roll_f, base;

  /* NPC doesn't have skills */
  if (IS_NPC(ch))
    return;

  /* PC doesn't have level required for the skill */
  if (GET_LEVEL(ch) < spell_info[sn].min_level[GET_CLASS(ch)])
    return;

  /* Skill is not practiced or skill is maxed */
  if (GET_SKILL(ch, sn) == 0 || GET_SKILL(ch, sn) == MAX_SKILL(ch))
    return;

  /* Base rate of increase for spells */
  if (sn > 0 && sn <= NUM_SPELLS)
  {
    if (spell_info[sn].violent)
      base = 5 * MAX_SKILL(ch);
    else
      base = 3 * MAX_SKILL(ch);
  }
  /* Base rate of increase for songs */
  if (sn > ZERO_SONGS && sn <= ZERO_SONGS + NUM_SONGS)
  {
    if (spell_info[sn].routines == MAG_AFFECTS)
      base = 3 * MAX_SKILL(ch);
    else if (spell_info[sn].routines == MAG_POINTS)
      base = 5 * MAX_SKILL(ch);
    else
      base = 5 * MAX_SKILL(ch);
  }

  /* Base rate of increase for skills */
  if (sn > ZERO_SKILLS && sn <= ZERO_SKILLS + NUM_SKILLS)
    base = 5 * MAX_SKILL(ch);
  else
    base = 5 * MAX_SKILL(ch);

  if (GET_CLASS(ch) == CLASS_ROGUE)
    need = MAX_SKILL(ch) - GET_SKILL(ch, sn) + GET_LUCK(ch) * 2;
  else
    need = MAX_SKILL(ch) - GET_SKILL(ch, sn);

  /*
    Size for successful roll
    GET_TOTAL(ch) is GET_LEVEL(ch) + an endgame rank
  */
  roll_s = MAX(0, base - (2 * GET_TOTAL(ch)));

  /*
    Size for failure roll
    GET_TOTAL(ch) is GET_LEVEL(ch) + an endgame rank
  */
  roll_f = MAX(0, base - (3 * GET_TOTAL(ch)));

  /* Was the skill check a success? */
  if (success)
  {
    if (need > rand_number(0, roll_s))
    {
      gain = GET_SKILL(ch, sn);
      gain++;
      SET_SKILL(ch, sn, MIN(MAX_SKILL(ch), gain));
      send_to_char(ch, "You have become better at %s! (%d%%)\n\r", spell_info[sn].name, GET_SKILL(ch, sn));

      if (GET_SKILL(ch, sn) >= MAX_SKILL(ch))
        send_to_char(ch, "You are now learned in at %s.\r\n", spell_info[sn].name);
    }
  }
  else /* Whatever skill, we failed it.  Lets try to learn from our mistakes. */
  {
    if (need > rand_number(0, roll_f))
    {
      gain = GET_SKILL(ch, sn);
      gain += dice(1, 4) + 1;

      SET_SKILL(ch, sn, MIN(MAX_SKILL(ch), gain));
      send_to_char(ch, "You learn from your mistakes, and your %s skill improves. (%d%%)\n\r", spell_info[sn].name, GET_SKILL(ch, sn));

      if (GET_SKILL(ch, sn) >= MAX_SKILL(ch))
        send_to_char(ch, "You are now learned in at %s.\r\n", spell_info[sn].name);
    }
  }
}

/* Return spell number if a char is affected by a spell (SPELL_XXX), FALSE indicates
 * not affected. */
int spell_type(struct char_data *ch, int type)
{
  struct affected_type *hjp;

  for (hjp = ch->affected; hjp; hjp = hjp->next)
    if (hjp->spell == type)
      return type;

  return (FALSE);
}

void headbutt_combat(struct char_data *ch, struct char_data *victim)
{
  byte chance = rand_number(1, 200);
  int roll = rand_number(1, 300);
  int skl = GET_SKILL(ch, SKILL_HEADBUTT);
  int stat = GET_LUCK(ch) + GET_STR(ch) + str_app[STRENGTH_APPLY_INDEX(ch)].todam;
  int tot = 0;

  if (!FIGHTING(ch) || !FIGHTING(victim) || !skl)
    return;

  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (IS_AFFECTED(ch, AFF_OFFENSE))
    skl += GET_SKILL(ch, SKILL_OFFENSIVE_STANCE);

  tot = skl + stat;
  if (chance > skl)
  {
    act("You try to headbutt $N but miss.  How embarassing!", false, ch, 0, victim, TO_CHAR);
    act("You evade a grab and $n misses $s headbutt.", false, ch, 0, victim, TO_VICT);
    act("$n tries to grab $N for a headbutt, but misses and hits the ground.", false, ch, 0, victim, TO_NOTVICT);
    check_improve(ch, SKILL_HEADBUTT, FALSE);
  }
  else
  {
    if (tot > roll)
    {
      hit(ch, victim, SKILL_HEADBUTT);
      if (!FIGHTING(ch) || !FIGHTING(victim))
        return;
      roll = rand_number(1, 400);
      if (tot > roll)
      {
        if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
          SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
        act("You noticed the dazed look on $N's face and grin.", false, ch, 0, victim, TO_CHAR);
        act("$n looks you square in the face and smiles...", false, ch, 0, victim, TO_VICT);
        act("$N looks dazed for a moment as $n studies $S face.", false, ch, 0, victim, TO_NOTVICT);
        act("You look at the spot between $N's eyes and headbutt it again!", false, ch, 0, victim, TO_CHAR);
        act("BAMM!!!! What was the license plate of that truck?!", false, ch, 0, victim, TO_VICT);
        act("$n takes $N and crushes $M with $s head,...Blood Everywhere!!", false, ch, 0, victim, TO_NOTVICT);
        hit(ch, victim, SKILL_HEADBUTT2);
      }
    }
    else
      hit(ch, victim, SKILL_HEADBUTT);
    check_improve(ch, SKILL_HEADBUTT, TRUE);
  }
}
ACMD(do_headbutt)
{
  struct char_data *victim;
  char name[256];

  one_argument(argument, name);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_HEADBUTT))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }
  if (!FIGHTING(ch))
  {
    send_to_char(ch, "You must be fighting to do this!\n\r");
    return;
  }

  if (!(victim = get_char_vis(ch, name, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch))
      victim = FIGHTING(ch);
    else
    {
      send_to_char(ch, "Headbutt whom?\n\r");
      return;
    }
  }
  if (victim == ch)
  {
    send_to_char(ch, "Surely you intend to headbang?\n\r");
    return;
  }
  if (!IS_NPC(victim))
  {
    send_to_char(ch, "Why would you do a thing like that?\n\r");
    return;
  }
  if (ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "Behave yourself here please!\n\r");
    return;
  }
  if (MOB_FLAGGED(victim, MOB_NOBASH) && AWAKE(victim))
  {
    send_to_char(ch, "%s is too stout, you can't risk your cranium!\n\r", GET_NAME(victim));
    return;
  }
  assign_wait(ch);
  headbutt_combat(ch, victim);
}
void tumble_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int chance = rand_number(GET_LUCK(ch), (GET_SKILL(ch, SKILL_TUMBLE) + GET_SKILL(ch, SKILL_ACROBATICS)));
  bool acro = FALSE;

  if (!FIGHTING(ch) || !FIGHTING(victim) || !GET_SKILL(ch, SKILL_TUMBLE))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > GET_SKILL(ch, SKILL_TUMBLE))
  {
    damage(ch, victim, 0, SKILL_TUMBLE);
    check_improve(ch, SKILL_TUMBLE, FALSE);
  }
  else
  {
    hit(ch, victim, SKILL_TUMBLE);
    check_improve(ch, SKILL_TUMBLE, TRUE);
    if (GET_SKILL(ch, SKILL_ACROBATICS))
    {
      if (chance > 150 && FIGHTING(ch))
      {
        act("You follow up on your attack with a swift blow!", false, ch, 0, victim, TO_CHAR);
        act("$n follows up with a swift blow!", false, ch, 0, victim, TO_NOTVICT);
        hit(ch, victim, SKILL_TUMBLE);
        acro = TRUE;
      }
      if (chance > 200 && FIGHTING(ch))
      {
        act("With $N still reeling, you unleash another furious attack!", false, ch, 0, victim, TO_CHAR);
        act("With $N still reeling, $n unleashes another furious attack!", false, ch, 0, victim, TO_NOTVICT);
        hit(ch, victim, SKILL_TUMBLE);
        acro = TRUE;
      }
      if (chance > 300 && FIGHTING(ch))
      {
        act("...and another!", false, ch, 0, victim, TO_CHAR);
        act("...and yet another!", false, ch, 0, victim, TO_NOTVICT);
        hit(ch, victim, SKILL_TUMBLE);
        acro = TRUE;
      }
      if (chance > 400 && FIGHTING(ch))
      {
        act("Chest heaving, you finish your amazing barrage with a thundering blow!", false, ch, 0, victim, TO_CHAR);
        act("Chest heaving, $n finishes $s amazing barrage with a thundering blow!", false, ch, 0, victim, TO_NOTVICT);
        hit(ch, victim, SKILL_TUMBLE);
        acro = TRUE;
        if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
          SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
      }
      if (acro == TRUE)
        check_improve(ch, SKILL_ACROBATICS, TRUE);
      else
        check_improve(ch, SKILL_ACROBATICS, FALSE);
    }
    else
    {
      if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
  }
}

ACMD(do_tumble)
{
  struct char_data *victim;
  char name[256];

  one_argument(argument, name);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_TUMBLE))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }
  if (!FIGHTING(ch))
  {
    send_to_char(ch, "You must be fighting to do this!\n\r");
    return;
  }

  if (!(victim = get_char_vis(ch, name, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch))
      victim = FIGHTING(ch);
    else
    {
      send_to_char(ch, "Tumble into whom?\n\r");
      return;
    }
  }
  if (victim == ch)
  {
    send_to_char(ch, "Are you trying to breakdance?\n\r");
    return;
  }
  if (!IS_NPC(victim))
  {
    send_to_char(ch, "Why would you do a thing like that?\n\r");
    return;
  }
  if (ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "Behave yourself here please!\n\r");
    return;
  }
  send_to_char(ch, "You dive forward into a combat roll!\r\n");
  assign_wait(ch);
  tumble_combat(ch, victim);
}
ACMD(do_taunt)
{
  struct char_data *tmp_ch, *next_tmp_ch;
  int percent, player_counter = 0;
  int prob = GET_SKILL(ch, SKILL_TAUNT) + GET_LUCK(ch);
  char actbuf[MAX_INPUT_LENGTH];

  if (IS_NPC(ch))
    return;

  if (!prob)
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "Behave yourself here please!\n\r");
    return;
  }

  if (IS_AFFECTED(ch, AFF_DEFENSE))
    prob += GET_SKILL(ch, SKILL_DEFENSIVE_STANCE);

  do_say(ch, strcpy(actbuf, "ARE YOU NOT ENTERTAINED!?"), 0, 0);

  for (tmp_ch = world[IN_ROOM(ch)].people; tmp_ch; tmp_ch = next_tmp_ch)
  {
    (next_tmp_ch = tmp_ch->next_in_room);
    player_counter++;
    /*
     * The skips: 1: the caster
     *            2: immortals
     *            3: if no pk on this mud, skips over all players
     *            4: pets (charmed NPCs)
     */

    if (tmp_ch == ch)
      continue;

    if (!IS_NPC(tmp_ch))
    {
      player_counter -= 1;
      continue;
    }
    if (IS_NPC(ch) && IS_NPC(tmp_ch))
      continue;

    if (!IS_NPC(tmp_ch))
      continue;
    if (AFF_FLAGGED(tmp_ch, AFF_CHARM))
    {
      send_to_char(ch, "The charmie ignores your taunt!\r\n");
      continue;
    }

    percent = rand_number(1, 200); /* 101% is a complete failure */

    if (percent > prob)
    {
      send_to_char(ch, "Your taunt goes unnoticed.\r\n");
      act("$n's taunt fails to provoke you", FALSE, ch, 0, 0, TO_VICT);
      check_improve(ch, SKILL_TAUNT, FALSE);
      continue;
    }

    send_to_char(ch, "Your taunt is successful...\r\n");

    /* act("$n roars ferociously!", FALSE, ch, 0, 0, TO_NOTVICT); */
    act("$n's taunt provokes you to anger!", FALSE, ch, 0, 0, TO_VICT);

    if (FIGHTING(tmp_ch))
    {
      stop_fighting(tmp_ch);
    }

    hit(tmp_ch, ch, TYPE_UNDEFINED);
    check_improve(ch, SKILL_TAUNT, TRUE);
    assign_wait(ch);
  }
  if (player_counter <= 1)
  {
    send_to_char(ch, "There is no one here except for you...\r\n");
  }
}

ACMD(do_rage)
{
  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_RAGE))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }
  if (!IS_AFFECTED(ch, AFF_RAGE))
  {
    send_to_char(ch, "You go into a rage! YOU ARE RAGING MAD!\n\r");
    act("$n goes into a rage!", false, ch, 0, 0, TO_NOTVICT);
    SET_BIT_AR(AFF_FLAGS(ch), AFF_RAGE);
    return;
  }
  else if (IS_AFFECTED(ch, AFF_RAGE))
  {
    if (FIGHTING(ch) != NULL)
    {
      act("You cannot think right now, you are RAGING!", false, ch, 0, 0, TO_CHAR);
      return;
    }
    else
    {
      act("You calm down and look exhausted!", false, ch, 0, 0, TO_CHAR);
      act("$n calms down from raging and $s is totally exhausted!", false, ch, 0, 0, TO_NOTVICT);
      GET_MOVE(ch) = 1;
      REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_RAGE);
      return;
    }
  }
}

void check_acrobatics(struct char_data *ch, struct char_data *victim)
{
  int num = rand_number(1, 201);
  int lrn = GET_SKILL(ch, SKILL_ACROBATICS) + GET_LUCK(ch) + GET_DEX(ch);
  int prob = GET_SKILL(ch, SKILL_ACROBATICS);
  bool proc = FALSE;

  if (IS_NPC(ch))
    return;

  if (!FIGHTING(ch) || !FIGHTING(victim) || !prob)
    return;

  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (lrn >= num)
  {
    switch (rand_number(1, 3))
    {
    case 1:
      dirtkick_combat(ch, victim);
      break;
    case 2:
      tumble_combat(ch, victim);
      break;
    case 3:
      garrotte_combat(ch, victim);
      break;
    default:
      break;
    }
    proc = TRUE;
  }
  if (proc)
    check_improve(ch, SKILL_ACROBATICS, TRUE);
  else
    check_improve(ch, SKILL_ACROBATICS, FALSE);
}
void check_lucky_strike(struct char_data *ch, struct char_data *victim)
{
  int num = rand_number(1, 201);
  int lrn = GET_SKILL(ch, SKILL_LUCKY_STRIKE) + GET_LUCK(ch) + GET_DEX(ch);
  int prob = GET_SKILL(ch, SKILL_LUCKY_STRIKE);
  bool proc = FALSE;

  if (IS_NPC(ch))
    return;
  if (!FIGHTING(ch) || !FIGHTING(victim) || !prob)
    return;
  if (!pierce_weapon(ch))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (lrn >= num)
  {
    switch (rand_number(1, 4))
    {
    case 1:
      impale_combat(ch, victim);
      break;
    case 2:
      rend_combat(ch, victim);
      break;
    case 3:
      mince_combat(ch, victim);
      break;
    case 4:
      thrust_combat(ch, victim);
      break;
    default:
      break;
    }
    proc = TRUE;
  }
  if (proc)
    check_improve(ch, SKILL_LUCKY_STRIKE, TRUE);
  else
    check_improve(ch, SKILL_LUCKY_STRIKE, FALSE);
}
/*
 * As of now, fighter only hits with mainhand, dual wield weapon is just a stat stick
 * 05 SEP 2025
 */
int is_fighter_unarmed(struct char_data *ch)
{
  bool unarmed = FALSE;
  if (IS_NPC(ch))
    unarmed = FALSE;
  else if (!IS_FIGHTER(ch))
    unarmed = FALSE;
  else if (!GET_EQ(ch, WEAR_WIELD) && !GET_EQ(ch, WEAR_OFFHAND)) // wielding no weapons
    unarmed = TRUE;
  else if (GET_EQ(ch, WEAR_WIELD) && OBJ_FLAGGED(GET_EQ(ch, WEAR_WIELD), ITEM_FIST_WEAPON)) /* wielding fist weapon */
    unarmed = TRUE;
  else if (GET_EQ(ch, WEAR_OFFHAND) && OBJ_FLAGGED(GET_EQ(ch, WEAR_OFFHAND), ITEM_FIST_WEAPON)) /* dual wielding fist weapon */
    unarmed = TRUE;
  else if (GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_OFFHAND)) // wielding any weapon
  {
    if (!OBJ_FLAGGED(GET_EQ(ch, WEAR_WIELD), ITEM_FIST_WEAPON) || !OBJ_FLAGGED(GET_EQ(ch, WEAR_OFFHAND), ITEM_FIST_WEAPON)) // either weapon non-fist weapon
      unarmed = FALSE;
    else
      unarmed = TRUE;
  }
  return unarmed;
}
void check_unarmed_combat(struct char_data *ch, struct char_data *victim)
{
  int num = rand_number(1, 201);
  int lrn = GET_SKILL(ch, SKILL_UNARMED_COMBAT) + GET_LUCK(ch) + GET_STR(ch);
  int prob = GET_SKILL(ch, SKILL_UNARMED_COMBAT);
  bool proc = FALSE;

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  if (!IS_FIGHTER(ch))
    return;

  if (!is_fighter_unarmed(ch))
    return;

  if (IS_AFFECTED(ch, AFF_RAGE))
    lrn += GET_STR(ch);

  if (lrn >= num)
  {
    switch (rand_number(1, 14))
    {
    case 1:
      kick_combat(ch, victim);
      break;
    case 2:
      trip_combat(ch, victim);
      break;
    case 3:
      left_hook_combat(ch, victim);
      break;
    case 4:
      right_hook_combat(ch, victim);
      break;
    case 5:
      sucker_punch_combat(ch, victim);
      break;
    case 6:
      uppercut_combat(ch, victim);
      break;
    case 7:
      haymaker_combat(ch, victim);
      break;
    case 8:
      clothesline_combat(ch, victim);
      break;
    case 9:
      piledriver_combat(ch, victim);
      break;
    case 10:
      chop_combat(ch, victim);
      break;
    case 11:
      palm_strike_combat(ch, victim);
      break;
    case 12:
      elbow_combat(ch, victim);
      break;
    case 13:
      roundhouse_combat(ch, victim);
      break;
    case 14:
      knee_combat(ch, victim);
      break;
    default:
      break;
    }
    proc = TRUE;
  }
  if (proc)
    check_improve(ch, SKILL_UNARMED_COMBAT, TRUE);
  else
    check_improve(ch, SKILL_UNARMED_COMBAT, FALSE);
}

void check_sword_and_board(struct char_data *ch, struct char_data *victim)
{
  int num = rand_number(1, 300);
  int lrn = GET_SKILL(ch, SKILL_SWORD_AND_BOARD) + GET_LUCK(ch);
  int prob = GET_SKILL(ch, SKILL_SWORD_AND_BOARD);
  int roll;
  bool proc = FALSE;

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (IS_AFFECTED(ch, AFF_DEFENSE))
    lrn += GET_SKILL(ch, SKILL_DEFENSIVE_STANCE);

  roll = rand_number(1, 2);
  if (lrn > num)
  {
    switch (roll)
    {
    case 1:
      weapon_punch_combat(ch, victim);
      break;
    case 2:
      shield_slam_combat(ch, victim);
      break;
    default:
      break;
    }
    proc = TRUE;
  }
  if (proc)
    check_improve(ch, SKILL_SWORD_AND_BOARD, TRUE);
  else
    check_improve(ch, SKILL_SWORD_AND_BOARD, FALSE);
}

void shield_slam_combat(struct char_data *ch, struct char_data *victim)
{
  /* 101% is a complete failure */
  int percent = rand_number(1, 200);
  int prob = GET_SKILL(ch, SKILL_SHIELD_SLAM) + GET_LUCK(ch);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;

  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (!GET_EQ(ch, WEAR_SHIELD))
    return;

  if (IS_AFFECTED(ch, AFF_DEFENSE))
    prob += GET_SKILL(ch, SKILL_DEFENSIVE_STANCE);

  if (percent > prob)
  {
    damage(ch, victim, 0, SKILL_SHIELD_SLAM);
    check_improve(ch, SKILL_SHIELD_SLAM, FALSE);
  }
  else
  {
    if (!MOB_FLAGGED(victim, MOB_NOBASH))
    {
      hit(ch, victim, SKILL_SHIELD_SLAM);
      check_improve(ch, SKILL_SHIELD_SLAM, TRUE);
      if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
  }
}
void weapon_punch_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 200);
  int prob = GET_SKILL(ch, SKILL_WEAPON_PUNCH) + GET_LUCK(ch);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (!GET_EQ(ch, WEAR_WIELD))
    return;

  if (IS_AFFECTED(ch, AFF_DEFENSE))
    prob += GET_SKILL(ch, SKILL_DEFENSIVE_STANCE);

  if (percent > prob)
  {
    damage(ch, victim, 0, SKILL_WEAPON_PUNCH);
    check_improve(ch, SKILL_WEAPON_PUNCH, FALSE);
  }
  else
  {
    if (!MOB_FLAGGED(victim, MOB_NOBASH))
    {
      hit(ch, victim, SKILL_WEAPON_PUNCH);
      check_improve(ch, SKILL_WEAPON_PUNCH, TRUE);
      if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
  }
}

void punch_combat(struct char_data *ch, struct char_data *victim)
{
  byte chance = rand_number(1, 200);
  int skl = GET_SKILL(ch, SKILL_PUNCH);
  int stat = GET_LUCK(ch) + GET_STR(ch) + str_app[STRENGTH_APPLY_INDEX(ch)].todam;
  int tot = 0;

  if (!FIGHTING(ch) || !FIGHTING(victim) || !skl)
    return;

  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (IS_AFFECTED(ch, AFF_OFFENSE))
    skl += GET_SKILL(ch, SKILL_OFFENSIVE_STANCE);

  tot = skl + stat;

  if (chance > skl)
  {
    damage(ch, victim, 0, SKILL_PUNCH);
    check_improve(ch, SKILL_PUNCH, FALSE);
  }
  else
  {
    hit(ch, victim, SKILL_PUNCH);
    check_improve(ch, SKILL_PUNCH, TRUE);
  }
}

ACMD(do_punch)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *victim;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_PUNCH))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }

  if (!FIGHTING(ch))
  {
    send_to_char(ch, "You must be fighting to do this!\n\r");
    return;
  }
  one_argument(argument, arg);

  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
    {
      victim = FIGHTING(ch);
    }
    else
    {
      send_to_char(ch, "Punch  who?\r\n");
      return;
    }
  }
  if (victim == ch)
  {
    send_to_char(ch, "Yeah, punch ourself...\r\n");
    return;
  }
  if (!CONFIG_PK_ALLOWED && !IS_NPC(victim) && !IS_NPC(ch))
    return;
  assign_wait(ch);
  punch_combat(ch, victim);
}

void kick_combat(struct char_data *ch, struct char_data *victim)
{
  byte chance = rand_number(1, 200);
  int skl = GET_SKILL(ch, SKILL_KICK);
  int stat = GET_LUCK(ch) + GET_STR(ch) + str_app[STRENGTH_APPLY_INDEX(ch)].todam;
  int tot = 0;

  if (!FIGHTING(ch) || !FIGHTING(victim) || !skl)
    return;

  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (IS_AFFECTED(ch, AFF_OFFENSE))
    skl += GET_SKILL(ch, SKILL_OFFENSIVE_STANCE);

  tot = skl + stat;

  if (chance > skl)
  {
    damage(ch, victim, 0, SKILL_KICK);
    check_improve(ch, SKILL_KICK, FALSE);
  }
  else
  {
    hit(ch, victim, SKILL_KICK);
    check_improve(ch, SKILL_KICK, TRUE);
  }
}

ACMD(do_kick)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *victim;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_KICK))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }

  if (!FIGHTING(ch))
  {
    send_to_char(ch, "You must be fighting to do this!\n\r");
    return;
  }
  one_argument(argument, arg);

  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
    {
      victim = FIGHTING(ch);
    }
    else
    {
      send_to_char(ch, "Kick who?\r\n");
      return;
    }
  }
  if (victim == ch)
  {
    send_to_char(ch, "Aren't we funny today...\r\n");
    return;
  }
  if (!CONFIG_PK_ALLOWED && !IS_NPC(victim) && !IS_NPC(ch))
    return;
  assign_wait(ch);
  kick_combat(ch, victim);
}

void bash_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_BASH) + GET_LUCK(ch);
  int level = GET_LEVEL(ch) + GET_SKILL(ch, SKILL_BASH) + GET_SKILL(ch, SKILL_SHIELD_MASTER);
  int damdice = GET_REAL_STR(ch) + spells_damage(ch);
  int numdice = GET_SKILL(ch, SKILL_BASH) + GET_SKILL(ch, SKILL_SHIELD_MASTER);
  int spelldam = dice(numdice, damdice) + level;

  if (IN_ROOM(ch) != IN_ROOM(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (IS_NPC(ch))
  {
    mudlog(NRM, LVL_GRGOD, TRUE, "inside npc bash_combat");
    mob_hit(ch, victim, SKILL_BASH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    level = GET_LEVEL(ch) + ch->mob_specials.mob_mult;
    spelldam = dice(GET_LEVEL(ch) + ch->mob_specials.mob_mult, GET_LEVEL(ch)) + level;
    if (GET_LUCK(ch) > rand_number(1, 25))
    {
      mag_damage(spelldam, ch, victim, SPELL_CONCUSSIVE_WAVE, SAVING_PARA);
      if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
    return;
  }

  if (!IS_NPC(ch))
  {
    if (!prob)
      return;
    if (GET_POS(victim) <= POS_DEAD)
      return;
    if (IN_ROOM(ch) != IN_ROOM(victim))
      return;

    if (percent > prob)
    {
      damage(ch, victim, 0, SKILL_BASH);
      check_improve(ch, SKILL_BASH, FALSE);
    }
    else
    {
      hit(ch, victim, SKILL_BASH);
      if (GET_LUCK(ch) > rand_number(1, 25))
      {
        if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
        {
          send_to_char(ch, "%s is immune to %s\r\n.", GET_SHORT(victim), spell_info[SPELL_CONCUSSIVE_WAVE].name);
          return;
        }
        mag_damage(spelldam, ch, victim, SPELL_CONCUSSIVE_WAVE, SAVING_PARA);
        if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
          SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
      }
      check_improve(ch, SKILL_BASH, TRUE);
    }
  }
}

ACMD(do_bash)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *victim;

  one_argument(argument, arg);

  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
    {
      victim = FIGHTING(ch);
    }
    else
    {
      send_to_char(ch, "Bash who?\r\n");
      return;
    }
  }
  if (victim == ch)
  {
    send_to_char(ch, "Aren't we funny today...\r\n");
    return;
  }
  if (IS_NPC(ch))
  {
    send_to_char(ch, "Your shield bashes into %s with a bone-jarring impact!\r\n", GET_NAME(victim));
    bash_combat(ch, victim);
    return;
  }

  if (!IS_NPC(ch))
  {
    if (!GET_SKILL(ch, SKILL_BASH))
    {
      send_to_char(ch, "You have no idea how.\r\n");
      return;
    }
    if (!GET_EQ(ch, WEAR_SHIELD))
    {
      send_to_char(ch, "You need to wear a shield to make it a success.\r\n");
      return;
    }
    if (!CONFIG_PK_ALLOWED && !IS_NPC(victim) && !IS_NPC(ch))
      return;

    if (MOB_FLAGGED(victim, MOB_NOKILL))
    {
      send_to_char(ch, "This mob is protected.\r\n");
      return;
    }

    if (MOB_FLAGGED(victim, MOB_NOBASH))
    {
      send_to_char(ch, "You cannot bash this target.\r\n");
      return;
    }
    send_to_char(ch, "Your shield bashes into %s with a bone-jarring impact!\r\n", GET_SHORT(victim));
    assign_wait(ch);
    bash_combat(ch, victim);
  }
}

void impale_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_IMPALE);
  //  char buf[MSL];

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  if (percent > prob)
  {
    check_improve(ch, SKILL_IMPALE, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_IMPALE, TRUE);
    hit(ch, victim, SKILL_IMPALE);
    return;
  }
}

void rend_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_REND);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  if (percent > prob)
  {
    check_improve(ch, SKILL_REND, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_REND, TRUE);
    hit(ch, victim, SKILL_REND);
    return;
  }
}

void mince_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_MINCE);
  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  if (percent > prob)
  {
    check_improve(ch, SKILL_MINCE, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_MINCE, TRUE);
    hit(ch, victim, SKILL_MINCE);
    return;
  }
}

void thrust_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_THRUST);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  if (percent > prob)
  {
    check_improve(ch, SKILL_THRUST, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_THRUST, TRUE);
    hit(ch, victim, SKILL_THRUST);
    return;
  }
}

void right_hook_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_R_HOOK);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_R_HOOK, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_R_HOOK, TRUE);
    hit(ch, victim, SKILL_R_HOOK);
    return;
  }
}

void left_hook_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_L_HOOK);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_L_HOOK, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_L_HOOK, TRUE);
    hit(ch, victim, SKILL_L_HOOK);

    return;
  }
}

void sucker_punch_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_SUCKER_PUNCH);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_SUCKER_PUNCH, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_SUCKER_PUNCH, TRUE);
    hit(ch, victim, SKILL_SUCKER_PUNCH);
    return;
  }
}
void uppercut_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_UPPERCUT);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_UPPERCUT, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_UPPERCUT, TRUE);
    hit(ch, victim, SKILL_UPPERCUT);

    return;
  }
}
void haymaker_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_HAYMAKER);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_HAYMAKER, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_HAYMAKER, TRUE);
    hit(ch, victim, SKILL_HAYMAKER);

    if (percent > 80)
    {
      if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
      {
        send_to_char(ch, "%s is immune to %s\r\n.", GET_SHORT(victim), spell_info[SPELL_HAYMAKER_DEBUFF].name);
        return;
      }
      mag_affects(GET_LEVEL(ch) + GET_SKILL(ch, SKILL_HAYMAKER), ch, victim, SPELL_HAYMAKER_DEBUFF, SAVING_PARA);
    }
    return;
  }
}
void clothesline_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_CLOTHESLINE);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_CLOTHESLINE, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_CLOTHESLINE, TRUE);
    hit(ch, victim, SKILL_CLOTHESLINE);
    if (percent > 80)
    {
      if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
      {
        send_to_char(ch, "%s is immune to %s\r\n.", GET_SHORT(victim), spell_info[SPELL_PALMSTRIKE_DEBUFF].name);
        return;
      }
      mag_affects(GET_LEVEL(ch) + GET_SKILL(ch, SKILL_CLOTHESLINE), ch, victim, SPELL_PALMSTRIKE_DEBUFF, SAVING_PARA);
    }
    return;
  }
}
void piledriver_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_PILEDRIVER);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  if (percent > prob)
  {
    check_improve(ch, SKILL_PILEDRIVER, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_PILEDRIVER, TRUE);
    hit(ch, victim, SKILL_PILEDRIVER);
    if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
      SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    return;
  }
}
void palm_strike_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_PALM_STRIKE);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_PALM_STRIKE, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_PALM_STRIKE, TRUE);
    hit(ch, victim, SKILL_PALM_STRIKE);
    if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
      SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    if (percent > 90)
    {
      if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
      {
        send_to_char(ch, "%s is immune to %s\r\n.", GET_SHORT(victim), spell_info[SPELL_PALMSTRIKE_DEBUFF].name);
        return;
      }
      mag_affects(GET_LEVEL(ch) + GET_SKILL(ch, SKILL_CLOTHESLINE), ch, victim, SPELL_PALMSTRIKE_DEBUFF, SAVING_PARA);
    }
    return;
  }
}
void chop_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_CHOP);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_CHOP, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_CHOP, TRUE);
    hit(ch, victim, SKILL_CHOP);
    return;
  }
}
void roundhouse_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_ROUNDHOUSE);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_ROUNDHOUSE, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_ROUNDHOUSE, TRUE);
    hit(ch, victim, SKILL_ROUNDHOUSE);
    if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
      SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    return;
  }
}
void trip_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_TRIP);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  if (percent > prob)
  {
    check_improve(ch, SKILL_TRIP, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_TRIP, TRUE);
    hit(ch, victim, SKILL_TRIP);
    if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
      SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    return;
  }
}

void knee_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_KNEE);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_KNEE, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_KNEE, TRUE);
    hit(ch, victim, SKILL_KNEE);
    return;
  }
}
void elbow_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_ELBOW);

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (percent > prob)
  {
    check_improve(ch, SKILL_ELBOW, FALSE);
    return;
  }
  else
  {
    check_improve(ch, SKILL_ELBOW, TRUE);
    hit(ch, victim, SKILL_ELBOW);
    return;
  }
}
int unarmed_combat_dam(struct char_data *ch, int dam, int skillnum)
{
  int damage_mult = 0;
  int str = GET_STR(ch) + str_app[STRENGTH_APPLY_INDEX(ch)].todam;
  int skl = GET_SKILL(ch, skillnum);
  int bonus = 0;

  if (dam < 1)
    dam = 0;

  if (IS_AFFECTED(ch, AFF_OFFENSE))
    skl += GET_SKILL(ch, SKILL_OFFENSIVE_STANCE);
  if (skillnum == SKILL_HEADBUTT2)
    skl += GET_SKILL(ch, SKILL_HEADBUTT);

  bonus += str + skl;

  switch (skillnum)
  {
  case SKILL_CHOP:
  case SKILL_R_HOOK:
  case SKILL_L_HOOK:
    damage_mult += bonus / 16;
    break;
  case SKILL_ELBOW:
  case SKILL_KNEE:
  case SKILL_TRIP:
  case SKILL_KICK:
    damage_mult += bonus / 14;
    break;
  case SKILL_SUCKER_PUNCH:
  case SKILL_UPPERCUT:
  case SKILL_HAYMAKER:
  case SKILL_CLOTHESLINE:
    damage_mult += bonus / 12;
    break;
  case SKILL_PILEDRIVER:
  case SKILL_PALM_STRIKE:
  case SKILL_ROUNDHOUSE:
  case SKILL_SPIN_KICK:
    damage_mult += bonus / 10;
    break;
  case SKILL_HEADBUTT:
  case SKILL_HEADBUTT2:
  case SKILL_PUNCH:
    damage_mult += bonus / 8;
    break;
  default:
    damage_mult = 1;
    break;
  }
  return (dam * damage_mult);
}
int skill_mult(struct char_data *ch, int dam, int skillnum)
{
  int skl = 0;
  int stat = GET_LUCK(ch);
  int bonus = 0;
  int dam_mult = 1;

  if (IS_NPC(ch))
  {
    if (ch->mob_specials.mob_mult > 0)
    {
      bonus += GET_STR(ch);
      bonus += GET_LEVEL(ch);
      bonus += ch->mob_specials.mob_mult;
    }
    else
      return 0;
  }
  if (dam < 1)
    dam = 0;

  /* Get the stat bonus */
  if (IS_ROGUE(ch) || IS_BARD(ch))
    stat += GET_DEX(ch);
  else if (IS_KNIGHT(ch) || IS_FIGHTER(ch))
    stat += GET_STR(ch);
  else if (IS_WIZARD(ch))
    stat += GET_INT(ch);
  else if (IS_PRIEST(ch))
    stat += GET_WIS(ch);

  /* Get the skill bonus */
  skl += GET_SKILL(ch, skillnum) + GET_COMBAT_POWER(ch);

  if (IS_AFFECTED(ch, AFF_DEFENSE))
    skl += GET_SKILL(ch, SKILL_DEFENSIVE_STANCE);
  if (IS_AFFECTED(ch, AFF_OFFENSE))
    skl += GET_SKILL(ch, SKILL_OFFENSIVE_STANCE);
  if (GET_SKILL(ch, SKILL_LUCKY_STRIKE))
    skl += GET_SKILL(ch, SKILL_LUCKY_STRIKE);

  bonus = stat + skl;
  switch (skillnum)
  {
  case SKILL_DISEMBOWEL:
    dam_mult = bonus;
    break;
  case SKILL_BACKSTAB:
    dam_mult = bonus / 5;
    break;
  case SKILL_CIRCLE:
  case SKILL_GARROTTE:
    dam_mult = bonus / 7;
    break;
  case SKILL_ASSAULT:
    dam_mult = bonus / 10;
    break;
  case SKILL_BASH:
    dam_mult = bonus / 20;
    break;
  case SKILL_RAMPAGE:
    dam_mult = bonus / 10;
    break;
  case SKILL_SHIELD_SLAM:
  case SKILL_WEAPON_PUNCH:
    dam_mult = bonus / 20;
    break;
  case SKILL_IMPALE:
  case SKILL_MINCE:
  case SKILL_THRUST:
  case SKILL_REND:
    dam_mult = bonus / 30;
    break;
  case SKILL_TUMBLE:
    if (IS_ROGUE(ch))
      dam_mult = bonus / 30;
    else
      dam_mult = bonus / 10;
    break;
  default:
    dam_mult = 1;
    break;
  }
  /*   send_to_char(ch, "dam is %d, bonus is %d, dam_mult is %d\r\n", dam, bonus, dam_mult);*/

  return (dam * dam_mult);
}

int whirlwind_mult(int level)
{
  return (1 + (level / 10));
}

ACMD(do_testcmd)
{
  char arg[MAX_INPUT_LENGTH], buf[MAX_INPUT_LENGTH];
  struct char_data *vict;

  half_chop(argument, arg, buf);

  if (!*arg)
  {
    send_to_char(ch, "test what on whom?\r\n");
    return;
  }
  if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_WORLD)))
  {
    send_to_char(ch, "%s", CONFIG_NOPERSON);
    return;
  }
  send_to_char(ch, "This is the test command.\n\r");
  act("You scream \tYcharge\tn!", FALSE, ch, NULL, NULL, TO_CHAR);
  act("You say \tOOLE\tn!", FALSE, ch, NULL, NULL, TO_CHAR);

  call_magic(ch, vict, NULL, SPELL_SANCTUARY, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_FURY, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_BLESS, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_HASTE, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_STONE_SKIN, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_STEEL_SKIN, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_ARMOR, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_STRENGTH, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_REGENERATION, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_BARD_REGEN, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_BARD_BLESS, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_BARD_RESISTS, 1000, CAST_SPELL);
  call_magic(ch, vict, NULL, SPELL_QUICKCAST, 1000, CAST_SPELL);
}

ACMD(do_ritual)
{
  char arg[MAX_INPUT_LENGTH];
  int cost = 100;
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_BARD_RITUAL);

  one_argument(argument, arg);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_BARD_RITUAL))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }

  if (GET_MANA(ch) < cost)
  {
    send_to_char(ch, "You don't have enough energy to perform a battle ritual.\r\n");
    return;
  }
  if (percent > prob)
  {
    send_to_char(ch, "You fumble about and fail the battle ritual.\r\n");
    assign_wait(ch);
    return;
  }

  if (char_has_mud_event(ch, eRITUAL))
  {
    send_to_char(ch, "You are already performing the battle ritual!\r\n");
    return;
  }

  act("You begin the battle ritual!", false, ch, 0, NULL, TO_CHAR);
  act("$n begins an ancient skaldic ritual!", FALSE, ch, 0, 0, TO_ROOM);

  GET_MANA(ch) -= cost;

  /* NEW_EVENT() will add a new mud event to the event list of the character.
   * This function below adds a new event of "eRITUAL", to "ch", and passes "NULL" as
   * additional data. The event will be called in "3 * PASSES_PER_SEC" or 3 seconds */
  NEW_EVENT(eRITUAL, ch, NULL, 3 * PASSES_PER_SEC);

  assign_wait(ch);
}

EVENTFUNC(event_ritual)
{
  struct char_data *ch, *tch;
  struct mud_event_data *pMudEvent;
  struct affected_type af;
  int cost = 100;
  int percent = rand_number(1, 101);
  int prob = 0;

  if (event_obj == NULL)
    return 0;

  pMudEvent = (struct mud_event_data *)event_obj;
  ch = (struct char_data *)pMudEvent->pStruct;
  prob = GET_SKILL(ch, SKILL_BARD_RITUAL);
  GET_MANA(ch) -= cost;

  if (GET_POS(ch) != POS_FIGHTING)
  {
    send_to_char(ch, "The battle is over, no need for the ritual!\n\r");
    act("$n stops $s ritual as combat ends.", false, ch, 0, NULL, TO_ROOM);
    return 0;
  }
  if (GET_MANA(ch) < cost)
  {
    send_to_char(ch, "You are exhausted from performing the ritual.\n\r");
    act("$n suddenly stops the ritual due to exhaustion.", false, ch, 0, NULL, TO_ROOM);
    return 0;
  }

  /* The "return" of the event function is the time until the event is called
   * again. If we return 0, then the event is freed and removed from the list, but
   * any other numerical response will be the delay until the next call */
  if (percent > prob)
  {
    send_to_char(ch, "You lost your place, you must restart the ritual.\r\n");
    act("$n seems to have lost $s place in the ritual.", false, ch, 0, NULL, TO_ROOM);
    check_improve(ch, SKILL_BARD_RITUAL, FALSE);
    return 0;
  }
  else
  {
    act("You continue performing the ancient skaldic battle ritual!", false, ch, 0, NULL, TO_CHAR);

    for (tch = world[IN_ROOM(ch)].people; tch != NULL; tch = tch->next_in_room)
    {
      if (!IS_NPC(tch))
      {
        if (!IS_AFFECTED(tch, AFF_RITUAL))
        {
          new_affect(&af);
          af.spell = SPELL_RITUAL;
          af.location = APPLY_HITROLL;
          af.modifier = 10;
          af.duration = 1;
          SET_BIT_AR(af.bitvector, AFF_RITUAL);
          affect_to_char(tch, &af);
        }
      }
    }
    check_improve(ch, SKILL_BARD_RITUAL, TRUE);
    return 7 * PASSES_PER_SEC;
  }
}

ACMD(do_garrotte)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *victim;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_GARROTTE))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }

  one_argument(argument, arg);

  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
      victim = FIGHTING(ch);
    else
    {
      send_to_char(ch, "Garrotte who?\r\n");
      return;
    }
  }
  if (victim == ch)
  {
    send_to_char(ch, "Aren't we funny today...\r\n");
    return;
  }
  if (!CONFIG_PK_ALLOWED && !IS_NPC(victim) && !IS_NPC(ch))
  {
    send_to_char(ch, "Not on players!\r\n");
    return;
  }
  /* peaceful rooms */
  if (ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  /* shopkeeper and MOB_NOKILL protection */
  if (!ok_damage_shopkeeper(ch, victim) || MOB_FLAGGED(victim, MOB_NOKILL))
  {
    send_to_char(ch, "This mob is protected.\r\n");
    return;
  }
  send_to_char(ch, "You silently maneuver behind %s, garrotte wire at the ready!\r\n", GET_SHORT(victim));
  assign_wait(ch);
  garrotte_combat(ch, victim);
}
void garrotte_combat(struct char_data *ch, struct char_data *victim)

{
  int percent = rand_number(1, 101); /* 101% is a complete failure */
  int prob = GET_SKILL(ch, SKILL_GARROTTE);

  /*   if (!FIGHTING(ch) || !FIGHTING(victim))
      return; */
  if (!prob)
  {
    send_to_char(ch, "You don't know how to do that!\r\n");
    return;
  }
  if (GET_POS(victim) <= POS_DEAD)
    return;

  // failed
  if (AWAKE(victim) && (percent > prob))
  {
    damage(ch, victim, 0, SKILL_GARROTTE);
    check_improve(ch, SKILL_GARROTTE, FALSE);
  }
  else // success
  {
    hit(ch, victim, SKILL_GARROTTE);
    check_improve(ch, SKILL_GARROTTE, TRUE);
  }
}
ACMD(do_rampage)
{
  // rampage skill not learned automatic failure
  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_RAMPAGE))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  rampage_combat(ch);
  assign_wait(ch);
}
void rampage_combat(struct char_data *ch)
{
  struct char_data *victim, *next_victim;
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_RAMPAGE);

  if (IS_NPC(ch) || !prob)
    return;

  if (percent > prob)
  {
    act("Your storm of steel is pathetic.  Do better.", FALSE, ch, 0, NULL, TO_CHAR);
    act("$n tries to storm the room with sword and shield, but fails!", TRUE, ch, 0, NULL, TO_NOTVICT);
    check_improve(ch, SKILL_RAMPAGE, FALSE);
    return;
  }
  else
  {
    act("You explode into a storm of sword and shield!", FALSE, ch, 0, NULL, TO_CHAR);
    act("$n becomes a whirlwind of sword and steel!", TRUE, ch, 0, NULL, TO_NOTVICT);
    for (victim = world[IN_ROOM(ch)].people; victim; victim = next_victim)
    {
      next_victim = victim->next_in_room;
      if (victim == ch)
        continue;
      if (!IS_NPC(victim) && GET_LEVEL(victim) >= LVL_IMMORT)
        continue;
      if (!CONFIG_PK_ALLOWED && !IS_NPC(ch) && !IS_NPC(victim))
        continue;
      if (!IS_NPC(ch) && IS_NPC(victim) && AFF_FLAGGED(victim, AFF_CHARM))
        continue;
      if (MOB_FLAGGED(victim, MOB_NOKILL))
        continue;
      hit(ch, victim, SKILL_RAMPAGE);
      check_improve(ch, SKILL_RAMPAGE, TRUE);
    }
  }
}

ACMD(do_spin_kick)
{
  // dirt skill not learned automatic failure
  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_SPIN_KICK))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  spinkick_combat(ch);
  assign_wait(ch);
}
void spinkick_combat(struct char_data *ch)
{
  struct char_data *victim, *next_victim;
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_SPIN_KICK);

  if (IS_NPC(ch) || !prob)
    return;

  // ch misses victim, using TYPE_UNDEFINED instead of SKILL_SPIN_KICK messages in <message> file.
  if (percent > prob)
  {
    act("You attempt to execute a beautiful spin kick, but slip and fall!", FALSE, ch, 0, NULL, TO_CHAR);
    act("$n tries to do a spin kick but slips and falls to the ground!", TRUE, ch, 0, NULL, TO_NOTVICT);
    check_improve(ch, SKILL_SPIN_KICK, FALSE);
    return;
  }
  else
  {
    act("You execute a beautiful spin kick!", FALSE, ch, 0, NULL, TO_CHAR);
    act("$n executes a beautiful spin kick!", TRUE, ch, 0, NULL, TO_NOTVICT);
    for (victim = world[IN_ROOM(ch)].people; victim; victim = next_victim)
    {
      next_victim = victim->next_in_room;
      if (victim == ch)
        continue;
      if (!IS_NPC(victim) && GET_LEVEL(victim) >= LVL_IMMORT)
        continue;
      if (!CONFIG_PK_ALLOWED && !IS_NPC(ch) && !IS_NPC(victim))
        continue;
      if (!IS_NPC(ch) && IS_NPC(victim) && AFF_FLAGGED(victim, AFF_CHARM))
        continue;
      if (MOB_FLAGGED(victim, MOB_NOKILL))
        continue;
      hit(ch, victim, SKILL_SPIN_KICK);
      check_improve(ch, SKILL_SPIN_KICK, TRUE);
    }
  }
}

ACMD(do_dirt_kick)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *victim;

  // dirt skill not learned automatic failure
  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_DIRT_KICK))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }
  one_argument(argument, arg);

  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
      victim = FIGHTING(ch);
    else
    {
      send_to_char(ch, "Dirt Kick who?\r\n");
      return;
    }
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  if (MOB_FLAGGED(victim, MOB_NOKILL))
  {
    send_to_char(ch, "This mob is protected.\r\n");
    return;
  }
  // do nothing if trying to dirt kick self
  if (victim == ch)
  {
    send_to_char(ch, "Aren't we funny today...\r\n");
    return;
  }
  dirtkick_combat(ch, victim);
  assign_wait(ch);
}

void dirtkick_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_DIRT_KICK);
  struct affected_type af;

  if (IS_NPC(ch) || !prob)
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  // ch misses victim, using TYPE_UNDEFINED instead of SKILL_DIRT_KICK messages in <message> file.
  if (percent > prob)
  {
    act("You try to kick dirt in $N's eyes, but slip and fall!", FALSE, ch, 0, victim, TO_CHAR);
    act("$n tries to kick dirt in $N's eyes, but slips and falls to the ground!", TRUE, ch, 0, victim, TO_NOTVICT);
    damage(ch, victim, 0, TYPE_UNDEFINED);
    check_improve(ch, SKILL_DIRT_KICK, FALSE);
  }
  else
  {
    // we have a chance to hit!
    // check to see if mob can be blinded or not
    if (MOB_FLAGGED(victim, MOB_NOBLIND) || MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      act("You kick dirt in $N's face, but nothing happens.", FALSE, ch, 0, victim, TO_CHAR);
    }
    else
    {
      // if vict is not affected by blind then apply the debuffs
      if (!AFF_FLAGGED(victim, AFF_BLIND) && !MOB_FLAGGED(victim, MOB_NO_DEBUFF))
      {
        new_affect(&af);
        af.spell = SKILL_DIRT_KICK;
        af.location = APPLY_HITROLL;
        af.modifier = -10;
        af.duration = 1;
        SET_BIT_AR(af.bitvector, AFF_BLIND);
        affect_to_char(victim, &af);

        new_affect(&af);
        af.spell = SKILL_DIRT_KICK;
        af.location = APPLY_AC;
        af.modifier = 40;
        af.duration = 1;
        SET_BIT_AR(af.bitvector, AFF_BLIND);
        affect_to_char(victim, &af);

        damage(ch, victim, rand_number(1, GET_LEVEL(ch)), TYPE_UNDEFINED);
        act("$N is temporarily blinded.", TRUE, ch, 0, victim, TO_NOTVICT);
        act("You kick dirt in $N's face!", FALSE, ch, 0, victim, TO_CHAR);
        act("Your dirt kick temporarily blinds $N.", FALSE, ch, 0, victim, TO_CHAR);
      }
      else
      {
        damage(ch, victim, rand_number(1, GET_LEVEL(ch)), TYPE_UNDEFINED);
        act("You kick dirt in $N's eyes!", FALSE, ch, 0, victim, TO_CHAR);
        act("$n kicks dirt in $N's eyes!", TRUE, ch, 0, victim, TO_NOTVICT);
      }
      check_improve(ch, SKILL_DIRT_KICK, TRUE);
    }
  }
}

ACMD(do_rescue)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *vict, *tmp_ch;
  int percent, prob;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_RESCUE))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }

  one_argument(argument, arg);

  if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "Whom do you want to rescue?\r\n");
    return;
  }
  if (vict == ch)
  {
    send_to_char(ch, "Rescue yourself?\r\n");
    return;
  }
  if (FIGHTING(ch) == vict)
  {
    send_to_char(ch, "How can you rescue someone you are trying to kill?\r\n");
    return;
  }
  for (tmp_ch = world[IN_ROOM(ch)].people; tmp_ch && (FIGHTING(tmp_ch) != vict); tmp_ch = tmp_ch->next_in_room)
    ;

  if ((FIGHTING(vict) != NULL) && (FIGHTING(ch) == FIGHTING(vict)) && (tmp_ch == NULL))
  {
    tmp_ch = FIGHTING(vict);
    if (FIGHTING(tmp_ch) == ch)
    {
      send_to_char(ch, "You have already rescued %s from %s.\r\n", GET_NAME(vict), GET_NAME(FIGHTING(ch)));
      return;
    }
  }

  if (!tmp_ch)
  {
    act("But nobody is fighting $M!", FALSE, ch, 0, vict, TO_CHAR);
    return;
  }
  percent = rand_number(1, 101); /* 101% is a complete failure */
  prob = GET_SKILL(ch, SKILL_RESCUE);

  if (percent > prob)
  {
    send_to_char(ch, "You fail the rescue!\r\n");
    check_improve(ch, SKILL_RESCUE, FALSE);
    return;
  }
  send_to_char(ch, "Banzai!  To the rescue...\r\n");
  act("You are rescued by $n, you are confused!", FALSE, ch, 0, vict, TO_VICT);
  act("$n heroically rescues $N!", FALSE, ch, 0, vict, TO_BRIEF);
  check_improve(ch, SKILL_RESCUE, TRUE);
  if (FIGHTING(vict) == tmp_ch)
    stop_fighting(vict);
  if (FIGHTING(tmp_ch))
    stop_fighting(tmp_ch);
  if (FIGHTING(ch))
    stop_fighting(ch);

  set_fighting(ch, tmp_ch);
  set_fighting(tmp_ch, ch);
  assign_wait(ch);
}
ACMD(do_silent_rescue)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *vict, *tmp_ch;
  int percent, prob;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_RESCUE))
    return;

  one_argument(argument, arg);

  if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
    return;

  if (IS_NPC(vict))
    return;

  if (vict == ch)
    return;

  if (FIGHTING(ch) == vict)
    return;

  for (tmp_ch = world[IN_ROOM(ch)].people; tmp_ch && (FIGHTING(tmp_ch) != vict);
       tmp_ch = tmp_ch->next_in_room)
    ;

  if ((FIGHTING(vict) != NULL) && (FIGHTING(ch) == FIGHTING(vict)) && (tmp_ch == NULL))
  {
    tmp_ch = FIGHTING(vict);
    if (FIGHTING(tmp_ch) == ch)
      return;
  }

  if (!tmp_ch)
    return;

  percent = rand_number(1, 101);
  prob = GET_SKILL(ch, SKILL_RESCUE);

  if (percent > prob)
  {
    send_to_char(ch, "You fail the rescue!\r\n");
    check_improve(ch, SKILL_RESCUE, FALSE);
    return;
  }
  send_to_char(ch, "Banzai!  To the rescue...\r\n");
  act("You are rescued by $n, you are confused!", FALSE, ch, 0, vict, TO_VICT);
  act("$n heroically rescues $N!", FALSE, ch, 0, vict, TO_BRIEF);
  check_improve(ch, SKILL_RESCUE, TRUE);
  if (FIGHTING(vict) == tmp_ch)
    stop_fighting(vict);
  if (FIGHTING(tmp_ch))
    stop_fighting(tmp_ch);
  if (FIGHTING(ch))
    stop_fighting(ch);

  set_fighting(ch, tmp_ch);
  set_fighting(tmp_ch, ch);
  set_fighting(vict, tmp_ch);

  GET_FOCUSED(vict) = 0;

  if (IS_AFFECTED(vict, AFF_FOCUSED))
    REMOVE_BIT_AR(AFF_FLAGS(vict), AFF_FOCUSED);

  assign_wait(ch);
}
double check_rogue_critical(struct char_data *ch)
{
  int tof_check = FALSE;
  int crit_check = FALSE;
  int anat_check = FALSE;
  double mult = 0.0;

  if (!IS_ROGUE(ch))
    return 0;
  if (GET_POS(ch) != POS_FIGHTING)
    return 0;

  if (GET_SKILL(ch, SKILL_CRITICAL_HIT) &&
      (GET_SKILL(ch, SKILL_CRITICAL_HIT) + GET_LUCK(ch) + GET_DEX(ch) >= rand_number(1, 201)))
  {
    check_improve(ch, SKILL_CRITICAL_HIT, TRUE);
    crit_check = TRUE;

    /* Anatomy Lessons come after critical */
    if (GET_SKILL(ch, SKILL_ANATOMY_LESSONS) &&
        (GET_SKILL(ch, SKILL_ANATOMY_LESSONS) + GET_LUCK(ch) + GET_DEX(ch) >= rand_number(1, 300)))
    {
      check_improve(ch, SKILL_ANATOMY_LESSONS, TRUE);
      anat_check = TRUE;
    }
    else
      check_improve(ch, SKILL_ANATOMY_LESSONS, FALSE);

    /* Check for TOF success */
    if (GET_SKILL(ch, SKILL_TWIST_OF_FATE) &&
        (GET_SKILL(ch, SKILL_TWIST_OF_FATE) + GET_LUCK(ch) + GET_DEX(ch) >= rand_number(1, 400)))
    {
      check_improve(ch, SKILL_TWIST_OF_FATE, TRUE);
      tof_check = TRUE;
    }
    else
      check_improve(ch, SKILL_TWIST_OF_FATE, FALSE);

    /* TOF does the most damage */
    if (tof_check == TRUE)
    {
      //      mult = 6;
      mult = 2.0;
      send_to_char(ch, "%sFate bends to your will! You exploit a vulnerability!%s\r\n", QBBLU, CCNRM(ch, C_NRM));
      return (mult);
    }
    /* Anatomy Lessons does the middle damage */
    else if (anat_check == TRUE)
    {
      //      mult = 4;
      mult = 1.0;
      send_to_char(ch, "%sYour anatomy lessons pay off!  You struck a nerve!%s\r\n", QBBLU, CCNRM(ch, C_NRM));
      return (mult);
    }
    /* Critical Hit does the least damage*/
    else if (crit_check == TRUE)
    {
      //      mult = 2;
      mult = 0.5;
      send_to_char(ch, "%sYour training pays off as you strike a critical area!%s\r\n", QBBLU, CCNRM(ch, C_NRM));
      return (mult);
    }
  }
  else
  {
    check_improve(ch, SKILL_CRITICAL_HIT, FALSE);
    return (0);
  }
  return 0;
}

int check_block(struct char_data *ch, struct char_data *victim)
{
  int block_skill = GET_SKILL(ch, SKILL_SHIELD_BLOCK) + GET_SKILL(ch, SKILL_SHIELD_MASTER) +
                    GET_LUCK(ch) + GET_STR(ch);
  int block_chance = rand_number(1, 500);
  if (IS_KNIGHT(ch) && GET_SKILL(ch, SKILL_SHIELD_BLOCK))
  {
    if (block_skill > block_chance)
    {
      act("You step in front of $N, blocking $S from fleeing!", false, ch, 0, victim, TO_CHAR);
      act("$n steps in front of $N and blocks $S from fleeing!", TRUE, ch, 0, victim, TO_ROOM);
      GET_MOVE(victim) -= 10;
      return (TRUE);
    }
    else
      return (FALSE);
  }
  return (FALSE);
}

void check_disembowel(struct char_data *ch, struct char_data *victim)
{
  if (!IS_NPC(victim))
    return;
  if (!IS_ROGUE(ch))
    return;
  if (MOB_FLAGGED(victim, MOB_NO_DISEMBOWEL))
    return;
  if (GET_POS(victim) < POS_STUNNED)
    return;
  if (GET_POS(ch) != POS_FIGHTING)
    return;
  if (FIGHTING(ch) != victim)
    return;

  int disem_skill = GET_SKILL(ch, SKILL_DISEMBOWEL) + GET_SKILL(ch, SKILL_TWIST_OF_FATE) + GET_LUCK(ch) + GET_DEX(ch);
  int disem_chance = rand_number(1, 1000);
  long health = ((long)GET_HIT(victim) * (long)100) / (long)GET_MAX_HIT(victim);

  if (health > 25)
    return;
  else
  {
    if (disem_skill > disem_chance)
    {
      act("You jam your blade into $N's stomach and disembowel $M!", false, ch, 0, victim, TO_CHAR);
      act("$n rips out $N's entrails, blood and guts everywhere!", TRUE, ch, 0, victim, TO_ROOM);
      disembowel(ch, victim);
    }
    else
    {
      send_to_char(ch, "You miss an opportunity to disembowel %s!\r\n", GET_NAME(victim));
      check_improve(ch, SKILL_DISEMBOWEL, FALSE);
      return;
    }
  }
}

ACMD(do_identify)
{
  struct obj_data *obj;
  struct char_data *victim;
  int i, found;
  size_t len;
  char buf[MAX_STRING_LENGTH];
  char arg[MAX_INPUT_LENGTH];
  one_argument(argument, arg);

  if (IS_NPC(ch) || !PLR_FLAGGED(ch, PLR_RANK_IDENTIFY))
  {
    send_to_char(ch, "You aren't wise enough to identify things.\r\n");
    return;
  }
  if (!*arg)
  {
    send_to_char(ch, "Identify what?\r\n");
    return;
  }
  if ((obj = get_obj_vis(ch, arg, NULL)) == NULL)
  {
    if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
    {
      send_to_char(ch, "You can't seem to find them.\r\n");
      return;
    }
    if (IS_NPC(victim))
    {
      send_to_char(ch, "You cannot identify NPCs.\r\n");
      return;
    }
    else
    { /* victim */
      send_to_char(ch, "Name: %s\r\n", GET_NAME(victim));
      if (!IS_NPC(victim))
        send_to_char(ch, "%s is %d years, %d months, %d days and %d hours old.\r\n",
                     GET_NAME(victim), age(victim)->year, age(victim)->month,
                     age(victim)->day, age(victim)->hours);
      send_to_char(ch, "Height %d cm, Weight %d pounds\r\n", GET_HEIGHT(victim), GET_WEIGHT(victim));
      send_to_char(ch, "Level: %d, Hits: %d, Mana: %d\r\n", GET_LEVEL(victim), GET_HIT(victim), GET_MANA(victim));
      send_to_char(ch, "AC: %d, Hitroll: %d, Damroll: %d\r\n", compute_armor_class(victim), GET_HITROLL(victim), GET_DAMROLL(victim));
      send_to_char(ch, "Str: %d, Int: %d, Wis: %d, Dex: %d, Con: %d, Luck: %d\r\n",
                   GET_STR(victim), GET_INT(victim),
                   GET_WIS(victim), GET_DEX(victim), GET_CON(victim), GET_LUCK(victim));
    }
  }
  /*   if ((obj = get_obj_vis(ch, arg, NULL)) != NULL) */
  if (((obj = get_obj_in_list_vis(ch, arg, NULL, ch->carrying)) != NULL) || ((obj = get_obj_in_equip_vis(ch, arg, NULL, ch->equipment)) != NULL))
  {
    char bitbuf[MAX_STRING_LENGTH];

    sprinttype(GET_OBJ_TYPE(obj), item_types, bitbuf, sizeof(bitbuf));
    send_to_char(ch, "You feel informed:\r\nObject '%s', Item type: %s, Item owner: %s\r\n", obj->short_description, bitbuf, obj->owner);

    sprintbitarray(GET_OBJ_WEAR(obj), wear_bits, TW_ARRAY_MAX, buf);
    send_to_char(ch, "Can be worn on: %s\r\n", buf);

    if (GET_OBJ_AFFECT(obj))
    {
      sprintbitarray(GET_OBJ_AFFECT(obj), affected_bits, AF_ARRAY_MAX, bitbuf);
      send_to_char(ch, "Item will give you following abilities:  %s\r\n", bitbuf);
    }

    sprintbitarray(GET_OBJ_EXTRA(obj), extra_bits, EF_ARRAY_MAX, bitbuf);
    send_to_char(ch, "Item is: %s\r\n", bitbuf);

    send_to_char(ch, "Weight: %d, Value: %d, Timer, %d Rent: %d, Min. level: %d\r\n",
                 GET_OBJ_WEIGHT(obj), GET_OBJ_COST(obj), GET_OBJ_TIMER(obj), GET_OBJ_RENT(obj), GET_OBJ_LEVEL(obj));

    switch (GET_OBJ_TYPE(obj))
    {
    case ITEM_SCROLL:
    case ITEM_POTION:
      len = i = 0;

      if (GET_OBJ_VAL(obj, 1) >= 1)
      {
        i = snprintf(bitbuf + len, sizeof(bitbuf) - len, " %s", skill_name(GET_OBJ_VAL(obj, 1)));
        if (i >= 0)
          len += i;
      }

      if (GET_OBJ_VAL(obj, 2) >= 1 && len < sizeof(bitbuf))
      {
        i = snprintf(bitbuf + len, sizeof(bitbuf) - len, " %s", skill_name(GET_OBJ_VAL(obj, 2)));
        if (i >= 0)
          len += i;
      }

      if (GET_OBJ_VAL(obj, 3) >= 1 && len < sizeof(bitbuf))
      {
        snprintf(bitbuf + len, sizeof(bitbuf) - len, " %s", skill_name(GET_OBJ_VAL(obj, 3)));
      }

      send_to_char(ch, "This %s casts: %s\r\n", item_types[(int)GET_OBJ_TYPE(obj)], bitbuf);
      break;
    case ITEM_WAND:
    case ITEM_STAFF:
      send_to_char(ch, "This %s casts: %s\r\nIt has %d maximum charge%s and %d remaining.\r\n",
                   item_types[(int)GET_OBJ_TYPE(obj)], skill_name(GET_OBJ_VAL(obj, 3)),
                   GET_OBJ_VAL(obj, 1), GET_OBJ_VAL(obj, 1) == 1 ? "" : "s", GET_OBJ_VAL(obj, 2));
      break;
    case ITEM_WEAPON:
      send_to_char(ch, "Damage Dice is '%dD%d' for an average per-round damage of %.1f.\r\n",
                   GET_OBJ_VAL(obj, 1), GET_OBJ_VAL(obj, 2), ((GET_OBJ_VAL(obj, 2) + 1) / 2.0) * GET_OBJ_VAL(obj, 1));
      break;
    case ITEM_ARMOR:
      send_to_char(ch, "AC-apply is %d\r\n", GET_OBJ_VAL(obj, 0));
      sprintbitarray(GET_OBJ_WEAR(obj), wear_bits, TW_ARRAY_MAX, buf);
      send_to_char(ch, "Can be worn on: %s\r\n", buf);
      break;
    case ITEM_TOKEN:
      send_to_char(ch, "Questpoints: %d\n\r", GET_OBJ_VAL(obj, 0));
      break;
    }
    found = FALSE;
    for (i = 0; i < MAX_OBJ_AFFECT; i++)
    {
      if ((obj->affected[i].location != APPLY_NONE) &&
          (obj->affected[i].modifier != 0))
      {
        if (!found)
        {
          send_to_char(ch, "Can affect you as :\r\n");
          found = TRUE;
        }
        sprinttype(obj->affected[i].location, apply_types, bitbuf, sizeof(bitbuf));
        send_to_char(ch, "   Affects: %s By %d\r\n", bitbuf, obj->affected[i].modifier);
      }
    }
  }
  else
  {
    send_to_char(ch, "You can't seem to find it.\r\n");
    return;
  }
}

ACMD(do_fury)
{
  if (IS_NPC(ch) || !PLR_FLAGGED(ch, PLR_RANK_FURY))
  {
    send_to_char(ch, "You are not powerful enough to fury.\r\n");
    return;
  }
  if (IS_AFFECTED(ch, AFF_FURY))
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_FURY);
  if (!IS_AFFECTED(ch, AFF_RANK_FURY))
  {
    send_to_char(ch, "Your face turns red as you become furious!\n\r");
    act("$n becomes furious!", false, ch, 0, 0, TO_NOTVICT);
    SET_BIT_AR(AFF_FLAGS(ch), AFF_RANK_FURY);
    return;
  }
  if (IS_AFFECTED(ch, AFF_RANK_FURY))
  {
    if (FIGHTING(ch) != NULL)
    {
      act("You cannot think right now, you are furious!", false, ch, 0, 0, TO_CHAR);
      return;
    }
    else
    {
      act("You calm down.", false, ch, 0, 0, TO_CHAR);
      act("$n calms down.", false, ch, 0, 0, TO_NOTVICT);
      REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_RANK_FURY);
      return;
    }
  }
}
ACMD(do_relocate)
{

  struct char_data *victim;
  char arg[MAX_INPUT_LENGTH];
  one_argument(argument, arg);
  int target;

  if (IS_NPC(ch) || !PLR_FLAGGED(ch, PLR_RANK_RELOC))
  {
    send_to_char(ch, "You are not powerful enough to relocate!\r\n");
    return;
  }

  // Rooms we cannot relocate from
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PRIVATE))
  {
    send_to_char(ch, "Something prevents you from leaving the room.\r\n");
    return;
  }
  if (!*arg)
  {
    send_to_char(ch, "Relocate to whom?\r\n");
    return;
  }
  else
  {
    if (!(victim = get_player_vis(ch, arg, NULL, FIND_CHAR_WORLD)))
      send_to_char(ch, "You can't seem to find them.\r\n");
    else if (IS_NPC(victim))
      send_to_char(ch, "You can only relocate to players.\r\n");
    else if (ch == victim)
      send_to_char(ch, "You cannot relocate to yourself.\r\n");
    else if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_PRIVATE) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_TUNNEL) ||
             ROOM_FLAGGED(IN_ROOM(victim), ROOM_GODROOM) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTRACK) ||
             ROOM_FLAGGED(IN_ROOM(victim), ROOM_PURGATORY) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTELEPORT))
      send_to_char(ch, "Something prevents you from reaching %s!\r\n", GET_NAME(victim));
    else if (GET_LEVEL(ch) < GET_LEVEL(victim))
      send_to_char(ch, "You are not powerful enough.\r\n");
    else if (IN_ROOM(victim) == IN_ROOM(ch))
      act("You are already in the same room as $N.", false, ch, 0, victim, TO_CHAR);
    else
    {
      act("$n vanises abruptly.", true, ch, 0, 0, TO_ROOM);
      target = victim->in_room;
      char_from_room(ch);
      char_to_room(ch, target);
      act("$n relocates $mself to you.", true, ch, 0, victim, TO_VICT);
      act("$n relocates to $N!", true, ch, 0, victim, TO_BRIEF);
      act("You relocate to $N!", false, ch, 0, victim, TO_CHAR);
      do_look(ch, "", 0, 0);
      return;
    }
    return;
  }
}
ACMD(do_recall)
{
  if (!PLR_FLAGGED(ch, PLR_RANK_RECALL))
  {
    send_to_char(ch, "You are not powerful enough to recall!\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_NORECALL))
  {
    send_to_char(ch, "You cannot recall from this room!");
    return;
  }

  act("$n disappears.", TRUE, ch, 0, 0, TO_ROOM);
  char_from_room(ch);
  char_to_room(ch, r_mortal_start_room);
  act("$n appears in the middle of the room.", TRUE, ch, 0, 0, TO_ROOM);
  look_at_room(ch, 0);
  entry_memory_mtrigger(ch);
  greet_mtrigger(ch, -1);
  greet_memory_mtrigger(ch);
}
int check_damage_reduction(struct char_data *ch, struct char_data *victim)
{
  /*
   * victim is who is getting damaged
   * ch is who is doing the damage
   *
   * with positive dr victim takes less damage
   */

  int dr = 0;

  if (IS_NPC(victim))
  {
    if (GET_LEVEL(victim) > GET_LEVEL(ch))
      dr += (GET_LEVEL(victim) - GET_LEVEL(ch));

    if (MOB_FLAGGED(victim, MOB_MELEE))
      dr -= 15;
    if (MOB_FLAGGED(victim, MOB_HEALER))
      dr -= 5;
    if (MOB_FLAGGED(victim, MOB_CASTER))
      dr -= 10;
    if (MOB_FLAGGED(victim, MOB_TANK))
      dr += 10;

    if (AFF_FLAGGED(victim, AFF_SANCTUARY) || AFF_FLAGGED(victim, AFF_RANK_SANC))
      dr += 10;

    if (AFF_FLAGGED(victim, AFF_DEFENSE) && !IS_AFFECTED(victim, AFF_WITHER))
      dr += 5;

    if (AFF_FLAGGED(victim, AFF_OFFENSE))
      dr -= 10;

    if (AFF_FLAGGED(victim, AFF_FURY) || AFF_FLAGGED(victim, AFF_RANK_FURY))
      dr -= 10;

    if (AFF_FLAGGED(victim, AFF_RAGE))
      dr -= 10;

    if (AFF_FLAGGED(victim, AFF_RESIST_EVIL))
      if (GET_ALIGNMENT(ch) <= -500)
        dr += 5;

    if (AFF_FLAGGED(victim, AFF_RESIST_GOOD))
      if (GET_ALIGNMENT(ch) > -500)
        dr += 5;

    /* Bard ritual makes bard (ch) do more damage to NPC (victim) */
    if (IS_AFFECTED(ch, AFF_RITUAL) && IS_BARD(ch))
      dr -= 10;

    if (AFF_FLAGGED(victim, AFF_DIVINE_SHIELD))
      dr = 100;

    return dr;
  }

  if (!IS_NPC(victim))
  {
    if (GET_LEVEL(victim) > GET_LEVEL(ch))
      dr += (GET_LEVEL(victim) - GET_LEVEL(ch));

    if (AFF_FLAGGED(victim, AFF_SANCTUARY) || AFF_FLAGGED(victim, AFF_RANK_SANC))
      dr += 25;

    if (AFF_FLAGGED(victim, AFF_RESIST_EVIL))
      if (GET_ALIGNMENT(ch) <= -500)
        dr += 5;

    if (AFF_FLAGGED(victim, AFF_RESIST_GOOD))
      if (GET_ALIGNMENT(ch) > -500)
        dr += 5;

    if (AFF_FLAGGED(victim, AFF_FURY) || AFF_FLAGGED(victim, AFF_RANK_FURY))
      dr -= 10;

    if (AFF_FLAGGED(victim, AFF_RAGE))
      dr -= 10;

    if (AFF_FLAGGED(victim, AFF_OFFENSE))
    {
      if (GET_SKILL(victim, SKILL_OFFENSIVE_STANCE) >= rand_number(1, 101))
      {
        dr -= 10;
        check_improve(victim, SKILL_OFFENSIVE_STANCE, TRUE);
      }
      else
      {
        dr -= 20;
        check_improve(victim, SKILL_OFFENSIVE_STANCE, FALSE);
      }
    }
    if (AFF_FLAGGED(victim, AFF_DEFENSE) && !IS_AFFECTED(victim, AFF_WITHER))
    {
      if (GET_SKILL(victim, SKILL_DEFENSIVE_STANCE) >= rand_number(1, 101))
      {
        dr += 10;
        check_improve(victim, SKILL_DEFENSIVE_STANCE, TRUE);
      }
      else
      {
        dr += 5;
        check_improve(victim, SKILL_DEFENSIVE_STANCE, FALSE);
      }
    }
    if (IS_AFFECTED(victim, AFF_RITUAL) && IS_BARD(victim))
      dr += 10;

    if (IS_AFFECTED(victim, AFF_BOLSTER_ALLY) && !IS_KNIGHT(victim))
      dr += 10;

    if (GET_SKILL(victim, SKILL_DAMAGE_REDUCTION) >= rand_number(1, 101))
    {
      switch (GET_CON(victim))
      {
      case 21:
        dr += 1;
        break;
      case 22:
        dr += 2;
        break;
      case 23:
        dr += 3;
        break;
      case 24:
        dr += 4;
        break;
      case 25:
      case 26:
      case 27:
      case 28:
      case 29:
      case 30:
      case 31:
      case 32:
      case 33:
      case 34:
      case 35:
      case 36:
      case 37:
      case 38:
      case 39:
      case 40:
      case 41:
      case 42:
      case 43:
      case 44:
      case 45:
      case 46:
      case 47:
      case 48:
      case 49:
      case 50:
        dr += 5;
        break;
      default:
        dr += 0;
        break;
      }
      check_improve(victim, SKILL_DAMAGE_REDUCTION, TRUE);
    }
    else
      check_improve(victim, SKILL_DAMAGE_REDUCTION, FALSE);

    return dr;
  }
  return 0;
}

/* simple utility function to check if ch is tanking */
bool is_tanking(struct char_data *ch)
{
  struct char_data *vict;
  for (vict = world[ch->in_room].people; vict; vict = vict->next_in_room)
  {
    if (FIGHTING(vict) == ch)
      return TRUE;
  }

  return FALSE;
}

ACMD(do_guard)
{
  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_GUARD))
  {
    send_to_char(ch, "You do not know how to guard.\r\n");
    return;
  }
  if (!IS_AFFECTED(ch, AFF_GUARD))
  {
    send_to_char(ch, "Your begin guarding your group members!\n\r");
    SET_BIT_AR(AFF_FLAGS(ch), AFF_GUARD);
    return;
  }
  else if (IS_AFFECTED(ch, AFF_GUARD))
  {
    act("You stop guarding your group.", false, ch, 0, 0, TO_CHAR);
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_GUARD);
    return;
  }
}

ACMD(do_scorn)
{
  struct char_data *victim;
  char name[256];

  one_argument(argument, name);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_SCORN))
  {
    send_to_char(ch, "You have no idea how to do that.\r\n");
    return;
  }

  if (!(victim = get_char_vis(ch, name, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && !victim)
      victim = FIGHTING(ch);
    else
    {
      send_to_char(ch, "Who do you wish to scorn?\n\r");
      return;
    }
  }
  if (victim == ch)
  {
    send_to_char(ch, "Your mental health is worth more.\n\r");
    return;
  }
  if (!IS_NPC(victim))
  {
    send_to_char(ch, "Why would you be so mean?\n\r");
    return;
  }
  if (ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "Behave yourself here please!\n\r");
    return;
  }
  assign_wait(ch);
  scorn_combat(ch, victim);
  return;
}
void scorn_combat(struct char_data *ch, struct char_data *victim)
{
  int level = GET_SKILL(ch, SKILL_SCORN) + spells_affects(ch) + GET_LUCK(ch) + GET_COMBAT_POWER(ch);
  struct affected_type af;
  if (IS_NPC(ch))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;
  send_to_char(ch, "%sYou express your scorn for %s.%s\r\n", CBYEL(ch, C_NRM), GET_SHORT(victim), CCNRM(ch, C_NRM));

  if (!FIGHTING(victim))
    set_fighting(victim, ch);

  if (!FIGHTING(ch))
    set_fighting(ch, victim);

  if (GET_SKILL(ch, SKILL_SCORN) + GET_LUCK(ch) >= rand_number(1, 200))
    check_improve(ch, SKILL_SCORN, TRUE);
  else
    check_improve(ch, SKILL_SCORN, FALSE);

  if (victim_savingthrow(victim, ch, SAVING_SPELL, SPELL_BARD_SCORN, (int)(level / 10)) || MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    send_to_char(ch, "%s resists your scornful words.\r\n", GET_SHORT(victim));
  else
  {
    send_to_char(ch, "%sAWWWW, you hurt %s's feelings.  Poor baby!%s\r\n", CBYEL(ch, C_NRM), GET_SHORT(victim), CCNRM(ch, C_NRM));
    new_affect(&af);
    af.spell = SPELL_BARD_SCORN;
    af.location = APPLY_SAVING_SPELL;
    af.modifier = dice(1, 5);
    af.duration = 1;
    affect_join(victim, &af, TRUE, FALSE, TRUE, FALSE);
  }
  return;
}

void wardance_combat(struct char_data *ch, struct char_data *victim)
{
  int num = rand_number(1, 201);
  int lrn = GET_SKILL(ch, SKILL_WAR_DANCE) + GET_LUCK(ch);
  int prob = GET_SKILL(ch, SKILL_WAR_DANCE);
  bool proc = FALSE;

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (IS_AFFECTED(ch, AFF_WAR_DANCE))
    lrn += GET_DEX(ch);
  else
    return;

  if (lrn >= num)
  {
    switch (rand_number(1, 2))
    {
    case 1:
      tumble_combat(ch, victim);
      break;
    case 2:
      scorn_combat(ch, victim);
      break;
    default:
      break;
    }
    proc = TRUE;
  }
  if (proc)
    check_improve(ch, SKILL_WAR_DANCE, TRUE);
  else
    check_improve(ch, SKILL_WAR_DANCE, FALSE);
}
void stop_rally_cry(struct char_data *ch)
{
  struct affected_type *rally;
  REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_RALLY);
  affect_from_char(ch, SPELL_BARD_RALLY);
  for (rally = ch->affected; rally; rally = rally->next)
  {
    if (rally->spell == spell_type(ch, SPELL_BARD_RALLY))
      affect_remove(ch, rally);
  }
  /*   send_to_char(ch, "You no longer hear the rallying cry.\r\n"); */
}
void check_rallying_cry(struct char_data *ch, struct char_data *victim, int rc_num_attack, int rc_dw_num_att, int rc_sh_num_att, int rc_unarmed_num_att)
{
  if (!IS_BARD(ch))
  {
    send_to_char(ch, "Your courage is boosted by a rallying cry!\r\n");
    hit(ch, FIGHTING(ch), TYPE_UNDEFINED);
  }
  else
  {
    send_to_char(ch, "You charge forward while screaming a rallying cry!\r\n");
    do
    {
      if (rc_num_attack > 0)
      {
        hit(ch, FIGHTING(ch), TYPE_UNDEFINED);
        rc_num_attack--;
      }
      if (rc_dw_num_att > 0)
      {
        hit(ch, FIGHTING(ch), SKILL_DUAL_WIELD);
        rc_dw_num_att--;
      }
      if (rc_sh_num_att > 0)
      {
        hit(ch, FIGHTING(ch), SKILL_SHIELD_MASTER);
        rc_sh_num_att--;
      }
      if (rc_unarmed_num_att > 0)
      {
        hit(ch, FIGHTING(ch), TYPE_UNDEFINED);
        rc_unarmed_num_att--;
      }
    } while (rc_num_attack > 0 || rc_dw_num_att > 0 || rc_sh_num_att > 0 || rc_unarmed_num_att > 0);
  }
  stop_rally_cry(ch);
  return;
}
ACMD(do_shepherd)
{
  int spell;

  if (IS_NPC(ch) || !IS_PRIEST(ch))
    return;

  skip_spaces(&argument);
  if (!*argument)
  {
    send_to_char(ch, "You must choose a healing spell for your flock.\r\n");
    return;
  }
  if (is_abbrev(argument, "none"))
  {
    GET_SHEPHERD(ch) = 0;
    send_to_char(ch, "You will no longer shepherd your group.\r\n");
    save_char(ch);
    return;
  }
  spell = find_skill_num(argument);
  if (spell < 1)
  {
    send_to_char(ch, "That is not a valid option.\r\n");
    return;
  }
  if (IS_SET(spell_info[spell].routines, MAG_POINTS))
  {
    if (spell == SPELL_BARD_HEAL || spell == SPELL_BARD_HEAL2 || spell == SPELL_BARD_HEAL3)
    {
      send_to_char(ch, "You may only shepherd your flock with healing spells.\r\n");
      return;
    }
    else
    {
      send_to_char(ch, "You begin shepherding your flock with %s.\r\n", spell_info[spell].name);
      GET_SHEPHERD(ch) = spell;
      save_char(ch);
      return;
    }
  }
  else
  {
    send_to_char(ch, "You may only shepherd your flock with healing spells.\r\n");
    return;
  }
}
static int shepherd_manacost(struct char_data *ch, int spellnum)
{
  int mana = MAX(spell_info[spellnum].mana_max - (spell_info[spellnum].mana_change * (GET_LEVEL(ch) - spell_info[spellnum].min_level[(int)GET_CLASS(ch)])), spell_info[spellnum].mana_min);
  return mana;
}
void check_priest_shepherd(struct char_data *ch)
{
  struct char_data *groupie;
  int percent;
  int spellnum = GET_SHEPHERD(ch);
  int mana = shepherd_manacost(ch, spellnum);
  int wait = PULSE_CASTING;

  if (IS_NPC(ch) || !IS_PRIEST(ch))
    return;
  if (!GET_SKILL(ch, SKILL_SHEPHERD))
    return;
  if (mana > GET_MANA(ch))
    return;
  if (!GET_SHEPHERD(ch))
    return;

/*   mana -= spells_healing(ch); */

  if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
  {
    struct iterator_data Iterator;

    groupie = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
    for (; groupie; groupie = next_in_list(&Iterator))
    {
      if (IS_NPC(groupie))
        continue;
      if (!IS_NPC(groupie))
      {
        percent = (GET_HIT(groupie) * 100) / GET_MAX_HIT(groupie);
        if (GET_SKILL(ch, SKILL_SHEPHERD) + GET_LUCK(ch) >= rand_number(1, 100))
        {
          if (percent <= 35)
          {
            if (cast_spell(ch, groupie, NULL, spellnum))
            {
              if (IS_AFFECTED(ch, AFF_QUICKCAST) || AFF_FLAGGED(ch, AFF_RANK_QUICKCAST))
                wait /= 2;
              if (IS_AFFECTED(ch, AFF_HASTE) || IS_AFFECTED(ch, AFF_RANK_HASTE))
                wait /= 2;

              GET_WAIT_STATE(ch) = wait;

              if (mana > 0)
                GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - mana));
              send_to_char(ch, "\r\n");
            }
          }
          check_improve(ch, SKILL_SHEPHERD, TRUE);
        }
        else
          check_improve(ch, SKILL_SHEPHERD, FALSE);
      }
    }
    remove_iterator(&Iterator);
  }
}
void fight_sanity(struct char_data *ch, struct char_data *victim)
{
  if (!FIGHTING(victim))
    set_fighting(victim, ch);
  if (!FIGHTING(ch))
    set_fighting(ch, victim);
}
int wtype0_count(struct char_data *mob)
{
  if (!IS_NPC(mob))
    return (0);

  int wtype_num_0 = NPC_ATTACK_NUM(mob, 0);

  if (wtype_num_0 > 0)
  {
    if (IS_AFFECTED(mob, AFF_HASTE))
      wtype_num_0++;
    if (IS_AFFECTED(mob, AFF_SLOW))
      wtype_num_0--;
    if (IS_AFFECTED(mob, AFF_WITHER))
      wtype_num_0--;
  }

  if (wtype_num_0 < 0)
    wtype_num_0 = 0;

  return wtype_num_0;
}
int wtype1_count(struct char_data *mob)
{
  if (!IS_NPC(mob))
    return (0);

  int wtype_num_1 = NPC_ATTACK_NUM(mob, 1);

  if (wtype_num_1 > 0)
  {
    if (IS_AFFECTED(mob, AFF_HASTE))
      wtype_num_1++;
    if (IS_AFFECTED(mob, AFF_SLOW))
      wtype_num_1--;
    if (IS_AFFECTED(mob, AFF_WITHER))
      wtype_num_1--;
  }
  if (wtype_num_1 < 0)
    wtype_num_1 = 0;

  return wtype_num_1;
}

int wtype2_count(struct char_data *mob)
{
  if (!IS_NPC(mob))
    return (0);

  int wtype_num_2 = NPC_ATTACK_NUM(mob, 2);

  if (wtype_num_2 > 0)
  {
    if (IS_AFFECTED(mob, AFF_HASTE))
      wtype_num_2++;
    if (IS_AFFECTED(mob, AFF_SLOW))
      wtype_num_2--;
    if (IS_AFFECTED(mob, AFF_WITHER))
      wtype_num_2--;
  }

  if (wtype_num_2 < 0)
    wtype_num_2 = 0;

  return wtype_num_2;
}

int wtype3_count(struct char_data *mob)
{
  if (!IS_NPC(mob))
    return (0);

  int wtype_num_3 = NPC_ATTACK_NUM(mob, 3);
  if (wtype_num_3 > 0)
  {
    if (IS_AFFECTED(mob, AFF_HASTE))
      wtype_num_3++;
    if (IS_AFFECTED(mob, AFF_SLOW))
      wtype_num_3--;
    if (IS_AFFECTED(mob, AFF_WITHER))
      wtype_num_3--;
  }

  if (wtype_num_3 < 0)
    wtype_num_3 = 0;

  return wtype_num_3;
}

int wtype4_count(struct char_data *mob)
{
  if (!IS_NPC(mob))
    return (0);

  int wtype_num_4 = NPC_ATTACK_NUM(mob, 4);

  if (wtype_num_4 > 0)
  {
    if (IS_AFFECTED(mob, AFF_HASTE))
      wtype_num_4++;
    if (IS_AFFECTED(mob, AFF_SLOW))
      wtype_num_4--;
    if (IS_AFFECTED(mob, AFF_WITHER))
      wtype_num_4--;
  }

  if (wtype_num_4 < 0)
    wtype_num_4 = 0;

  return wtype_num_4;
}

void mob_hit_tank(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z)
{
  if (!IS_NPC(mob))
    return;

  if (GET_POS(mob) != POS_FIGHTING)
    return;

  for (int n = 0; n < 25; n++)
  {
    /* Default if mob is not set with advanced attacks */
    if (NPC_ATTACK_X(mob, 0) == 0)
      x = mob->mob_specials.damnodice;
    if (NPC_ATTACK_Y(mob, 0) == 0)
      y = mob->mob_specials.damsizedice;
    if (NPC_ATTACK_Z(mob, 0) == 0)
      z = GET_DAMROLL(mob);

    if (num_attack > 0)
    {
      mob_hit(mob, victim, type_attack, x, y, z);
      num_attack--;
    }
  }
}

void mob_hit_room(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z)
{
  struct char_data *tch, *next_tch;
  struct char_data *tank = NULL;
  int i;

  if (!IS_NPC(mob))
    return;
  if (IS_NPC(victim))
    return;

  if (GET_POS(mob) != POS_FIGHTING)
    return;
  else
    tank = FIGHTING(mob);

  for (tch = world[IN_ROOM(victim)].people; tch; tch = next_tch)
  {
    next_tch = tch->next_in_room;
    if (GET_POS(mob) != POS_FIGHTING)
      continue;
    if (IS_NPC(tch))
      continue;
    if (tch == mob)
      continue;
    if (PRF_FLAGGED(tch, PRF_NOHASSLE))
      continue;
    for (i = 0; i < num_attack; i++)
    {
      if (tank)
      {
        if (GET_POS(tank) == POS_FIGHTING && AFF_FLAGGED(tank, AFF_DEFENSE))
        {
          if (perform_enhanced_parry(tank, tch))
            continue;
          else /* We fail enhanced parry */
          {
            mob_hit(mob, tch, type_attack, x, y, z);
            check_improve(tank, SKILL_ENHANCED_PARRY, FALSE);
          }
          fight_sanity(mob, tank);
        }
        else /* Tank isnt able */
          mob_hit(mob, tch, type_attack, x, y, z);
      }
      else
        mob_hit(mob, tch, type_attack, x, y, z);
    }
  }
}
void mob_hit_attackers(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z)
{
  struct char_data *tank, *tch, *next_tch;
  int i;

  if (!IS_NPC(mob))
    return;

  if (GET_POS(mob) != POS_FIGHTING)
    return;
  else
  {
    tank = FIGHTING(mob);
    for (tch = world[IN_ROOM(victim)].people; tch; tch = next_tch)
    {
      next_tch = tch->next_in_room;
      if (GET_POS(mob) != POS_FIGHTING)
        continue;
      if (IS_NPC(tch))
        continue;
      if (IN_ROOM(mob) != IN_ROOM(tch))
        continue;
      if (PRF_FLAGGED(tch, PRF_NOHASSLE))
        continue;
      if (tch == mob)
        continue;
      if (FIGHTING(tch) == mob)
      {
        for (i = 0; i < num_attack; i++)
        {
          if (GET_POS(tank) == POS_FIGHTING && AFF_FLAGGED(tank, AFF_DEFENSE))
          {
            if (perform_enhanced_parry(tank, tch))
              continue;
            else /* We fail enhanced parry */
            {
              mob_hit(mob, tch, type_attack, x, y, z);
              check_improve(tank, SKILL_ENHANCED_PARRY, FALSE);
            }
            fight_sanity(mob, tank);
          }
          else /* Tank isnt in able */
            mob_hit(mob, tch, type_attack, x, y, z);
        }
      }
    }
  }
}

void mob_hit_group(struct char_data *mob, int type_attack, int num_attack, int x, int y, int z)
{
  struct char_data *groupie;
  struct char_data *tank;
  int i;

  if (!IS_NPC(mob))
    return;

  if (GET_POS(mob) != POS_FIGHTING)
    return;
  else
  {
    tank = FIGHTING(mob);
    if (GROUP(tank))
    {
      if (GROUP(tank)->members && GROUP(tank)->members->iSize)
      {
        struct iterator_data Iterator;

        groupie = (struct char_data *)merge_iterator(&Iterator, GROUP(tank)->members);
        for (; groupie; groupie = next_in_list(&Iterator))
        {
          if (IS_NPC(groupie))
            continue;
          if (IN_ROOM(mob) != IN_ROOM(groupie))
            continue;
          if (PRF_FLAGGED(groupie, PRF_NOHASSLE))
            continue;
          for (i = 0; i < num_attack; i++)
          {
            if (GET_POS(tank) == POS_FIGHTING && AFF_FLAGGED(tank, AFF_DEFENSE))
            {
              if (perform_enhanced_parry(tank, groupie))
                continue;
              else /* We fail enhanced parry */
              {
                mob_hit(mob, groupie, type_attack, x, y, z);
                check_improve(tank, SKILL_ENHANCED_PARRY, FALSE);
              }
              fight_sanity(mob, tank);
            }
            else /* Tank isnt able */
            {
              if (!IS_NPC(groupie))
              {
                mob_hit(mob, groupie, type_attack, x, y, z);
              }
            }
          }
        }
        remove_iterator(&Iterator);
      }
    }
  }
}
bool check_enhanced_parry(struct char_data *ch, struct char_data *helping)
{
  char buf[MSL];
  struct char_data *mob;
  int chance = rand_number(1, 800);
  int skill = GET_SKILL(ch, SKILL_ENHANCED_PARRY) + GET_LUCK(ch) + GET_DEX(ch);

  if (!FIGHTING(ch))
    return (FALSE);
  else
    mob = FIGHTING(ch);

  if (skill >= chance)
  {
    sprintf(buf, "%s lunges and parries %s's attack!", GET_NAME(ch), GET_NAME(mob));
    act(buf, false, ch, 0, mob, TO_NOTVICT);
    sprintf(buf, "You lunge and parry the attack directed at %s!", GET_NAME(helping));
    act(buf, false, ch, 0, mob, TO_CHAR);
    check_improve(ch, SKILL_ENHANCED_PARRY, TRUE);
    return (TRUE);
  }
  return (FALSE);
}
int perform_enhanced_parry(struct char_data *ch, struct char_data *helping)
{
  struct char_data *mob;
  char buf[MSL];
  int skill = GET_SKILL(ch, SKILL_ENHANCED_PARRY) + GET_LUCK(ch) + GET_DEX(ch);
  int chance = rand_number(1, 600);
  mob = FIGHTING(ch);
  if (ch == helping)
    return (FALSE);
  if (skill >= chance)
  {
    sprintf(buf, "%s lunges and parries %s's attack directed at %s!", GET_NAME(ch), GET_NAME(mob), GET_NAME(helping));
    act(buf, false, ch, 0, mob, TO_NOTVICT);
    act("$n group parries your attack!", false, ch, 0, mob, TO_VICT);
    sprintf(buf, "You lunge and parry the attack directed at %s!", GET_NAME(helping));
    act(buf, false, ch, 0, mob, TO_CHAR);
    check_improve(ch, SKILL_ENHANCED_PARRY, TRUE);
    return (TRUE);
  }
  return (FALSE);
}

int pierce_weapon(struct char_data *ch)
{
  if (IS_NPC(ch))
    return (0);

  if (
      (GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 3) != TYPE_PECK - TYPE_HIT) &&
      (GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 3) != TYPE_STING - TYPE_HIT) &&
      (GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 3) != TYPE_BITE - TYPE_HIT) &&
      (GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 3) != TYPE_PIERCE - TYPE_HIT) &&
      (GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 3) != TYPE_STAB - TYPE_HIT) &&
      (GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 3) != TYPE_THRUST - TYPE_HIT) &&
      (GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 3) != TYPE_SPIKE - TYPE_HIT))
    return (0);
  else
    return (1);
}
/* Calculate the THAC0 of the attacker. 'victim' currently isn't used but you
 * could use it for special cases like weapons that hit evil creatures easier
 * or a weapon that always misses attacking an animal. */
int compute_thaco(struct char_data *ch, struct char_data *victim)
{
  int calc_thaco = 0;

  if (!IS_NPC(ch))
  {
    calc_thaco -= str_app[STRENGTH_APPLY_INDEX(ch)].tohit;
    calc_thaco -= (GET_HITROLL(ch) + (GET_COMBAT_POWER(ch) / 10)); /* Don't add more here or else NPC armor has to get below -1000 at endgame */

    if (GET_CLASS(ch) == CLASS_WIZARD)
      calc_thaco -= GET_INT(ch); /* Intelligence helps! */
    else if (GET_CLASS(ch) == CLASS_PRIEST)
      calc_thaco -= GET_WIS(ch); /* So does wisdom */

    if (IS_FIGHTER(ch) && GET_SKILL(ch, SKILL_UNARMED_COMBAT))
    {
      if (is_fighter_unarmed(ch))
      {
        //       mudlog(BRF, LVL_IMMORT, TRUE, "compute_thaco : is_fighter_unarmed");
        calc_thaco -= str_app[STRENGTH_APPLY_INDEX(ch)].tohit;
      }
    }
    else
    {
      if (GET_EQ(ch, WEAR_WIELD))
        calc_thaco -= GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 0);
    }
  }
  if (IS_NPC(ch))
  {
    //    calc_thaco -= ch->mob_specials.mob_mult;  Already factored in medit
    calc_thaco -= GET_HITROLL(ch);
  }
  return calc_thaco;
}

void mob_hit(struct char_data *ch, struct char_data *victim, int type, int x, int y, int z)
{

  struct affected_type *aff;

  int victim_ac, calc_thaco, dam, diceroll;
  int tof = 0;
  double mult;

  /* Check that the attacker and victim exist */
  if (!ch || !victim)
    return;

  /* Do some sanity checking, in case someone flees, etc. */
  if (GET_POS(ch) < POS_FIGHTING)
    return;

  if (IN_ROOM(ch) != IN_ROOM(victim))
  {
    if (FIGHTING(ch) && FIGHTING(ch) == victim)
    {
      stop_fighting(ch);
      return;
    }
  }

  /* Calculate chance of hit. Lower THAC0 is better for attacker. */
  calc_thaco = compute_thaco(ch, victim);

  /* Calculate the raw armor including magic armor.  Lower AC is better for defender. */
  victim_ac = effective_armor_class(victim);

  /* roll the die and take your chances... */
  diceroll = dice(1, GET_LUCK(ch));

  if (!AWAKE(victim))
    dam = TRUE;

  if (calc_thaco - diceroll <= victim_ac)
    dam = TRUE;
  else
    dam = FALSE;

  if ((ch != victim) && (GET_HIT(victim) > 0) && !IS_NPC(victim))
  {
    int skill;
    int test, threshold;
    if (type != SKILL_BASH && /* Types of attacks a player cannot dodge, parry, evade or deflect with mirror images */
        type != SKILL_WEAPON_PUNCH &&
        type != SKILL_SHIELD_SLAM &&
        type != SKILL_PUNCH &&
        type != SKILL_KICK &&
        type != SKILL_SPIN_KICK &&
        type != SKILL_HEADBUTT &&
        type != SKILL_HEADBUTT2)
    {

      /* Mirror Image Spell */
      if (IS_AFFECTED(victim, AFF_MIRROR_IMAGES))
      {
        for (aff = victim->affected; aff; aff = aff->next)
        {
          if (aff->spell == spell_type(victim, SPELL_MIRROR_IMAGE))
          {
            skill = GET_SKILL(victim, SPELL_MIRROR_IMAGE) /*  + spells_affects(victim) */ + GET_INT(victim) + GET_LUCK(victim) + aff->modifier;
            threshold = rand_number(50, 1000);
            if (skill >= threshold)
            {
              if (aff->modifier > 0)
              {

                act("$N is fooled and attacks a mirror image of $n!", false, victim, 0, ch, TO_NOTVICT);
                act("You are fooled by another of $n's mirror images!", false, victim, 0, ch, TO_VICT);
                act("You smile and watch $N attack a mirror image of you!", false, victim, 0, ch, TO_CHAR);
                aff->modifier--;
                check_improve(victim, SPELL_MIRROR_IMAGE, TRUE);
              }
              else
              {
                send_to_char(victim, "%s\n\r", spell_info[aff->spell].wear_off_msg);
                affect_remove(victim, aff);
                REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_MIRROR_IMAGES);
              }
              return;
            }
            else
              check_improve(victim, SPELL_MIRROR_IMAGE, FALSE);
          }
        }
      } /* End of Mirror Image */

      if (GET_SKILL(victim, SKILL_EVADE) > 0)
      {
        skill = GET_SKILL(victim, SKILL_EVADE);
        test = rand_number(50, 1000) - GET_INT(victim) - GET_LUCK(victim);
        if (skill >= test)
        {
          act("$n evades $N's attack!", false, victim, 0, ch, TO_NOTVICT);
          act("$n evades your attack!", false, victim, 0, ch, TO_VICT);
          act("You evade $N's attack!", false, victim, 0, ch, TO_CHAR);
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          check_improve(victim, SKILL_EVADE, TRUE);
          return;
        }
        else
          check_improve(victim, SKILL_EVADE, FALSE);
      }
      if (GET_SKILL(victim, SKILL_SHIELD_BLOCK) > 0)
      {
        skill = GET_SKILL(victim, SKILL_SHIELD_BLOCK);
        if (AFF_FLAGGED(victim, AFF_DEFENSE))
          skill += GET_SKILL(victim, SKILL_DEFENSIVE_STANCE) + GET_STR(victim) + GET_LUCK(victim) + GET_CON(victim);
        test = rand_number(50, 1000);
        if (skill >= test)
        {
          act("$n blocks $N's attack with $s shield!", false, victim, 0, ch, TO_NOTVICT);
          act("$n blocks your attack with $s shield!", false, victim, 0, ch, TO_VICT);
          act("You block $N's attack with your shield!", false, victim, 0, ch, TO_CHAR);
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          check_improve(victim, SKILL_SHIELD_BLOCK, TRUE);
          return;
        }
        else
          check_improve(victim, SKILL_SHIELD_BLOCK, FALSE);
      }
      if ((GET_SKILL(victim, SKILL_PARRY) > 0) && (!AFF_FLAGGED(victim, AFF_OFFENSE)))
      {
        skill = GET_SKILL(victim, SKILL_PARRY);
        if (AFF_FLAGGED(victim, AFF_DEFENSE))
          skill += GET_SKILL(victim, SKILL_DEFENSIVE_STANCE) + GET_STR(victim) + GET_LUCK(victim);
        test = rand_number(50, 1000);
        if (skill >= test)
        {
          act("$n parries $N's attack!", false, victim, 0, ch, TO_NOTVICT);
          act("$n parries your attack!", false, victim, 0, ch, TO_VICT);
          act("You parry $N's attack!", false, victim, 0, ch, TO_CHAR);
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          check_improve(victim, SKILL_PARRY, TRUE);
          return;
        }
        else
          check_improve(victim, SKILL_PARRY, FALSE);
      }
      if ((GET_SKILL(victim, SKILL_DODGE) > 0) && (!AFF_FLAGGED(victim, AFF_OFFENSE)))
      {
        if (GET_SKILL(victim, SKILL_TWIST_OF_FATE) > rand_number(1, 101))
        {
          check_improve(victim, SKILL_TWIST_OF_FATE, TRUE);
          tof = GET_SKILL(victim, SKILL_TWIST_OF_FATE);
        }
        else
          check_improve(victim, SKILL_TWIST_OF_FATE, FALSE);
        skill = GET_SKILL(victim, SKILL_DODGE);
        tof = GET_SKILL(victim, SKILL_TWIST_OF_FATE);
        if (AFF_FLAGGED(victim, AFF_DEFENSE))
          skill += GET_SKILL(victim, SKILL_DEFENSIVE_STANCE);
        test = rand_number(50, 1000) - GET_DEX(victim) - GET_LUCK(victim) - tof;
        if (skill >= test)
        {
          act("$n dodges $N's attack!", false, victim, 0, ch, TO_NOTVICT);
          act("$n dodges your attack!", false, victim, 0, ch, TO_VICT);
          act("You dodge $N's attack!", false, victim, 0, ch, TO_CHAR);
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          check_improve(victim, SKILL_DODGE, TRUE);
          return;
        }
        else
          check_improve(victim, SKILL_DODGE, FALSE);
      }
    }
  }

  if (!dam)
  {
    damage(ch, victim, 0, type);
  }
  else /* dam == TRUE */
  {
    /* okay, we know the guy has been hit.  now calculate damage.
     * Start with the damage bonuses: the damroll and strength apply */

    dam += dice(x, y) + z;
    dam += str_app[STRENGTH_APPLY_INDEX(ch)].todam;
    dam += GET_DAMROLL(ch);

    /* Include a damage multiplier if victim isn't ready to fight:
     * Position sitting  1.33 x normal
     * Position resting  1.66 x normal
     * Position sleeping 2.00 x normal
     * Position stunned  2.33 x normal
     * Position incap    2.66 x normal
     * Position mortally 3.00 x normal
     * Note, this is a hack because it depends on the particular
     * values of the POSITION_XXX constants.
     *
     * */

    mult = 1.0;
    if (GET_POS(victim) < POS_FIGHTING)
    {
      if (GET_POS(victim) == POS_SITTING)
        mult = 1.0;
      else if (GET_POS(victim) == POS_RESTING)
        mult = 1.5;
      else if (GET_POS(victim) == POS_SLEEPING)
        mult = 2.0;
      else if (GET_POS(victim) == POS_STUNNED)
        mult = 2.5;
      else if (GET_POS(victim) == POS_INCAP)
        mult = 3.0;
      else if (GET_POS(victim) == POS_MORTALLYW)
        mult = 3.5;
    }
    else
      mult = 1.0;

    if (IS_AFFECTED(victim, AFF_DAZED))
    {
      mult += 2.0;
      send_to_char(ch, "%sYou do extra damage because %s is DAZED!%s\r\n", CCYEL(ch, C_NRM), GET_SHORT(victim), CCNRM(ch, C_NRM));
      send_to_char(victim, "%sYou take extra damage because you are DAZED!%s\r\n", CCYEL(victim, C_NRM), CCNRM(victim, C_NRM));
      REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
    else if (AFF_FLAGGED(ch, AFF_FURY) || AFF_FLAGGED(ch, AFF_RANK_FURY))
      mult += 0.5;
    if (IS_NPC(ch) && AFF_FLAGGED(ch, AFF_OFFENSE) && !IS_AFFECTED(ch, AFF_WITHER))
      mult += 0.25;

    dam = (int)(dam * mult);
    /* at least 1 hp damage min per hit */
    dam = MAX(1, dam);

    /* Manashield */
    if (IS_AFFECTED(victim, AFF_MANASHIELD))
    {
      if (GET_MANA(victim) >= dam)
      {
        GET_MANA(victim) -= dam;
        act("$n's mana shield absorbs $N's attack!", false, victim, 0, ch, TO_NOTVICT);
        act("$n absorbs your attack with $s mana shield!", false, victim, 0, ch, TO_VICT);
        act("You absorb $N's attack with your mana shield!", false, victim, 0, ch, TO_CHAR);
        if (GET_POS(victim) != POS_FIGHTING)
          set_fighting(victim, ch);
        check_improve(victim, SKILL_EVADE, TRUE);
        return;
      }
      else
      {
        struct affected_type *mana;
        send_to_char(victim, "Your mana shield cannot protect you anymore.\r\n");
        for (mana = victim->affected; mana; mana = mana->next)
        {
          if (mana->spell == spell_type(victim, SPELL_MANASHIELD))
          {
            affect_remove(victim, mana);
            REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_MANASHIELD);
          }
        }
        //        REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_MANASHIELD);
        damage(ch, victim, dam, type);
      }
    }
    else
      damage(ch, victim, dam, type);
  }

  /* check if the victim has a hitprcnt trigger */
  hitprcnt_mtrigger(victim);
}
ACMD(do_npcdisarm)
{
  struct char_data *victim;
  char buf[MAX_INPUT_LENGTH];
  one_argument(argument, buf);

  if (!IS_NPC(ch))
    return;
  /*   if (IS_NPC(victim))
      return; */

  if (!(victim = get_char_vis(ch, buf, NULL, FIND_CHAR_ROOM)))
    return;

  if (GET_EQ(victim, WEAR_WIELD))
    obj_to_char(unequip_char(victim, WEAR_WIELD), victim);

  if (GET_MOB_VNUM(ch) == 2110) /* Xolotl */
  {
    send_to_char(victim, "%s%s savagely bites your arm, resulting in a fountain of blood!%s\n\r", CCRED(victim, C_SPR), GET_SHORT(ch), CCNRM(victim, C_SPR));
    act("$n savagely bites $N's arm, resulting in a fountain of blood!", FALSE, ch, NULL, victim, TO_BRIEF);
  }
  else
    send_to_char(victim, "NPC DISARM\r\n");
}
ACMD(do_focus)
{
  struct char_data *victim;
  struct char_data *new_victim;
  char buf[MAX_STRING_LENGTH];
  one_argument(argument, buf);

  if (!(new_victim = get_char_vis(ch, buf, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "There is nobody to focus!\r\n");
    return;
  }
  victim = FIGHTING(ch);

  if (IS_NPC(ch))
  {
    if (!FIGHTING(new_victim))
      return;
    if (FIGHTING(ch) != new_victim)
    {
      send_to_char(ch, "You switch your focus to %s!\r\n", GET_NAME(new_victim));
      send_to_char(new_victim, "%s%s switches %s focus to you!%s\r\n", CBRED(new_victim, C_NRM), GET_SHORT(ch), HSHR(ch), CCNRM(new_victim, C_NRM));
      act("$n switches $s focus to $N.", FALSE, ch, NULL, new_victim, TO_BRIEF);
      FIGHTING(new_victim) = ch;
      FIGHTING(ch) = new_victim;
      hit(ch, new_victim, TYPE_UNDEFINED);
      fight_sanity(ch, new_victim);

      if (!IS_AFFECTED(new_victim, AFF_FOCUSED))
        SET_BIT_AR(AFF_FLAGS(new_victim), AFF_FOCUSED);
      GET_FOCUSED(new_victim) = 3;
    }
  }
  else
  {
    int skill = GET_SKILL(ch, SKILL_FOCUS) + GET_LUCK(ch) + GET_STR(ch);
    int prob = rand_number(1, 200);

    if (!IS_NPC(new_victim))
    {
      send_to_char(ch, "You cannot focus on players!\r\n");
      return;
    }
    if (FIGHTING(ch) == victim && new_victim != FIGHTING(ch))
    {
      if (skill > prob)
      {
        send_to_char(ch, "You switch your focus to %s!\r\n", GET_SHORT(new_victim));
        act("$n switches $s focus to $N.", FALSE, ch, NULL, new_victim, TO_BRIEF);
        FIGHTING(new_victim) = ch;
        FIGHTING(ch) = new_victim;
        hit(ch, new_victim, TYPE_UNDEFINED);
        set_fighting(ch, new_victim);
      }
      else
      {
        send_to_char(ch, "You fail to switch your focus to %s!\r\n", GET_SHORT(new_victim));
        act("$n fails to switch $s focus to $N.", FALSE, ch, NULL, new_victim, TO_BRIEF);
      }
      assign_wait(ch);
    }
  }
}
ACMD(do_reclaim)
{
  struct obj_data *i;
  struct char_data *taken_from = NULL;
  char name[MAX_NAME_LENGTH];
  char arg[MAX_STRING_LENGTH];
  one_argument(argument, arg);
  bool called = FALSE;
  int pos = 0;

  strcpy(name, GET_PC_NAME(ch));
  if (IS_NPC(ch))
    return;

  if (!*arg)
  {
    send_to_char(ch, "Syntax:  reclaim items\r\n");
    return;
  }
  if (is_abbrev(arg, "items"))
  {
    for (i = object_list; i; i = i->next)
    {
      if (i->owner == NULL)
        continue;
      if (strcmp(i->owner, name))
        continue;
      if (i->carried_by && GET_NAME(i->carried_by) == GET_NAME(ch))
        continue;
      if (i->carried_by && i->carried_by != ch)
      {
        send_to_char(ch, "With a wave of your hand %s appears in your inventory!\r\n", GET_OBJ_SHORT(i));
        send_to_char(i->carried_by, "Suddenly, %s disappears from your inventory!\r\n", GET_OBJ_SHORT(i));
        obj_from_char(i);
        obj_to_char(i, ch);
        called = TRUE;
      }
      if ((IN_ROOM(i) != NOWHERE) && (world[IN_ROOM(i)].contents))
      {
        send_to_char(ch, "With a wave of your hand %s appears in your inventory!\r\n", GET_OBJ_SHORT(i));
        send_to_room(IN_ROOM(i), "%s disappears from the room!\r\n", GET_OBJ_SHORT(i));
        obj_from_room(i);
        obj_to_char(i, ch);
        called = TRUE;
      }
      if (i->in_obj && GET_OBJ_OWNER(i->in_obj) != GET_NAME(ch))
      {
        send_to_char(ch, "With a wave of your hand %s appears in your inventory!\r\n", GET_OBJ_SHORT(i));
        if (i->in_obj->carried_by != NULL)
          send_to_char(i->in_obj->carried_by, "%s disappears from your %s\r\n", GET_OBJ_SHORT(i), GET_OBJ_SHORT(i->in_obj));
        obj_from_obj(i);
        obj_to_char(i, ch);
        called = TRUE;
      }
      if (i->worn_by && i->worn_by != ch)
      {
        taken_from = i->worn_by;
        pos = i->worn_on;
        send_to_char(ch, "With a wave of your hand %s appears in your inventory!\r\n", GET_OBJ_SHORT(i));
        send_to_char(i->worn_by, "Suddenly, %s disappears from your equipment!\r\n", GET_OBJ_SHORT(i));
        obj_to_char(unequip_char(taken_from, pos), taken_from);
        obj_from_char(i);
        obj_to_char(i, ch);
        called = TRUE;
      }
    }
    if (!called)
    {
      send_to_char(ch, "You tried to call your items, but nothing came!\r\n");
    }
  }
  else
  {
    send_to_char(ch, "Syntax:  reclaim items\r\n");
    return;
  }
}

ACMD(do_bolster)
{
  char arg[MAX_INPUT_LENGTH];
  int cost = 100;
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_BOLSTER_ALLIES);

  one_argument(argument, arg);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_BOLSTER_ALLIES))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }

  if (GET_MANA(ch) < cost)
  {
    send_to_char(ch, "You don't have enough energy to bolster your allies.\r\n");
    return;
  }
  if (percent > prob)
  {
    send_to_char(ch, "In the chaos of battle you forget to bolster your allies.\r\n");
    assign_wait(ch);
    return;
  }

  if (char_has_mud_event(ch, eBOLSTER))
  {
    send_to_char(ch, "You are bolstering your allies!\r\n");
    return;
  }

  act("You begin bolstering your allies!", false, ch, 0, NULL, TO_CHAR);
  act("$n begins bolstering $s allies!", FALSE, ch, 0, 0, TO_ROOM);

  GET_MANA(ch) -= cost;

  /* NEW_EVENT() will add a new mud event to the event list of the character.
   * This function below adds a new event of "eRITUAL", to "ch", and passes "NULL" as
   * additional data. The event will be called in "3 * PASSES_PER_SEC" or 3 seconds */
  NEW_EVENT(eBOLSTER, ch, NULL, 3 * PASSES_PER_SEC);

  assign_wait(ch);
}

EVENTFUNC(event_bolster)
{
  struct char_data *ch, *tch;
  struct mud_event_data *pMudEvent;
  struct affected_type af;
  int cost = 100;
  int percent = rand_number(1, 101);
  int prob = 0;

  if (event_obj == NULL)
    return 0;

  pMudEvent = (struct mud_event_data *)event_obj;
  ch = (struct char_data *)pMudEvent->pStruct;
  prob = GET_SKILL(ch, SKILL_BOLSTER_ALLIES);
  GET_MANA(ch) -= cost;

  if (GET_POS(ch) != POS_FIGHTING)
  {
    send_to_char(ch, "The battle is over, no need to bolster your allies!\n\r");
    act("$n stops bolstering $s allies as combat ends.", false, ch, 0, NULL, TO_ROOM);
    return 0;
  }
  if (GET_MANA(ch) < cost)
  {
    send_to_char(ch, "You are mentally exhausted from bolstering your allies.\n\r");
    act("$n suddenly stops bolstering $s allies due to mental exhaustion.", false, ch, 0, NULL, TO_ROOM);
    return 0;
  }

  /* The "return" of the event function is the time until the event is called
   * again. If we return 0, then the event is freed and removed from the list, but
   * any other numerical response will be the delay until the next call */
  if (percent > prob)
  {
    send_to_char(ch, "In the heat of battle you forget to bolster your allies.\r\n");
    act("Intently focused on the battle at hand, $n forgets to bolster $s allies.", false, ch, 0, NULL, TO_ROOM);
    check_improve(ch, SKILL_BOLSTER_ALLIES, FALSE);
    return 0;
  }
  else
  {
    act("You continue bolstering your allies!", false, ch, 0, NULL, TO_CHAR);

    for (tch = world[IN_ROOM(ch)].people; tch != NULL; tch = tch->next_in_room)
    {
      if (!IS_NPC(tch) && tch != ch)
      {
        if (!IS_AFFECTED(tch, AFF_BOLSTER_ALLY))
        {
          new_affect(&af);
          af.spell = SPELL_BOLSTER_ALLIES;
          af.location = APPLY_AC;
          af.modifier = -100;
          af.duration = 1;
          SET_BIT_AR(af.bitvector, AFF_BOLSTER_ALLY);
          affect_to_char(tch, &af);
        }
      }
    }
    check_improve(ch, SKILL_BOLSTER_ALLIES, TRUE);
    return 7 * PASSES_PER_SEC;
  }
}

ACMD(do_xtgmichaelxtg)
{
  struct char_data *victim;
  struct char_data *next_victim;
  char arg[MAX_INPUT_LENGTH];

  int level = GET_LEVEL(ch) + ch->mob_specials.mob_mult;
  int spelldam = dice(GET_LEVEL(ch) + ch->mob_specials.mob_mult, GET_LEVEL(ch)) + level;

  if (!IS_NPC(ch))
    return;

  one_argument(argument, arg);

  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
      victim = FIGHTING(ch);
    else
      return;
  }

  if (victim == ch)
    return;
  if (IS_NPC(victim))
    return;

  if (IN_ROOM(ch) != IN_ROOM(victim))
    return;
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
    return;

  switch (rand_number(1, 7))
  {
  case 1:
    act("$n charges $N while lowering $s shield for a powerful bash!", TRUE, ch, 0, victim, TO_BRIEF);
    mob_hit(ch, victim, SKILL_BASH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    if (GET_LUCK(ch) > rand_number(1, 100))
    {
      mag_damage(spelldam, ch, victim, SPELL_CONCUSSIVE_WAVE, SAVING_PARA);
      if (!AFF_FLAGGED(victim, AFF_DAZED))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
    break;

  case 2:
    act("$n raises the hilt of $s sword, aiming at $N's skull!", TRUE, ch, 0, victim, TO_BRIEF);
    mob_hit(ch, victim, SKILL_WEAPON_PUNCH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 3:
    act("$n pivots, looking for an opening to slam $s shield into into $N's chest!", TRUE, ch, 0, victim, TO_BRIEF);
    mob_hit(ch, victim, SKILL_SHIELD_SLAM, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 4:
    act("$n switches stances before $e thrusts a kick at $N's solar plexus! ", TRUE, ch, 0, victim, TO_BRIEF);
    mob_hit(ch, victim, SKILL_KICK, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 5:
    act("$n sidesteps and sends a quick punch directly at $N's temple!", TRUE, ch, 0, victim, TO_BRIEF);
    mob_hit(ch, victim, SKILL_PUNCH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 6:
    act("$n steps forward and quickly grabs $N's head in $s hands.", TRUE, ch, 0, victim, TO_BRIEF);
    mob_hit(ch, victim, SKILL_HEADBUTT, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    if (rand_number(1, 400) < level + GET_LUCK(ch) + GET_STR(ch))
    {
      if (!AFF_FLAGGED(victim, AFF_DAZED))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
      act("You noticed the dazed look on $N's face and grin.", false, ch, 0, victim, TO_CHAR);
      act("$n looks you square in the face and smiles...", false, ch, 0, victim, TO_VICT);
      act("$N looks dazed for a moment as $n studies $S face.", false, ch, 0, victim, TO_BRIEF);
      act("You look at the spot between $N's eyes and headbutt it again!", false, ch, 0, victim, TO_CHAR);
      act("BAMM!!!! What was the license plate of that truck?!", false, ch, 0, victim, TO_VICT);
      act("$n takes $N and crushes $M with $s head,...Blood Everywhere!!", false, ch, 0, victim, TO_BRIEF);
      mob_hit(ch, victim, SKILL_HEADBUTT2, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    }
    break;
  case 7:
    act("$n switches stances and unleashes a powerful spin kick!", TRUE, ch, 0, NULL, TO_BRIEF);
    for (victim = world[IN_ROOM(ch)].people; victim; victim = next_victim)
    {
      next_victim = victim->next_in_room;
      if (victim == ch)
        continue;
      if (IS_NPC(victim))
        continue;
      if (!IS_NPC(victim) && GET_LEVEL(victim) >= LVL_IMMORT)
        continue;
      mob_hit(ch, victim, SKILL_SPIN_KICK, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    }
    break;
  default:
    mudlog(NRM, LVL_GRGOD, TRUE, "inside michael combat default");
    mob_hit(ch, victim, TYPE_SLASH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;
  }
}

ACMD(do_xtgtargetxtg)
{
  struct char_data *victim;
  struct char_data *weakest = NULL;
  int lowest_hp = 1000000;
  int spell_level = GET_LEVEL(ch) + GET_MOB_MULT(ch);

  if (!IS_NPC(ch))
    return;

  for (victim = world[IN_ROOM(ch)].people; victim; victim = victim->next_in_room)
  {
    if (victim == ch)
      continue;
    if (IS_NPC(victim))
      continue;
    if (GET_FOCUSED(victim) || IS_AFFECTED(victim, AFF_FOCUSED))
      continue;

    if (GET_HIT(victim) < lowest_hp)
    {
      lowest_hp = GET_HIT(victim);
      weakest = victim;
    }
  }
  if (weakest == NULL)
  {
    call_magic(ch, ch, NULL, SPELL_DIVINE_ARMOR, spell_level, CAST_SPELL);
    return;
  }
  if (FIGHTING(ch) == weakest)
  {
    mudlog(NRM, LVL_GRGOD, TRUE, "do_xtgtargetxtg tried to focus the current target");
    call_magic(ch, ch, NULL, SPELL_DIVINE_ARMOR, spell_level, CAST_SPELL);
    return;
  }

  send_to_char(ch, "You switch your focus to %s!\r\n", GET_NAME(weakest));
  send_to_char(weakest, "%s%s switches %s focus to you!%s\r\n", CBRED(weakest, C_NRM), GET_SHORT(ch), HSHR(ch), CCNRM(weakest, C_NRM));
  act("$n switches $s focus to $N.", FALSE, ch, NULL, weakest, TO_BRIEF);

  stop_fighting(ch);
  stop_fighting(weakest);
  set_fighting(ch, weakest);
  set_fighting(weakest, ch);

  mob_hit(ch, weakest, TYPE_SLASH, NPC_ATTACK_X(ch, 0), NPC_ATTACK_Y(ch, 0), NPC_ATTACK_Z(ch, 0));
  do_xtgmichaelxtg(ch, GET_NAME(weakest), 0, 0);
  fight_sanity(ch, weakest);

  if (!IS_AFFECTED(weakest, AFF_FOCUSED))
    SET_BIT_AR(AFF_FLAGS(weakest), AFF_FOCUSED);
  GET_FOCUSED(weakest) = 2;
}

void check_mob_switch(struct char_data *ch)
{
  struct char_data *victim;
  if (!IS_NPC(ch))
    return;
  if (IS_NPC(ch))
  {
    if (!MOB_FLAGGED(ch, MOB_SWITCHES))
      return;

    if (GET_POS(ch) != POS_FIGHTING)
      return;
    for (victim = world[IN_ROOM(ch)].people; victim; victim = victim->next_in_room)
    {
      if (victim == ch)
        continue;
      if (IS_NPC(victim))
        continue;
      if (FIGHTING(ch) == victim)
        continue;
      if (FIGHTING(victim) == ch && !rand_number(0, 10))
      {
        if (!FIGHTING(victim))
          return;
        if (FIGHTING(ch) != victim)
        {
          send_to_char(ch, "You switch your target to %s!\r\n", GET_NAME(victim));
          send_to_char(victim, "%s%s begins attacking you instead!%s\r\n", CBRED(victim, C_NRM), GET_SHORT(ch), CCNRM(victim, C_NRM));
          act("$n switches $s target to $N.", FALSE, ch, NULL, victim, TO_BRIEF);
          FIGHTING(victim) = ch;
          FIGHTING(ch) = victim;
          mob_hit(ch, victim, TYPE_UNDEFINED, NPC_ATTACK_X(ch, 0), NPC_ATTACK_Y(ch, 0), NPC_ATTACK_Z(ch, 0));
          fight_sanity(ch, victim);
          return;
        }
      }
    }
  }
}
ACMD(do_xtgjesusxtg)
{
  struct char_data *vict, *next_v;
  struct obj_data *blood;

  blood = read_object(real_object(1507), REAL);
  if (!IS_NPC(ch))
    return;

  act("\r\n\r\n\r\nThe Most High answeres the prayer for His grace and forgiveness for your sins and trespasses.\r\n\r\n"
      "The brilliant light of the cathedral twists into an unnatural, suffocating darkness.\r\n"
      "The air grows impossibly still, charged with an oppressive silence that crushes all sound.\r\n",
      FALSE, ch, 0, 0, TO_BRIEF);

  for (vict = world[IN_ROOM(ch)].people; vict; vict = next_v)
  {
    next_v = vict->next_in_room;
    if (FIGHTING(vict))
      stop_fighting(vict);
    if (IS_NPC(vict))
      clearMemory(vict);
  }
  act("All combat ceases, frozen in the heavy gloom.\r\n\r\n"
      "The form $n begins to glow with an inner, ethereal radiance.\r\n\r\n"
      "The darkness retreats, and $n's mortal flesh begins to dim.\r\n",
      FALSE, ch, 0, 0, TO_BRIEF);

  send_to_room(IN_ROOM(ch), "%s says, '\tcFather, into your hands, I commit my spirit.\tn'\r\n\r\n", GET_SHORT(ch));

  act("The radiant essence of the Son of the Most High ascends to Heaven in a blinding flash of pure spirit.\r\n\r\n"
      "$n crumbles to dust.\r\n\r\n",
      FALSE, ch, blood, 0, TO_BRIEF);
}

ACMD(do_lucifer)
{
  struct char_data *victim;
  struct char_data *clone = NULL;
  struct obj_data *wielded = NULL;
  struct obj_data *offhand = NULL;
  struct obj_data *wear = NULL;
  struct affected_type *victim_aff;
  struct affected_type *clone_aff;
  char arg[MAX_INPUT_LENGTH];
  char clone_name[MAX_STRING_LENGTH];
  char clone_short[MAX_STRING_LENGTH];
  char clone_long[MAX_STRING_LENGTH];
  char clone_descr[MAX_STRING_LENGTH];
  int i, j, k, l, num_att, clone_vnum;

  one_argument(argument, arg);
  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
    return;
  else if (IS_NPC(victim))
    return;
  else
  {
    switch (GET_CLASS(victim))
    {
    case CLASS_WIZARD:
      clone_vnum = LUCIFER_CLONE_WIZARD;
      break;
    case CLASS_PRIEST:
      clone_vnum = LUCIFER_CLONE_PRIEST;
      break;
    case CLASS_ROGUE:
      clone_vnum = LUCIFER_CLONE_ROGUE;
      break;
    case CLASS_FIGHTER:
      clone_vnum = LUCIFER_CLONE_FIGHTER;
      break;
    case CLASS_KNIGHT:
      clone_vnum = LUCIFER_CLONE_KNIGHT;
      break;
    case CLASS_BARD:
      clone_vnum = LUCIFER_CLONE_BARD;
      break;
    default:
      clone_vnum = LUCIFER_CLONE_DEFAULT;
      break;
    }
    if (!(clone = read_mobile(clone_vnum, VIRTUAL)))
    {
      send_to_char(ch, "You don't quite remember how clone %s.\r\n", GET_NAME(victim));
      return;
    }

    char_to_room(clone, IN_ROOM(ch));

    strcpy(clone_name, victim->player.name);
    strcat(clone_name, " clone");
    clone->player.name = strdup(clone_name);

    sprintf(clone_short, "A clone of %s", GET_NAME(victim));
    clone->player.short_descr = strdup(clone_short);

    sprintf(clone_long, "A perfect clone of %s.\r\n", GET_NAME(victim));
    clone->player.long_descr = strdup(clone_long);

    sprintf(clone_descr, "This is %s, you're pretty sure.  Yes, this is %s.\r\n", GET_NAME(victim), GET_NAME(victim));
    clone->player.description = strdup(clone_descr);

    GET_LEVEL(clone) = GET_LEVEL(victim);
    GET_MOB_MULT(clone) = 5 * GET_RANK(victim);

    GET_MAX_HIT(clone) = GET_MAX_HIT(victim) * 5;
    GET_HIT(clone) = GET_MAX_HIT(victim) * 5;
    GET_MAX_MANA(clone) = GET_MAX_MANA(victim);
    GET_MANA(clone) = GET_MAX_MANA(victim);
    GET_MAX_MOVE(clone) = GET_MAX_MOVE(victim);
    GET_MOVE(clone) = GET_MAX_MOVE(victim);

    GET_ALIGNMENT(clone) = GET_ALIGNMENT(victim);
    GET_AC(clone) = GET_AC(victim);

    for (j = 0; j < NUM_AFF_FLAGS; j++)
    {
      if (AFF_FLAGGED(victim, j))
        SET_BIT_AR(AFF_FLAGS(clone), j);
    }

    for (victim_aff = victim->affected; victim_aff; victim_aff = victim_aff->next)
    {
      int duration = victim_aff->duration;
      int modifier = victim_aff->modifier;
      clone_aff = victim_aff;
      clone_aff->duration = duration;
      clone_aff->modifier = modifier;
      affect_to_char(clone, clone_aff);
    }

    for (i = 0; i < NUM_RESISTS; i++)
      GET_RESISTS(clone, i) = GET_RESISTS(victim, i);

    if (GET_EQ(victim, WEAR_WIELD) != NULL)
      wielded = GET_EQ(victim, WEAR_WIELD);

    if (GET_EQ(victim, WEAR_OFFHAND) != NULL)
      offhand = GET_EQ(victim, WEAR_OFFHAND);

    for (l = 0; l < NUM_WEARS; l++)
    {
      if (GET_EQ(victim, l))
      {
        wear = read_object(GET_OBJ_RNUM(GET_EQ(victim, l)), REAL);
        equip_char(clone, wear, l);
        SET_BIT_AR(GET_OBJ_EXTRA(wear), ITEM_CLONED);
        SET_BIT_AR(GET_OBJ_EXTRA(wear), ITEM_DECAYING);
        GET_OBJ_TIMER(wear) = 1;
      }
    }

    for (k = 0; k < NUM_OF_SAVING_THROWS; k++)
      GET_SAVE(clone, k) = GET_SAVE(victim, k);

    if (IS_FIGHTER(victim))
    {
      num_att = 7;
      NPC_ATTACK_NUM(clone, 0) = num_att;
      NPC_ATTACK_TYPE(clone, 0) = TYPE_CLAW;
      NPC_ATTACK_TG(clone, 0) = 0; /* tank */
      SET_BIT_AR(MOB_FLAGS(clone), MOB_PARRY);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_FIGHTER);
    }
    if (IS_PRIEST(victim))
    {
      num_att = 3;
      SET_BIT_AR(MOB_FLAGS(clone), MOB_PARRY);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_PRIEST);
    }
    if (IS_BARD(victim))
    {
      num_att = 3;
      SET_BIT_AR(MOB_FLAGS(clone), MOB_DODGE);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_BARD);
    }

    if (IS_WIZARD(victim))
    {
      num_att = 1;
      SET_BIT_AR(MOB_FLAGS(clone), MOB_EVADE);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_WIZARD);
    }

    if (IS_KNIGHT(victim))
    {
      num_att = 2;
      SET_BIT_AR(MOB_FLAGS(clone), MOB_PARRY);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_DODGE);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_EVADE);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_KNIGHT);
    }

    if (IS_ROGUE(victim))
    {
      num_att = 3;
      if (offhand)
      {
        NPC_ATTACK_NUM(clone, 1) = num_att;
        NPC_ATTACK_TYPE(clone, 1) = GET_OBJ_VAL(offhand, 3);
        NPC_ATTACK_TG(clone, 1) = 0; /* tank */
        NPC_ATTACK_X(clone, 1) = GET_STR(victim);
        NPC_ATTACK_Y(clone, 1) = GET_STR(victim) / 5;
        NPC_ATTACK_Z(clone, 1) = GET_DAMROLL(victim) + rand_number(str_app[STRENGTH_APPLY_INDEX(victim)].todam, GET_STR(victim));
      }
      SET_BIT_AR(MOB_FLAGS(clone), MOB_DODGE);
      SET_BIT_AR(MOB_FLAGS(clone), MOB_ROGUE);
    }

    NPC_ATTACK_NUM(clone, 0) = num_att;
    NPC_ATTACK_TYPE(clone, 0) = TYPE_HIT;
    NPC_ATTACK_TG(clone, 0) = 0; /* tank */

    if (wielded)
    {
      NPC_ATTACK_TYPE(clone, 0) = GET_OBJ_VAL(wielded, 3);
      NPC_ATTACK_X(clone, 0) = GET_OBJ_VAL(wielded, 1);
      NPC_ATTACK_Y(clone, 0) = GET_OBJ_VAL(wielded, 2);
      NPC_ATTACK_Z(clone, 0) = GET_DAMROLL(victim) + str_app[STRENGTH_APPLY_INDEX(victim)].todam;
    }
    else
    {
      if (IS_FIGHTER(victim))
      {
        NPC_ATTACK_X(clone, 0) = GET_STR(victim);
        NPC_ATTACK_Y(clone, 0) = GET_STR(victim) / 5;
        NPC_ATTACK_Z(clone, 0) = GET_DAMROLL(victim) + rand_number(str_app[STRENGTH_APPLY_INDEX(victim)].todam, GET_STR(victim));
      }
      else
      {
        NPC_ATTACK_X(clone, 0) = GET_STR(victim) / 5;
        NPC_ATTACK_Y(clone, 0) = GET_STR(victim) / 5;
        NPC_ATTACK_TYPE(clone, 0) = TYPE_HIT;
      }
    }
    GET_DAMROLL(clone) += str_app[STRENGTH_APPLY_INDEX(victim)].todam;
    GET_HITROLL(clone) += str_app[STRENGTH_APPLY_INDEX(victim)].tohit;

    add_follower(clone, ch);
    SET_BIT_AR(AFF_FLAGS(clone), AFF_CHARM);

    GET_STR(clone) = GET_STR(victim);
    GET_INT(clone) = GET_INT(victim);
    GET_WIS(clone) = GET_WIS(victim);
    GET_DEX(clone) = GET_DEX(victim);
    GET_CON(clone) = GET_CON(victim);
    GET_LUCK(clone) = GET_LUCK(victim);
    GET_SEX(clone) = GET_SEX(victim);
  }
}
ACMD(do_lucifer_clone_eq)
{
  struct char_data *victim = NULL;
  struct char_data *clone = NULL;
  struct obj_data *wear = NULL;
  char player_name[MAX_INPUT_LENGTH];
  char clone_name[MAX_INPUT_LENGTH];

  two_arguments(argument, player_name, clone_name);

  int l;

  if (!(victim = get_char_vis(ch, player_name, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "I can't find that player.\r\n");
    return;
  }
  else if (!(clone = get_char_vis(ch, clone_name, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "I can't find that clone.\r\n");
    return;
  }
  else if (IS_NPC(victim) || !IS_NPC(clone))
  {
    send_to_char(ch, "You can't do this\r\n");
    return;
  }
  else
  {
    for (l = 0; l < NUM_WEARS; l++)
    {
      if (GET_EQ(victim, l))
      {
        wear = read_object(GET_OBJ_RNUM(GET_EQ(victim, l)), REAL);
        send_to_char(ch, "%s was loaded on clone\r\n", GET_OBJ_SHORT(wear));
        equip_char(clone, wear, l);
        SET_BIT_AR(GET_OBJ_EXTRA(wear), ITEM_CLONED);
      }
    }
  }
}
ACMD(do_cleave)
{
  struct char_data *victim;
  char arg[MAX_INPUT_LENGTH];
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_CLEAVE);

  one_argument(argument, arg);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_CLEAVE))
  {
    send_to_char(ch, "You have no idea how to cleave.\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }
  if (!FIGHTING(ch))
  {
    send_to_char(ch, "You must be fighting to cleave.\r\n");
    return;
  }
  if (percent > prob)
  {
    send_to_char(ch, "You attempt to cleave, but miss your mark.\r\n");
    assign_wait(ch);
    check_improve(ch, SKILL_CLEAVE, FALSE);
    return;
  }

  victim = FIGHTING(ch);

  act("You cleave into $N with a mighty blow!", false, ch, 0, victim, TO_CHAR);
  act("$n cleaves into $N with a mighty blow!", false, ch, 0, victim, TO_NOTVICT);
  act("$n cleaves into you with a mighty blow!", false, ch, 0, victim, TO_VICT);

  hit(ch, victim, TYPE_UNDEFINED);
  assign_wait(ch);
  check_improve(ch, SKILL_CLEAVE, TRUE);
}
void cleave_combat(struct char_data *ch, struct char_data *victim)
{
  int percent = rand_number(1, 101);
  int prob = GET_SKILL(ch, SKILL_CLEAVE);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_CLEAVE))
    return;
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
    return;
  if (!FIGHTING(ch))
    return;
  if (percent > prob)
  {
    check_improve(ch, SKILL_CLEAVE, FALSE);
    return;
  }

  act("You cleave into $N with a mighty blow!", false, ch, 0, victim, TO_CHAR);
  act("$n cleaves into $N with a mighty blow!", false, ch, 0, victim, TO_NOTVICT);
  act("$n cleaves into you with a mighty blow!", false, ch, 0, victim, TO_VICT);

  hit(ch, victim, TYPE_UNDEFINED);
}
ACMD(do_blast)
{
  int spell;

  if (IS_NPC(ch) || !IS_WIZARD(ch))
    return;

  skip_spaces(&argument);
  if (!*argument)
  {
    send_to_char(ch, "You must choose a damage spell to blast with.\r\n");
    return;
  }
  if (is_abbrev(argument, "none"))
  {
    GET_BLAST(ch) = 0;
    send_to_char(ch, "You will no longer blast when fighting.\r\n");
    save_char(ch);
    return;
  }
  spell = find_skill_num(argument);
  if (spell < 1)
  {
    send_to_char(ch, "That is not a valid option.\r\n");
    return;
  }
  if (IS_SET(spell_info[spell].routines, MAG_DAMAGE))
  {
    if (!GET_SKILL(ch, spell))
    {
      send_to_char(ch, "You may only blast with spells you know!\r\n");
      return;
    }
    else
    {
      send_to_char(ch, "You begin blasting with %s.\r\n", spell_info[spell].name);
      GET_BLAST(ch) = spell;
      save_char(ch);
      return;
    }
  }
  else
  {
    send_to_char(ch, "You may only blast with single target damage spells.\r\n");
    return;
  }
}
static int blast_manacost(struct char_data *ch, int spellnum)
{
  int mana = MAX(spell_info[spellnum].mana_max - (spell_info[spellnum].mana_change * (GET_LEVEL(ch) - spell_info[spellnum].min_level[(int)GET_CLASS(ch)])), spell_info[spellnum].mana_min);
  return mana;
}
void check_wizard_blast(struct char_data *ch)
{
  struct char_data *victim = NULL;
  int spellnum = GET_BLAST(ch);
  int mana = blast_manacost(ch, spellnum)/*  - spells_damage(ch) */;
  int level = GET_LEVEL(ch) + spells_damage(ch);
  if (mana < 0)
    mana = 0;

  if (IS_NPC(ch) || !IS_WIZARD(ch))
    return;
  if (!GET_SKILL(ch, SKILL_BLAST))
    return;
  if (mana > GET_MANA(ch))
    return;
  if (!GET_BLAST(ch))
    return;
  if (GET_POS(ch) != POS_FIGHTING)
    return;

  victim = FIGHTING(ch);
  if (!victim)
  {
    send_to_char(ch, "There is no victim!\r\n");
    return;
  }
  else if (!IS_NPC(victim))
  {
    send_to_char(ch, "The victim is a NPC!\r\n");
    return;
  }
  if (GET_POS(FIGHTING(ch)) == POS_FIGHTING && FIGHTING(ch) != NULL)
  {
    if (GET_SKILL(ch, SKILL_BLAST) + GET_LUCK(ch) >= rand_number(1, 100))
    {
      if (blast_damage(level, ch, FIGHTING(ch), spellnum, SAVING_SPELL) == -1)
        return;
      else
      {
        if (mana > 0)
          GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - mana));
        send_to_char(ch, "\r\n");
      }
      check_improve(ch, SKILL_BLAST, TRUE);
    }
  }
  else
    check_improve(ch, SKILL_BLAST, FALSE);
}

int blast_damage(int level, struct char_data *ch, struct char_data *victim,
               int spellnum, int savetype)
{
  const char *to_char = NULL, *to_room = NULL, *to_vict = NULL;
  int dam = 0;
  int wdam = 0;
  int base = 0;

  if (IS_NPC(ch))
    return (0);
  if (victim == NULL || ch == NULL)
    return (0);
  if (GET_POS(victim) == POS_DEAD)
    return (0);


  wdam = get_weapon_damage(ch);

  switch (spellnum)
  {
  case SPELL_DISRUPT:
    to_char = "You blast forth tendrils of arcane disruption!";
    to_vict = "Tendrils of arcane magic form around $n's outstreched hand and flow towards you!";
    base = 5;
    break;
  case SPELL_ELDRITCH_BLAST:
    to_char = "You blast forth a crackling bolt of eldritch energy!";
    to_vict = "$n points at you and unleashes a crackling bolt of eldritch energy from $s outstreched hand!";
    base = 4;
    break;
  case SPELL_MAGIC_MISSILE:
    to_char = "You blast forth a magic missile from your fingertip!";
    to_vict = "$n shoots a magic missile from $s fingertips in your direction!";
    base = 1;
    break;
  case SPELL_FIREBALL:
    to_char = "You blast forth a gigantic fireball!";
    to_vict = "$n weaves an incantion, flames gather and condense into a giant ball of fire directed at you!";
    base = 2;
    break;
  case SPELL_ENERGY_DRAIN:
    to_char = "You blast forth a shadowy stream of dark energies!";
    to_vict = "$n whispers an incantation and dark energy gathers around your body!";
    base = 3;
    break;
  }

  if (to_char != NULL)
    act(to_char, FALSE, ch, 0, victim, TO_CHAR);
  if (to_room != NULL)
    act(to_room, FALSE, ch, 0, victim, TO_BRIEF);
  if (to_vict != NULL)
    act(to_vict, FALSE, ch, 0, victim, TO_VICT);

  if (!IS_NPC(ch) && IS_AFFECTED(ch, AFF_DIRGE_OF_DEVILS))
    level += spells_damage(ch); // Dissonance allows double dipping on spells_damage

  /* and finally, inflict the damage */

  if (!IS_NPC(ch))
  {
    dam = wdam + level;
    if (base > 0)
      dam *= base;

    /* 
     * Wizards have unique spell skills:
     * A single spell can be a critical hit spell.
     * A single spell may be twinned and hit a second time with unique damage.
     * A twinned spell may be tripled and hit a third time with unique damage.
     */
    if (IS_WIZARD(ch)) 
    {
      if (GET_SKILL(ch, SKILL_SPELL_CRITICAL))
        check_critical_blast(ch, victim, spellnum, savetype, dam);
      else
      {
        damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
        check_spell_leech(ch, victim, spellnum, dam);
        check_spell_affect(ch, victim, spellnum);
      }
      if (GET_SKILL(ch, SKILL_SPELL_TWINNING) && IS_SET(SINFO.routines, MAG_DAMAGE) && GET_POS(victim) > POS_DEAD)
        check_spell_twinning(ch, victim, spellnum, savetype, dam);
      return (1);
    }
  }
  return (1);
}
int check_spell_penetration(struct char_data *ch, struct char_data *victim, int spellnum)
{
  if (IS_NPC(ch)) 
    return (0);
  if (GET_SKILL(ch, SKILL_SPELL_PENETRATION))
  {
    if (rand_number(1, 200) > GET_SKILL(ch, SKILL_SPELL_PENETRATION) + GET_INT(ch) + GET_LUCK(ch))
    {
      check_improve(ch, SKILL_SPELL_PENETRATION, FALSE);
      return (0);
    }
    else
    {
      check_improve(ch, SKILL_SPELL_PENETRATION, TRUE);
      send_to_char(ch, "%sYour %s penetrates %s's magical defenses!%s\r\n", QBWHT, spell_info[spellnum].name, GET_SHORT(victim),CNRM);
      return (1);
    }
  }
  return (0);
}
/*
 * Check if the blast spell is a critical hit.
 * We create unique damage for this.
*/
void check_critical_blast(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  int crit_dam = dam * 2;


  if (IS_NPC(ch))
    return;
  if (GET_POS(victim) == POS_DEAD)
    return;   
  if (GET_SKILL(ch, SKILL_SPELL_CRITICAL) && IS_SET(SINFO.routines, MAG_DAMAGE))
  {
    if (rand_number(1, 201) > (GET_SKILL(ch, SKILL_SPELL_CRITICAL) + GET_INT(ch) + GET_LUCK(ch)))
    {
      check_improve(ch, SKILL_SPELL_CRITICAL, FALSE);
      damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
      check_spell_leech(ch, victim, spellnum, dam);
      check_spell_affect(ch, victim, spellnum);    
    }
    else
    {
      check_improve(ch, SKILL_SPELL_CRITICAL, TRUE);
      send_to_char(ch, "%sYour %s critically strikes %s!%s\r\n", QBWHT, spell_info[spellnum].name, GET_SHORT(victim), CNRM);
      damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? crit_dam / 2 : crit_dam, spellnum);
      check_spell_leech(ch, victim, spellnum, crit_dam);
      check_spell_affect(ch, victim, spellnum);
    }
  }
}
/*
 * Check if the spell is a critical hit.
 * We create unique damage for this.
*/
void check_critical_spell(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  int crit_dam = dam * 2;
  if (IS_NPC(ch))
    return;
  if (GET_POS(victim) == POS_DEAD)
    return;   
  if (GET_SKILL(ch, SKILL_SPELL_CRITICAL) && (IS_SET(SINFO.routines, MAG_DAMAGE) || IS_SET(SINFO.routines, MAG_AREAS)))
  {
    if (rand_number(1, 201) > (GET_SKILL(ch, SKILL_SPELL_CRITICAL) + GET_INT(ch) + GET_LUCK(ch)))
    {
      check_improve(ch, SKILL_SPELL_CRITICAL, FALSE);
      damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
      check_spell_leech(ch, victim, spellnum, dam);
    }
    else
    {
      check_improve(ch, SKILL_SPELL_CRITICAL, TRUE);
      send_to_char(ch, "%sYour %s critically strikes %s!%s\r\n", QBWHT, spell_info[spellnum].name, GET_SHORT(victim),CNRM);
      damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? crit_dam / 2 : crit_dam, spellnum);
      check_spell_leech(ch, victim, spellnum, crit_dam);
    }
  }
}


/*
 * Check if we are twinning the spell.
 * We create unique damage for this.
 * May be a critical hit.
*/
void check_spell_twinning(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  if (IS_NPC(ch))
    return;
  if (GET_POS(victim) == POS_DEAD)
    return;
  if (GET_SKILL(ch, SKILL_SPELL_TWINNING) && IS_SET(SINFO.routines, MAG_DAMAGE))
  {
    /* Spell Twinning failure exits function */
    if (rand_number(1, 201) > GET_SKILL(ch, SKILL_SPELL_TWINNING) + GET_INT(ch) + GET_LUCK(ch))
    {
      check_improve(ch, SKILL_SPELL_TWINNING, FALSE);
      return;
    }
    else /* Successful Twinning */
    {
      check_improve(ch, SKILL_SPELL_TWINNING, TRUE);
      if (GET_SKILL(ch, SKILL_SPELL_CRITICAL)) 
        check_critical_blast(ch, victim, spellnum, savetype, dam);        
      else
      {
        damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
        check_spell_leech(ch, victim, spellnum, dam);
      }
    }
      if (GET_SKILL(ch, SKILL_SPELL_TRIPLING) && IS_SET(SINFO.routines, MAG_DAMAGE) && GET_POS(victim) > POS_DEAD)
        check_spell_tripling(ch, victim, spellnum, savetype, dam);
  }
}
/*
 * Check if we are tripling the spell.
 * We create unique damage for this.
 * May be a critical hit. 
*/
void check_spell_tripling(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  if (IS_NPC(ch))
    return;
  if (GET_POS(victim) == POS_DEAD)
    return;
  if (GET_SKILL(ch, SKILL_SPELL_TRIPLING) && IS_SET(SINFO.routines, MAG_DAMAGE))
  {
    /* Spell Tripling failure exits function */
    if (rand_number(1, 201) > GET_SKILL(ch, SKILL_SPELL_TRIPLING) + GET_INT(ch) + GET_LUCK(ch))
    {
      check_improve(ch, SKILL_SPELL_TRIPLING, FALSE);
      return;
    }
    else
    {
      check_improve(ch, SKILL_SPELL_TRIPLING, TRUE);
      if (GET_SKILL(ch, SKILL_SPELL_CRITICAL))
        check_critical_blast(ch, victim, spellnum, savetype, dam);
      else
      {
        damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
        check_spell_leech(ch, victim, spellnum, dam);
      }
    }
  }
}
/*
 * Check if the damage spell drains life
 * Character hitpoints cannot go above maximum.
 * Draining life makes you evil.
 * 
 * Current spells: Nightmare, Energy Drain
*/
void check_spell_leech(struct char_data *ch, struct char_data *victim, int spellnum, int dam)
{
  int hpgain = dam;
  int align_loss = (dam / 10);
  int align_curr = GET_ALIGNMENT(ch);
  if (spellnum == SPELL_NIGHTMARE || spellnum == SPELL_ENERGY_DRAIN)
  {
    if (!IS_NPC(ch) && align_curr > -1000)
    {
      align_curr -= align_loss;
      if (align_curr <= -1000)
        align_curr = -1000;
      GET_ALIGNMENT(ch) = align_curr;
    }
    if (GET_HIT(ch) < GET_MAX_HIT(ch) && !victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      /* We don't reduce healing because we're checking against save */
      send_to_char(ch, "You drain %s of %s life force!\r\n",GET_SHORT(victim),HSHR(victim));
      GET_HIT(ch) += hpgain;

      if (GET_HIT(ch) > GET_MAX_HIT(ch))
        GET_HIT(ch) = GET_MAX_HIT(ch);
    }
  }
}
void check_spell_affect(struct char_data *ch, struct char_data *victim, int spellnum)
{
  int level = GET_LEVEL(ch) + spells_affects(ch);
  if (IS_SET(SINFO.routines, MAG_AFFECTS))
    mag_affects(level, ch, victim, spellnum, SAVING_SPELL);
  else
    return;
}


int get_weapon_damage(struct char_data *ch)
{
  int wdam = 0;
  if (!IS_NPC(ch))
  {
    if (!GET_EQ(ch, WEAR_WIELD) && !GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_INT(ch), GET_INT(ch) / 5);

    else if (GET_EQ(ch, WEAR_WIELD) && !GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 1), GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 2));

    else if (!GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_OBJ_VAL(GET_EQ(ch, WEAR_OFFHAND), 1), GET_OBJ_VAL(GET_EQ(ch, WEAR_OFFHAND), 2));

    else if (GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 1), GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 2));

    wdam += GET_DAMROLL(ch) + GET_COMBAT_POWER(ch);
    return wdam;
  }
  if (IS_NPC(ch))
  {
    if (!GET_EQ(ch, WEAR_WIELD) && !GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_INT(ch), GET_INT(ch) / 5);

    else if (GET_EQ(ch, WEAR_WIELD) && !GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 1), GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 2));

    else if (!GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_OBJ_VAL(GET_EQ(ch, WEAR_OFFHAND), 1), GET_OBJ_VAL(GET_EQ(ch, WEAR_OFFHAND), 2));

    else if (GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_OFFHAND))
      wdam = dice(GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 1), GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 2));

    wdam += GET_DAMROLL(ch) + ch->mob_specials.mob_mult;
    return wdam;
  }
  return 0;
}