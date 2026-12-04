/**************************************************************************
 * File: salty_magic.c
 * Usage: Custom magic, bard songs/rituals, priest shepherd, knight bolster,
 *        wizard blasts, and spell critical/twinning/tripling/leech procs.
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
#include "screen.h"
#include "fight.h"
#include "mud_event.h"
#include "dg_scripts.h"
#include "salty.h"

#define SINFO spell_info[spellnum]

static int spell_manacost(struct char_data *ch, int spellnum)
{
  return MAX(SINFO.mana_max - (SINFO.mana_change * (GET_LEVEL(ch) - SINFO.min_level[(int)GET_CLASS(ch)])), SINFO.mana_min);
}

/* Return spell number if a char is affected by a spell (SPELL_XXX), FALSE indicates
 * not affected. */
int spell_type(struct char_data *ch, int type)
{
  struct affected_type *hjp;

  for (hjp = ch->affected; hjp; hjp = hjp->next)
    if (hjp->spell == type)
      return type;

  return FALSE;
}

/* Bard Chant & Dance */

ACMD(do_chant)
{
  if (IS_NPC(ch))
    return;

  send_to_char(ch, "This skill is being reworked.\r\n");
  send_to_char(ch, "harmony has been moved to the song: suite of seraphim\r\n");
  send_to_char(ch, "dissonance has been moved to the song: dirge of devils\r\n");
}

ACMD(do_dance)
{
  struct char_data *groupie;
  struct affected_type *af, *next_af;
  char arg[MAX_INPUT_LENGTH];

  if (IS_NPC(ch))
    return;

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
    if (AFF_FLAGGED(ch, AFF_WAR_DANCE))
    {
      act("You are already dancing the war dance.", TRUE, ch, 0, 0, TO_CHAR);
      return;
    }
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_SLOW_DANCE);
    SET_BIT_AR(AFF_FLAGS(ch), AFF_WAR_DANCE);
    send_to_char(ch, "You begin the dance of war!\n\r");
    save_char(ch);
  }
  else if (!str_cmp("slow", arg))
  {
    if (!GET_SKILL(ch, SKILL_SLOW_DANCE))
    {
      send_to_char(ch, "You don't know how to do the slow dance.");
      return;
    }
    if (AFF_FLAGGED(ch, AFF_SLOW_DANCE))
    {
      act("You are already dancing the slow dance.", TRUE, ch, 0, 0, TO_CHAR);
      return;
    }
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_WAR_DANCE);
    SET_BIT_AR(AFF_FLAGS(ch), AFF_SLOW_DANCE);
    send_to_char(ch, "You begin dancing the slow dance!\n\r");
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
        for (af = groupie->affected; af; af = next_af)
        {
          next_af = af->next;
          if (af->spell == SPELL_BARD_DANCE_S || af->spell == SPELL_BARD_DANCE_W)
            affect_remove(groupie, af);
        }
        if (!IS_NPC(groupie))
        {
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_SLOW_DANCE);
          REMOVE_BIT_AR(AFF_FLAGS(groupie), AFF_WAR_DANCE);
        }
      }
      remove_iterator(&Iterator);
    }
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_SLOW_DANCE);
    REMOVE_BIT_AR(AFF_FLAGS(ch), AFF_WAR_DANCE);
    send_to_char(ch, "You stop dancing.\n\r");
    act("$n is no longer dancing.", TRUE, ch, 0, 0, TO_ROOM | ACT_CAT(BRIEF_SONGS));
    save_char(ch);
  }
}

/* Bard Battle Ritual */

ACMD(do_ritual)
{
  int cost = 100;
  int prob = GET_SKILL(ch, SKILL_BARD_RITUAL);

  if (IS_NPC(ch) || !prob)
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
  if (rand_number(1, 101) > prob)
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

  act("You begin the battle ritual!", FALSE, ch, 0, NULL, TO_CHAR);
  act("$n begins an ancient skaldic ritual!", FALSE, ch, 0, 0, TO_ROOM | ACT_CAT(BRIEF_SONGS));

  GET_MANA(ch) -= cost;
  NEW_EVENT(eRITUAL, ch, NULL, 3 * PASSES_PER_SEC);
  assign_wait(ch);
}

EVENTFUNC(event_ritual)
{
  struct char_data *ch, *tch;
  struct mud_event_data *pMudEvent;
  struct affected_type af;
  int cost = 100;
  int prob;

  if (event_obj == NULL)
    return 0;

  pMudEvent = (struct mud_event_data *)event_obj;
  ch = (struct char_data *)pMudEvent->pStruct;
  prob = GET_SKILL(ch, SKILL_BARD_RITUAL);
  GET_MANA(ch) -= cost;

  if (GET_POS(ch) != POS_FIGHTING)
  {
    send_to_char(ch, "The battle is over, no need for the ritual!\n\r");
    act("$n stops $s ritual as combat ends.", FALSE, ch, 0, NULL, TO_ROOM | ACT_CAT(BRIEF_SONGS));
    return 0;
  }
  if (GET_MANA(ch) < cost)
  {
    send_to_char(ch, "You are exhausted from performing the ritual.\n\r");
    act("$n suddenly stops the ritual due to exhaustion.", FALSE, ch, 0, NULL, TO_ROOM | ACT_CAT(BRIEF_SONGS));
    return 0;
  }

  if (rand_number(1, 101) > prob)
  {
    send_to_char(ch, "You lost your place, you must restart the ritual.\r\n");
    act("$n seems to have lost $s place in the ritual.", FALSE, ch, 0, NULL, TO_ROOM | ACT_CAT(BRIEF_SONGS));
    check_improve(ch, SKILL_BARD_RITUAL, FALSE);
    return 0;
  }

  act("You continue performing the ancient skaldic battle ritual!", FALSE, ch, 0, NULL, TO_CHAR);

  for (tch = world[IN_ROOM(ch)].people; tch != NULL; tch = tch->next_in_room)
  {
    if (!IS_NPC(tch) && !IS_AFFECTED(tch, AFF_RITUAL))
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
  check_improve(ch, SKILL_BARD_RITUAL, TRUE);
  return 7 * PASSES_PER_SEC;
}

/* Knight Bolster Allies */

ACMD(do_bolster)
{
  int cost = 100;
  int prob = GET_SKILL(ch, SKILL_BOLSTER_ALLIES);

  if (IS_NPC(ch) || !prob)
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
  if (rand_number(1, 101) > prob)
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

  act("You begin bolstering your allies!", FALSE, ch, 0, NULL, TO_CHAR);
  act("$n begins bolstering $s allies!", FALSE, ch, 0, 0, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));

  GET_MANA(ch) -= cost;
  NEW_EVENT(eBOLSTER, ch, NULL, 3 * PASSES_PER_SEC);
  assign_wait(ch);
}

EVENTFUNC(event_bolster)
{
  struct char_data *ch, *tch;
  struct mud_event_data *pMudEvent;
  struct affected_type af;
  int cost = 100;
  int prob;

  if (event_obj == NULL)
    return 0;

  pMudEvent = (struct mud_event_data *)event_obj;
  ch = (struct char_data *)pMudEvent->pStruct;
  prob = GET_SKILL(ch, SKILL_BOLSTER_ALLIES);
  GET_MANA(ch) -= cost;

  if (GET_POS(ch) != POS_FIGHTING)
  {
    send_to_char(ch, "The battle is over, no need to bolster your allies!\n\r");
    act("$n stops bolstering $s allies as combat ends.", FALSE, ch, 0, NULL, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
    return 0;
  }
  if (GET_MANA(ch) < cost)
  {
    send_to_char(ch, "You are mentally exhausted from bolstering your allies.\n\r");
    act("$n suddenly stops bolstering $s allies due to mental exhaustion.", FALSE, ch, 0, NULL, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
    return 0;
  }

  if (rand_number(1, 101) > prob)
  {
    send_to_char(ch, "In the heat of battle you forget to bolster your allies.\r\n");
    act("Intently focused on the battle at hand, $n forgets to bolster $s allies.", FALSE, ch, 0, NULL, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
    check_improve(ch, SKILL_BOLSTER_ALLIES, FALSE);
    return 0;
  }

  act("You continue bolstering your allies!", FALSE, ch, 0, NULL, TO_CHAR);

  for (tch = world[IN_ROOM(ch)].people; tch != NULL; tch = tch->next_in_room)
  {
    if (!IS_NPC(tch) && tch != ch && !IS_AFFECTED(tch, AFF_BOLSTER_ALLY))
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
  check_improve(ch, SKILL_BOLSTER_ALLIES, TRUE);
  return 7 * PASSES_PER_SEC;
}

/* Priest Shepherd */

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

  if (!IS_SET(spell_info[spell].routines, MAG_POINTS) ||
      spell == SPELL_BARD_HEAL || spell == SPELL_BARD_HEAL2 || spell == SPELL_BARD_HEAL3)
  {
    send_to_char(ch, "You may only shepherd your flock with healing spells.\r\n");
    return;
  }

  send_to_char(ch, "You begin shepherding your flock with %s.\r\n", spell_info[spell].name);
  GET_SHEPHERD(ch) = spell;
  save_char(ch);
}

void check_priest_shepherd(struct char_data *ch)
{
  struct char_data *groupie;
  struct iterator_data Iterator;
  int spellnum, mana, percent;

  if (IS_NPC(ch) || !IS_PRIEST(ch))
    return;
  if (!GET_SKILL(ch, SKILL_SHEPHERD))
    return;

  spellnum = GET_SHEPHERD(ch);
  if (spellnum <= 0)
    return;

  mana = spell_manacost(ch, spellnum);
  if (mana > GET_MANA(ch))
    return;

  if (!GROUP(ch) || !GROUP(ch)->members || !GROUP(ch)->members->iSize)
    return;

  groupie = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
  for (; groupie; groupie = next_in_list(&Iterator))
  {
    if (IS_NPC(groupie) || GET_MAX_HIT(groupie) <= 0)
      continue;

    percent = (GET_HIT(groupie) * 100) / GET_MAX_HIT(groupie);
    if (GET_SKILL(ch, SKILL_SHEPHERD) + GET_LUCK(ch) >= rand_number(1, 100))
    {
      if (percent <= 35 && cast_spell(ch, groupie, NULL, spellnum))
      {
        int wait = PULSE_CASTING;

        if (IS_AFFECTED(ch, AFF_QUICKCAST) || AFF_FLAGGED(ch, AFF_RANK_QUICKCAST))
          wait /= 2;
        if (IS_AFFECTED(ch, AFF_HASTE) || IS_AFFECTED(ch, AFF_RANK_HASTE))
          wait /= 2;

        GET_WAIT_STATE(ch) = wait;

        if (mana > 0)
          GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - mana));
        send_to_char(ch, "\r\n");
      }
      check_improve(ch, SKILL_SHEPHERD, TRUE);
    }
    else
      check_improve(ch, SKILL_SHEPHERD, FALSE);
  }
  remove_iterator(&Iterator);
}

/* Wizard Blast & Spell Procs */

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
  if (!IS_SET(spell_info[spell].routines, MAG_DAMAGE))
  {
    send_to_char(ch, "You may only blast with single target damage spells.\r\n");
    return;
  }
  if (!GET_SKILL(ch, spell))
  {
    send_to_char(ch, "You may only blast with spells you know!\r\n");
    return;
  }

  send_to_char(ch, "You begin blasting with %s.\r\n", spell_info[spell].name);
  GET_BLAST(ch) = spell;
  save_char(ch);
}

void check_wizard_blast(struct char_data *ch)
{
  struct char_data *victim;
  int spellnum, mana, level;

  if (IS_NPC(ch) || !IS_WIZARD(ch))
    return;
  if (!GET_SKILL(ch, SKILL_BLAST) || GET_POS(ch) != POS_FIGHTING)
    return;

  spellnum = GET_BLAST(ch);
  if (spellnum <= 0)
    return;

  mana = MAX(0, spell_manacost(ch, spellnum));
  if (mana > GET_MANA(ch))
    return;

  victim = FIGHTING(ch);
  if (!victim)
  {
    send_to_char(ch, "There is no victim!\r\n");
    return;
  }
  if (!IS_NPC(victim))
  {
    send_to_char(ch, "The victim is a NPC!\r\n");
    return;
  }

  if (GET_POS(victim) == POS_FIGHTING)
  {
    if (GET_SKILL(ch, SKILL_BLAST) + GET_LUCK(ch) >= rand_number(1, 100))
    {
      level = GET_LEVEL(ch) + spells_damage(ch);
      if (blast_damage(level, ch, victim, spellnum, SAVING_SPELL) == -1)
        return;

      if (mana > 0)
        GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - mana));
      send_to_char(ch, "\r\n");
      check_improve(ch, SKILL_BLAST, TRUE);
    }
    else
      check_improve(ch, SKILL_BLAST, FALSE);
  }
}

int blast_damage(int level, struct char_data *ch, struct char_data *victim,
                 int spellnum, int savetype)
{
  const char *to_char = NULL, *to_vict = NULL;
  int dam, wdam, base = 0;

  if (!ch || !victim || IS_NPC(ch) || GET_POS(victim) == POS_DEAD)
    return 0;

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
  if (to_vict != NULL)
    act(to_vict, FALSE, ch, 0, victim, TO_VICT);

  if (IS_AFFECTED(ch, AFF_DIRGE_OF_DEVILS))
    level += spells_damage(ch); /* Dissonance allows double dipping on spells_damage */

  dam = wdam + level;
  if (base > 0)
    dam *= base;

  /* Wizards have unique spell skills: critical hit, twinning, and tripling. */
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
    if (GET_SKILL(ch, SKILL_BLAST_TWINNING) && IS_SET(SINFO.routines, MAG_DAMAGE) && GET_POS(victim) > POS_DEAD)
      check_spell_twinning(ch, victim, spellnum, savetype, dam);
  }

  return 1;
}

int check_spell_penetration(struct char_data *ch, struct char_data *victim, int spellnum)
{
  int skl;

  if (IS_NPC(ch))
    return 0;

  skl = GET_SKILL(ch, SKILL_SPELL_PENETRATION);
  if (!skl)
    return 0;

  if (rand_number(1, 200) > skl + GET_INT(ch) + GET_LUCK(ch))
  {
    check_improve(ch, SKILL_SPELL_PENETRATION, FALSE);
    return 0;
  }

  check_improve(ch, SKILL_SPELL_PENETRATION, TRUE);
  send_to_char(ch, "%sYour %s penetrates %s's magical defenses!%s\r\n", QBWHT, SINFO.name, GET_SHORT(victim), CNRM);
  return 1;
}

static void resolve_critical_spell(struct char_data *ch, struct char_data *victim,
                                   int spellnum, int savetype, int dam,
                                   bool allow_area, bool apply_affect)
{
  int skl, dealt;

  if (IS_NPC(ch) || GET_POS(victim) == POS_DEAD)
    return;

  skl = GET_SKILL(ch, SKILL_SPELL_CRITICAL);
  if (!skl)
    return;
  if (!IS_SET(SINFO.routines, MAG_DAMAGE) && (!allow_area || !IS_SET(SINFO.routines, MAG_AREAS)))
    return;

  if (rand_number(1, 201) > skl + GET_INT(ch) + GET_LUCK(ch))
  {
    check_improve(ch, SKILL_SPELL_CRITICAL, FALSE);
    dealt = dam;
  }
  else
  {
    check_improve(ch, SKILL_SPELL_CRITICAL, TRUE);
    send_to_char(ch, "%sYour %s critically strikes %s!%s\r\n", QBWHT, SINFO.name, GET_SHORT(victim), CNRM);
    dealt = dam * 2;
  }

  damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dealt / 2 : dealt, spellnum);
  check_spell_leech(ch, victim, spellnum, dealt);
  if (apply_affect)
    check_spell_affect(ch, victim, spellnum);
}

void check_critical_blast(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  resolve_critical_spell(ch, victim, spellnum, savetype, dam, FALSE, TRUE);
}

void check_critical_spell(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  resolve_critical_spell(ch, victim, spellnum, savetype, dam, TRUE, FALSE);
}

static bool try_repeat_blast(struct char_data *ch, struct char_data *victim,
                             int spellnum, int savetype, int dam, int repeat_skill)
{
  int skl;

  if (IS_NPC(ch) || GET_POS(victim) == POS_DEAD)
    return FALSE;

  skl = GET_SKILL(ch, repeat_skill);
  if (!skl || !IS_SET(SINFO.routines, MAG_DAMAGE))
    return FALSE;

  if (rand_number(1, 201) > skl + GET_INT(ch) + GET_LUCK(ch))
  {
    check_improve(ch, repeat_skill, FALSE);
    return FALSE;
  }

  check_improve(ch, repeat_skill, TRUE);
  if (GET_SKILL(ch, SKILL_SPELL_CRITICAL))
    check_critical_blast(ch, victim, spellnum, savetype, dam);
  else
  {
    damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
    check_spell_leech(ch, victim, spellnum, dam);
  }
  return TRUE;
}

void check_spell_twinning(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  if (!try_repeat_blast(ch, victim, spellnum, savetype, dam, SKILL_BLAST_TWINNING))
    return;

  if (GET_SKILL(ch, SKILL_BLAST_TRIPLING) && IS_SET(SINFO.routines, MAG_DAMAGE) && GET_POS(victim) > POS_DEAD)
    check_spell_tripling(ch, victim, spellnum, savetype, dam);
}

void check_spell_tripling(struct char_data *ch, struct char_data *victim, int spellnum, int savetype, int dam)
{
  try_repeat_blast(ch, victim, spellnum, savetype, dam, SKILL_BLAST_TRIPLING);
}

/*
 * Check if the damage spell drains life.
 * Character hitpoints cannot go above maximum.
 * Draining life makes you evil.
 * Current spells: Nightmare, Energy Drain
 */
void check_spell_leech(struct char_data *ch, struct char_data *victim, int spellnum, int dam)
{
  if (spellnum != SPELL_NIGHTMARE && spellnum != SPELL_ENERGY_DRAIN)
    return;

  if (!IS_NPC(ch) && GET_ALIGNMENT(ch) > -1000)
    GET_ALIGNMENT(ch) = MAX(-1000, GET_ALIGNMENT(ch) - (dam / 10));

  if (GET_HIT(ch) < GET_MAX_HIT(ch) && !victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
  {
    send_to_char(ch, "You drain %s of %s life force!\r\n", GET_SHORT(victim), HSHR(victim));
    GET_HIT(ch) = MIN(GET_MAX_HIT(ch), GET_HIT(ch) + dam);
  }
}

void check_spell_affect(struct char_data *ch, struct char_data *victim, int spellnum)
{
  if (IS_SET(SINFO.routines, MAG_AFFECTS))
    mag_affects(GET_LEVEL(ch) + spells_affects(ch), ch, victim, spellnum, SAVING_SPELL);
}
