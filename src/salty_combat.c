/**************************************************************************
 * File: salty_combat.c
 * Usage: Player combat skills, maneuvers, stances, skill improvement,
 *        damage reduction, critical hits, blocking, rescues, and weapon damage.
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
#include "shop.h"
#include "dg_scripts.h"
#include "mud_event.h"
#include "salty.h"

void assign_wait(struct char_data *ch)
{
  if (IS_NPC(ch))
    return;

  if (IS_AFFECTED(ch, AFF_HASTE) || IS_AFFECTED(ch, AFF_RANK_HASTE))
    GET_WAIT_STATE(ch) = PULSE_VIOLENCE;
  else
    GET_WAIT_STATE(ch) = PULSE_VIOLENCE * 2;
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
    act("$n notices $N lunging at $m!", FALSE, victim, 0, ch, TO_ROOM);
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
      act("$n plunges $s weapon into the back of $N, AGAIN!", false, ch, 0, victim, TO_ROOM);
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
    act("You notice $N rushing you!", FALSE, victim, 0, ch, TO_CHAR);
    act("$e notices you rushing $m!", FALSE, victim, 0, ch, TO_VICT);
    act("$n notices $N rushing $m!", FALSE, victim, 0, ch, TO_ROOM);
    hit(victim, ch, TYPE_UNDEFINED);
    return;
  }

  percent = rand_number(1, 101); /* 101% is a complete failure */
  prob = GET_SKILL(ch, SKILL_ASSAULT);

  act("$n charges toward $N and assaults $M!", false, ch, 0, victim, TO_ROOM);
  act("You charge toward $N and assault $M!", false, ch, 0, victim, TO_CHAR);
  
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

  /* Base rate of increase for spells, songs, and skills */
  if (sn > 0 && sn <= NUM_SPELLS)
    base = (spell_info[sn].violent ? 5 : 3) * MAX_SKILL(ch);
  else if (sn > ZERO_SONGS && sn <= ZERO_SONGS + NUM_SONGS)
    base = (spell_info[sn].routines == MAG_AFFECTS ? 3 : 5) * MAX_SKILL(ch);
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
    act("You try to headbutt $N but miss.  How embarassing!", false, ch, 0, victim, TO_CHAR | ACT_CAT(BRIEF_OWN_MISS));
    act("You evade a grab and $n misses $s headbutt.", false, ch, 0, victim, TO_VICT);
    act("$n tries to grab $N for a headbutt, but misses and hits the ground.", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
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
        act("You noticed the dazed look on $N's face and grin.", false, ch, 0, victim, TO_CHAR | ACT_CAT(BRIEF_OWN_PROCS));
        act("$n looks you square in the face and smiles...", false, ch, 0, victim, TO_VICT);
        act("$N looks dazed for a moment as $n studies $S face.", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
        act("You look at the spot between $N's eyes and headbutt it again!", false, ch, 0, victim, TO_CHAR | ACT_CAT(BRIEF_OWN_PROCS));
        act("BAMM!!!! What was the license plate of that truck?!", false, ch, 0, victim, TO_VICT);
        act("$n takes $N and crushes $M with $s head,...Blood Everywhere!!", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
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
  int chance = 0;
  bool acro = FALSE;

  if (!FIGHTING(ch) || !FIGHTING(victim) || !GET_SKILL(ch, SKILL_TUMBLE))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (IS_ROGUE(ch))
    chance = rand_number(GET_LUCK(ch), (GET_SKILL(ch, SKILL_TUMBLE) + GET_SKILL(ch, SKILL_ACROBATICS)));
  else if (IS_BARD(ch))
  {
    if (IS_AFFECTED(ch, AFF_WAR_DANCE))
      chance = rand_number(GET_LUCK(ch), (GET_SKILL(ch, SKILL_TUMBLE) + GET_SKILL(ch, SKILL_WAR_DANCE)));
    else
      chance = rand_number(GET_LUCK(ch), (GET_SKILL(ch, SKILL_TUMBLE)));
  }
  else
    chance = rand_number(GET_LUCK(ch), (GET_SKILL(ch, SKILL_TUMBLE)));

  if (percent > GET_SKILL(ch, SKILL_TUMBLE))
  {
    damage(ch, victim, 0, SKILL_TUMBLE);
    check_improve(ch, SKILL_TUMBLE, FALSE);
  }
  else
  {
    hit(ch, victim, SKILL_TUMBLE);
    check_improve(ch, SKILL_TUMBLE, TRUE);
    if (GET_SKILL(ch, SKILL_ACROBATICS) || IS_AFFECTED(ch, AFF_WAR_DANCE))
    {
      if (chance > 125 && FIGHTING(ch))
      {
        act("You follow up on your attack with a swift blow!", false, ch, 0, victim, TO_CHAR | ACT_CAT(BRIEF_OWN_PROCS));
        act("$n follows up with a swift blow!", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
        hit(ch, victim, SKILL_TUMBLE);
        acro = TRUE;
      }
      if (chance > 150 && FIGHTING(ch))
      {
        act("With $N still reeling, you unleash another furious attack!", false, ch, 0, victim, TO_CHAR | ACT_CAT(BRIEF_OWN_PROCS));
        act("With $N still reeling, $n unleashes another furious attack!", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
        hit(ch, victim, SKILL_TUMBLE);
        acro = TRUE;
      }
      if (chance > 175 && FIGHTING(ch))
      {
        act("...and another!", false, ch, 0, victim, TO_CHAR | ACT_CAT(BRIEF_OWN_PROCS));
        act("...and yet another!", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
        hit(ch, victim, SKILL_TUMBLE);
        acro = TRUE;
      }
      if (chance > 199 && FIGHTING(ch))
      {
        act("Chest heaving, you finish your amazing barrage with a thundering blow!", false, ch, 0, victim, TO_CHAR | ACT_CAT(BRIEF_OWN_PROCS));
        act("Chest heaving, $n finishes $s amazing barrage with a thundering blow!", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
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

    act("$n's taunt provokes you to anger!", FALSE, ch, 0, 0, TO_VICT);
    act("$N is provoked to anger and attacks you!", FALSE, ch, 0, tmp_ch, TO_CHAR);
    act("$n is provoked to anger by $N's taunt!", FALSE, tmp_ch, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_RESCUE_TAUNT));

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
    act("$n goes into a rage!", false, ch, 0, 0, TO_ROOM);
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
      act("$n calms down from raging and $s is totally exhausted!", false, ch, 0, 0, TO_ROOM);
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
struct combat_skill_def
{
  int skillnum;
  bool daze;
  int debuff_spell;
  int debuff_min_roll;
};

static const struct combat_skill_def lucky_strike_skills[] = {
  { SKILL_IMPALE, FALSE, 0, 0 },
  { SKILL_REND,   FALSE, 0, 0 },
  { SKILL_MINCE,  FALSE, 0, 0 },
  { SKILL_THRUST, FALSE, 0, 0 }
};

static const struct combat_skill_def unarmed_combat_skills[] = {
  { SKILL_TRIP,         TRUE,  0,                       0  },
  { SKILL_L_HOOK,       FALSE, 0,                       0  },
  { SKILL_R_HOOK,       FALSE, 0,                       0  },
  { SKILL_SUCKER_PUNCH, FALSE, 0,                       0  },
  { SKILL_UPPERCUT,     FALSE, 0,                       0  },
  { SKILL_HAYMAKER,     FALSE, SPELL_HAYMAKER_DEBUFF,   80 },
  { SKILL_CLOTHESLINE,  FALSE, SPELL_PALMSTRIKE_DEBUFF, 80 },
  { SKILL_PILEDRIVER,   TRUE,  0,                       0  },
  { SKILL_CHOP,         FALSE, 0,                       0  },
  { SKILL_PALM_STRIKE,  TRUE,  SPELL_PALMSTRIKE_DEBUFF, 90 },
  { SKILL_ELBOW,        FALSE, 0,                       0  },
  { SKILL_ROUNDHOUSE,   TRUE,  0,                       0  },
  { SKILL_KNEE,         FALSE, 0,                       0  }
};

static void perform_combat_skill(struct char_data *ch, struct char_data *victim,
                                 const struct combat_skill_def *def)
{
  int prob = GET_SKILL(ch, def->skillnum);
  int percent;

  if (IS_NPC(ch) || !prob || !FIGHTING(ch) || !FIGHTING(victim))
    return;
  if (GET_POS(victim) <= POS_DEAD)
    return;

  percent = rand_number(1, 101);
  if (percent > prob)
  {
    check_improve(ch, def->skillnum, FALSE);
    return;
  }

  check_improve(ch, def->skillnum, TRUE);
  hit(ch, victim, def->skillnum);

  if (GET_POS(victim) <= POS_DEAD)
    return;

  if (def->daze && !AFF_FLAGGED(victim, AFF_DAZED) && !MOB_FLAGGED(victim, MOB_NO_DAZE))
    SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);

  if (def->debuff_spell > 0 && percent > def->debuff_min_roll)
  {
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[def->debuff_spell].name);
      return;
    }
    mag_affects(GET_LEVEL(ch) + prob, ch, victim, def->debuff_spell, SAVING_PARA);
  }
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
    int idx = rand_number(0, (int)(sizeof(lucky_strike_skills) / sizeof(lucky_strike_skills[0])) - 1);
    perform_combat_skill(ch, victim, &lucky_strike_skills[idx]);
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
    int count = (int)(sizeof(unarmed_combat_skills) / sizeof(unarmed_combat_skills[0]));
    int roll = rand_number(0, count);

    if (roll == 0)
      kick_combat(ch, victim);
    else
      perform_combat_skill(ch, victim, &unarmed_combat_skills[roll - 1]);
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
  else if (IS_WIZARD(ch) || IS_NECROMANCER(ch))
    stat += GET_INT(ch);
  else if (IS_PRIEST(ch))
    stat += GET_WIS(ch);

  /* Get the skill bonus */
  skl += GET_SKILL(ch, skillnum) + combat_power(ch);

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
  case SKILL_RIPOSTE:
    dam_mult = 1;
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
    else if (IS_BARD(ch) && IS_AFFECTED(ch, AFF_WAR_DANCE))
      dam_mult = bonus / 5;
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
    act("$n tries to storm the room with sword and shield, but fails!", TRUE, ch, 0, NULL, TO_ROOM);
    check_improve(ch, SKILL_RAMPAGE, FALSE);
    return;
  }
  else
  {
    act("You explode into a storm of sword and shield!", FALSE, ch, 0, NULL, TO_CHAR);
    act("$n goes on an aboslute rampage!", TRUE, ch, 0, NULL, TO_ROOM);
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
    act("$n tries to do a spin kick but slips and falls to the ground!", TRUE, ch, 0, NULL, TO_ROOM);
    check_improve(ch, SKILL_SPIN_KICK, FALSE);
    return;
  }
  else
  {
    act("You execute a beautiful spin kick!", FALSE, ch, 0, NULL, TO_CHAR);
    act("$n executes a beautiful spin kick!", TRUE, ch, 0, NULL, TO_ROOM);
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
    act("$n tries to kick dirt in $N's eyes, but slips and falls to the ground!", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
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
        act("$N is temporarily blinded.", TRUE, ch, 0, victim, TO_ROOM);
        act("You kick dirt in $N's face!", FALSE, ch, 0, victim, TO_CHAR);
        act("Your dirt kick temporarily blinds $N.", FALSE, ch, 0, victim, TO_CHAR);
      }
      else
      {
        damage(ch, victim, rand_number(1, GET_LEVEL(ch)), TYPE_UNDEFINED);
        act("You kick dirt in $N's eyes!", FALSE, ch, 0, victim, TO_CHAR);
        act("$n kicks dirt in $N's eyes!", TRUE, ch, 0, victim, TO_ROOM);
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
  act("$n heroically rescues $N!", FALSE, ch, 0, vict, TO_NOTVICT | ACT_CAT(BRIEF_RESCUE_TAUNT));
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
  act("$n heroically rescues $N!", FALSE, ch, 0, vict, TO_NOTVICT | ACT_CAT(BRIEF_RESCUE_TAUNT));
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
      act("$n rips out $N's entrails, blood and guts everywhere!", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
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

    if (GET_SKILL(victim, SKILL_DAMAGE_REDUCTION) > 0)
    {
      if (GET_SKILL(victim, SKILL_DAMAGE_REDUCTION) >= rand_number(1, 101))
      {
        int con = GET_CON(victim);
        if (con > 20)
          dr += MIN(con - 20, 5);
        check_improve(victim, SKILL_DAMAGE_REDUCTION, TRUE);
      }
      else
        check_improve(victim, SKILL_DAMAGE_REDUCTION, FALSE);
    }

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
  int level = GET_SKILL(ch, SKILL_SCORN) + spells_affects(ch) + GET_LUCK(ch) + combat_power(ch);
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
  if (!ch || !FIGHTING(ch))
    return;

  if (!IS_BARD(ch))
  {
    if (!BRIEF_FLAGGED(ch, BRIEF_OWN_PROCS))
      send_to_char(ch, "Your courage is boosted by a rallying cry!\r\n");
    hit(ch, FIGHTING(ch), TYPE_UNDEFINED);
  }
  else
  {
    if (!BRIEF_FLAGGED(ch, BRIEF_OWN_PROCS))
      send_to_char(ch, "You charge forward while screaming a rallying cry!\r\n");
    do
    {
      if (rc_num_attack > 0)
      {
        if (!FIGHTING(ch))
          break;
        hit(ch, FIGHTING(ch), TYPE_UNDEFINED);
        rc_num_attack--;
      }
      if (rc_dw_num_att > 0)
      {
        if (!FIGHTING(ch))
          break;
        hit(ch, FIGHTING(ch), SKILL_DUAL_WIELD);
        rc_dw_num_att--;
      }
      if (rc_sh_num_att > 0)
      {
        if (!FIGHTING(ch))
          break;
        hit(ch, FIGHTING(ch), SKILL_SHIELD_MASTER);
        rc_sh_num_att--;
      }
      if (rc_unarmed_num_att > 0)
      {
        if (!FIGHTING(ch))
          break;
        hit(ch, FIGHTING(ch), SKILL_UNARMED_COMBAT);
        rc_unarmed_num_att--;
      }
    } while (FIGHTING(ch) && (rc_num_attack > 0 || rc_dw_num_att > 0 || rc_sh_num_att > 0 || rc_unarmed_num_att > 0));
  }
  stop_rally_cry(ch);
  return;
}
int pierce_weapon(struct char_data *ch)
{
  struct obj_data *weap;

  if (IS_NPC(ch) || !(weap = GET_EQ(ch, WEAR_WIELD)))
    return 0;

  switch (GET_OBJ_VAL(weap, 3) + TYPE_HIT)
  {
  case TYPE_PECK:
  case TYPE_STING:
  case TYPE_BITE:
  case TYPE_PIERCE:
  case TYPE_STAB:
  case TYPE_THRUST:
  case TYPE_SPIKE:
    return 1;
  default:
    return 0;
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
  act("$n cleaves into $N with a mighty blow!", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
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
  act("$n cleaves into $N with a mighty blow!", false, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SKILLS_OTHER));
  act("$n cleaves into you with a mighty blow!", false, ch, 0, victim, TO_VICT);

  hit(ch, victim, TYPE_UNDEFINED);
}
int get_weapon_damage(struct char_data *ch)
{
  struct obj_data *weap = GET_EQ(ch, WEAR_WIELD) ? GET_EQ(ch, WEAR_WIELD) : GET_EQ(ch, WEAR_OFFHAND);
  int wdam = weap ? dice(GET_OBJ_VAL(weap, 1), GET_OBJ_VAL(weap, 2))
                  : dice(GET_INT(ch), GET_INT(ch) / 5);

  wdam += GET_DAMROLL(ch);
  wdam += IS_NPC(ch) ? ch->mob_specials.mob_mult : combat_power(ch);
  return wdam;
}

/**************************************************************************
 * Core Offensive & Combat Commands (merged from act.offensive.c & salty.c)
 **************************************************************************/

/* main engine for assist mechanic */
void perform_assist(struct char_data *ch, struct char_data *helpee)
{
  struct char_data *opponent = NULL;

  if (!ch)
    return;

  /* hit same opponent as person you are helping */
  if (FIGHTING(helpee))
    opponent = FIGHTING(helpee);
  else
    for (opponent = world[IN_ROOM(ch)].people;
         opponent && (FIGHTING(opponent) != helpee);
         opponent = opponent->next_in_room)
      ;

  if (!opponent)
    act("But nobody is fighting $N!", FALSE, ch, 0, helpee, TO_CHAR);
  /* prevent accidental pkill */
  else if (!CONFIG_PK_ALLOWED && !IS_NPC(opponent))
    send_to_char(ch, "You cannot kill other players.\r\n");
  else
  {
    send_to_char(ch, "You join the fight!\r\n");
    act("$N assists you!", 0, helpee, 0, ch, TO_CHAR);
    act("$n assists $N.", FALSE, ch, 0, helpee, TO_NOTVICT);
    set_fighting(ch, opponent);
  }
}

ACMD(do_assist)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *helpee;

  if (FIGHTING(ch))
  {
    send_to_char(ch, "You're already fighting!  How can you assist someone else?\r\n");
    return;
  }
  one_argument(argument, arg);

  if (!*arg)
    send_to_char(ch, "Whom do you wish to assist?\r\n");
  else if (!(helpee = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
    send_to_char(ch, "%s", CONFIG_NOPERSON);
  else if (helpee == ch)
    send_to_char(ch, "You can't help yourself any more than this!\r\n");
  else
    perform_assist(ch, helpee);
}

ACMD(do_hit)
{
  char arg[MAX_INPUT_LENGTH];
  char buf[MAX_INPUT_LENGTH];
  struct char_data *vict;
  struct obj_data *wpn;

  one_argument(argument, arg);

  if (!*arg)
    send_to_char(ch, "Hit who?\r\n");
  else if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
    send_to_char(ch, "That player is not here.\r\n");
  else if (vict == ch)
  {
    send_to_char(ch, "You hit yourself...OUCH!.\r\n");
    act("$n hits $mself, and says OUCH!", FALSE, ch, 0, vict, TO_ROOM);
  }
  else if (AFF_FLAGGED(ch, AFF_CHARM) && (ch->master == vict))
    act("$N is just such a good friend, you simply can't hit $M.", FALSE, ch, 0, vict, TO_CHAR);
  else
  {
    if (!CONFIG_PK_ALLOWED && !IS_NPC(vict) && !IS_NPC(ch))
      return;
    /* PVE Priority, Salty 05 JAN 2019 */
    if ((GET_POS(ch) == POS_STANDING) && (vict != FIGHTING(ch)))
    {
      if (GET_EQ(ch, WEAR_WIELD))
      {
        wpn = GET_EQ(ch, WEAR_WIELD);
        if (wpn->action_description)
        {
          snprintf(buf, sizeof(buf), "%s's %s", GET_NAME(ch), wpn->action_description);
          act(buf, false, ch, 0, 0, TO_ROOM);
          snprintf(buf, sizeof(buf), "Your %s", wpn->action_description);
          act(buf, false, ch, 0, 0, TO_CHAR);
        }
      }

      if (GET_DEX(ch) > GET_DEX(vict) || (GET_DEX(ch) == GET_DEX(vict) && rand_number(1, 2) == 1))
        hit(ch, vict, TYPE_UNDEFINED);
      else
        hit(vict, ch, TYPE_UNDEFINED);

      GET_WAIT_STATE(ch) = PULSE_VIOLENCE;
    }
    else
      send_to_char(ch, "You're fighting the best you can!\r\n");
  }
}

ACMD(do_kill)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *vict;

  if (GET_LEVEL(ch) < LVL_GRGOD || IS_NPC(ch) || !PRF_FLAGGED(ch, PRF_NOHASSLE))
  {
    do_hit(ch, argument, cmd, subcmd);
    return;
  }
  one_argument(argument, arg);

  if (!*arg)
  {
    send_to_char(ch, "Kill who?\r\n");
  }
  else
  {
    if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
      send_to_char(ch, "That player is not here.\r\n");
    else if (ch == vict)
      send_to_char(ch, "Your mother would be so sad.. :(\r\n");
    else
    {
      act("You chop $M to pieces!  Ah!  The blood!", FALSE, ch, 0, vict, TO_CHAR);
      act("$N chops you to pieces!", FALSE, vict, 0, ch, TO_CHAR);
      act("$n brutally slays $N!", FALSE, ch, 0, vict, TO_NOTVICT);
      raw_kill(vict, ch);
    }
  }
}

ACMD(do_order)
{
  char name[MAX_INPUT_LENGTH], message[MAX_INPUT_LENGTH];
  bool found = FALSE;
  struct char_data *vict;
  struct follow_type *k;

  half_chop(argument, name, message);

  if (!*name || !*message)
    send_to_char(ch, "Order who to do what?\r\n");
  else if (!(vict = get_char_vis(ch, name, NULL, FIND_CHAR_ROOM)) &&
           !is_abbrev(name, "followers") && str_cmp(name, "all"))
    send_to_char(ch, "That person isn't here.\r\n");
  else if (ch == vict)
    send_to_char(ch, "You obviously suffer from skitzofrenia.\r\n");
  else
  {
    if (AFF_FLAGGED(ch, AFF_CHARM))
    {
      send_to_char(ch, "Your superior would not aprove of you giving orders.\r\n");
      return;
    }
    if (vict)
    {
      char buf[MAX_INPUT_LENGTH + 64];

      snprintf(buf, sizeof(buf), "$N orders you to '%s'", message);
      act(buf, FALSE, vict, 0, ch, TO_CHAR);
      act("$n gives $N an order.", FALSE, ch, 0, vict, TO_ROOM);

      if ((vict->master != ch) || !AFF_FLAGGED(vict, AFF_CHARM))
        act("$n has an indifferent look.", FALSE, vict, 0, 0, TO_ROOM);
      else
      {
        send_to_char(ch, "%s", CONFIG_OK);
        command_interpreter(vict, message);
      }
    }
    else
    { /* This is order "followers" */
      char buf[MAX_INPUT_LENGTH + 64];

      snprintf(buf, sizeof(buf), "$n issues the order '%s'.", message);
      act(buf, FALSE, ch, 0, 0, TO_ROOM);

      for (k = ch->followers; k; k = k->next)
      {
        if (IN_ROOM(ch) == IN_ROOM(k->follower))
          if (AFF_FLAGGED(k->follower, AFF_CHARM))
          {
            found = TRUE;
            command_interpreter(k->follower, message);
          }
      }
      if (found)
        send_to_char(ch, "%s", CONFIG_OK);
      else
        send_to_char(ch, "Nobody here is a loyal subject of yours!\r\n");
    }
  }
}

ACMD(do_flee)
{
  int i, attempt, loss;
  struct char_data *was_fighting;
  struct char_data *tmp_kn, *next_tmp_kn;

  if (GET_POS(ch) < POS_FIGHTING)
  {
    send_to_char(ch, "You are in pretty bad shape, unable to flee!\r\n");
    return;
  }
  if (IS_NPC(ch) && GET_MOVE(ch) < 10)
  {
    send_to_char(ch, "You are exhausted!\r\n");
    return;
  }
  for (i = 0; i < 6; i++)
  {
    attempt = rand_number(0, DIR_COUNT - 1); /* Select a random direction */
    if (CAN_GO(ch, attempt) &&
        !ROOM_FLAGGED(EXIT(ch, attempt)->to_room, ROOM_DEATH))
    {
      act("$n panics, and attempts to flee!", TRUE, ch, 0, 0, TO_ROOM);
      was_fighting = FIGHTING(ch);

      if (IS_NPC(ch))
      {
        for (tmp_kn = world[IN_ROOM(ch)].people; tmp_kn; tmp_kn = next_tmp_kn)
        {
          next_tmp_kn = tmp_kn->next_in_room;

          if (tmp_kn == ch)
            continue;
          if (IS_NPC(tmp_kn))
            continue;
          if (!GET_SKILL(tmp_kn, SKILL_SHIELD_BLOCK))
            continue;
          if (!IS_KNIGHT(tmp_kn))
            continue;
          if (FIGHTING(tmp_kn) != ch)
            continue;
          if (check_block(tmp_kn, ch))
            return;
        }
      }
      if (!IS_NPC(ch))
      {
        if (FIGHTING(ch) && MOB_FLAGGED(FIGHTING(ch), MOB_BLOCK))
        {
          act("$N tried to flee, but $n blocked $S way!", false, FIGHTING(ch), 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_RESCUE_TAUNT));
          act("You tried to flee, but $N blocked your way!", false, ch, 0, FIGHTING(ch), TO_CHAR);
          act("$N tried to flee, and you blocked $S way!", false, FIGHTING(ch), 0, ch, TO_CHAR);
          return;
        }
        if (do_simple_move(ch, attempt, TRUE))
        {
          send_to_char(ch, "You flee head over heels.\r\n");
          if (was_fighting && !IS_NPC(ch))
          {
            loss = GET_MAX_HIT(was_fighting) - GET_HIT(was_fighting);
            loss *= GET_LEVEL(was_fighting);
            gain_exp(ch, -loss);
          }
          if (FIGHTING(ch))
            stop_fighting(ch);
          if (was_fighting && ch == FIGHTING(was_fighting))
            stop_fighting(was_fighting);
        }
        else
        {
          act("$n tries to flee, but can't!", TRUE, ch, 0, 0, TO_ROOM);
        }
      }
      return;
    }
  }
  send_to_char(ch, "PANIC!  You couldn't escape!\r\n");
}

EVENTFUNC(event_whirlwind)
{
  struct char_data *ch, *tch, *next_tch;
  struct mud_event_data *pMudEvent;

  if (event_obj == NULL)
    return 0;

  pMudEvent = (struct mud_event_data *)event_obj;
  ch = (struct char_data *)pMudEvent->pStruct;

  send_to_char(ch, "You deliver a vicious WHIRLWIND!!!\n\r");
  for (tch = world[IN_ROOM(ch)].people; tch != NULL; tch = next_tch)
  {
    next_tch = tch->next_in_room;
    if (ch != tch && IS_NPC(tch))
      hit(ch, tch, SKILL_WHIRLWIND);
  }
  if (GET_POS(ch) != POS_FIGHTING)
  {
    send_to_char(ch, "You must be fighting in order to whirlwind!\n\r");
    return 0;
  }

  if (GET_SKILL(ch, SKILL_WHIRLWIND) < rand_number(1, 101))
  {
    send_to_char(ch, "You stop spinning.\r\n");
    return 0;
  }
  else
    return 1.5 * PASSES_PER_SEC;
}

ACMD(do_whirlwind)
{
  int prob, percent, atk;
  struct char_data *tch, *next_tch;
  struct obj_data *wielded = GET_EQ(ch, WEAR_WIELD);

  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_WHIRLWIND))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }

  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
  {
    send_to_char(ch, "This room just has such a peaceful, easy feeling...\r\n");
    return;
  }

  if (GET_POS(ch) < POS_FIGHTING)
  {
    send_to_char(ch, "You must be on your feet to perform a whirlwind.\r\n");
    return;
  }

  if (!wielded)
  {
    send_to_char(ch, "You need to wield a weapon to make this a success.\n\r");
    return;
  }

  send_to_char(ch, "You begin to whirl rapidly around the room.\r\n");
  act("$n begins to whirl around the room rapidly!!", FALSE, ch, 0, 0, TO_ROOM | ACT_CAT(BRIEF_SKILLS_OTHER));

  for (tch = world[IN_ROOM(ch)].people; tch; tch = next_tch)
  {
    next_tch = tch->next_in_room;

    if (tch == ch)
      continue;
    if (!IS_NPC(tch) && GET_LEVEL(tch) >= LVL_IMMORT)
      continue;
    if (!CONFIG_PK_ALLOWED && !IS_NPC(ch) && !IS_NPC(tch))
      continue;
    if (!IS_NPC(ch) && IS_NPC(tch) && AFF_FLAGGED(tch, AFF_CHARM))
      continue;
    hit(ch, tch, SKILL_WHIRLWIND);

    if (IN_ROOM(ch) != IN_ROOM(tch) || GET_POS(tch) <= POS_DEAD)
      continue;

    prob = GET_SKILL(ch, SKILL_WHIRLWIND);
    atk = (prob / 25) + rand_number(0, 3);
    percent = rand_number(1, 101);

    if (prob >= percent)
    {
      send_to_char(ch, "You whirl about %s, enabling you to strike %d times!\n\r", GET_NAME(tch), atk);
      for (int i = 0; i < atk && IN_ROOM(ch) == IN_ROOM(tch) && GET_POS(tch) > POS_DEAD; i++)
        hit(ch, tch, SKILL_WHIRLWIND);
      check_improve(ch, SKILL_WHIRLWIND, TRUE);
    }
    else
      check_improve(ch, SKILL_WHIRLWIND, FALSE);
  }
  assign_wait(ch);
}

ACMD(do_bandage)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *vict;
  int percent, prob;

  if (!GET_SKILL(ch, SKILL_BANDAGE))
  {
    send_to_char(ch, "You are unskilled in the art of bandaging.\r\n");
    return;
  }

  if (GET_POS(ch) != POS_STANDING)
  {
    send_to_char(ch, "You are not in a proper position for that!\r\n");
    return;
  }

  one_argument(argument, arg);

  if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "Who do you want to bandage?\r\n");
    return;
  }

  if (GET_HIT(vict) >= 0)
  {
    send_to_char(ch, "You can only bandage someone who is close to death.\r\n");
    return;
  }

  assign_wait(ch);
  percent = rand_number(1, 101); /* 101% is a complete failure */
  prob = GET_SKILL(ch, SKILL_BANDAGE);

  if (percent <= prob)
  {
    act("Your attempt to bandage fails.", FALSE, ch, 0, 0, TO_CHAR);
    act("$n tries to bandage $N, but fails miserably.", TRUE, ch,
        0, vict, TO_NOTVICT | ACT_CAT(BRIEF_HEALS_OTHER));
    damage(vict, vict, 2, TYPE_SUFFERING);
    check_improve(ch, SKILL_BANDAGE, FALSE);
    return;
  }

  act("You successfully bandage $N.", FALSE, ch, 0, vict, TO_CHAR);
  act("$n bandages $N, who looks a bit better now.", TRUE, ch, 0,
      vict, TO_NOTVICT | ACT_CAT(BRIEF_HEALS_OTHER));
  act("Someone bandages you, and you feel a bit better now.",
      FALSE, ch, 0, vict, TO_VICT);
  check_improve(ch, SKILL_BANDAGE, TRUE);
  GET_HIT(vict) = 0;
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
      act("$n switches $s focus to $N.", FALSE, ch, NULL, new_victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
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
        act("$n switches $s focus to $N.", FALSE, ch, NULL, new_victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
        FIGHTING(new_victim) = ch;
        FIGHTING(ch) = new_victim;
        hit(ch, new_victim, TYPE_UNDEFINED);
        set_fighting(ch, new_victim);
      }
      else
      {
        send_to_char(ch, "You fail to switch your focus to %s!\r\n", GET_SHORT(new_victim));
        act("$n fails to switch $s focus to $N.", FALSE, ch, NULL, new_victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
      }
      assign_wait(ch);
    }
  }
}

