/**************************************************************************
 *  File: fight.c                                           Part of tbaMUD *
 *  Usage: Combat system.                                                  *
 *                                                                         *
 *  All rights reserved.  See license for complete information.            *
 *                                                                         *
 *  Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University *
 *  CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.               *
 **************************************************************************/

#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "handler.h"
#include "interpreter.h"
#include "db.h"
#include "spells.h"
#include "screen.h"
#include "constants.h"
#include "dg_scripts.h"
#include "act.h"
#include "class.h"
#include "fight.h"
#include "shop.h"
#include "quest.h"
#include "mud_event.h"
#include "salty.h"

#define MORGUE 1099



/* locally defined global variables, used externally */
/* head of l-list of fighting chars */
struct char_data *combat_list = NULL;
/* Weapon attack texts */
struct attack_hit_type attack_hit_text[] =
    {
        {"hit", "hits"}, /* 0 */
        {"sting", "stings"},
        {"whip", "whips"},
        {"slash", "slashes"},
        {"bite", "bites"},
        {"bludgeon", "bludgeons"}, /* 5 */
        {"crush", "crushes"},
        {"pound", "pounds"},
        {"claw", "claws"},
        {"maul", "mauls"},
        {"thrash", "thrashes"}, /* 10 */
        {"pierce", "pierces"},
        {"blast", "blasts"},
        {"punch", "punches"},
        {"stab", "stabs"},
        {"shove", "shoves"},
        {"slice", "slices"},   // TYPE_SLICE
        {"chop", "chops"},     // TYPE_CHOP
        {"smash", "smashes"},  // TYPE_SMASH
        {"club", "clubs"},     // TYPE_CLUB
        {"gore", "gores"},     // TYPE_GORE
        {"ram", "rams"},       // TYPE_RAM
        {"thrust", "thrusts"}, // TYPE_THRUST
        {"spike", "spikes"},   // TYPE_SPIKE
        {"hammer", "hammers"}, // TYPE_HAMMER
        {"peck", "pecks"},
        {"tail whip", "tail whips"},
        {"trample", "tramples"},
        {"charge", "charges"},
        {"bash", "bashes"},
        {"kick", "kicks"},
        {"trip", "trips"},
        {"judgment", "judges"},
        {"shoot", "shoots"}
};

/* local (file scope only) variables */
static struct char_data *next_combat_list = NULL;

/* local file scope utility functions */
static void perform_group_gain(struct char_data *ch, long base, struct char_data *victim);
static void dam_message(int dam, struct char_data *ch, struct char_data *victim, int w_type);
static void make_corpse(struct char_data *ch);
/* static void make_player_dead(struct char_data *ch); */
static void change_alignment(struct char_data *ch, struct char_data *victim);
static void group_gain(struct char_data *ch, struct char_data *victim);
static void solo_gain(struct char_data *ch, struct char_data *victim);
/** @todo refactor this function name */
static char *replace_string(const char *str, const char *weapon_singular, const char *weapon_plural);
void fight_sanity(struct char_data *ch, struct char_data *victim);

#define IS_WEAPON(type) (((type) >= TYPE_HIT) && ((type) < TYPE_SUFFERING))

/* The Fight related routines */
void appear(struct char_data *ch)
{
  if (affected_by_spell(ch, SPELL_INVISIBLE))
    affect_from_char(ch, SPELL_INVISIBLE);

  REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_INVISIBLE);
  REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_HIDE);

  if (GET_LEVEL(ch) < LVL_IMMORT)
    act("$n slowly fades into existence.", FALSE, ch, 0, 0, TO_ROOM);
  else
    act("You feel a strange presence as $n appears, seemingly from nowhere.",
        FALSE, ch, 0, 0, TO_ROOM);
}


int effective_armor_class(struct char_data *ch)
{
  int ac = compute_armor_class(ch) / 10;
  return ac;
}
int compute_armor_class(struct char_data *ch)
{
  int armorclass = GET_AC(ch) - (GET_COMBAT_POWER(ch) / 10);

  if (AWAKE(ch))
    armorclass += dex_app[GET_DEX(ch)].defensive * 10;

  if (!IS_NPC(ch))
  {
    if (IS_AFFECTED(ch, AFF_DEFENSE))
      armorclass -= (GET_SKILL(ch, SKILL_DEFENSIVE_STANCE));
    if (IS_AFFECTED(ch, AFF_OFFENSE))
      armorclass += (200 - GET_SKILL(ch, SKILL_OFFENSIVE_STANCE)) / 4;
    if (IS_AFFECTED(ch, AFF_RAGE))
      armorclass += (200 - GET_SKILL(ch, SKILL_RAGE)) / 4;
  }
  if (IS_NPC(ch))
  {
    /*     armorclass -= ch->mob_specials.mob_mult; */
    if (IS_AFFECTED(ch, AFF_DEFENSE))
      armorclass -= 50;
    if (IS_AFFECTED(ch, AFF_OFFENSE))
      armorclass += 50;
    if (IS_AFFECTED(ch, AFF_RAGE))
      armorclass += 50;
  }
  if (IS_AFFECTED(ch, AFF_FURY) || AFF_FLAGGED(ch, AFF_RANK_FURY))
    armorclass += 50;

  return armorclass;
}

void update_pos(struct char_data *victim)
{
  if ((GET_HIT(victim) > 0) && (GET_POS(victim) > POS_STUNNED))
    return;
  else if (GET_HIT(victim) > 0)
    GET_POS(victim) = POS_STANDING;
  else if (GET_HIT(victim) <= -11)
    GET_POS(victim) = POS_DEAD;
  else if (GET_HIT(victim) <= -6)
    GET_POS(victim) = POS_MORTALLYW;
  else if (GET_HIT(victim) <= -3)
    GET_POS(victim) = POS_INCAP;
  else
    GET_POS(victim) = POS_STUNNED;
}

void check_killer(struct char_data *ch, struct char_data *vict)
{
  if (PLR_FLAGGED(vict, PLR_KILLER) || PLR_FLAGGED(vict, PLR_THIEF))
    return;
  if (PLR_FLAGGED(ch, PLR_KILLER) || IS_NPC(ch) || IS_NPC(vict) || ch == vict)
    return;

  SET_BIT_AR(PLR_FLAGS(ch), PLR_KILLER);
  send_to_char(ch, "If you want to be a PLAYER KILLER, so be it...\r\n");
  mudlog(BRF, MAX(LVL_IMMORT, MAX(GET_INVIS_LEV(ch), GET_INVIS_LEV(vict))),
         TRUE, "PC Killer bit set on %s for initiating attack on %s at %s.",
         GET_NAME(ch), GET_NAME(vict), world[IN_ROOM(vict)].name);
}

/* start one char fighting another (yes, it is horrible, I know... )  */
void set_fighting(struct char_data *ch, struct char_data *vict)
{
  if (ch == vict)
    return;

  if (FIGHTING(ch))
  {
    //    core_dump();  Salty, 30 JAN 2025
    return;
  }

  ch->next_fighting = combat_list;
  combat_list = ch;

  if (AFF_FLAGGED(ch, AFF_SLEEP))
    affect_from_char(ch, SPELL_SLEEP);

  FIGHTING(ch) = vict;
  GET_POS(ch) = POS_FIGHTING;

  if (!CONFIG_PK_ALLOWED)
    check_killer(ch, vict);
}

/* remove a char from the list of fighting chars */
void stop_fighting(struct char_data *ch)
{
  struct char_data *temp;

  if (IS_AFFECTED(ch, AFF_RALLY))
    stop_rally_cry(ch);

  if (ch == next_combat_list)
    next_combat_list = ch->next_fighting;

  REMOVE_FROM_LIST(ch, combat_list, next_fighting);
  ch->next_fighting = NULL;
  FIGHTING(ch) = NULL;
  GET_POS(ch) = POS_STANDING;
  update_pos(ch);
}

static void make_corpse(struct char_data *ch)
{
  char name[MAX_NAME_LENGTH + 64];
  char corp[MAX_NAME_LENGTH + 64];
  char buf2[MAX_NAME_LENGTH + 64];
  struct obj_data *corpse, *o;
  //  struct obj_data *money;
  int i, x, y;

  corpse = create_obj();

  corpse->item_number = NOTHING;
  IN_ROOM(corpse) = NOWHERE;
  corpse->name = strdup("corpse");
  if (!IS_NPC(ch))
  {
    snprintf(name, sizeof(name), "%s", GET_NAME(ch));
    snprintf(corp, sizeof(corp), " corpse");
    strcat(name, corp);
    corpse->name = strdup(name);
  }
  snprintf(buf2, sizeof(buf2), "The corpse of %s is lying here.", GET_NAME(ch));
  corpse->description = strdup(buf2);

  snprintf(buf2, sizeof(buf2), "the corpse of %s", GET_NAME(ch));
  corpse->short_description = strdup(buf2);

  GET_OBJ_TYPE(corpse) = ITEM_CONTAINER;
  for (x = y = 0; x < EF_ARRAY_MAX || y < TW_ARRAY_MAX; x++, y++)
  {
    if (x < EF_ARRAY_MAX)
      GET_OBJ_EXTRA_AR(corpse, x) = 0;
    if (y < TW_ARRAY_MAX)
      corpse->obj_flags.wear_flags[y] = 0;
  }
  SET_BIT_AR(GET_OBJ_WEAR(corpse), ITEM_WEAR_TAKE);
  SET_BIT_AR(GET_OBJ_EXTRA(corpse), ITEM_NODONATE);
  GET_OBJ_VAL(corpse, 0) = 0; /* You can't store stuff in a corpse */
  GET_OBJ_VAL(corpse, 3) = 1; /* corpse identifier */
  GET_OBJ_WEIGHT(corpse) = GET_WEIGHT(ch) + IS_CARRYING_W(ch);
  GET_OBJ_RENT(corpse) = 100000;
  if (IS_NPC(ch))
    GET_OBJ_TIMER(corpse) = CONFIG_MAX_NPC_CORPSE_TIME;
  else
    GET_OBJ_TIMER(corpse) = CONFIG_MAX_PC_CORPSE_TIME;

  /* GET_OBJ_LEVEL(corpse) = (GET_LEVEL(ch)) + dice(1, 10); */

  /* transfer character's inventory to the corpse */
  corpse->contains = ch->carrying;
  for (o = corpse->contains; o != NULL; o = o->next_content)
    o->in_obj = corpse;
  object_list_new_owner(corpse, NULL);

  /* transfer character's equipment to the corpse */
  for (i = 0; i < NUM_WEARS; i++)
    if (GET_EQ(ch, i))
    {
      remove_otrigger(GET_EQ(ch, i), ch);
      if (OBJ_FLAGGED(GET_EQ(ch, i), ITEM_ANTI_MORTAL))
        extract_obj(GET_EQ(ch, i));
      obj_to_obj(unequip_char(ch, i), corpse);
    }

  ch->carrying = NULL;
  IS_CARRYING_N(ch) = 0;
  IS_CARRYING_W(ch) = 0;

  if (IS_NPC(ch))
    obj_to_room(corpse, IN_ROOM(ch));
  else
    obj_to_room(corpse, real_room(MORGUE));
}

/* static void make_player_dead(struct char_data *ch)
{
  int xploss = 0;
  if (IS_NPC(ch))
    return;
  if (!IS_NPC(ch))
  {
    SET_BIT_AR(PLR_FLAGS(ch), PLR_CRASH);
    if (GET_EXP(ch) >= 2)
      xploss = GET_EXP(ch) / 2;
  }

  GET_EXP(ch) -= xploss;
  GET_DEATHS(ch) += 1;
} */

/* When ch kills victim */
static void change_alignment(struct char_data *ch, struct char_data *victim)
{
  /* new alignment change algorithm: if you kill a monster with alignment A,
   * you move 1/16th of the way to having alignment -A.  Simple and fast. */
  GET_ALIGNMENT(ch) += (-GET_ALIGNMENT(victim) - GET_ALIGNMENT(ch)) / 16;
}

void death_cry(struct char_data *ch)
{
  int door;

  if (ch->in_room == NOWHERE)
  {
    mudlog(NRM, LVL_GRGOD, TRUE, "character death cry in room NOWHERE");
    return;
  }

  act("Your blood freezes as you hear $n's death cry.", FALSE, ch, 0, 0, TO_ROOM);

  for (door = 0; door < DIR_COUNT; door++)
    if (CAN_GO(ch, door))
      send_to_room(world[IN_ROOM(ch)].dir_option[door]->to_room, "Your blood freezes as you hear someone's death cry.\r\n");
}

void raw_kill(struct char_data *ch, struct char_data *killer)
{
  struct char_data /* *i, */ *k, *temp;

  if (FIGHTING(ch))
    stop_fighting(ch);

  /* luminari */
  for (k = combat_list; k; k = temp)
  {
    temp = k->next_fighting;
    if (FIGHTING(k) == ch)
      stop_fighting(k);
  }
  while (ch->affected)
    affect_remove(ch, ch->affected);

  /* To make ordinary commands work in scripts.  welcor*/
  //  GET_POS(ch) = POS_STANDING;
  /* Hopefully prevents double kills */
  GET_POS(ch) = POS_DEAD;

  if (killer)
  {
    if (death_mtrigger(ch, killer))
      death_cry(ch);
  }
  else
    death_cry(ch);

/*
 * Commented out to test simple_list() forced to reset itself SYSERR.
 * Also, previously removed questing via triggers and questpoints.
 * Salty 24 SEP 2025
 * 
  if (killer)
  {
    struct char_data *i;
    if (killer->group)
    {
      while ((i = (struct char_data *)simple_list(killer->group->members)) != NULL)
        if (IN_ROOM(i) == IN_ROOM(ch) || (world[IN_ROOM(i)].zone == world[IN_ROOM(ch)].zone))
          autoquest_trigger_check(i, ch, NULL, AQ_MOB_KILL);
    }
    else
      autoquest_trigger_check(killer, ch, NULL, AQ_MOB_KILL);
  } 
  */
  /* Alert Group if Applicable */
  if (GROUP(ch))
  {
    send_to_group(ch, GROUP(ch), "%s has died.\r\n", GET_NAME(ch));
  }
  update_pos(ch);
  /*   if (IS_NPC(ch)) */
  make_corpse(ch);
  /*   if (!IS_NPC(ch))
      make_player_dead(ch); */

  Crash_rentsave(ch, 0);
  extract_char(ch);

  if (killer)
  {
    autoquest_trigger_check(killer, NULL, NULL, AQ_MOB_SAVE);
    autoquest_trigger_check(killer, NULL, NULL, AQ_ROOM_CLEAR);
  }
}

void die(struct char_data *ch, struct char_data *killer)
{
  update_pos(ch);
  if (!IS_NPC(ch))
  {
    gain_exp(ch, -(GET_EXP(ch) / 2));
    REMOVE_BIT_AR(PLR_FLAGS(ch), PLR_KILLER);
    REMOVE_BIT_AR(PLR_FLAGS(ch), PLR_THIEF); 
  }
  raw_kill(ch, killer);
}

static void perform_group_gain(struct char_data *ch, long base, struct char_data *victim)
{
  long share, hap_share;

  if (IS_AFFECTED(ch, AFF_EXPGAIN) && !IS_NPC(ch))
    base *= 1000;

  share = LMIN(CONFIG_MAX_EXP_GAIN, LMAX(1, base));

  if ((IS_HAPPYHOUR) && (IS_HAPPYEXP))
  {
    /* This only reports the correct amount - the calc is done in gain_exp */
    hap_share = share + (long)((float)share * ((float)HAPPY_EXP / (float)(100)));
    share = LMIN(CONFIG_MAX_EXP_GAIN, LMAX(1, hap_share));
  }

  if (share > 1)
    send_to_char(ch, "You receive your share of experience -- %s points.\r\n", add_commas(share));
  else
    send_to_char(ch, "You receive your share of experience -- one measly little point!\r\n");

  gain_exp(ch, share);
  change_alignment(ch, victim);
  GET_KILLS(ch)
  ++;
}

static void group_gain(struct char_data *ch, struct char_data *victim)
{
  int tot_members = 0;
  long tot_gain = 0, base = 0;
  struct char_data *k, *i;

  /*
   * Salty 15 JAN 2019
   */
  tot_gain = LMIN(CONFIG_MAX_EXP_GAIN, GET_EXP(victim));

  /* prevent illegal xp creation when killing players */
  if (!IS_NPC(victim))
    tot_gain = LMIN(CONFIG_MAX_EXP_LOSS * 2 / 3, tot_gain);

  if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
  {
    struct iterator_data Iterator;

    k = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
    for (; k; k = next_in_list(&Iterator))
    {
      if (IN_ROOM(ch) == IN_ROOM(k))
        tot_members++;
    }
    remove_iterator(&Iterator);
  }

  if (tot_members > 1)
    base = tot_gain / tot_members;

  /* send_to_room(IN_ROOM(ch), "tmembers %d, tgain %ld, fmembers %f, fexp %f, fmult %f, base %ld\r\n",
                 tot_members, tot_gain, 0.0, 0.0, 0.0, base);  */

  if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
  {
    struct iterator_data Iterator;

    k = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
    for (; k; k = next_in_list(&Iterator))
    {
      if (IN_ROOM(k) == IN_ROOM(ch))
        perform_group_gain(k, base, victim);
    }
    remove_iterator(&Iterator);
  }

  if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
  {
    struct iterator_data Iterator;

    i = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
    for (; i; i = next_in_list(&Iterator))
    {
      if (IN_ROOM(i) == IN_ROOM(ch) || (world[IN_ROOM(i)].zone == world[IN_ROOM(ch)].zone))
        autoquest_trigger_check(i, ch, NULL, AQ_MOB_KILL);
      if (i->group->leader && PRF_FLAGGED(i, PRF_AUTOLOOT))
        do_get(i, "all corpse", 0, 0);
      else if (PRF_FLAGGED(i, PRF_AUTOLOOT))
        do_get(i, "all corpse", 0, 0);
    }
    remove_iterator(&Iterator);
  }
}
static void solo_gain(struct char_data *ch, struct char_data *victim)
{
  long exp, happy_exp;
  int mult = 1;

  exp = LMIN(CONFIG_MAX_EXP_GAIN, GET_EXP(victim));
  exp *= mult;
  exp = LMAX(1, exp);

  if (IS_AFFECTED(ch, AFF_EXPGAIN) && !IS_NPC(ch))
    exp *= 2;

  if (IS_HAPPYHOUR && IS_HAPPYEXP)
  {
    happy_exp = exp + (long)((float)exp * ((float)HAPPY_EXP / (float)(100)));
    exp = LMAX(happy_exp, 1);
  }

  if (exp > 1)
    send_to_char(ch, "You receive %s experience points.\r\n", add_commas(exp));
  else
    send_to_char(ch, "You receive one lousy experience point.\r\n");

  gain_exp(ch, exp);
  change_alignment(ch, victim);
  GET_KILLS(ch)
  ++;
  if (PRF_FLAGGED(ch, PRF_AUTOLOOT))
    do_get(ch, "all corpse", 0, 0);
}

static char *replace_string(const char *str, const char *weapon_singular, const char *weapon_plural)
{
  static char buf[256];
  char *cp = buf;

  for (; *str; str++)
  {
    if (*str == '#')
    {
      switch (*(++str))
      {
      case 'w':
        for (; *weapon_plural; *(cp++) = *(weapon_plural++))
          ;
        break;
      case 'W':
        for (; *weapon_singular; *(cp++) = *(weapon_singular++))
          ;
        break;
      default:
        *(cp++) = '#';
        break;
      }
    }
    else
      *(cp++) = *str;

    *cp = 0;
  } /* For */

  return (buf);
}

static void dam_message(int dam, struct char_data *ch, struct char_data *victim,
                        int w_type)
{
  char *buf;
  char val[MAX_STRING_LENGTH];
  int msgnum;

  static struct dam_weapon_type
  {
    const char *to_room;
    const char *to_char;
    const char *to_victim;
  } dam_weapons[] = {

      // 0
      {"$n misses $N with $s #W.",
       "You miss $N with your #W.",
       "$n misses you with $s #W."},

      {"$n #w $N.",
       "You #W $N.",
       "$n #w you."},

      {"$n #w $N somewhat hard.",
       "You #W $N somewhat hard.",
       "$n #w you somewhat hard."},

      {"$n #w $N hard.",
       "You #W $N hard.",
       "$n #w you hard."},

      {"$n #w $N very hard.",
       "You #W $N very hard.",
       "$n #w you very hard."},

      // 5
      {"$n #w $N really hard.",
       "You #W $N really hard.",
       "$n #w you really hard."},

      {"$n #w $N super hard.",
       "You #W $N incredibly hard.",
       "$n #w you incredibly hard."},

      {"$n #w $N extremely hard.",
       "You #W $N extremely hard.",
       "$n #w you extremely hard."},

      {"$n #w $N tremendously hard.",
       "You #W $N tremendously hard.",
       "$n #w you tremendously hard."},

      {"$n #w $N insanely hard.",
       "You #W $N insanely hard.",
       "$n #w you insanely hard."},

      // 10
      {"$n #w $N obscenely hard.",
       "You #W $N obscenely hard.",
       "$n #w you obscenely hard."},
  };

  w_type -= TYPE_HIT;

  if (dam == 0) // 0
    msgnum = 0;
  else if (dam <= 50)
    msgnum = 1;
  else if (dam <= 100)
    msgnum = 2;
  else if (dam <= 200)
    msgnum = 3;
  else if (dam <= 300)
    msgnum = 4;
  else if (dam <= 400) // 5
    msgnum = 5;
  else if (dam <= 600)
    msgnum = 6;
  else if (dam <= 800)
    msgnum = 7;
  else if (dam <= 1000)
    msgnum = 8;
  else if (dam <= 1500)
    msgnum = 9;
  else if (dam <= 2000) // 10
    msgnum = 10;
  else
    msgnum = 10;

  // damage message to onlookers
  buf = replace_string(dam_weapons[msgnum].to_room,
                       attack_hit_text[w_type].singular, attack_hit_text[w_type].plural);
  act(buf, FALSE, ch, NULL, victim, TO_NOTVICT);

  // damage message to damager
  buf = replace_string(dam_weapons[msgnum].to_char, attack_hit_text[w_type].singular, attack_hit_text[w_type].plural);
  sprintf(val, " [%d]", dam);
  strcat(buf, val);
  send_to_char(ch, QGRN);
  act(buf, FALSE, ch, NULL, victim, TO_CHAR);
  send_to_char(ch, QNRM);

  // damage message to damagee
  buf = replace_string(dam_weapons[msgnum].to_victim,
                       attack_hit_text[w_type].singular, attack_hit_text[w_type].plural);
  sprintf(val, " [%d]", dam);
  strcat(buf, val);
  send_to_char(victim, CCYEL(victim, C_CMP));
  act(buf, FALSE, ch, NULL, victim, TO_VICT | TO_SLEEP);
  send_to_char(victim, CCNRM(victim, C_CMP));
}

/*  message for doing damage with a spell or skill. Also used for weapon
 *  damage on miss and death blows.*/
int skill_message(int dam, struct char_data *ch, struct char_data *vict,
                  int attacktype)
{
  int i, j, nr;
  struct message_type *msg;
  char buf[MAX_STRING_LENGTH];
  char ddam[MAX_STRING_LENGTH];
  struct obj_data *weap = GET_EQ(ch, WEAR_WIELD);

  // @todo restructure the messages library to a pointer based system as
  // opposed to the current cyclic location system.
  for (i = 0; i < MAX_MESSAGES; i++)
  {
    if (fight_messages[i].a_type == attacktype)
    {
      nr = dice(1, fight_messages[i].number_of_attacks);
      for (j = 1, msg = fight_messages[i].msg; (j < nr) && msg; j++)
        msg = msg->next;

      if (!IS_NPC(vict) && (GET_LEVEL(vict) >= LVL_IMPL))
      {
        act(msg->god_msg.attacker_msg, FALSE, ch, weap, vict, TO_CHAR);
        act(msg->god_msg.victim_msg, FALSE, ch, weap, vict, TO_VICT);
        act(msg->god_msg.room_msg, FALSE, ch, weap, vict, TO_NOTVICT);
      }
      else if (dam != 0)
      {
        // Don't send redundant color codes for TYPE_SUFFERING & other types
        // of damage without attacker_msg.
        if (GET_POS(vict) == POS_DEAD)
        {
          if (msg->die_msg.attacker_msg)
          {
            strcpy(buf, msg->die_msg.attacker_msg);
            sprintf(ddam, " [%d]", dam);
            strcat(buf, ddam);
            send_to_char(ch, QGRN /* CBMAG(ch, C_CMP) */);
            act(buf, FALSE, ch, weap, vict, TO_CHAR);
            send_to_char(ch, CCNRM(ch, C_CMP));
          }

          strcpy(buf, msg->die_msg.victim_msg);
          sprintf(ddam, " [%d]", dam);
          strcat(buf, ddam);
          send_to_char(vict, CCYEL(vict, C_NRM));
          act(buf, FALSE, ch, weap, vict, TO_VICT | TO_SLEEP);
          send_to_char(vict, CCNRM(vict, C_CMP));

          strcpy(buf, msg->die_msg.room_msg);
          act(buf, FALSE, ch, weap, vict, TO_NOTVICT);
        }
        else /* POS not dead */
        {
          if (msg->hit_msg.attacker_msg)
          {
            strcpy(buf, msg->hit_msg.attacker_msg);
            sprintf(ddam, " [%d]", dam);
            strcat(buf, ddam);
            send_to_char(ch, QGRN /* CBMAG(ch, C_CMP) */);
            act(buf, FALSE, ch, weap, vict, TO_CHAR);
            send_to_char(ch, CCNRM(ch, C_CMP));
          }

          strcpy(buf, msg->hit_msg.victim_msg);
          sprintf(ddam, " [%d]", dam);
          strcat(buf, ddam);
          send_to_char(vict, CCYEL(vict, C_NRM));
          act(buf, FALSE, ch, weap, vict, TO_VICT | TO_SLEEP);
          send_to_char(vict, CCNRM(vict, C_CMP));

          strcpy(buf, msg->hit_msg.room_msg);
          act(buf, FALSE, ch, weap, vict, TO_NOTVICT);
        }
      }
      else if (ch != vict)
      { // Dam == 0
        if (msg->miss_msg.attacker_msg)
        {
          strcpy(buf, msg->miss_msg.attacker_msg);
          sprintf(ddam, " [%d]", dam);
          strcat(buf, ddam);
          send_to_char(ch, QWHT);
          act(buf, FALSE, ch, weap, vict, TO_CHAR);
          send_to_char(ch, CCNRM(ch, C_CMP));
        }

        strcpy(buf, msg->miss_msg.victim_msg);
        sprintf(ddam, " [%d]", dam);
        strcat(buf, ddam);
        send_to_char(vict, CCYEL(vict, C_NRM));
        act(buf, FALSE, ch, weap, vict, TO_VICT | TO_SLEEP);
        send_to_char(vict, CCNRM(vict, C_CMP));

        strcpy(buf, msg->miss_msg.room_msg);
        act(buf, FALSE, ch, weap, vict, TO_NOTVICT);
      }
      return (1);
    }
  }
  return (0);
}

/* This function returns the following codes:
 *	< 0	Victim died.
 *	= 0	No damage.
 *	> 0	How much damage done. */
int damage(struct char_data *ch, struct char_data *victim, int dam, int attacktype)
{
  int resist_type = -1;
  int tdam = 0;
  bool dampen = FALSE;

  if (GET_POS(victim) <= POS_DEAD)
  {
    /* This is "normal"-ish now with delayed extraction. -gg 3/15/2001 */
    if (PLR_FLAGGED(victim, PLR_NOTDEADYET) || MOB_FLAGGED(victim, MOB_NOTDEADYET) || PLR_FLAGGED(victim, PLR_CRASH))
      return (-1);

    log("SYSERR: Attempt to damage corpse '%s' in room #%d by '%s'.",
        GET_NAME(victim), GET_ROOM_VNUM(IN_ROOM(victim)), GET_NAME(ch));
    die(victim, ch);
    return (-1); /* -je, 7/7/92 */
  }

  /* peaceful rooms */
  if (ch->nr != real_mobile(DG_CASTER_PROXY) && ch != victim && ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return (0);
  }
  /* shopkeeper and MOB_NOKILL protection */
  if (!ok_damage_shopkeeper(ch, victim) || MOB_FLAGGED(victim, MOB_NOKILL))
  {
    send_to_char(ch, "This mob is protected.\r\n");
    return (0);
  }

  /* You can't damage an immortal! */
  if (!IS_NPC(victim) && ((GET_LEVEL(victim) >= LVL_IMMORT) && PRF_FLAGGED(victim, PRF_NOHASSLE)))
    dam = 0;

  if (victim != ch)
  {
    /* Start the attacker fighting the victim */
    if (GET_POS(ch) > POS_STUNNED && (FIGHTING(ch) == NULL))
    {
      set_fighting(ch, victim);
    }

    /* Start the victim fighting the attacker */
    if (GET_POS(victim) > POS_STUNNED && (FIGHTING(victim) == NULL))
    {
      set_fighting(victim, ch);
      if (MOB_FLAGGED(victim, MOB_MEMORY) && !IS_NPC(ch))
        remember(victim, ch);
    }
  }

  /* If you attack a pet, it hates your guts */
  if (victim->master == ch)
    stop_follower(victim);

  /* If the attacker is invisible, he becomes visible */
  if (AFF_FLAGGED(ch, AFF_INVISIBLE) || AFF_FLAGGED(ch, AFF_HIDE))
    appear(ch);

  /* spell attacks */
  if (attacktype > 0 && attacktype <= MAX_SPELLS)
  {
    if (spell_info[attacktype].violent)
      resist_type = RESIST_MAGIC;
    if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_MAGIC_DAMPEN))
      dampen = TRUE;
    else if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_MAGIC_DAMPEN))
      dampen = TRUE;
  }
  if (attacktype > ZERO_SKILLS && attacktype <= ZERO_SKILLS + NUM_SKILLS)
  {
    switch (attacktype)
    {
    case SKILL_WHIRLWIND:
    case SKILL_GARROTTE:
      resist_type = RESIST_EXOTIC;
      break;

    case SKILL_RAMPAGE:
      resist_type = RESIST_SLASH;
      break;

    case SKILL_IMPALE:
    case SKILL_REND:
    case SKILL_MINCE:
    case SKILL_THRUST:
    case SKILL_BACKSTAB:
    case SKILL_CIRCLE:
    case SKILL_DISEMBOWEL:
      resist_type = RESIST_PIERCE;
      break;

    case SKILL_HEADBUTT2:
    case SKILL_HEADBUTT:
    case SKILL_SPIN_KICK:
    case SKILL_TRIP:
    case SKILL_KICK:
    case SKILL_PUNCH:
    case SKILL_KNEE:
    case SKILL_ELBOW:
    case SKILL_R_HOOK:
    case SKILL_L_HOOK:
    case SKILL_SUCKER_PUNCH:
    case SKILL_UPPERCUT:
    case SKILL_HAYMAKER:
    case SKILL_CLOTHESLINE:
    case SKILL_PILEDRIVER:
    case SKILL_PALM_STRIKE:
    case SKILL_CHOP:
    case SKILL_ROUNDHOUSE:
    case SKILL_TUMBLE:
      resist_type = RESIST_UNARMED;
      break;

    case SKILL_WEAPON_PUNCH:
    case SKILL_SHIELD_SLAM:
    case SKILL_BASH:
    case SKILL_ASSAULT:
      resist_type = RESIST_BLUNT;
      break;

    default:
      resist_type = RESIST_EXOTIC;
      break;
    }
  }
  /* basic melee attacks (not skills) */
  if (attacktype >= TYPE_HIT && attacktype < TYPE_HIT + NUM_ATTACK_TYPES)
  {
    switch (attacktype)
    {
    case TYPE_HIT:
    case TYPE_THRASH:
    case TYPE_PUNCH:
    case TYPE_BASH:
    case TYPE_KICK:
    case TYPE_TRIP:
      resist_type = RESIST_UNARMED;
      break;

    case TYPE_CRUSH:
    case TYPE_SHIELD_SLAM:
    case TYPE_BLAST:
    case TYPE_RAM:
    case TYPE_GORE:
    case TYPE_TAIL_WHIP:
    case TYPE_TRAMPLE:
    case TYPE_CHARGE:
    case TYPE_JUDGMENT:
      resist_type = RESIST_EXOTIC;
      break;

    case TYPE_BLUDGEON:
    case TYPE_POUND:
    case TYPE_MAUL:
    case TYPE_SMASH:
    case TYPE_CLUB:
    case TYPE_HAMMER:
      resist_type = RESIST_BLUNT;
      break;

    case TYPE_STING:
    case TYPE_BITE:
    case TYPE_PIERCE:
    case TYPE_STAB:
    case TYPE_THRUST:
    case TYPE_SPIKE:
    case TYPE_PECK:
    case TYPE_SHOOT:
      resist_type = RESIST_PIERCE;
      break;

    case TYPE_WHIP:
    case TYPE_SLASH:
    case TYPE_CLAW:
    case TYPE_SLICE:
    case TYPE_CHOP:
      resist_type = RESIST_SLASH;
      break;

    default:
      resist_type = -1;
      break;
    }
  }

  /* calculate resists and affect damage output */
  if (resist_type > -1 && dam >= 2)
  {
    int resist = 0;
    for (int r = 0; r < NUM_RESISTS; r++)
    {
      if (resist_type == r)
      {
        if (GET_RESISTS(victim, r) > 0)
        {
          resist = dam * MIN(GET_RESISTS(victim, r), 100) / 100;
          dam -= resist;
        }

        if (GET_RESISTS(victim, r) < 0)
        {
          resist = dam * MIN(abs(GET_RESISTS(victim, r)), 100) / 100;
          dam += resist;
        }
      }
    }
  }
  if (dampen)
    if (!IS_NPC(ch))
      dam /= 2;

  tdam = dam * MIN(check_damage_reduction(ch, victim), 100) / 100;
  dam -= tdam;

  /* Check for PK if this is not a PK MUD */
  if (!CONFIG_PK_ALLOWED && !IS_NPC(victim))
  {
    check_killer(ch, victim);
    if (PLR_FLAGGED(ch, PLR_KILLER) && (ch != victim))
      dam = 0;
  }

  /* Set the maximum damage per round and subtract the hit points */

  dam = MAX(MIN(dam, 100000000), 0);

  GET_HIT(victim) -= MIN(dam, GET_MAX_HIT(victim) + 1);

  update_pos(victim);

  /* skill_message sends a message from the messages file in lib/misc.
   * dam_message just sends a generic "You hit $n extremely hard.".
   * skill_message is preferable to dam_message because it is more
   * descriptive.
   *
   * If we are _not_ attacking with a weapon (i.e. a spell), always use
   * skill_message. If we are attacking with a weapon: If this is a miss or a
   * death blow, send a skill_message if one exists; if not, default to a
   * dam_message. Otherwise, always send a dam_message. */
  if (!IS_WEAPON(attacktype))
    skill_message(dam, ch, victim, attacktype);
  else
  {
    if (GET_POS(victim) == POS_DEAD || dam == 0)
    {
      if (!skill_message(dam, ch, victim, attacktype))
        dam_message(dam, ch, victim, attacktype);
    }
    else
    {
      dam_message(dam, ch, victim, attacktype);
    }
  }
  if (attacktype == SPELL_EARTHQUAKE)
  {
    if (rand_number(1, 4) == 1)
    {
      if (IS_NPC(victim))
      {
        if (!AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
        {
          SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
          send_to_char(victim, "You lose your balance and fall over, you are DAZED!\r\n");
        }
      }
      if (!IS_NPC(victim))
      {
        if (!AFF_FLAGGED(victim, AFF_DAZED))
        {
          SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
          send_to_char(victim, "You lose your balance and fall over, you are DAZED!\r\n");
        }
      }
    }
  }

  if (!IS_NPC(victim) && IS_AFFECTED(victim, AFF_FIRESHIELD))
    if (attacktype != SPELL_FIRESHIELD_EFFECT && dam > 0)
      damage(victim, ch, MAX(10,dam / 10), SPELL_FIRESHIELD_EFFECT);

  /* Use send_to_char -- act() doesn't send message if you are DEAD. */
  switch (GET_POS(victim))
  {
  case POS_MORTALLYW:
    act("$n is mortally wounded, and will die soon, if not aided.", TRUE, victim, 0, 0, TO_ROOM);
    send_to_char(victim, "You are mortally wounded, and will die soon, if not aided.\r\n");
    break;
  case POS_INCAP:
    act("$n is incapacitated and will slowly die, if not aided.", TRUE, victim, 0, 0, TO_ROOM);
    send_to_char(victim, "You are incapacitated and will slowly die, if not aided.\r\n");
    break;
  case POS_STUNNED:
    act("$n is stunned, but will probably regain consciousness again.", TRUE, victim, 0, 0, TO_ROOM);
    send_to_char(victim, "You're stunned, but will probably regain consciousness again.\r\n");
    break;
  case POS_DEAD:
    act("$n is dead!  R.I.P.", FALSE, victim, 0, 0, TO_ROOM);
    send_to_char(victim, "You are dead!  Sorry...\r\n");
    break;

  default: /* >= POSITION SLEEPING */
    if (dam > (GET_MAX_HIT(victim) / 4))
      send_to_char(victim, "That really did HURT!\r\n");

    if (!IS_NPC(victim))
    {
      if (GET_HIT(victim) < (GET_MAX_HIT(victim) / 4))
      {
        send_to_char(victim, "%sYou wish that your wounds would stop BLEEDING so much!%s\r\n",
                     CCRED(victim, C_SPR), CCNRM(victim, C_SPR));
      }
      if (GET_WIMP_LEV(victim) && (victim != ch) &&
          GET_HIT(victim) < GET_WIMP_LEV(victim) && GET_HIT(victim) > 0)
      {
        send_to_char(victim, "You wimp out, and attempt to flee!\r\n");
        do_flee(victim, NULL, 0, 0);
      }
    }
    if (ch != victim && IS_NPC(victim) && MOB_FLAGGED(victim, MOB_WIMPY))
    {
      if (GET_HIT(victim) < (GET_MAX_HIT(victim) / 5))
        do_flee(victim, NULL, 0, 0);
    }
    break;
  }

  /* Help out poor linkless people who are attacked */
  if (!IS_NPC(victim) && !(victim->desc) && GET_POS(victim) > POS_STUNNED)
  {
    do_flee(victim, NULL, 0, 0);
    if (!FIGHTING(victim))
    {
      act("$n is rescued by divine forces.", FALSE, victim, 0, 0, TO_ROOM);
      GET_WAS_IN(victim) = IN_ROOM(victim);
      char_from_room(victim);
      char_to_room(victim, 0);
    }
  }
/*   if (IS_NPC(victim) && GET_POS(victim) > POS_DEAD)
  {
    if (attacktype == SKILL_GARROTTE)
    {
      struct affected_type af;
      if (!victim_savingthrow(victim, ch, SAVING_SPELL, SKILL_GARROTTE, 0))
      {
        if (!AFF_FLAGGED(victim, AFF_SILENCE) && !MOB_FLAGGED(victim, MOB_NOSILENCE))
        {
          new_affect(&af);
          af.spell = SKILL_GARROTTE;
          af.location = APPLY_MANA_REGEN;
          af.modifier = 1000;
          af.duration = 0;
          SET_BIT_AR(af.bitvector, AFF_SILENCE);
          affect_to_char(victim, &af);
          act("$N is silenced by $n's garrotte!", TRUE, ch, 0, victim, TO_NOTVICT);
          act("You choke the voice out of $N's throat!", FALSE, ch, 0, victim, TO_CHAR);
        }
      }
    }
  } */

  /* stop someone from fighting if they're stunned or worse */
  if (GET_POS(victim) < POS_STUNNED && FIGHTING(victim) != NULL)
    stop_fighting(victim);

  /* Uh oh.  Victim died. */
  if (GET_POS(victim) == POS_DEAD)
  {
    if (attacktype == SKILL_BACKSTAB || 
        attacktype == SKILL_ASSAULT || 
        attacktype == SKILL_CIRCLE || 
        attacktype == SKILL_HEADBUTT || 
        attacktype == SKILL_GARROTTE)
      GET_WAIT_STATE(ch) = 0;


    if (!IS_NPC(victim))
    {
      mudlog(BRF, LVL_IMMORT,
             TRUE, "%s killed by %s at %s", GET_NAME(victim), GET_NAME(ch), world[IN_ROOM(victim)].name);
      if (MOB_FLAGGED(ch, MOB_MEMORY))
        forget(ch, victim);
      game_info("%s killed by %s at %s.", GET_NAME(victim), GET_NAME(ch), world[IN_ROOM(victim)].name);
      die(victim, ch);
    }
    /* Cant determine GET_GOLD on corpse, so do now and store */
    if (IS_NPC(victim))
    {
      stop_fighting(ch);
      stop_fighting(victim);
      die(victim, ch);
      if (ch != victim && IS_NPC(victim))
      {
        if (GROUP(ch))
          group_gain(ch, victim);
        else
          solo_gain(ch, victim);
      }
    }

    return (-1);
  }
  return (dam);
}

void hit(struct char_data *ch, struct char_data *victim, int type)
{
  struct obj_data *wielded = NULL;
  struct affected_type *aff;

  int w_type, victim_ac, calc_thaco, dam, diceroll;
  int test = 0;
  int skill = 0;
  double mult;
  /* Check that the attacker and victim exist */
  if (!ch || !victim)
    return;

  /* Do some sanity checking, in case someone flees, etc. */
  if (IN_ROOM(ch) != IN_ROOM(victim))
  {
    if (FIGHTING(ch) && FIGHTING(ch) == victim)
      stop_fighting(ch);
    return;
  }

  /* Find the weapon type (for display purposes only) */

  if (!IS_NPC(ch))
  {
    if (type == SKILL_DUAL_WIELD)
      wielded = GET_EQ(ch, WEAR_OFFHAND);
    else if (type == SKILL_SHIELD_MASTER)
      wielded = GET_EQ(ch, WEAR_SHIELD);
    else if (type == SKILL_UNARMED_COMBAT)
    {
      if (GET_EQ(ch, WEAR_OFFHAND))
        wielded = GET_EQ(ch, WEAR_OFFHAND);
    }
    else
      wielded = GET_EQ(ch, WEAR_WIELD);

    if (wielded == GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_WIELD))
      w_type = GET_OBJ_VAL(wielded, 3) + TYPE_HIT;
    else if (wielded == GET_EQ(ch, WEAR_OFFHAND) && GET_EQ(ch, WEAR_OFFHAND))
      w_type = GET_OBJ_VAL(wielded, 3) + TYPE_HIT;
    else if (wielded == GET_EQ(ch, WEAR_SHIELD) && GET_EQ(ch, WEAR_SHIELD))
      w_type = TYPE_SHIELD_SLAM;
    else
      w_type = TYPE_HIT;

    if (type == TYPE_HIT)
      w_type = TYPE_HIT;
  }
  else if (IS_NPC(ch))
  {
    wielded = GET_EQ(ch, WEAR_WIELD);
    w_type = type;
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

  /* Parry, Dodge, Shield Block and Evade
Salty 04 JAN 2019
*/

  if (ch != victim && GET_HIT(victim) > 0 && IS_NPC(victim)) /* !IS_NPC(victim) is handled in void mob_hit() in salty.c */
  {
    /*
     * NPC cannot dodge backstab and circle
     *
     */
    if (type != SKILL_GARROTTE &&
        type != SKILL_BACKSTAB &&
        type != SKILL_CIRCLE &&
        type != SKILL_ASSAULT &&
        type != SKILL_BASH &&
        type != SKILL_TUMBLE &&
        type != SKILL_HEADBUTT &&
        type != SKILL_HEADBUTT2 &&
        type != SKILL_EXECUTE &&
        type != SKILL_CHOP &&
        type != SKILL_R_HOOK &&
        type != SKILL_L_HOOK &&
        type != SKILL_ELBOW &&
        type != SKILL_KNEE &&
        type != SKILL_KICK &&
        type != SKILL_PUNCH &&
        type != SKILL_SUCKER_PUNCH &&
        type != SKILL_UPPERCUT &&
        type != SKILL_HAYMAKER &&
        type != SKILL_CLOTHESLINE &&
        type != SKILL_TRIP &&
        type != SKILL_PILEDRIVER &&
        type != SKILL_PALM_STRIKE &&
        type != SKILL_ROUNDHOUSE &&
        type != SKILL_SHIELD_SLAM &&
        type != SKILL_WEAPON_PUNCH &&
        type != SKILL_SPIN_KICK &&
        type != SKILL_IMPALE &&
        type != SKILL_REND &&
        type != SKILL_MINCE &&
        type != SKILL_THRUST)
    {
      if (MOB_FLAGGED(victim, MOB_DODGE))
      {
        skill = (GET_DEX(victim) + GET_LUCK(victim) + GET_WIS(victim));
        if (AFF_FLAGGED(victim, AFF_PARA))
          skill -= 100;
        if (AFF_FLAGGED(victim, AFF_CURSE))
          skill -= 25;
        if (AFF_FLAGGED(victim, AFF_BLIND))
          skill -= 50;

        test = rand_number(50, 400);
        if (skill >= test)
        {
          act("$n dodges $N's attack!", false, victim, 0, ch, TO_NOTVICT);
          act("$n dodges your attack!", false, victim, 0, ch, TO_VICT);
          act("You dodge $N's attack!", false, victim, 0, ch, TO_CHAR);
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          return;
        }
      }
      if (MOB_FLAGGED(victim, MOB_EVADE))
      {
        skill = (GET_DEX(victim) + GET_LUCK(victim) + GET_INT(victim));
        if (AFF_FLAGGED(victim, AFF_PARA))
          skill -= 100;
        if (AFF_FLAGGED(victim, AFF_CURSE))
          skill -= 25;
        if (AFF_FLAGGED(victim, AFF_BLIND))
          skill -= 50;

        test = rand_number(50, 400);
        if (skill >= test)
        {
          act("$n evades $N's attack!", false, victim, 0, ch, TO_NOTVICT);
          act("$n evades your attack!", false, victim, 0, ch, TO_VICT);
          act("You evade $N's attack!", false, victim, 0, ch, TO_CHAR);
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          return;
        }
      }
      if (MOB_FLAGGED(victim, MOB_PARRY))
      {
        skill = (GET_STR(victim) + GET_LUCK(victim) + GET_DEX(victim));
        if (AFF_FLAGGED(victim, AFF_PARA))
          skill -= 100;
        if (AFF_FLAGGED(victim, AFF_CURSE))
          skill -= 25;
        if (AFF_FLAGGED(victim, AFF_BLIND))
          skill -= 50;
        test = rand_number(50, 400);
        if (skill >= test)
        {
          act("$n parries $N's attack!", false, victim, 0, ch, TO_NOTVICT);
          act("$n parries your attack!", false, victim, 0, ch, TO_VICT);
          act("You parry $N's attack!", false, victim, 0, ch, TO_CHAR);
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          return;
        }
      }
      /* Mirror Image Spell --- dg spell */
      if (IS_AFFECTED(victim, AFF_MIRROR_IMAGES))
      {
        int threshold = rand_number(50, 1000);
        for (aff = victim->affected; aff; aff = aff->next)
        {
          if (aff->spell == spell_type(victim, SPELL_MIRROR_IMAGE))
          {
            skill = GET_LEVEL(victim) + victim->mob_specials.mob_mult + GET_INT(victim) + GET_LUCK(victim) + aff->modifier;
            if (skill >= threshold)
            {
              if (aff->modifier > 0)
              {

                act("$N is fooled and attacks a mirror image of $n!", false, victim, 0, ch, TO_NOTVICT);
                act("You are fooled by another of $n's mirror images!", false, victim, 0, ch, TO_VICT);
                act("You smile and watch $N attack a mirror image of you!", false, victim, 0, ch, TO_CHAR);
                aff->modifier--;
              }
              else
              {
                send_to_char(victim, "%s\n\r", spell_info[aff->spell].wear_off_msg);
                affect_remove(victim, aff);
                REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_MIRROR_IMAGES);
              }
              return;
            }
          }
          if (aff->spell == spell_type(victim, SPELL_REFRACTED_IMAGE))
          {
            skill = GET_LEVEL(victim) + victim->mob_specials.mob_mult + GET_INT(victim) + GET_LUCK(victim) + aff->modifier;
            if (skill >= threshold)
            {
              if (aff->modifier > 0)
              {

                act("A refracted image of $n's disappears as $N attacks $m!", false, victim, 0, ch, TO_NOTVICT);
                act("Your attack passes straight through a refracted image of $n!", false, victim, 0, ch, TO_VICT);
                act("You smile and watch $N attack a mirror image of you!", false, victim, 0, ch, TO_CHAR);
                aff->modifier--;
              }
              else
              {
                send_to_char(victim, "%s\n\r", spell_info[aff->spell].wear_off_msg);
                affect_remove(victim, aff);
                REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_MIRROR_IMAGES);
              }
              return;
            }
          }
        }
      } /* End of Mirror Image */
    }
  }
  if (CONFIG_DEBUG_MODE >= NRM)
    send_to_char(ch, "\t2Dam: \t3%d\tn\r\n", dam);

  if (!dam)
  {
    /* skill misses should use the skill message */
    if (type == SKILL_BACKSTAB)
      damage(ch, victim, 0, SKILL_BACKSTAB);
    else if (type == SKILL_CIRCLE)
      damage(ch, victim, 0, SKILL_CIRCLE);
    else if (type == SKILL_GARROTTE)
      damage(ch, victim, 0, SKILL_GARROTTE);
    else if (type == SKILL_ASSAULT)
      damage(ch, victim, 0, SKILL_ASSAULT);
    else if (type == SKILL_HEADBUTT)
      damage(ch, victim, 0, SKILL_HEADBUTT);
    else if (type == SKILL_HEADBUTT2)
      damage(ch, victim, 0, SKILL_HEADBUTT2);
    else if (type == SKILL_TUMBLE)
      damage(ch, victim, 0, SKILL_TUMBLE);
    else if (type == SKILL_SHIELD_SLAM)
      damage(ch, victim, 0, SKILL_SHIELD_SLAM);
    else if (type == SKILL_WEAPON_PUNCH)
      damage(ch, victim, 0, SKILL_WEAPON_PUNCH);
    else if (type == SKILL_IMPALE)
      damage(ch, victim, 0, SKILL_IMPALE);
    else if (type == SKILL_REND)
      damage(ch, victim, 0, SKILL_REND);
    else if (type == SKILL_MINCE)
      damage(ch, victim, 0, SKILL_MINCE);
    else if (type == SKILL_THRUST)
      damage(ch, victim, 0, SKILL_THRUST);
    else if (type == SKILL_TUMBLE)
      damage(ch, victim, 0, SKILL_TUMBLE);
    else if (type == SKILL_THRUST)
      damage(ch, victim, 0, SKILL_THRUST);
    else if (type == SKILL_KNEE)
      damage(ch, victim, 0, SKILL_KNEE);
    else if (type == SKILL_TRIP)
      damage(ch, victim, 0, SKILL_TRIP);
    else if (type == SKILL_ELBOW)
      damage(ch, victim, 0, SKILL_ELBOW);
    else if (type == SKILL_KICK)
      damage(ch, victim, 0, SKILL_KICK);
    else if (type == SKILL_PUNCH)
      damage(ch, victim, 0, SKILL_PUNCH);
    else if (type == SKILL_R_HOOK)
      damage(ch, victim, 0, SKILL_R_HOOK);
    else if (type == SKILL_L_HOOK)
      damage(ch, victim, 0, SKILL_L_HOOK);
    else if (type == SKILL_SUCKER_PUNCH)
      damage(ch, victim, 0, SKILL_SUCKER_PUNCH);
    else if (type == SKILL_UPPERCUT)
      damage(ch, victim, 0, SKILL_UPPERCUT);
    else if (type == SKILL_HAYMAKER)
      damage(ch, victim, 0, SKILL_HAYMAKER);
    else if (type == SKILL_CLOTHESLINE)
      damage(ch, victim, 0, SKILL_CLOTHESLINE);
    else if (type == SKILL_PILEDRIVER)
      damage(ch, victim, 0, SKILL_PILEDRIVER);
    else if (type == SKILL_PALM_STRIKE)
      damage(ch, victim, 0, SKILL_PALM_STRIKE);
    else if (type == SKILL_CHOP)
      damage(ch, victim, 0, SKILL_CHOP);
    else if (type == SKILL_ROUNDHOUSE)
      damage(ch, victim, 0, SKILL_ROUNDHOUSE);
    else
      damage(ch, victim, 0, w_type);
  }
  else
  {
    /* okay, we know the guy has been hit.  now calculate damage.
     * Start with the damage bonuses: the damroll and strength apply */
    dam = str_app[STRENGTH_APPLY_INDEX(ch)].todam;
    dam += GET_DAMROLL(ch) + (GET_COMBAT_POWER(ch) / 10);

    /* Maybe holding arrow? */
    if (wielded && (GET_OBJ_TYPE(wielded) == ITEM_WEAPON))
    {
      int wdice = 0;
      /* Add weapon-based damage if a weapon is being wielded */
      if (IS_FIGHTER(ch) && is_fighter_unarmed(ch) && OBJ_FLAGGED(wielded, ITEM_FIST_WEAPON) )
      {
        wdice += rand_number(str_app[STRENGTH_APPLY_INDEX(ch)].todam, GET_STR(ch));
        wdice += dice(GET_OBJ_VAL(wielded, 1), GET_OBJ_VAL(wielded, 2));
      }
      else
        wdice += dice(GET_OBJ_VAL(wielded, 1), GET_OBJ_VAL(wielded, 2));
      dam += wdice;
    }
    else
    {
      /* If no weapon, add bare hand damage instead */
      if (IS_NPC(ch))
        dam += dice(ch->mob_specials.damnodice, ch->mob_specials.damsizedice);
      else
      {
        if (IS_FIGHTER(ch) && is_fighter_unarmed(ch))
        {
          dam += dice(GET_STR(ch), GET_STR(ch) / 5);
          dam += rand_number(str_app[STRENGTH_APPLY_INDEX(ch)].todam, GET_STR(ch));
        }
        else
          dam += dice(1, 2); /* Max 2 bare hand damage for players */
      }
    }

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
      REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
    if (AFF_FLAGGED(ch, AFF_FURY) || AFF_FLAGGED(ch, AFF_RANK_FURY))
    {
      if (IS_PRIEST(ch))
        mult += 1.5;
      else
        mult += 0.5;
    }
    if (IS_NPC(ch) && AFF_FLAGGED(ch, AFF_OFFENSE) && !IS_AFFECTED(ch, AFF_WITHER))
      mult += 0.25;

    if (!IS_NPC(ch))
    {
      if (AFF_FLAGGED(ch, AFF_OFFENSE) && !IS_AFFECTED(ch, AFF_WITHER))
      {
        if (GET_SKILL(ch, SKILL_OFFENSIVE_STANCE) >= rand_number(1, 101))
        {
          mult += 0.25;
          check_improve(ch, SKILL_OFFENSIVE_STANCE, TRUE);
        }
        else
          check_improve(ch, SKILL_OFFENSIVE_STANCE, FALSE);
      }
      if (AFF_FLAGGED(ch, AFF_RAGE))
      {
        if (GET_SKILL(ch, SKILL_RAGE) >= rand_number(1, 101))
        {
          mult += 0.25;
          check_improve(ch, SKILL_RAGE, TRUE);
        }
        else
          check_improve(ch, SKILL_RAGE, FALSE);
      }
      if (GET_SKILL(ch, SKILL_BATTLE_RYTHM) >= rand_number(1, 101))
      {
        mult += 0.5;
        check_improve(ch, SKILL_BATTLE_RYTHM, TRUE);
      }
      else
        check_improve(ch, SKILL_BATTLE_RYTHM, FALSE);

      if (GET_SKILL(ch, SKILL_ENHANCED_DAMAGE) >= rand_number(1, 101))
      {
        mult += 0.25;
        check_improve(ch, SKILL_ENHANCED_DAMAGE, TRUE);
      }
      else
        check_improve(ch, SKILL_ENHANCED_DAMAGE, FALSE);

      if (GET_SKILL(ch, SKILL_CRITICAL_HIT) && GET_POS(ch) == POS_FIGHTING)
        mult += check_rogue_critical(ch);
    }
    dam = (int)(dam * mult);

    /* report for debugging if necessary */
    if (CONFIG_DEBUG_MODE >= NRM)
    {
      send_to_char(ch, "\t1Debug:\r\n   \t2Thaco: \t3%d\r\n   \t2AC: \t3%d\r\n   \t2Diceroll: \t3%d\tn   \t2Dam: \t3%d\tn\r\n",
                   calc_thaco, victim_ac, diceroll, dam);
      send_to_char(victim, "\t1Debug:\r\n   \t2Thaco: \t3%d\r\n   \t2AC: \t3%d\r\n   \t2Diceroll: \t3%d\tn   \t2Dam: \t3%d\tn\r\n",
                   calc_thaco, victim_ac, diceroll, dam);
    }

    /* at least 1 hp damage min per hit */
    dam = MAX(1, dam);

    switch (type)
    {
    case SKILL_GARROTTE:
    case SKILL_RAMPAGE:
    case SKILL_BACKSTAB:
    case SKILL_CIRCLE:
    case SKILL_BASH:
    case SKILL_ASSAULT:
    case SKILL_IMPALE:
    case SKILL_REND:
    case SKILL_MINCE:
    case SKILL_THRUST:
    case SKILL_TUMBLE:
    case SKILL_SHIELD_SLAM:
    case SKILL_WEAPON_PUNCH:
      damage(ch, victim, skill_mult(ch, dam, type), type);
      break;

    case SKILL_HEADBUTT2:
    case SKILL_HEADBUTT:
    case SKILL_SPIN_KICK:
    case SKILL_TRIP:
    case SKILL_KICK:
    case SKILL_PUNCH:
    case SKILL_KNEE:
    case SKILL_ELBOW:
    case SKILL_R_HOOK:
    case SKILL_L_HOOK:
    case SKILL_SUCKER_PUNCH:
    case SKILL_UPPERCUT:
    case SKILL_HAYMAKER:
    case SKILL_CLOTHESLINE:
    case SKILL_PILEDRIVER:
    case SKILL_PALM_STRIKE:
    case SKILL_CHOP:
    case SKILL_ROUNDHOUSE:
      damage(ch, victim, unarmed_combat_dam(ch, dam, type), type);
      break;
    default:
      damage(ch, victim, dam, w_type);
      break;
    }
  }

  /* check if the victim has a hitprcnt trigger */
  hitprcnt_mtrigger(victim);
}

/* control the fights going on.  Called every 2 seconds from comm.c. */
void perform_violence(void)
{
  struct char_data *ch, *tch, *vict;

  int dw_num_att = 0, num_attack = 0, sh_num_att = 0, unarmed_num_att = 0;
  int rc_num_attack, rc_dw_num_att, rc_sh_num_att, rc_unarmed_num_att;
  int off_stance_bonus = 0;

  for (ch = combat_list; ch; ch = next_combat_list)
  {
    next_combat_list = ch->next_fighting;

    if (IS_PRIEST(ch))
      check_priest_shepherd(ch);

    if (FIGHTING(ch) == NULL || IN_ROOM(ch) != IN_ROOM(FIGHTING(ch)))
    {
      stop_fighting(ch);
      continue;
    }
    if (FIGHTING(ch) && IN_ROOM(ch) == IN_ROOM(FIGHTING(ch)))
    {
      vict = FIGHTING(ch);
    }
    if (IS_NPC(ch) && IS_NPC(vict))
    {
      stop_fighting(ch);
      stop_fighting(vict);
      return;
    }

    if (IS_NPC(ch))
    {
      if (GET_MOB_WAIT(ch) > 0)
      {
        GET_MOB_WAIT(ch) -= PULSE_VIOLENCE;
        continue;
      }
      else
        GET_MOB_WAIT(ch) = 0;

      if (GET_POS(ch) < POS_STUNNED)
        continue;

      if (GET_POS(ch) == POS_FIGHTING)
      {      
        /* check if the NPC switches targets.  We do this first so the rest of the combat round happens to new target */
        if (IS_NPC(ch) && MOB_FLAGGED(ch, MOB_SWITCHES))
          if (!rand_number(0, 3))
            check_mob_switch(ch);

        /* check if the character has a fight trigger */
        if (GET_POS(ch) == POS_FIGHTING)
          fight_mtrigger(ch);
        if (MOB_FLAGGED(ch, MOB_SPEC) && GET_MOB_SPEC(ch) && !MOB_FLAGGED(ch, MOB_NOTDEADYET))
        {
          char actbuf[MAX_INPUT_LENGTH] = "";
          (GET_MOB_SPEC(ch))(ch, ch, 0, actbuf);
        }
        if (FIGHTING(ch))
          vict = FIGHTING(ch);

        /* If mob has default number of attacks we give it 1 hit */

        if (!wtype4_count(ch))
        {
          if (!wtype3_count(ch))
          {
            if (!wtype2_count(ch))
            {
              if (!wtype1_count(ch))
              {
                if (!wtype0_count(ch))
                  NPC_ATTACK_NUM(ch, 0) = 1;
              }
            }
          }
        }

        if (wtype0_count(ch) > 0)
        {
          if (NPC_ATTACK_TG(ch, 0) == 0) /* Tank */
            mob_hit_tank(ch, vict, NPC_ATTACK_TYPE(ch, 0) + TYPE_HIT, NPC_ATTACK_NUM(ch, 0),
                        NPC_ATTACK_X(ch, 0), NPC_ATTACK_Y(ch, 0), NPC_ATTACK_Z(ch, 0));
          else if (NPC_ATTACK_TG(ch, 0) == 1) /* Attackers */
            mob_hit_attackers(ch, vict, NPC_ATTACK_TYPE(ch, 0) + TYPE_HIT, NPC_ATTACK_NUM(ch, 0),
                              NPC_ATTACK_X(ch, 0), NPC_ATTACK_Y(ch, 0), NPC_ATTACK_Z(ch, 0));
          else if (NPC_ATTACK_TG(ch, 0) == 2) /* Group */
            mob_hit_group(ch, NPC_ATTACK_TYPE(ch, 0) + TYPE_HIT, NPC_ATTACK_NUM(ch, 0),
                          NPC_ATTACK_X(ch, 0), NPC_ATTACK_Y(ch, 0), NPC_ATTACK_Z(ch, 0));
          else if (NPC_ATTACK_TG(ch, 0) == 3) /* Room */
            mob_hit_room(ch, vict, NPC_ATTACK_TYPE(ch, 0) + TYPE_HIT, NPC_ATTACK_NUM(ch, 0),
                        NPC_ATTACK_X(ch, 0), NPC_ATTACK_Y(ch, 0), NPC_ATTACK_Z(ch, 0));
        }
        if (wtype1_count(ch) > 0)
        {
          if (NPC_ATTACK_TG(ch, 1) == 0) /* Tank */
            mob_hit_tank(ch, vict, NPC_ATTACK_TYPE(ch, 1) + TYPE_HIT, NPC_ATTACK_NUM(ch, 1),
                        NPC_ATTACK_X(ch, 1), NPC_ATTACK_Y(ch, 1), NPC_ATTACK_Z(ch, 1));
          else if (NPC_ATTACK_TG(ch, 1) == 1) /* Attackers */
            mob_hit_attackers(ch, vict, NPC_ATTACK_TYPE(ch, 1) + TYPE_HIT, NPC_ATTACK_NUM(ch, 1),
                              NPC_ATTACK_X(ch, 1), NPC_ATTACK_Y(ch, 1), NPC_ATTACK_Z(ch, 1));
          else if (NPC_ATTACK_TG(ch, 1) == 2) /* Group */
            mob_hit_group(ch, NPC_ATTACK_TYPE(ch, 1) + TYPE_HIT, NPC_ATTACK_NUM(ch, 1),
                          NPC_ATTACK_X(ch, 1), NPC_ATTACK_Y(ch, 1), NPC_ATTACK_Z(ch, 1));
          else if (NPC_ATTACK_TG(ch, 1) == 3) /* Room */
            mob_hit_room(ch, vict, NPC_ATTACK_TYPE(ch, 1) + TYPE_HIT, NPC_ATTACK_NUM(ch, 1),
                        NPC_ATTACK_X(ch, 1), NPC_ATTACK_Y(ch, 1), NPC_ATTACK_Z(ch, 1));
        }
        if (wtype2_count(ch) > 0)
        {
          if (NPC_ATTACK_TG(ch, 2) == 0) /* Tank */
            mob_hit_tank(ch, vict, NPC_ATTACK_TYPE(ch, 2) + TYPE_HIT, NPC_ATTACK_NUM(ch, 2),
                        NPC_ATTACK_X(ch, 2), NPC_ATTACK_Y(ch, 2), NPC_ATTACK_Z(ch, 2));
          else if (NPC_ATTACK_TG(ch, 2) == 1) /* Attackers */
            mob_hit_attackers(ch, vict, NPC_ATTACK_TYPE(ch, 2) + TYPE_HIT, NPC_ATTACK_NUM(ch, 2),
                              NPC_ATTACK_X(ch, 2), NPC_ATTACK_Y(ch, 2), NPC_ATTACK_Z(ch, 2));
          else if (NPC_ATTACK_TG(ch, 2) == 2) /* Group */
            mob_hit_group(ch, NPC_ATTACK_TYPE(ch, 2) + TYPE_HIT, NPC_ATTACK_NUM(ch, 2),
                          NPC_ATTACK_X(ch, 2), NPC_ATTACK_Y(ch, 2), NPC_ATTACK_Z(ch, 2));
          else if (NPC_ATTACK_TG(ch, 2) == 3) /* Room */
            mob_hit_room(ch, vict, NPC_ATTACK_TYPE(ch, 2) + TYPE_HIT, NPC_ATTACK_NUM(ch, 2),
                        NPC_ATTACK_X(ch, 2), NPC_ATTACK_Y(ch, 2), NPC_ATTACK_Z(ch, 2));
        }
        if (wtype3_count(ch) > 0)
        {
          if (NPC_ATTACK_TG(ch, 3) == 0) /* Tank */
            mob_hit_tank(ch, vict, NPC_ATTACK_TYPE(ch, 3) + TYPE_HIT, NPC_ATTACK_NUM(ch, 3),
                        NPC_ATTACK_X(ch, 3), NPC_ATTACK_Y(ch, 3), NPC_ATTACK_Z(ch, 3));
          else if (NPC_ATTACK_TG(ch, 3) == 1) /* Attackers */
            mob_hit_attackers(ch, vict, NPC_ATTACK_TYPE(ch, 3) + TYPE_HIT, NPC_ATTACK_NUM(ch, 3),
                              NPC_ATTACK_X(ch, 3), NPC_ATTACK_Y(ch, 3), NPC_ATTACK_Z(ch, 3));
          else if (NPC_ATTACK_TG(ch, 3) == 2) /* Group */
            mob_hit_group(ch, NPC_ATTACK_TYPE(ch, 3) + TYPE_HIT, NPC_ATTACK_NUM(ch, 3),
                          NPC_ATTACK_X(ch, 3), NPC_ATTACK_Y(ch, 3), NPC_ATTACK_Z(ch, 3));
          else if (NPC_ATTACK_TG(ch, 3) == 3) /* Room */
            mob_hit_room(ch, vict, NPC_ATTACK_TYPE(ch, 3) + TYPE_HIT, NPC_ATTACK_NUM(ch, 3),
                        NPC_ATTACK_X(ch, 3), NPC_ATTACK_Y(ch, 3), NPC_ATTACK_Z(ch, 3));
        }
        if (wtype4_count(ch) > 0)
        {
          if (NPC_ATTACK_TG(ch, 4) == 0) /* Tank */
            mob_hit_tank(ch, vict, NPC_ATTACK_TYPE(ch, 4) + TYPE_HIT, NPC_ATTACK_NUM(ch, 4),
                        NPC_ATTACK_X(ch, 4), NPC_ATTACK_Y(ch, 4), NPC_ATTACK_Z(ch, 4));
          else if (NPC_ATTACK_TG(ch, 4) == 1) /* Attackers */
            mob_hit_attackers(ch, vict, NPC_ATTACK_TYPE(ch, 4) + TYPE_HIT, NPC_ATTACK_NUM(ch, 4),
                              NPC_ATTACK_X(ch, 4), NPC_ATTACK_Y(ch, 4), NPC_ATTACK_Z(ch, 4));
          else if (NPC_ATTACK_TG(ch, 4) == 2) /* Group */
            mob_hit_group(ch, NPC_ATTACK_TYPE(ch, 4) + TYPE_HIT, NPC_ATTACK_NUM(ch, 4),
                          NPC_ATTACK_X(ch, 4), NPC_ATTACK_Y(ch, 4), NPC_ATTACK_Z(ch, 4));
          else if (NPC_ATTACK_TG(ch, 4) == 3) /* Room */
            mob_hit_room(ch, vict, NPC_ATTACK_TYPE(ch, 4) + TYPE_HIT, NPC_ATTACK_NUM(ch, 4),
                        NPC_ATTACK_X(ch, 4), NPC_ATTACK_Y(ch, 4), NPC_ATTACK_Z(ch, 4));
        }
      }

      if (GET_POS(ch) < POS_FIGHTING)
      {
        GET_POS(ch) = POS_FIGHTING;
        act("$n scrambles to $s feet!", TRUE, ch, 0, 0, TO_ROOM);
      }
    }

    if (!IS_NPC(ch))
    {

      if (GET_POS(ch) < POS_FIGHTING)
      {
        send_to_char(ch, "You need to be standing if you want to fight!\r\n");
        continue;
      }

      if (IS_WIZARD(ch) && FIGHTING(ch) != NULL)
      {      
        check_wizard_blast(ch);
        if (GET_SKILL(ch, SKILL_SPELL_TWINNING))
          check_wizard_blast(ch);
        if (GET_SKILL(ch, SKILL_SPELL_TRIPLING))
          check_wizard_blast(ch);
      }
      num_attack = 1;

      if (IS_AFFECTED(ch, AFF_OFFENSE) && (GET_SKILL(ch, SKILL_OFFENSIVE_STANCE) + GET_STR(ch) + GET_LUCK(ch) >= rand_number(1, 200)) && !IS_AFFECTED(ch, AFF_WITHER))
        off_stance_bonus = GET_SKILL(ch, SKILL_OFFENSIVE_STANCE);

      if (IS_AFFECTED(ch, AFF_HASTE) || PLR_FLAGGED(ch, PLR_RANK_HASTE))
        num_attack++;        

      if (GET_SKILL(ch, SKILL_SECOND_ATTACK) && (GET_SKILL(ch, SKILL_SECOND_ATTACK) + GET_STR(ch) + GET_LUCK(ch) + off_stance_bonus >= rand_number(1, 300)))
      {
        num_attack++;
        check_improve(ch, SKILL_SECOND_ATTACK, TRUE);
      }
      else
        check_improve(ch, SKILL_SECOND_ATTACK, FALSE);
      if (GET_SKILL(ch, SKILL_THIRD_ATTACK) && (GET_SKILL(ch, SKILL_THIRD_ATTACK) + GET_STR(ch) + GET_LUCK(ch) + off_stance_bonus >= rand_number(1, 300)))
      {
        num_attack++;
        check_improve(ch, SKILL_THIRD_ATTACK, TRUE);
      }
      else
        check_improve(ch, SKILL_THIRD_ATTACK, FALSE);
      if (GET_SKILL(ch, SKILL_FOURTH_ATTACK) && (GET_SKILL(ch, SKILL_FOURTH_ATTACK) + GET_STR(ch) + GET_LUCK(ch) + off_stance_bonus >= rand_number(1, 300)))
      {
        num_attack++;
        check_improve(ch, SKILL_FOURTH_ATTACK, TRUE);
      }
      else
        check_improve(ch, SKILL_FOURTH_ATTACK, FALSE);
      if (GET_SKILL(ch, SKILL_FIFTH_ATTACK) && (GET_SKILL(ch, SKILL_FIFTH_ATTACK) + GET_STR(ch) + GET_LUCK(ch) + off_stance_bonus >= rand_number(1, 300)))
      {
        num_attack++;
        check_improve(ch, SKILL_FIFTH_ATTACK, TRUE);
      }
      else
        check_improve(ch, SKILL_FIFTH_ATTACK, FALSE);
      if (GET_SKILL(ch, SKILL_SIXTH_ATTACK) && (GET_SKILL(ch, SKILL_SIXTH_ATTACK) + GET_STR(ch) + GET_LUCK(ch) + off_stance_bonus >= rand_number(1, 300)))
      {
        num_attack++;
        check_improve(ch, SKILL_SIXTH_ATTACK, TRUE);
      }
      else
        check_improve(ch, SKILL_SIXTH_ATTACK, FALSE);
      if (GET_SKILL(ch, SKILL_SEVENTH_ATTACK) && (GET_SKILL(ch, SKILL_SEVENTH_ATTACK) + GET_STR(ch) + GET_LUCK(ch) + off_stance_bonus >= rand_number(1, 300)))
      {
        num_attack++;
        check_improve(ch, SKILL_SEVENTH_ATTACK, TRUE);
      }
      else
        check_improve(ch, SKILL_SEVENTH_ATTACK, FALSE);

      /* Dual Wield */
      if (IS_ROGUE(ch) && GET_SKILL(ch, SKILL_DUAL_WIELD))
      {
        dw_num_att = 0;
        if (!GET_EQ(ch, WEAR_OFFHAND))
          dw_num_att = 0;

        else if (GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_OFFHAND))
        {
          if (GET_SKILL(ch, SKILL_DUAL_WIELD) >= rand_number(1, 101))
          {
            dw_num_att = 1;
            check_improve(ch, SKILL_DUAL_WIELD, TRUE);
            if (IS_AFFECTED(ch, AFF_HASTE) || PLR_FLAGGED(ch, PLR_RANK_HASTE))
              dw_num_att++;
            if (GET_SKILL(ch, SKILL_SECOND_ATTACK) && ((GET_SKILL(ch, SKILL_SECOND_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200)))
              dw_num_att++;
            if (GET_SKILL(ch, SKILL_THIRD_ATTACK) && ((GET_SKILL(ch, SKILL_THIRD_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200)))
              dw_num_att++;
          }
          else
          {
            dw_num_att = 0;
            check_improve(ch, SKILL_DUAL_WIELD, FALSE);
          }
        }
      } 

      /* Shield Mastery */
      if (IS_KNIGHT(ch) && GET_SKILL(ch, SKILL_SHIELD_MASTER))
      {
        sh_num_att = 0;
        if (!GET_EQ(ch, WEAR_SHIELD))
          sh_num_att = 0;

        else if (GET_EQ(ch, WEAR_SHIELD))
        {
          if (GET_SKILL(ch, SKILL_SHIELD_MASTER) >= rand_number(1, 101))
          {
            sh_num_att = 1;
            if (IS_AFFECTED(ch, AFF_HASTE) || PLR_FLAGGED(ch, PLR_RANK_HASTE))
              sh_num_att++;
            if ((GET_SKILL(ch, SKILL_SECOND_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200))
              sh_num_att++;
            if ((GET_SKILL(ch, SKILL_THIRD_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200))
              sh_num_att++;
            if ((GET_SKILL(ch, SKILL_FOURTH_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200))
              sh_num_att++;
            if ((GET_SKILL(ch, SKILL_FIFTH_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200))
              sh_num_att++;
            if ((GET_SKILL(ch, SKILL_SIXTH_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200))
              sh_num_att++;
            if ((GET_SKILL(ch, SKILL_SEVENTH_ATTACK) + GET_LUCK(ch)) >= rand_number(1, 200))
              sh_num_att++;            
            check_improve(ch, SKILL_SHIELD_MASTER, TRUE);
          }
          else
          {
            sh_num_att = 0;
            check_improve(ch, SKILL_SHIELD_MASTER, FALSE);
          }
        }
      }

      /* Unarmed Combat */
      if (IS_FIGHTER(ch))
      {
        unarmed_num_att = 0;
        if (is_fighter_unarmed(ch))
        {
          if ( GET_SKILL(ch, SKILL_UNARMED_COMBAT)  >= rand_number(1, 101))
          {
            unarmed_num_att = 1;

            if (IS_AFFECTED(ch, AFF_OFFENSE) & !IS_AFFECTED(ch, AFF_WITHER) &&
                (GET_SKILL(ch, SKILL_OFFENSIVE_STANCE) + GET_LUCK(ch) + GET_STR(ch) >= rand_number(1, 300)))
              off_stance_bonus = GET_SKILL(ch, SKILL_OFFENSIVE_STANCE);            

            if (IS_AFFECTED(ch, AFF_HASTE) || PLR_FLAGGED(ch, PLR_RANK_HASTE))
              unarmed_num_att++;
            if (GET_SKILL(ch, SKILL_SECOND_ATTACK) && (GET_SKILL(ch, SKILL_SECOND_ATTACK) + off_stance_bonus + GET_LUCK(ch)) >= rand_number(1, 300))
              unarmed_num_att++;
            if (GET_SKILL(ch, SKILL_THIRD_ATTACK) && (GET_SKILL(ch, SKILL_THIRD_ATTACK) + off_stance_bonus + GET_LUCK(ch)) >= rand_number(1, 300))
              unarmed_num_att++;
            if (GET_SKILL(ch, SKILL_FOURTH_ATTACK) && (GET_SKILL(ch, SKILL_FOURTH_ATTACK) + off_stance_bonus + GET_LUCK(ch)) >= rand_number(1, 300))
              unarmed_num_att++;
            if (GET_SKILL(ch, SKILL_FIFTH_ATTACK) && (GET_SKILL(ch, SKILL_FIFTH_ATTACK) + off_stance_bonus + GET_LUCK(ch)) >= rand_number(1, 300))
              unarmed_num_att++;
            if (GET_SKILL(ch, SKILL_SIXTH_ATTACK) && (GET_SKILL(ch, SKILL_SIXTH_ATTACK) + off_stance_bonus + GET_LUCK(ch)) >= rand_number(1, 300))
              unarmed_num_att++;
            if (GET_SKILL(ch, SKILL_SEVENTH_ATTACK) && (GET_SKILL(ch, SKILL_SEVENTH_ATTACK) + off_stance_bonus + GET_LUCK(ch)) >= rand_number(1, 300))
              unarmed_num_att++;
            
            check_improve(ch, SKILL_UNARMED_COMBAT, TRUE);
          }
          else
          {
            unarmed_num_att = 0;
            check_improve(ch, SKILL_UNARMED_COMBAT, FALSE);
          }
        }
      }
      /* Hit with wield, shield or offhand weapon */

      rc_num_attack = num_attack;
      rc_dw_num_att = dw_num_att;
      rc_sh_num_att = sh_num_att;
      rc_unarmed_num_att = unarmed_num_att;


      do
      {
        if (num_attack > 0)
        {
          hit(ch, FIGHTING(ch), TYPE_UNDEFINED);
          num_attack--;
        }
        if (dw_num_att > 0)
        {
          hit(ch, FIGHTING(ch), SKILL_DUAL_WIELD);
          dw_num_att--;
        }
        if (sh_num_att > 0)
        {
          hit(ch, FIGHTING(ch), SKILL_SHIELD_MASTER);
          sh_num_att--;
        }
        if (unarmed_num_att > 0)
        {
          hit(ch, FIGHTING(ch), SKILL_UNARMED_COMBAT);
          unarmed_num_att--;
        }
      } while (num_attack > 0 || dw_num_att > 0 || sh_num_att > 0 || unarmed_num_att > 0);

      if (GET_SKILL(ch, SKILL_SWORD_AND_BOARD))
        check_sword_and_board(ch, vict);

      if (GET_SKILL(ch, SKILL_WAR_DANCE))
        wardance_combat(ch, vict);

      if (GET_EQ(ch, WEAR_WIELD) && GET_EQ(ch, WEAR_OFFHAND))
      {
        if (GET_SKILL(ch, SKILL_LUCKY_STRIKE) >= rand_number(1, 101))
          check_lucky_strike(ch, vict);
      }
      if (GET_SKILL(ch, SKILL_ACROBATICS) >= rand_number(1, 101))
        check_acrobatics(ch, vict);

      if (IS_FIGHTER(ch) && GET_SKILL(ch, SKILL_UNARMED_COMBAT) > rand_number(1,101))
        check_unarmed_combat(ch, vict);
        
      if (IS_AFFECTED(ch, AFF_RALLY) && !IS_NPC(ch))
        check_rallying_cry(ch, vict, rc_num_attack, rc_dw_num_att, rc_sh_num_att, rc_unarmed_num_att);

      if (GROUP(ch))
      {
        /*
         *
         *  tch is the player doing the action, ch is the target of the action
         *
         */
        if (GROUP(ch)->members && GROUP(ch)->members->iSize)
        {
          struct iterator_data Iterator;

          tch = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
          for (; tch; tch = next_in_list(&Iterator))
          {
            if (tch == ch)
              continue;

            if (!IS_NPC(tch) && FIGHTING(tch) && IS_AFFECTED(tch, AFF_WAR_DANCE))
            {
              if (GET_SKILL(tch, SKILL_WAR_DANCE) > 0)
              {
                if (!IS_NPC(ch) && ch != tch)
                {
                  mag_affects(GET_LEVEL(tch) + spells_damage(tch), tch, ch, SPELL_BARD_DANCE_W, CAST_SPELL);
                  check_improve(tch, SKILL_WAR_DANCE, TRUE);
                }
              }
              else
                check_improve(tch, SKILL_WAR_DANCE, FALSE);
            }

            if (FIGHTING(tch) && IS_AFFECTED(tch, AFF_SLOW_DANCE))
            {
              if (GET_SKILL(tch, SKILL_SLOW_DANCE) > rand_number(1, 100))
              {
                if (!IS_NPC(ch))
                {
                  mag_affects(spells_damage(tch), tch, ch, SPELL_BARD_DANCE_S, CAST_SPELL);
                  check_improve(tch, SKILL_SLOW_DANCE, TRUE);
                }
              }
              else
                check_improve(tch, SKILL_SLOW_DANCE, FALSE);
            }

            if (!IS_NPC(tch) && !PRF_FLAGGED(tch, PRF_AUTOASSIST))
              continue;
            if (IN_ROOM(ch) != IN_ROOM(tch))
              continue;
            if (!CAN_SEE(tch, ch))
              continue;
            if (!IS_NPC(tch) && IS_AFFECTED(tch, AFF_GUARD) && is_tanking(ch))
            {
              if (GET_SKILL(tch, SKILL_GUARD) + GET_LUCK(tch) + GET_DEX(tch) > rand_number(1, 300))
              {
                check_improve(tch, SKILL_GUARD, TRUE);
                if (GET_FOCUSED(ch) <= 0)
                  do_silent_rescue(tch, GET_NAME(ch), 0, 0);
                else
                  continue;
              }
              else
                check_improve(tch, SKILL_GUARD, FALSE);
            }
            if (GET_POS(tch) != POS_STANDING)
              continue;
            if (FIGHTING(tch))
              continue;
            else
            {
              do_assist(tch, GET_NAME(ch), 0, 0);
              continue;
            }
          }
          remove_iterator(&Iterator);
        }
      } /* end of if GROUP(ch) */

      if (GET_FOCUSED(ch) > 0 && !IS_NPC(ch))
        GET_FOCUSED(ch)
        --;

      if (IS_ROGUE(ch) && GET_SKILL(ch, SKILL_DISEMBOWEL))
        check_disembowel(ch, vict);

      if (IS_AFFECTED(ch, AFF_RITUAL) && (ch != vict))
      {
        long amt = GET_EXP(vict) / 100;
        long hexp = 0;
        
        if (IS_HAPPYHOUR && IS_HAPPYEXP)
        {
          hexp = amt + (long)((float)amt * ((float)HAPPY_EXP / (float)(100)));
          amt = LMAX(hexp, 1);
        }
        gain_exp(ch, amt);
/*         if (!PRF_FLAGGED(ch, PRF_BRIEF)) */
          send_to_char(ch, "You learn a lot from the battle ritual!\n\r");
      }
      /*
       *  room event (eSPL_BLAZE_OF_INSIGHT) affect on !NPC characters
       *  ch is the target
       *  victim is caster
       */
      if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_BLAZE_INSIGHT) && IS_NPC(vict))
      {
        int flames = GET_LEVEL(vict) + vict->mob_specials.mob_mult;
        mag_damage(flames, vict, ch, SPELL_FLAMES_OF_INSIGHT, SAVING_SPELL);
        mag_affects(flames, vict, ch, SPELL_FLAMES_OF_INSIGHT, SAVING_SPELL);
      }
    }
    // End of !IS_NPC(ch)
  }
}
/*
 * Rework of disembowel ?
 * 
 * 
*/
void disembowel(struct char_data *ch, struct char_data *victim)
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

  stop_fighting(ch);
  stop_fighting(victim);
  update_pos(victim);
  raw_kill(victim, ch);

  if (ch != victim && IS_NPC(victim))
  {
    if (GROUP(ch))
      group_gain(ch, victim);
    else
      solo_gain(ch, victim);
  }    
}