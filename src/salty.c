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
#include "fight.h"
#include "dg_scripts.h"
#include "salty.h"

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

/*
  Salty
  06 JAN 2019
*/
ACMD(do_stalk)
{
  char buf[MAX_INPUT_LENGTH];
  struct char_data *victim;
  int location;

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_STALK))
    return;

  one_argument(argument, buf);

  if (rand_number(0, 101) >= GET_SKILL(ch, SKILL_STALK))
  {
    check_improve(ch, SKILL_STALK, FALSE);
    return;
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

ACMD(do_identify)
{
  struct obj_data *obj;
  struct char_data *victim;
  int i, found;
  size_t len;
  char buf[1024];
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
    send_to_char(ch, "Name: %s\r\n", GET_NAME(victim));
    send_to_char(ch, "%s is %d years, %d months, %d days and %d hours old.\r\n",
                 GET_NAME(victim), age(victim)->year, age(victim)->month,
                 age(victim)->day, age(victim)->hours);
    send_to_char(ch, "Height %d cm, Weight %d pounds\r\n", GET_HEIGHT(victim), GET_WEIGHT(victim));
    send_to_char(ch, "Level: %d, Hits: %d, Mana: %d\r\n", GET_LEVEL(victim), GET_HIT(victim), GET_MANA(victim));
    send_to_char(ch, "AC: %d, Hitroll: %d, Damroll: %d\r\n", compute_armor_class(victim), GET_HITROLL(victim), GET_DAMROLL(victim));
    send_to_char(ch, "Str: %d, Int: %d, Wis: %d, Dex: %d, Con: %d, Luck: %d\r\n",
                 GET_STR(victim), GET_INT(victim),
                 GET_WIS(victim), GET_DEX(victim), GET_CON(victim), GET_LUCK(victim));
    return;
  }

  if (((obj = get_obj_in_list_vis(ch, arg, NULL, ch->carrying)) != NULL) || ((obj = get_obj_in_equip_vis(ch, arg, NULL, ch->equipment)) != NULL))
  {
    char bitbuf[1024];

    sprinttype(GET_OBJ_TYPE(obj), item_types, bitbuf, sizeof(bitbuf));
    send_to_char(ch, "You feel informed:\r\nObject '%s', Item type: %s, Item owner: %s\r\n",
                 obj->short_description, bitbuf, obj->owner ? obj->owner : "None");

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
      bitbuf[0] = '\0';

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
    act("$n becomes furious!", false, ch, 0, 0, TO_ROOM);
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
      act("$n calms down.", false, ch, 0, 0, TO_ROOM);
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
  if (IS_NPC(ch) || !PLR_FLAGGED(ch, PLR_RANK_RECALL))
  {
    send_to_char(ch, "You are not powerful enough to recall!\r\n");
    return;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_NORECALL))
  {
    send_to_char(ch, "You cannot recall from this room!\r\n");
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
ACMD(do_focus)
{
  struct char_data *new_victim;
  char buf[MAX_INPUT_LENGTH];
  one_argument(argument, buf);

  if (!(new_victim = get_char_vis(ch, buf, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "There is nobody to focus!\r\n");
    return;
  }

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
    if (FIGHTING(ch) && new_victim != FIGHTING(ch))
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

static bool is_obj_on_char(const struct obj_data *obj, const struct char_data *ch)
{
  while (obj->in_obj)
    obj = obj->in_obj;

  return (obj->carried_by == ch || obj->worn_by == ch);
}

static bool reclaim_single_obj(struct char_data *ch, struct obj_data *obj)
{
  if (obj->carried_by)
  {
    send_to_char(obj->carried_by, "Suddenly, %s disappears from your inventory!\r\n", GET_OBJ_SHORT(obj));
    obj_from_char(obj);
  }
  else if (obj->worn_by)
  {
    struct char_data *taken_from = obj->worn_by;
    send_to_char(taken_from, "Suddenly, %s disappears from your equipment!\r\n", GET_OBJ_SHORT(obj));
    unequip_char(taken_from, obj->worn_on);
  }
  else if (obj->in_obj)
  {
    if (obj->in_obj->carried_by != NULL)
      send_to_char(obj->in_obj->carried_by, "%s disappears from your %s!\r\n", GET_OBJ_SHORT(obj), GET_OBJ_SHORT(obj->in_obj));
    obj_from_obj(obj);
  }
  else if (IN_ROOM(obj) != NOWHERE)
  {
    send_to_room(IN_ROOM(obj), "%s disappears from the room!\r\n", GET_OBJ_SHORT(obj));
    obj_from_room(obj);
  }
  else
  {
    return FALSE;
  }

  obj_to_char(obj, ch);
  send_to_char(ch, "With a wave of your hand %s appears in your inventory!\r\n", GET_OBJ_SHORT(obj));
  return TRUE;
}

ACMD(do_reclaim)
{
  struct obj_data *i, *next_obj;
  char name[MAX_NAME_LENGTH + 1];
  char arg[MAX_INPUT_LENGTH];
  char *target = arg;
  int dotmode, num = 1;
  bool called = FALSE;

  if (IS_NPC(ch))
    return;

  one_argument(argument, arg);
  strlcpy(name, GET_PC_NAME(ch), sizeof(name));

  if (!*arg)
  {
    dotmode = FIND_ALL;
  }
  else
  {
    dotmode = find_all_dots(arg);
    if (dotmode == FIND_ALLDOT && !*arg)
    {
      send_to_char(ch, "Reclaim all of what?\r\n");
      return;
    }
    if (dotmode == FIND_INDIV)
    {
      num = get_number(&target);
      if (num <= 0 || !*target)
      {
        send_to_char(ch, "Reclaim what?\r\n");
        return;
      }
    }
  }

  for (i = object_list; i; i = next_obj)
  {
    next_obj = i->next;

    if (i->owner == NULL || strcmp(i->owner, name))
      continue;

    /* Skip anything already carried, worn, or inside a container on ch */
    if (is_obj_on_char(i, ch))
      continue;

    /* When reclaiming all, leave items inside containers owned by ch intact
     * (the owned container itself will be reclaimed). */
    if (dotmode == FIND_ALL && i->in_obj && GET_OBJ_OWNER(i->in_obj) && !strcmp(GET_OBJ_OWNER(i->in_obj), name))
      continue;

    if (dotmode != FIND_ALL && !isname(target, i->name))
      continue;

    if (dotmode == FIND_INDIV && --num > 0)
      continue;

    if (reclaim_single_obj(ch, i))
      called = TRUE;

    if (dotmode == FIND_INDIV)
      break;
  }

  if (!called)
  {
    if (dotmode == FIND_ALL)
      send_to_char(ch, "You tried to call your items, but nothing came!\r\n");
    else
      send_to_char(ch, "You couldn't find any '%s' to reclaim.\r\n", target);
  }
}
