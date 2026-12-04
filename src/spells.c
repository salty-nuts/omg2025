/**************************************************************************
 *  File: spells.c                                          Part of tbaMUD *
 *  Usage: Implementation of "manual spells."                              *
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
#include "spells.h"
#include "handler.h"
#include "db.h"
#include "constants.h"
#include "interpreter.h"
#include "dg_scripts.h"
#include "act.h"
#include "fight.h"
#include "house.h"
#include "screen.h"
#include "mud_event.h"
#include "shop.h"
#include "salty.h"

/* this function takes a real number for a room and returns:
   FALSE - mortals shouldn't be able to teleport to this destination
   TRUE - mortals CAN teleport to this destination
 * accepts NULL ch data
 */
int valid_mortal_tele_dest(struct char_data *ch, room_rnum dest, bool dim_lock)
{

  if (dest == NOWHERE)
    return FALSE;

  /*
    if (IS_AFFECTED(ch, AFF_DIM_LOCK) && dim_lock)
      return FALSE;
  */

  /* this function needs a vnum, not rnum */
  if (ch && !House_can_enter(ch, GET_ROOM_VNUM(dest)))
    return FALSE;

  if (ZONE_FLAGGED(GET_ROOM_ZONE(dest), ZONE_NOASTRAL))
    return FALSE;

  if (ROOM_FLAGGED(dest, ROOM_PRIVATE))
    return FALSE;

  if (ROOM_FLAGGED(dest, ROOM_DEATH))
    return FALSE;

  if (ROOM_FLAGGED(dest, ROOM_GODROOM))
    return FALSE;

  if (ZONE_FLAGGED(GET_ROOM_ZONE(dest), ZONE_CLOSED))
    return FALSE;

  if (ZONE_FLAGGED(GET_ROOM_ZONE(dest), ZONE_NOASTRAL))
    return FALSE;

  // passed all tests!
  return TRUE;
}
ASPELL(spell_fear)
{
  int i, attempt, loss;
  struct char_data *was_fighting;
  const char *to_char = NULL, *to_room = NULL, *to_vict = NULL;

  to_char = "You call upon the spirits of the ancestors to incite fear into your foes!";
  to_room = "You are horrified as spirits crawl out of the floor and mindlessly advance toward $N!";
  to_vict = "$n summons evil spirits of the cave floor - they begin advancing toward you!";
  if (to_char != NULL)
    act(to_char, FALSE, ch, 0, 0, TO_CHAR);
  if (to_room != NULL)
    act(to_room, FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_AFFECTS_OTHER));
  if (to_vict != NULL)
    act(to_vict, FALSE, ch, 0, victim, TO_VICT);
  if (ch == victim)
    return;

  /*   if (!FIGHTING(victim))
      return; */

  if (victim_savingthrow(victim, ch, SAVING_SPELL, SPELL_FEAR, 0))
  {
    send_to_char(victim, "You resist the urge to flee from the evil spirits!\r\n");
    if (IS_NPC(victim))
      send_to_char(ch, "%s resists the urge to flee!\r\n", GET_SHORT(victim));
    else
      act("$N resists the urge to flee from the evil spirits!", FALSE, ch, NULL, victim, TO_NOTVICT | ACT_CAT(BRIEF_AFFECTS_OTHER));
    return;
  }
  else
  {
    for (i = 0; i < 6; i++)
    {
      attempt = rand_number(0, DIR_COUNT - 1); /* Select a random direction */
      if (CAN_GO(victim, attempt) &&
          !ROOM_FLAGGED(EXIT(victim, attempt)->to_room, ROOM_DEATH))
      {
        act("$n turns wild with panic, and attempts to flee!", TRUE, victim, 0, 0, TO_ROOM);
        was_fighting = FIGHTING(victim);

        if (FIGHTING(victim))
        {
          if (do_simple_move(victim, attempt, TRUE))
          {
            send_to_char(victim, "You flee from the evil spirits chasing you!\r\n");

            if (was_fighting && !IS_NPC(victim))
            {
              loss = LMIN(GET_MAX_HIT(was_fighting) * GET_LEVEL(was_fighting), GET_EXP(victim));
              gain_exp(victim, -loss);
            }
            if (FIGHTING(victim))
              stop_fighting(victim);
            if (was_fighting && victim == FIGHTING(was_fighting))
              stop_fighting(was_fighting);
          }
          else
          {
            act("$n tries to flee, but can't!", TRUE, victim, 0, 0, TO_ROOM);
          }
        }
        return;
      }
    }
    send_to_char(ch, "PANIC!  You couldn't escape!\r\n");
  }
}
ASPELL(spell_npc_disarm)
{
  struct obj_data *wielded;
  int dam = 0;
  if (ch == victim)
    return;
  if (victim == NULL)
    return;

  if (GET_EQ(victim, WEAR_WIELD))
  {
    wielded = GET_EQ(victim, WEAR_WIELD);
    if (GET_MOB_VNUM(ch) == 2110) /* Xolotl */
    {
      dam = dice(GET_OBJ_VAL(wielded, 1), GET_OBJ_VAL(wielded, 2)) * 543;
      send_to_char(victim, "%s%s savagely bites your arm, resulting in a fountain of blood!%s\n\r", CCRED(victim, C_SPR), GET_SHORT(ch), CCNRM(victim, C_SPR));
      act("$n savagely bites $N's arm, resulting in a fountain of blood!", FALSE, ch, NULL, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
      damage(ch, victim, dam, TYPE_BITE);
    }
    obj_to_char(unequip_char(victim, WEAR_WIELD), victim);
    GET_WAIT_STATE(ch) = PULSE_VIOLENCE * 2;
  }
  return;
}
ASPELL(spell_locate_char)
{
  struct char_data *i;
  int found = 0, num = 0;

  if (ch == NULL)
    return;
  if (victim == NULL)
    return;
  if (victim == ch)
  {
    send_to_char(ch, "You were once lost, but now you are found!\r\n");
    return;
  }

  send_to_char(ch, "%s\r\n", QNRM);
  for (i = character_list; i; i = i->next)
  {
    if (is_abbrev(GET_NAME(victim), GET_NAME(i)) && CAN_SEE(ch, i) && IN_ROOM(i) != NOWHERE)
    {
      found = 1;
      send_to_char(ch, "%3d. %-25s%s - %-25s%s", ++num, GET_NAME(i), QNRM,
                   world[IN_ROOM(i)].name, QNRM);
      send_to_char(ch, "%s\r\n", QNRM);
    }
  }

  if (!found)
    send_to_char(ch, "Couldn't find any such creature.\r\n");
}
ASPELL(spell_blood_mana)
{
  int dam, mana;
  int align_loss;
  int align_curr = GET_ALIGNMENT(ch);
  if (IS_NPC(ch))
    return;

  dam = GET_HIT(ch) / 4;

  if (GET_HIT(ch) < 500)
  {
    send_to_char(ch, "You need at least 500 HP to cast Blood Mana.\n\r");
    return;
  }
  if (dam < 100)
    dam = 100;
  else
  {
    align_loss = dam / 100;
    mana = dam * 2;
    act("$n makes a blood offering unto a mortar and pestle.", TRUE, ch, 0, 0, TO_ROOM);
    send_to_char(ch, "You sacrifice some blood in your dark mana ritual.\n\r");
    GET_HIT(ch) -= dam;
    GET_MANA(ch) += mana;
    if (align_curr > -1000)
    {
      align_curr -= align_loss;
      if (align_curr <= -1000)
        align_curr = -1000;
      GET_ALIGNMENT(ch) = align_curr;
    }
    update_pos(ch);
  }
}

/* Special spells appear below. */
ASPELL(spell_cancellation)
{
  struct affected_type *af;
  if (IS_NPC(ch))
    return;
  if (IS_NPC(victim))
    return;

  if (victim->affected)
  {
    for (af = victim->affected; af; af = af->next)
        if (GET_LEVEL(ch) > LVL_MAX_MORTAL)
        affect_remove(victim, af);
      else
      {
        if (af->spell != spell_type(victim, SPELL_PURGATORY))
          affect_remove(victim, af);
      }
    send_to_char(victim, "The spells affecting you are cancelled by %s's powerful magic!\r\n", GET_NAME(ch));
    return;
  }
  else
  {
    send_to_char(ch, "You don't seem to be able to cancel any spells.\n\r");
    return;
  }
}
ASPELL(spell_satiate)
{
  if (IS_NPC(victim))
    return;

  act("$n is glowing with a bright light.", true, victim, 0, 0, TO_ROOM);
  act("You are full.", true, victim, 0, 0, TO_CHAR);

  if (GET_COND(victim, HUNGER) > -1)
    GET_COND(victim, HUNGER) = 24;
  if (GET_COND(victim, THIRST) > -1)
    GET_COND(victim, THIRST) = 24;
  if (GET_COND(victim, DRUNK) > -1)
    GET_COND(victim, DRUNK) = 0;

  update_pos(victim);
}

ASPELL(spell_create_water)
{
  int water;

  if (ch == NULL || obj == NULL)
    return;
  /* level = MAX(MIN(level, LVL_IMPL), 1);	 - not used */

  if (GET_OBJ_TYPE(obj) == ITEM_DRINKCON)
  {
    if ((GET_OBJ_VAL(obj, 2) != LIQ_WATER) && (GET_OBJ_VAL(obj, 1) != 0))
    {
      name_from_drinkcon(obj);
      GET_OBJ_VAL(obj, 2) = LIQ_SLIME;
      name_to_drinkcon(obj, LIQ_SLIME);
    }
    else
    {
      water = MAX(GET_OBJ_VAL(obj, 0) - GET_OBJ_VAL(obj, 1), 0);
      if (water > 0)
      {
        if (GET_OBJ_VAL(obj, 1) >= 0)
          name_from_drinkcon(obj);
        GET_OBJ_VAL(obj, 2) = LIQ_WATER;
        GET_OBJ_VAL(obj, 1) += water;
        name_to_drinkcon(obj, LIQ_WATER);
        weight_change_object(obj, water);
        act("$p is filled.", FALSE, ch, obj, 0, TO_CHAR);
      }
    }
  }
}

ASPELL(spell_recall)
{
  if (victim == NULL || IS_NPC(victim))
    return;

  if (ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(victim)), ZONE_NOASTRAL))
  {
    send_to_char(ch, "A bright flash prevents your spell from working!\r\n");
    return;
  }

  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_NORECALL))
  {
    send_to_char(ch, "You cannot recall from this room!\r\n");
    return;
  }

  room_rnum from_room = IN_ROOM(victim);

  act("$n disappears.", TRUE, victim, 0, 0, TO_ROOM);
  char_from_room(victim);
  char_to_room(victim, r_mortal_start_room);
  act("$n appears in the middle of the room.", TRUE, victim, 0, 0, TO_ROOM);
  move_necromancer_pets(victim, from_room, r_mortal_start_room);
  look_at_room(victim, 0);
  entry_memory_mtrigger(victim);
  greet_mtrigger(victim, -1);
  greet_memory_mtrigger(victim);
}

ASPELL(spell_teleport)
{
  room_rnum to_room;

  if (victim == NULL || IS_NPC(victim))
    return;

  if (ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(victim)), ZONE_NOASTRAL))
  {
    send_to_char(ch, "A bright flash prevents your spell from working!\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_NOTELEPORT))
  {
    send_to_char(ch, "Your teleport spell fails in this room!\r\n");
    return;
  }

  do
  {
    to_room = rand_number(0, top_of_world);
  } while (ROOM_FLAGGED(to_room, ROOM_PRIVATE) || ROOM_FLAGGED(to_room, ROOM_DEATH) ||
           ROOM_FLAGGED(to_room, ROOM_GODROOM) || ZONE_FLAGGED(GET_ROOM_ZONE(to_room), ZONE_CLOSED) ||
           ROOM_FLAGGED(to_room, ROOM_NOTELEPORT) || ROOM_FLAGGED(to_room, ROOM_PURGATORY) ||
           ZONE_FLAGGED(GET_ROOM_ZONE(to_room), ZONE_NOASTRAL));

  room_rnum from_room = IN_ROOM(victim);

  act("$n slowly fades out of existence and is gone.",
      FALSE, victim, 0, 0, TO_ROOM);
  char_from_room(victim);
  char_to_room(victim, to_room);
  act("$n slowly fades into existence.", FALSE, victim, 0, 0, TO_ROOM);
  move_necromancer_pets(victim, from_room, to_room);
  look_at_room(victim, 0);
  entry_memory_mtrigger(victim);
  greet_mtrigger(victim, -1);
  greet_memory_mtrigger(victim);
}

#define SUMMON_FAIL "You failed the summon.\r\n"
ASPELL(spell_summon)
{
  if (ch == NULL || victim == NULL)
    return;

  if (IN_ROOM(victim) == IN_ROOM(ch))
    return;

  if (GET_LEVEL(victim) > GET_LEVEL(ch))
  {
    send_to_char(ch, "%s", SUMMON_FAIL);
    return;
  }

  if (ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(victim)), ZONE_NOASTRAL) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_PURGATORY) ||
      ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(ch)), ZONE_NOASTRAL))
  {
    send_to_char(ch, "A bright flash prevents your spell from working!\r\n");
    return;
  }

  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_NOSUMMON))
  {
    send_to_char(ch, "Summoning is forbidden in this room!\r\n");
    return;
  }

  if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTELEPORT))
  {
    send_to_char(ch, "Your summon cannot seem to reach into %s room.\r\n", HSHR(victim));
    return;
  }

  if (!CONFIG_PK_ALLOWED)
  {
    if (MOB_FLAGGED(victim, MOB_AGGRESSIVE))
    {
      act("As the words escape your lips and $N travels\r\n"
          "through time and space towards you, you realize that $E is\r\n"
          "aggressive and might harm you, so you wisely send $M back.",
          FALSE, ch, 0, victim, TO_CHAR);
      return;
    }
    if (!IS_NPC(victim) && !PRF_FLAGGED(victim, PRF_SUMMONABLE) &&
        !PLR_FLAGGED(victim, PLR_KILLER))
    {
      send_to_char(victim, "%s just tried to summon you to: %s.\r\n"
                           "This failed because you have summon protection on.\r\n"
                           "Type NOSUMMON to allow other players to summon you.\r\n",
                   GET_NAME(ch), world[IN_ROOM(ch)].name);

      send_to_char(ch, "You failed because %s has summon protection on.\r\n", GET_NAME(victim));
      mudlog(BRF, MAX(LVL_IMMORT, MAX(GET_INVIS_LEV(ch), GET_INVIS_LEV(victim))), TRUE,
             "%s failed summoning %s to %s.", GET_NAME(ch), GET_NAME(victim), world[IN_ROOM(ch)].name);
      return;
    }
  }

  if (MOB_FLAGGED(victim, MOB_NOSUMMON) ||
      (IS_NPC(victim) && victim_savingthrow(victim, ch, SAVING_SPELL, SPELL_SUMMON, 0)))
  {
    send_to_char(ch, "%s", SUMMON_FAIL);
    return;
  }

  room_rnum from_room = IN_ROOM(victim);

  act("$n disappears suddenly.", TRUE, victim, 0, 0, TO_ROOM);

  char_from_room(victim);
  char_to_room(victim, IN_ROOM(ch));

  act("$n arrives suddenly.", TRUE, victim, 0, 0, TO_ROOM);
  act("$n has summoned you!", FALSE, ch, 0, victim, TO_VICT);
  move_necromancer_pets(victim, from_room, IN_ROOM(ch));
  look_at_room(victim, 0);
  entry_memory_mtrigger(victim);
  greet_mtrigger(victim, -1);
  greet_memory_mtrigger(victim);
}

/* Used by the locate object spell to check the alias list on objects */
static int isname_obj(char *search, char *list)
{
  char *found_in_list; /* But could be something like 'ring' in 'shimmering.' */
  char searchname[512];
  char namelist[MAX_STRING_LENGTH];
  int found_pos = -1;
  int found_name = 0; /* found the name we're looking for */
  int match = 1;
  int i;

  /* Force to lowercase for string comparisons */
  sprintf(searchname, "%s", search);
  for (i = 0; searchname[i]; i++)
    searchname[i] = LOWER(searchname[i]);

  sprintf(namelist, "%s", list);
  for (i = 0; namelist[i]; i++)
    namelist[i] = LOWER(namelist[i]);

  /* see if searchname exists any place within namelist */
  found_in_list = strstr(namelist, searchname);
  if (!found_in_list)
  {
    return 0;
  }

  /* Found the name in the list, now see if it's a valid hit. The following
   * avoids substrings (like ring in shimmering) is it at beginning of
   * namelist? */
  for (i = 0; searchname[i]; i++)
    if (searchname[i] != namelist[i])
      match = 0;

  if (match) /* It was found at the start of the namelist string. */
    found_name = 1;
  else
  { /* It is embedded inside namelist. Is it preceded by a space? */
    found_pos = found_in_list - namelist;
    if (namelist[found_pos - 1] == ' ')
      found_name = 1;
  }

  if (found_name)
    return 1;
  else
    return 0;
}

ASPELL(spell_locate_object)
{
  struct obj_data *i;
  char name[MAX_INPUT_LENGTH];
  char obj_name[MAX_STRING_LENGTH];
  int j;

  if (!obj)
  {
    send_to_char(ch, "You sense nothing.\r\n");
    return;
  }

  /*  added a global var to catch 2nd arg. */
  sprintf(name, "%s", cast_arg2);

  j = GET_INT(ch); /* # items to show = character's int*/

  for (i = object_list; i && (j > 0); i = i->next)
  {
    //		if (IN_ROOM(i) == NOWHERE)
    //      continue;
    if (!isname_obj(name, i->name))
      continue;

    sprintf(obj_name, "%c%s", UPPER(*i->short_description), i->short_description + 1);

    if (i->carried_by)
      send_to_char(ch, " %s is being carried by %s.\r\n", obj_name, PERS(i->carried_by, ch));
    else if (IN_ROOM(i) != NOWHERE)
      send_to_char(ch, " %s is in %s.\r\n", obj_name, world[IN_ROOM(i)].name);
    else if (i->in_obj)
      send_to_char(ch, " %s is in %s.\r\n", obj_name, i->in_obj->short_description);
    else if (i->worn_by)
      send_to_char(ch, " %s is being worn by %s.\r\n", obj_name, PERS(i->worn_by, ch));
    //    else
    //	  continue;
    //    send_to_char(ch, "'s location is uncertain.\r\n");

    j--;
  }
}

ASPELL(spell_charm)
{
  struct affected_type af;

  if (victim == NULL || ch == NULL)
    return;

  if (victim == ch)
    send_to_char(ch, "You like yourself even better!\r\n");
  else if (!IS_NPC(victim) && !PRF_FLAGGED(victim, PRF_SUMMONABLE))
    send_to_char(ch, "You fail because SUMMON protection is on!\r\n");
  else if (AFF_FLAGGED(victim, AFF_SANCTUARY) || AFF_FLAGGED(victim, AFF_RANK_SANC))
    send_to_char(ch, "Your victim is protected by sanctuary!\r\n");
  else if (MOB_FLAGGED(victim, MOB_NOCHARM))
    send_to_char(ch, "Your victim resists!\r\n");
  else if (AFF_FLAGGED(ch, AFF_CHARM))
    send_to_char(ch, "You can't have any followers of your own!\r\n");
  else if (AFF_FLAGGED(victim, AFF_CHARM) || level < GET_LEVEL(victim))
    send_to_char(ch, "You fail.\r\n");
  /* player charming another player - no legal reason for this */
  else if (!CONFIG_PK_ALLOWED && !IS_NPC(victim))
    send_to_char(ch, "You fail - shouldn't be doing it anyway.\r\n");
  else if (circle_follow(victim, ch))
    send_to_char(ch, "Sorry, following in circles is not allowed.\r\n");
  else if (victim_savingthrow(victim, ch, SAVING_PARA, SPELL_CHARM, 0))
    send_to_char(ch, "Your victim resists!\r\n");
  else
  {
    if (victim->master)
      stop_follower(victim);

    add_follower(victim, ch);

    new_affect(&af);
    af.spell = SPELL_CHARM;
    af.duration = 24 * 2;
    if (GET_INT(ch))
      af.duration *= GET_INT(ch);
    if (GET_INT(victim))
      af.duration /= GET_INT(victim);
    SET_BIT_AR(af.bitvector, AFF_CHARM);
    affect_to_char(victim, &af);

    act("Isn't $n just such a nice fellow?", FALSE, ch, 0, victim, TO_VICT);
    if (IS_NPC(victim))
      REMOVE_BIT_AR(MOB_FLAGS(victim), MOB_SPEC);
  }
}

ASPELL(spell_group_summon)
{
  struct char_data *tch = NULL;

  if (ch == NULL)
    return;

  if (!GROUP(ch))
    return;

  if (!valid_mortal_tele_dest(ch, IN_ROOM(ch), TRUE))
  {
    send_to_char(ch, "A bright flash prevents your spell from working!\r\n");
    return;
  }

  if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
  {
    struct iterator_data Iterator;

    tch = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
    for (; tch; tch = next_in_list(&Iterator))
    {

      if (ch == tch)
        continue;

      if (MOB_FLAGGED(tch, MOB_NOSUMMON))
        continue;

      if (IN_ROOM(tch) == IN_ROOM(ch))
        continue;

      if (!valid_mortal_tele_dest(tch, IN_ROOM(tch), TRUE))
        continue;

      act("$n disappears suddenly.", TRUE, tch, 0, 0, TO_ROOM);

      char_from_room(tch);
      char_to_room(tch, IN_ROOM(ch));

      act("$n arrives suddenly.", TRUE, tch, 0, 0, TO_ROOM);
      act("$n has summoned you!", FALSE, ch, 0, tch, TO_VICT);
      look_at_room(tch, 0);
      entry_memory_mtrigger(tch);
      greet_mtrigger(tch, -1);
      greet_memory_mtrigger(tch);
    }
    remove_iterator(&Iterator);
  }
}

ASPELL(spell_identify)
{
  int i, found;
  size_t len;
  char buf[MAX_STRING_LENGTH];

  if (obj)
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
  else if (victim)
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

/* Cannot use this spell on an equipped object or it will mess up the wielding
 * character's hit/dam totals. */
ASPELL(spell_enchant_weapon)
{
  int i;
  if (ch == NULL || obj == NULL)
    return;

  /* Either already enchanted or not a weapon. */
  if (GET_OBJ_TYPE(obj) != ITEM_WEAPON)
  {
    send_to_char(ch, "%s is not a weapon.\r\n", GET_OBJ_SHORT(obj));
    return;
  }

  if (OBJ_FLAGGED(obj, ITEM_MAGIC))
  {
    send_to_char(ch, "%s is already magical.\r\n", GET_OBJ_SHORT(obj));
    return;
  }
  if (OBJ_FLAGGED(obj, ITEM_NEWBIE))
  {
    send_to_char(ch, "You cannot enchant newbie items.\r\n");
    return;
  }
  level += spells_affects(ch);

  /* Make sure no other affections.*/
  for (i = 0; i < MAX_OBJ_AFFECT; i++)
    if (obj->affected[i].location != APPLY_NONE)
      obj->affected[i].modifier += (level / 20);

  GET_OBJ_VAL(obj, 1) += level / 50;
  GET_OBJ_VAL(obj, 2) += level / 100;

  if (IS_GOOD(ch))
  {
    SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_ANTI_EVIL);
    act("$p glows blue.", FALSE, ch, obj, 0, TO_CHAR);
  }
  else if (IS_EVIL(ch))
  {
    SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_ANTI_GOOD);
    act("$p glows red.", FALSE, ch, obj, 0, TO_CHAR);
  }
  else
    act("$p glows yellow.", FALSE, ch, obj, 0, TO_CHAR);

  SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_MAGIC);
}

ASPELL(spell_enchant_armor)
{
  int i;

  if (ch == NULL || obj == NULL)
    return;

  /* Either already enchanted or not armor. */
  if (GET_OBJ_TYPE(obj) != ITEM_ARMOR)
  {
    send_to_char(ch, "%s is not an armor.\r\n", GET_OBJ_SHORT(obj));
    return;
  }
  if (OBJ_FLAGGED(obj, ITEM_MAGIC))
  {
    send_to_char(ch, "%s is already magical.\r\n", GET_OBJ_SHORT(obj));
    return;
  }
  if (OBJ_FLAGGED(obj, ITEM_NEWBIE))
  {
    send_to_char(ch, "You cannot enchant newbie items.\r\n");
    return;
  }
  level += spells_affects(ch);

  /* Make sure no other affections.*/
  for (i = 0; i < MAX_OBJ_AFFECT; i++)
    if (obj->affected[i].location != APPLY_NONE)
      obj->affected[i].modifier += 3;

  GET_OBJ_VAL(obj, 0) += 10;

  if (IS_GOOD(ch))
  {
    SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_ANTI_EVIL);
    act("$p glows blue.", FALSE, ch, obj, 0, TO_CHAR);
  }
  else if (IS_EVIL(ch))
  {
    SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_ANTI_GOOD);
    act("$p glows red.", FALSE, ch, obj, 0, TO_CHAR);
  }
  else
    act("$p glows yellow.", FALSE, ch, obj, 0, TO_CHAR);

  SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_MAGIC);
}

ASPELL(spell_clone_object)
{
  char name[MAX_INPUT_LENGTH];
  obj_rnum rnum;

  if (ch == NULL || obj == NULL)
    return;

  if (OBJ_FLAGGED(obj, ITEM_CLONED))
  {
    send_to_char(ch, "Clone an cloned item? Bad idea.\r\n");
    return;
  }
  if (OBJ_FLAGGED(obj, ITEM_LIMITED))
  {
    send_to_char(ch, "You cannot clone limited items.\r\n");
    return;
  }
  if (OBJ_FLAGGED(obj, ITEM_NORENT))
  {
    send_to_char(ch, "You cannot clone unrentable items.\r\n");
    return;
  }
  if (OBJ_FLAGGED(obj, ITEM_DECAYING))
  {
    send_to_char(ch, "You cannot clone decaying items.\r\n");
    return;
  }

  if (GET_OBJ_TYPE(obj) == ITEM_ARMOR || GET_OBJ_TYPE(obj) == ITEM_WEAPON ||
      GET_OBJ_TYPE(obj) == ITEM_LIGHT || GET_OBJ_TYPE(obj) == ITEM_BARD ||
      GET_OBJ_TYPE(obj) == ITEM_WORN)
  {

    rnum = real_object(GET_OBJ_VNUM(obj));
    if (rnum == NOTHING || (obj = read_object(rnum, REAL)) == NULL)
    {
      send_to_char(ch, "You fail to duplicate that item.\r\n");
      return;
    }
    obj_to_char(obj, ch);

    SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_CLONED);
    snprintf(name, sizeof(name), "%s clone", GET_OBJ_NAME(obj));
    GET_OBJ_NAME(obj) = strdup(name);

    act("$n makes a strange magical gesture.", TRUE, ch, 0, 0, TO_ROOM);
    act("You create a duplicate of $p.", FALSE, ch, obj, 0, TO_CHAR);
    act("$n creates a duplicate of $p.", FALSE, ch, obj, 0, TO_ROOM);
    load_otrigger(obj);
  }
  else
  {
    send_to_char(ch, "%s cannot be cloned.\r\n", GET_OBJ_SHORT(obj));
    return;
  }
}

ASPELL(spell_detect_poison)
{
  if (victim)
  {
    if (victim == ch)
    {
      if (AFF_FLAGGED(victim, AFF_POISON))
        send_to_char(ch, "You can sense poison in your blood.\r\n");
      else
        send_to_char(ch, "You feel healthy.\r\n");
    }
    else
    {
      if (AFF_FLAGGED(victim, AFF_POISON))
        act("You sense that $E is poisoned.", FALSE, ch, 0, victim, TO_CHAR);
      else
        act("You sense that $E is healthy.", FALSE, ch, 0, victim, TO_CHAR);
    }
  }

  if (obj)
  {
    switch (GET_OBJ_TYPE(obj))
    {
    case ITEM_DRINKCON:
    case ITEM_FOUNTAIN:
    case ITEM_FOOD:
      if (GET_OBJ_VAL(obj, 3))
        act("You sense that $p has been contaminated.", FALSE, ch, obj, 0, TO_CHAR);
      else
        act("You sense that $p is safe for consumption.", FALSE, ch, obj, 0,
            TO_CHAR);
      break;
    default:
      send_to_char(ch, "You sense that it should not be consumed.\r\n");
    }
  }
}

/*
  Relocation

  Salty, 05 JAN 2019
*/
ASPELL(spell_relocate)
{
  int target;
  if (IS_NPC(victim))
  {
    send_to_char(ch, "You failed.\r\n");
    return;
  }
  if (!IS_NPC(victim) && ((GET_LEVEL(victim) >= LVL_IMMORT)))
  {
    send_to_char(ch, "The immortal power of %s repels your magic!\r\n", GET_NAME(victim));
    return;
  }
  // Rooms we cannot relocate from
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PRIVATE))
  {
    send_to_char(ch, "Something about this room prevents you from leaving!\r\n");
    return;
  }
  // Rooms we cannot relocate to
  if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_PRIVATE) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_TUNNEL) ||
      ROOM_FLAGGED(IN_ROOM(victim), ROOM_GODROOM) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTRACK))
  {
    send_to_char(ch, "Something prevents you from reaching that player!\r\n");
    return;
  }

  if ((GET_LEVEL(ch) + 5) < GET_LEVEL(victim))
  {
    send_to_char(ch, "You failed.\r\n");
    return;
  }

  room_rnum from_room = IN_ROOM(ch);

  act("$n disappears suddenly.", true, ch, 0, 0, TO_ROOM);

  target = victim->in_room;
  char_from_room(ch);
  char_to_room(ch, target);

  act("$n relocates to here.", true, ch, 0, 0, TO_ROOM);
  act("You relocate to $N!", false, ch, 0, victim, TO_CHAR);
  move_necromancer_pets(ch, from_room, target);
  do_look(ch, "", 0, 0);
}

ASPELL(spell_astral_walk)
{
  int target_room;

  if (!IS_NPC(victim) && ((GET_LEVEL(victim) >= LVL_IMMORT)))
  {
    send_to_char(ch, "The immortal power of %s repels your magic!\r\n", GET_NAME(victim));
    return;
  }
  // Rooms we cannot astral walk from
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PRIVATE))
  {
    send_to_char(ch, "Something prevents you from leaving the room.\r\n");
    return;
  }
  // Rooms we cannot astral walk to
  if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_PRIVATE) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_TUNNEL) ||
      ROOM_FLAGGED(IN_ROOM(victim), ROOM_GODROOM) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTRACK) ||
      ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTELEPORT) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_PURGATORY))
  {
    send_to_char(ch, "Something prevents you from reaching that player!\r\n");
    return;
  }
  // Zones we cannot astral walk to
  if (ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(victim)), ZONE_NOASTRAL) || ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(victim)), ZONE_CLOSED))
  {
    send_to_char(ch, "You cannot reach that zone!\r\n");
    return;
  }
  if ((GET_LEVEL(ch) + 5) < GET_LEVEL(victim))
  {
    send_to_char(ch, "You failed.\r\n");
    return;
  }
  if (victim_savingthrow(victim, ch, SAVING_SPELL, SPELL_ASTRAL_WALK, 0))
  {
    send_to_char(ch, "You fail to %s to %s.\r\n", spell_info[SPELL_ASTRAL_WALK].name, GET_SHORT(victim));
    return;
  }
  room_rnum from_room = IN_ROOM(ch);

  act("$n opens a doorway in space and steps in.", true, ch, 0, 0, TO_ROOM);

  target_room = victim->in_room;
  char_from_room(ch);
  char_to_room(ch, target_room);

  act("Suddenly, a doorway appears from nowhere. $n steps out and the doorway disappears.", true, ch, 0, 0, TO_ROOM);
  act("You open a doorway to the astral plane and step out in front of $N.", false, ch, 0, victim, TO_CHAR);
  move_necromancer_pets(ch, from_room, target_room);
  do_look(ch, "", 0, 0);
}

ASPELL(spell_portal)
{
  int target;
  struct char_data *groupie;

  if (!IS_NPC(victim) && ((GET_LEVEL(victim) >= LVL_IMMORT)))
  {
    send_to_char(ch, "The immortal power of %s repels your magic!\r\n", GET_NAME(victim));
    return;
  }
  // Rooms we cannot portal from
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PRIVATE))
  {
    send_to_char(ch, "Something prevents you from leaving the room.\r\n");
    return;
  }
  // Zones we cannot portal to
  if (ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(victim)), ZONE_NOASTRAL) || ZONE_FLAGGED(GET_ROOM_ZONE(IN_ROOM(victim)), ZONE_CLOSED))
  {
    send_to_char(ch, "You cannot reach that zone!\r\n");
    return;
  }

  // Rooms we cannot portal to
  if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_PRIVATE) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_TUNNEL) ||
      ROOM_FLAGGED(IN_ROOM(victim), ROOM_GODROOM) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTRACK) ||
      ROOM_FLAGGED(IN_ROOM(victim), ROOM_NOTELEPORT) || ROOM_FLAGGED(IN_ROOM(victim), ROOM_PURGATORY))
  {
    send_to_char(ch, "Something prevents you from reaching that player!\r\n");
    return;
  }
  if (victim_savingthrow(victim, ch, SAVING_SPELL, SPELL_PORTAL, 0))
  {
    send_to_char(ch, "You fail to %s to %s.\r\n", spell_info[SPELL_PORTAL].name, GET_SHORT(victim));
    return;
  }

  act("$n opens a mystical portal through spacetime.", true, ch, 0, 0, TO_ROOM);

  target = victim->in_room;

  if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
  {
    struct iterator_data Iterator;

    groupie = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
    for (; groupie; groupie = next_in_list(&Iterator))
    {
      room_rnum from_room = IN_ROOM(groupie);
      act("You step into the portal.", false, groupie, 0, NULL, TO_CHAR);
      char_from_room(groupie);
      char_to_room(groupie, target);
      move_necromancer_pets(groupie, from_room, target);
      do_look(groupie, "", 0, 0);
      act("You step out the portal and look around.", false, groupie, 0, NULL, TO_CHAR);
    }
    remove_iterator(&Iterator);
  }
  else
  {
    room_rnum from_room = IN_ROOM(ch);
    act("You step into the portal.", false, ch, 0, NULL, TO_CHAR);
    char_from_room(ch);
    char_to_room(ch, target);
    move_necromancer_pets(ch, from_room, target);
    do_look(ch, "", 0, 0);
    act("You step out the portal and look around.", false, ch, 0, NULL, TO_CHAR);
  }
}

ASPELL(spell_mana_transfer)
{
  int managain = 500;
  if (IS_NPC(victim))
  {
    send_to_char(ch, "You failed.\r\n");
    return;
  }
  if (GET_MANA(victim) >= GET_MAX_MANA(victim))
  {
    send_to_char(ch, "%s has full mana!\n\r", GET_NAME(victim));
    return;
  }
  else
  {
    send_to_char(ch, "You transfer 500 mana to %s!\r\n", GET_NAME(victim));
    send_to_char(victim, "%s transfers some mana to you!\n\r", GET_NAME(ch));
    GET_MANA(victim) += managain;
    return;
  }
}
EVENTFUNC(event_chain_lightning)
{
  struct char_data *ch;
  struct mud_event_data *pMudEvent;
  int level;
  if (event_obj == NULL)
    return 0;

  pMudEvent = (struct mud_event_data *)event_obj;
  ch = (struct char_data *)pMudEvent->pStruct;

  if (ch == NULL)
    return 0;

  level = GET_LEVEL(ch);

  if (!IS_NPC(ch))
    return 0;
  else
    level += GET_MOB_MULT(ch);

  if (!rand_number(0, level))
  {
    send_to_room(IN_ROOM(ch), "The chain lightning fizzles out.\r\n");
    return 0;
  }
  else
  {
    call_magic(ch, NULL, NULL, SPELL_CHAIN_LIGHTNING, GET_LEVEL(ch) + spells_damage(ch), CAST_SPELL);
    return 7 * PASSES_PER_SEC;
  }
}
ASPELL(spell_energize)
{
  struct mud_event_data *pMudEvent = NULL;

  if (ch == NULL)
    return;

  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }

  if ((pMudEvent = char_has_mud_event(ch, eCHAIN_LIGHTNING)))
  {
    send_to_char(ch, "You are already bristling with energy!\r\n");
    return;
  }

  send_to_char(ch, "You summon a storm of electricity!\r\n");
  act("$n summons a storm of electricity!", FALSE, ch, 0, 0, TO_ROOM);

  NEW_EVENT(eCHAIN_LIGHTNING, ch, NULL, 50);
}
ASPELL(spell_heal_the_world)
{
  struct descriptor_data *j;

  if (IS_NPC(ch))
    return;

  mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "%s healed the world", GET_NAME(ch));

  for (j = descriptor_list; j; j = j->next)
  {
    if (!IS_PLAYING(j) || !(victim = j->character) || GET_LEVEL(victim) >= LVL_IMMORT)
      continue;

    cast_spell(ch, victim, NULL, SPELL_MIRACLE);
    update_pos(victim);
  }
}

/* =========================================================================
 * Necromancer Pet Helpers & Dark Spells
 * ========================================================================= */

struct char_data *find_necromancer_pet(struct char_data *ch)
{
  struct follow_type *f;

  if (!ch)
    return NULL;

  for (f = ch->followers; f; f = f->next)
  {
    struct char_data *pet = f->follower;
    if (pet && IS_NPC(pet) && MOB_FLAGGED(pet, MOB_SUMMONED) &&
        IN_ROOM(pet) == IN_ROOM(ch))
      return pet;
  }
  return NULL;
}

void dismiss_necromancer_pets(struct char_data *ch, bool silent)
{
  struct follow_type *f, *next_f;

  if (!ch)
    return;

  for (f = ch->followers; f; f = next_f)
  {
    struct char_data *pet = f->follower;
    next_f = f->next;

    if (!pet || !IS_NPC(pet) || !MOB_FLAGGED(pet, MOB_SUMMONED))
      continue;

    if (!silent && IN_ROOM(pet) != NOWHERE)
      act("$n dissolves into a swirling cloud of bone dust and shadow.",
          FALSE, pet, 0, 0, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));

    if (FIGHTING(pet))
      stop_fighting(pet);

    stop_follower(pet);
    extract_char(pet);
  }
}

void move_necromancer_pets(struct char_data *ch, room_rnum from_room, room_rnum to_room)
{
  struct follow_type *f, *next_f;

  if (!ch || from_room == NOWHERE || to_room == NOWHERE || from_room == to_room)
    return;

  for (f = ch->followers; f; f = next_f)
  {
    struct char_data *pet = f->follower;
    next_f = f->next;

    if (!pet || !IS_NPC(pet) || !MOB_FLAGGED(pet, MOB_SUMMONED))
      continue;
    if (IN_ROOM(pet) != from_room)
      continue;

    if (FIGHTING(pet))
      stop_fighting(pet);

    act("$n vanishes in a swirl of dark mist to follow $N.",
        TRUE, pet, 0, ch, TO_ROOM | ACT_CAT(BRIEF_MOVEMENT));
    char_from_room(pet);
    char_to_room(pet, to_room);
    act("$n materializes beside $N.",
        TRUE, pet, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_MOVEMENT));
    act("$n materializes beside you.",
        TRUE, pet, 0, ch, TO_VICT | ACT_CAT(BRIEF_MOVEMENT));
  }
}

void necromancer_pet_combat_round(struct char_data *pet, struct char_data *vict)
{
  struct char_data *master;
  int power, mastery, dam;

  if (!pet || !IS_NPC(pet) || !MOB_FLAGGED(pet, MOB_SUMMONED))
    return;
  if (!vict || GET_POS(vict) <= POS_DEAD || IN_ROOM(pet) != IN_ROOM(vict))
    return;

  master = pet->master;
  if (!master || IS_NPC(master))
    return;

  mastery = GET_SKILL(master, SKILL_UNDEAD_MASTERY);
  power = GET_LEVEL(master) + GET_RANK(master) + spells_damage(master) + (spells_affects(master) / 2);
  power = MAX(10, power);

  switch (pet->mob_specials.pet_role)
  {
  case NECRO_PET_GOLEM:
    /* Bone Golem automatically guards/rescues its Necromancer master */
    if (IN_ROOM(master) == IN_ROOM(pet) && FIGHTING(vict) == master)
    {
      act("$n steps in front of $N, absorbing the assault!",
          FALSE, pet, 0, master, TO_NOTVICT | ACT_CAT(BRIEF_RESCUE_TAUNT));
      act("$n steps in front of you, intercepting the attack!",
          FALSE, pet, 0, master, TO_VICT);
      if (FIGHTING(master) == vict)
        stop_fighting(master);
      stop_fighting(vict);
      set_fighting(vict, pet);
      if (!FIGHTING(pet))
        set_fighting(pet, vict);
      if (mastery > 0)
        check_improve(master, SKILL_UNDEAD_MASTERY, TRUE);
    }
    break;

  case NECRO_PET_REAPER:
    /* Dread Reaper procs a necrotic scythe cleave that leeches HP for itself */
    if (rand_number(1, 100) <= 30 + (mastery / 3))
    {
      dam = (power * (150 + mastery)) / 100 + dice(3, MAX(6, GET_LEVEL(master) / 4));
      act("$n sweeps $s ghostly scythe across $N in a necrotic cleave!",
          FALSE, pet, 0, vict, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
      if (damage(pet, vict, dam, TYPE_SLASH) > 0)
      {
        int leech = MAX(1, dam / 4);
        GET_HIT(pet) = MIN(GET_MAX_HIT(pet), GET_HIT(pet) + leech);
      }
      if (mastery > 0)
        check_improve(master, SKILL_UNDEAD_MASTERY, TRUE);
    }
    break;

  case NECRO_PET_WRAITH:
    /* Shadow Wraith unleashes a magic bolt every round, bypassing physical resists */
    dam = (power * (180 + mastery)) / 100 + dice(4, MAX(6, GET_LEVEL(master) / 4));
    if (AFF_FLAGGED(pet, AFF_FURY))
      dam = (dam * 125) / 100;
    act("$n hurls a lance of grave-cold shadow at $N!",
        FALSE, pet, 0, vict, TO_NOTVICT | ACT_CAT(BRIEF_SPELLS_OTHER));
    if (damage(pet, vict, dam, SPELL_ENERGY_DRAIN) > 0 && IN_ROOM(master) == IN_ROOM(pet))
    {
      int leech = MAX(1, dam / 7);
      if (GET_HIT(master) < GET_MAX_HIT(master))
        GET_HIT(master) = MIN(GET_MAX_HIT(master), GET_HIT(master) + leech);
    }
    if (mastery > 0)
      check_improve(master, SKILL_UNDEAD_MASTERY, TRUE);
    break;

  default:
    break;
  }
}

ASPELL(spell_mend_undead)
{
  struct char_data *pet;
  int heal, power;

  if (!ch)
    return;

  pet = find_necromancer_pet(ch);
  if (!pet)
  {
    send_to_char(ch, "You have no summoned undead servant here to mend.\r\n");
    return;
  }

  power = GET_LEVEL(ch) + (IS_NPC(ch) ? 0 : GET_RANK(ch)) +
          spells_damage(ch) + spells_affects(ch);
  heal = MAX(GET_MAX_HIT(pet) / 3, power * 15 + dice(10, MAX(10, level)));
  GET_HIT(pet) = MIN(GET_MAX_HIT(pet), GET_HIT(pet) + heal);

  /* Cleanse debilitating conditions from the undead servant */
  if (affected_by_spell(pet, SPELL_POISON))
    affect_from_char(pet, SPELL_POISON);
  if (affected_by_spell(pet, SPELL_BLINDNESS))
    affect_from_char(pet, SPELL_BLINDNESS);
  if (affected_by_spell(pet, SPELL_PARALYZE))
    affect_from_char(pet, SPELL_PARALYZE);
  if (affected_by_spell(pet, SPELL_SLOW))
    affect_from_char(pet, SPELL_SLOW);
  if (affected_by_spell(pet, SPELL_WITHER))
    affect_from_char(pet, SPELL_WITHER);
  REMOVE_BIT_AR(AFF_FLAGS(pet), AFF_POISON);
  REMOVE_BIT_AR(AFF_FLAGS(pet), AFF_BLIND);
  REMOVE_BIT_AR(AFF_FLAGS(pet), AFF_PARA);
  REMOVE_BIT_AR(AFF_FLAGS(pet), AFF_SLOW);
  REMOVE_BIT_AR(AFF_FLAGS(pet), AFF_WITHER);

  send_to_char(ch, "Dark tendrils knit %s's wounds together (+%d HP, %d/%d).\r\n",
               GET_SHORT(pet), heal, GET_HIT(pet), GET_MAX_HIT(pet));
  act("Dark energy flows from $n into $N, mending its shattered form!",
      FALSE, ch, 0, pet, TO_NOTVICT | ACT_CAT(BRIEF_HEALS_OTHER));
}

ASPELL(spell_unholy_frenzy)
{
  struct char_data *pet;
  struct affected_type af[2];
  int i, bonus, dur;

  if (!ch)
    return;

  pet = find_necromancer_pet(ch);
  if (!pet)
  {
    send_to_char(ch, "You have no summoned undead servant here to empower.\r\n");
    return;
  }

  affect_from_char(pet, SPELL_UNHOLY_FRENZY);

  bonus = MAX(5, (GET_LEVEL(ch) + spells_affects(ch)) / 4);
  dur = MAX(10, 10 + GET_LEVEL(ch) / 5);

  for (i = 0; i < 2; i++)
  {
    new_affect(&af[i]);
    af[i].spell = SPELL_UNHOLY_FRENZY;
    af[i].duration = dur;
  }

  af[0].location = APPLY_DAMROLL;
  af[0].modifier = bonus;
  SET_BIT_AR(af[0].bitvector, AFF_HASTE);
  SET_BIT_AR(af[0].bitvector, AFF_FURY);

  af[1].location = APPLY_HITROLL;
  af[1].modifier = bonus;
  SET_BIT_AR(af[1].bitvector, AFF_SANCTUARY);

  for (i = 0; i < 2; i++)
    affect_to_char(pet, &af[i]);

  act("$N erupts in violet necromantic flames, surging with unholy fury!",
      FALSE, ch, 0, pet, TO_CHAR);
  act("$N erupts in violet necromantic flames at $n's command!",
      FALSE, ch, 0, pet, TO_NOTVICT | ACT_CAT(BRIEF_AFFECTS_OTHER));
}

ASPELL(spell_dark_pact)
{
  struct char_data *pet;
  int hp_cost, mana_gain;

  if (!ch)
    return;

  pet = find_necromancer_pet(ch);
  if (!pet)
  {
    send_to_char(ch, "You have no summoned undead servant here to siphon.\r\n");
    return;
  }

  hp_cost = MAX(1, GET_MAX_HIT(pet) / 4);
  if (GET_HIT(pet) <= hp_cost + (GET_MAX_HIT(pet) / 10))
  {
    send_to_char(ch, "%s is too weakened to endure a dark pact right now.\r\n", GET_SHORT(pet));
    return;
  }

  GET_HIT(pet) -= hp_cost;
  mana_gain = MAX(100, (GET_MAX_MANA(ch) / 3) + spells_affects(ch) * 3);
  GET_MANA(ch) = MIN(GET_MAX_MANA(ch), GET_MANA(ch) + mana_gain);

  send_to_char(ch, "You siphon dark essence from %s (-%d pet HP), restoring %d mana!\r\n",
               GET_SHORT(pet), hp_cost, mana_gain);
  act("Shadowy wisps tear from $N and pour into $n!",
      FALSE, ch, 0, pet, TO_NOTVICT | ACT_CAT(BRIEF_AFFECTS_OTHER));
}

ASPELL(spell_corpse_explosion)
{
  struct char_data *tch, *next_tch;
  struct obj_data *item, *next_item;
  int dam, power, hits = 0;

  if (!ch || !obj)
    return;

  if (!IS_CORPSE(obj))
  {
    send_to_char(ch, "You can only detonate a corpse!\r\n");
    return;
  }

  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }

  /* Never destroy items inside the corpse; drop them safely onto the room floor */
  for (item = obj->contains; item; item = next_item)
  {
    next_item = item->next_content;
    obj_from_obj(item);
    obj_to_room(item, IN_ROOM(ch));
  }

  power = GET_LEVEL(ch) + (IS_NPC(ch) ? 0 : GET_RANK(ch)) +
          spells_damage(ch) + spells_affects(ch);
  dam = MAX(50, power * 8 + dice(10, MAX(10, GET_LEVEL(ch))));

  act("You channel dark energy into $p, detonating it in a shower of bone and shadow!",
      FALSE, ch, obj, 0, TO_CHAR);
  act("$n detonates $p in a violent blast of necrotic energy!",
      FALSE, ch, obj, 0, TO_ROOM | ACT_CAT(BRIEF_SPELLS_OTHER));

  extract_obj(obj);

  for (tch = world[IN_ROOM(ch)].people; tch; tch = next_tch)
  {
    next_tch = tch->next_in_room;
    if (tch == ch || !IS_NPC(tch))
      continue;
    if (AFF_FLAGGED(tch, AFF_CHARM) || MOB_FLAGGED(tch, MOB_NOKILL))
      continue;
    if (!ok_damage_shopkeeper(ch, tch))
      continue;

    damage(ch, tch, victim_savingthrow(tch, ch, SAVING_SPELL, SPELL_CORPSE_EXPLOSION, 0) ? (dam * 3) / 4 : dam,
           SPELL_CORPSE_EXPLOSION);
    hits++;
  }

  if (!hits)
    send_to_char(ch, "The necrotic blast dissipates without hitting any foes.\r\n");
}

ACMD(do_beckon)
{
  struct follow_type *f, *next_f;
  char arg[MAX_INPUT_LENGTH];
  int moved = 0, already_here = 0;

  if (IS_NPC(ch))
    return;

  one_argument(argument, arg);

  if (*arg && is_abbrev(arg, "dismiss"))
  {
    bool had_pet = FALSE;
    for (f = ch->followers; f; f = f->next)
      if (f->follower && IS_NPC(f->follower) && MOB_FLAGGED(f->follower, MOB_SUMMONED))
        had_pet = TRUE;

    if (!had_pet)
    {
      send_to_char(ch, "You have no summoned servant to dismiss.\r\n");
      return;
    }
    dismiss_necromancer_pets(ch, FALSE);
    send_to_char(ch, "You release your summoned servant back to the grave.\r\n");
    return;
  }

  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_NOMOB))
  {
    send_to_char(ch, "Your servant cannot enter this room.\r\n");
    return;
  }

  for (f = ch->followers; f; f = next_f)
  {
    struct char_data *pet = f->follower;
    next_f = f->next;

    if (!pet || !IS_NPC(pet) || !MOB_FLAGGED(pet, MOB_SUMMONED))
      continue;

    if (IN_ROOM(pet) == IN_ROOM(ch))
    {
      already_here++;
      continue;
    }

    if (FIGHTING(pet))
      stop_fighting(pet);

    act("$n vanishes in a swirl of dark mist to answer $N's call.",
        TRUE, pet, 0, ch, TO_ROOM | ACT_CAT(BRIEF_MOVEMENT));
    char_from_room(pet);
    char_to_room(pet, IN_ROOM(ch));
    act("$n steps out of the shadows beside $N.",
        TRUE, pet, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_MOVEMENT));
    act("You beckon into the shadows, and $n steps forth beside you.",
        FALSE, pet, 0, ch, TO_VICT);
    moved++;
  }

  if (!moved)
  {
    if (already_here)
      send_to_char(ch, "Your summoned servant is already right beside you.\r\n");
    else
      send_to_char(ch, "You have no summoned servant to beckon.\r\n");
  }
}