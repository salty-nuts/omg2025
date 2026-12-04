/**************************************************************************
 *  File: magic.c                                           Part of tbaMUD *
 *  Usage: Low-level functions for magic; spell template code.             *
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
#include "interpreter.h"
#include "constants.h"
#include "dg_scripts.h"
#include "class.h"
#include "fight.h"
#include "mud_event.h"
#include "salty.h"
#include "screen.h"

#define SINFO spell_info[spellnum]
/* local file scope function prototypes */
static int mag_materials(struct char_data *ch, IDXTYPE item0, IDXTYPE item1, IDXTYPE item2, int extract, int verbose);
static void perform_mag_groups(int level, struct char_data *ch, struct char_data *tch, int spellnum, int savetype);

/*
 * Returns false if victim fails saving throw, caster wins.
 * Returns true is caster succeeds or victim fails saving throw.
 *
 * caster spell skill now affects saving throws in favor of caster.
 * different buffs affect victim and / or caster
 *
 * Negative value for victim_save is better for victim
 * Positive bonus for victim_save is better for caster
 * Positive caster_modifier is better for caster
 * Negative caster_modifier is better for victim
 */
int victim_savingthrow(struct char_data *victim, struct char_data *caster, int type, int spellnum, int caster_modifier)
{
  /* NPCs use warrior tables according to some book */
  int victim_save = saving_throws(victim, type, GET_LEVEL(victim)); // saving_throws() is the effective saving throws, lower is better
  victim_save += GET_SAVE(victim, type);
  int rand = rand_number(0, 101);

  // send_to_char(caster, "spellnum is %d, spellname is %s\r\n",spellnum,spell_info[spellnum].name);
  /* Anti-Magic shell makes save easier for victim */
  if (IS_NPC(victim) && IS_AFFECTED(victim, AFF_SPELL_SHIELD))
    victim_save -= victim->mob_specials.mob_mult;

  // send_to_char(caster, "MULT: save is %d, rand is %d\r\n",  victim_save, rand);

  if (!IS_NPC(caster))
  {
    caster_modifier += (int)(GET_SKILL(caster, spellnum) / 10);
    // send_to_char(caster, "SKILL: save is %d, rand is %d\r\n",  victim_save, rand);

    if (IS_AFFECTED(caster, AFF_DIRGE_OF_DEVILS))
    {
      caster_modifier += 10;
      // send_to_char(caster, "DISS: save is %d, rand is %d\r\n",  victim_save, rand);
    }
    if (IS_SET(spell_info[spellnum].routines, MAG_AFFECTS))
    {
      caster_modifier += (int)(spells_affects(caster) / 25);
      // send_to_char(caster, "AFF: save is %d, rand is %d\r\n",  victim_save, rand);
    }
    if (IS_SET(spell_info[spellnum].routines, MAG_DAMAGE))
    {
      caster_modifier += (int)(spells_damage(caster) / 25);
      // send_to_char(caster, "DAM: save is %d, rand is %d\r\n",  victim_save, rand);
    }
    if (ROOM_FLAGGED(IN_ROOM(caster), ROOM_CONSECRATE) && IS_GOOD(caster))
    {
      caster_modifier += 10;
      // send_to_char(caster, "CONSEC: save is %d, rand is %d\r\n",  victim_save, rand);
    }
    if (ROOM_FLAGGED(IN_ROOM(caster), ROOM_DESECRATE) && IS_EVIL(caster))
    {
      caster_modifier += 10;
      // send_to_char(caster, "DESEC: save is %d, rand is %d\r\n",  victim_save, rand);
    }
    if (check_spell_penetration(caster, victim, spellnum) == TRUE)
      return (FALSE);
  }
  if (IS_NPC(caster))
  {
    caster_modifier += (caster->mob_specials.mob_mult / 2);
    if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_CONSECRATE) && IS_GOOD(caster))
    {
      caster_modifier += 10;
      // send_to_char(caster, "CONSEC: save is %d, rand is %d\r\n",  victim_save, rand);
    }
    if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_DESECRATE) && IS_EVIL(caster))
    {
      caster_modifier += 10;
      // send_to_char(caster, "DESEC: save is %d, rand is %d\r\n",  victim_save, rand);
    }
    if (MOB_FLAGGED(caster, MOB_CASTER) || MOB_FLAGGED(caster, MOB_HEALER))
      caster_modifier += (caster->mob_specials.mob_mult / 2);
  }

  if (!IS_NPC(victim))
  {
    if (IS_AFFECTED(victim, AFF_SANCTUARY))
      victim_save -= 5;
    if (IS_AFFECTED(victim, AFF_DEFENSE))
      victim_save += 5;
    if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_CONSECRATE) && IS_GOOD(victim))
      victim_save -= 5;
    if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_DESECRATE) && IS_EVIL(victim))
      victim_save -= 5;
    if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_BLAZE_INSIGHT)) /* Blazing insight dg_spell burns your mind*/
      victim_save += 15;
  }
  /*
   *
   *  Negative value for save is better for victim
   *  Positive bonus for save is better for caster
   *  Positive caster_modifier is better for caster
   *  Negative caster_modifier is better for victim
   *
   */
  victim_save += caster_modifier;

  if (!IS_NPC(caster) && PRF_FLAGGED(caster, PRF_NOHASSLE))
    return FALSE;

  //  send_to_char(caster, "TOTAL: victim_save is %d, rand is %d, caster_modifier is %d\r\n", victim_save,rand, caster_modifier);

  /*
   * Caster can succeed when rand = 0 and save is negative
   * Otherwise, caster fails unless rand > 0 and save is positive
   *
   */
  if (MAX(1, victim_save) < rand)
    return (TRUE);

  /*
   *  Default return is false, in favor of the caster
   */
  return (FALSE);
}

/* affect_update: called from comm.c (causes spells to wear off) */
void affect_update(void)
{
  struct affected_type *af, *next;
  struct char_data *i;

  for (i = character_list; i; i = i->next)
    for (af = i->affected; af; af = next)
    {
      next = af->next;
      if (af->duration >= 1)
        af->duration--;
      else if (af->duration == -1) /* No action */
        ;
      else
      {
        if ((af->spell > 0) && (af->spell <= MAX_SPELLS))
          if (!af->next || (af->next->spell != af->spell) ||
              (af->next->duration > 0))
            if (spell_info[af->spell].wear_off_msg)
              send_to_char(i, "%s\r\n", spell_info[af->spell].wear_off_msg);
        affect_remove(i, af);
      }
    }
}

/* Checks for up to 3 vnums (spell reagents) in the player's inventory. If
 * multiple vnums are passed in, the function ANDs the items together as
 * requirements (ie. if one or more are missing, the spell will not fail).
 * @param ch The caster of the spell.
 * @param item0 The first required item of the spell, NOTHING if not required.
 * @param item1 The second required item of the spell, NOTHING if not required.
 * @param item2 The third required item of the spell, NOTHING if not required.
 * @param extract TRUE if mag_materials should consume (destroy) the items in
 * the players inventory, FALSE if not. Items will only be removed on a
 * successful cast.
 * @param verbose TRUE to provide some generic failure or success messages,
 * FALSE to send no in game messages from this function.
 * @retval int TRUE if ch has all materials to cast the spell, FALSE if not.
 */
static int mag_materials(struct char_data *ch, IDXTYPE item0,
                         IDXTYPE item1, IDXTYPE item2, int extract, int verbose)
{
  /* Begin Local variable definitions. */
  /*------------------------------------------------------------------------*/
  /* Used for object searches. */
  struct obj_data *tobj = NULL;
  /* Points to found reagents. */
  struct obj_data *obj0 = NULL, *obj1 = NULL, *obj2 = NULL;
  /*------------------------------------------------------------------------*/
  /* End Local variable definitions. */

  /* Begin success checks. Checks must pass to signal a success. */
  /*------------------------------------------------------------------------*/
  /* Check for the objects in the players inventory. */
  for (tobj = ch->carrying; tobj; tobj = tobj->next_content)
  {
    if ((item0 != NOTHING) && (GET_OBJ_VNUM(tobj) == item0))
    {
      obj0 = tobj;
      item0 = NOTHING;
    }
    else if ((item1 != NOTHING) && (GET_OBJ_VNUM(tobj) == item1))
    {
      obj1 = tobj;
      item1 = NOTHING;
    }
    else if ((item2 != NOTHING) && (GET_OBJ_VNUM(tobj) == item2))
    {
      obj2 = tobj;
      item2 = NOTHING;
    }
  }

  /* If we needed items, but didn't find all of them, then the spell is a
   * failure. */
  if ((item0 != NOTHING) || (item1 != NOTHING) || (item2 != NOTHING))
  {
    /* Generic spell failure messages. */
    if (verbose)
    {
      switch (rand_number(0, 2))
      {
      case 0:
        send_to_char(ch, "A wart sprouts on your nose.\r\n");
        break;
      case 1:
        send_to_char(ch, "Your hair falls out in clumps.\r\n");
        break;
      case 2:
        send_to_char(ch, "A huge corn develops on your big toe.\r\n");
        break;
      }
    }
    /* Return fales, the material check has failed. */
    return (FALSE);
  }
  /*------------------------------------------------------------------------*/
  /* End success checks. */

  /* From here on, ch has all required materials in their inventory and the
   * material check will return a success. */

  /* Begin Material Processing. */
  /*------------------------------------------------------------------------*/
  /* Extract (destroy) the materials, if so called for. */
  if (extract)
  {
    if (obj0 != NULL)
      extract_obj(obj0);
    if (obj1 != NULL)
      extract_obj(obj1);
    if (obj2 != NULL)
      extract_obj(obj2);
    /* Generic success messages that signals extracted objects. */
    if (verbose)
    {
      send_to_char(ch, "A puff of smoke rises from your pack.\r\n");
      act("A puff of smoke rises from $n's pack.", TRUE, ch, NULL, NULL, TO_ROOM);
    }
  }

  /* Don't extract the objects, but signal materials successfully found. */
  if (!extract && verbose)
  {
    send_to_char(ch, "Your pack rumbles.\r\n");
    act("Something rumbles in $n's pack.", TRUE, ch, NULL, NULL, TO_ROOM);
  }
  /*------------------------------------------------------------------------*/
  /* End Material Processing. */

  /* Signal to calling function that the materials were successfully found
   * and processed. */
  return (TRUE);
}

/* Every spell that does damage comes through here.  This calculates the amount
 * of damage, adds in any modifiers, determines what the saves are, tests for
 * save and calls damage(). -1 = dead, otherwise the amount of damage done. */
int mag_damage(int level, struct char_data *ch, struct char_data *victim,
               int spellnum, int savetype)
{
  const char *to_char = NULL, *to_room = NULL, *to_vict = NULL;
  int dam = 0;
  int wdam = 0;
  int mod = 1;
  int base = 0;
  struct affected_type *aff;

  if (victim == NULL || ch == NULL)
    return (0);

  if (GET_POS(victim) == POS_DEAD)
    return (0);

  wdam = get_weapon_damage(ch);
  if (!IS_NPC(ch))
  {
    switch (spellnum)
    {
    case SPELL_DISRUPT:
      to_char = "Tendrils of arcane disruption eminate from your fingertips!";
      to_vict = "Tendrils of arcane magic form around $n's outstreched hand and slowly enshroud you!";
      base = 5;
      break;
    case SPELL_ELDRITCH_BLAST:
      to_char = "You unleash a crackling bolt of eldritch energy!";
      to_vict = "$n points at you and unleashes a crackling bolt of eldritch energy from $s outstreched hand!";
      base = 4;
      break;
    case SPELL_MAGIC_MISSILE:
      to_char = "A magic missile shoots from your fingertip!";
      to_vict = "$n shoots a magic missile from $s fingertips in your direction!";
      base = 1;
      break;
    case SPELL_FIREBALL:
      to_char = "You weave an incantation, flames gather and condense into a fireball!";
      to_vict = "$n weaves an incantion, flames gather and condense into a giant ball of fire directed at you!";
      base = 2;
      break;
    case SPELL_ENERGY_DRAIN:
      to_char = "You focus, channeling energy to drain the life force of $N";
      to_vict = "$n whispers an incantation and dark energy gathers around your body, seeking out your life force!";
      to_room = "$n channels dark magics and drains the life force from $N!";
      base = 3;
      break;
    case SPELL_NIGHTMARE:
      to_char = "You call upon dark dreams, to torment the mind $N!";
      to_vict = "$n utters a dark prayer and a dark spirits swirl around you, tormenting your mind!";
      to_room = "$n utters a dark prayer and a swirling mass of dark spirits surround $N!";
      base = 10;
      break;
    // Area spells have cast messages in mag_areas();
    case SPELL_MISSILE_SPRAY:
      base = 1;
      break;
    case SPELL_BARD_STORM:
      base = 10;
      break;
    case SPELL_FIREBLAST:
      base = 2;
      break;
    case SPELL_SYMBOL_OF_PAIN:
      base = 10;
      break;
    case SPELL_CONCUSSIVE_WAVE:
      base = 4;
      break;
    case SPELL_CHAIN_LIGHTNING:
      base = 4;
      break;
    case SPELL_NOVA:
      base = 4;
      break;
    default:
      base = 1;
      break;
    }
  }
  else
  {
    switch (spellnum)
    {
    case SPELL_FLAMES_OF_INSIGHT:
      send_to_char(victim, "\r\n");
      to_vict = "Flames woven from pure light and energy swirl around you!";
      base = 1500;
      for (aff = victim->affected; aff; aff = aff->next)
      {
        if (aff->spell == spell_type(victim, SPELL_FLAMES_OF_INSIGHT))
          if (aff->modifier > 0)
            mod += aff->modifier;
      }
      break;
    case SPELL_SOULFIRE_LANCE:
      to_vict = "Threads of soul fire weave around $n's hand as $e reaches out toward you!";
      to_room = "$n weaves threads of soul fire around $s hand and reaches out towards $N!";
      base = 2000;
      break;
    case SPELL_DISRUPT:
      to_char = "Tendrils of arcane disruption eminate from your fingertips!";
      to_vict = "Tendrils of arcane magic form around $n's outstreched hand and slowly enshroud you!";
      base = 1000;
      /*     for (aff = victim->affected; aff; aff = aff->next)
          {
            if (aff->spell == spell_type(victim, SPELL_DISRUPT))
              if (aff->modifier > 0)
                mod += aff->modifier;
          } */
      break;
    case SPELL_ANGELIC_AURA:
      to_char = "Your angelic aura pulsates with divine energy.";
      to_vict = "An angelic aura radiates from $n!";
      if (IS_EVIL(victim))
      {
        base = 2000;
        for (aff = victim->affected; aff; aff = aff->next)
        {
          if (aff->spell == spell_type(victim, SPELL_ANGELIC_AURA))
            if (aff->modifier > 0)
              mod += aff->modifier;
        }
        break;
      }
      else if (IS_NEUTRAL(victim))
      {
        base = 1000;
        break;
      }
      else
      {
        base = 500;
        break;
      }
      break;

    case SPELL_DISPEL_EVIL: /* NPC only */
      to_room = "$N is bathed in column of holy light!";
      if (IS_EVIL(victim))
      {
        if (victim->affected)
        {
          for (aff = victim->affected; aff; aff = aff->next)
            affect_remove(victim, aff);
          send_to_char(ch, "The holy light sears your flesh and dissolves your protections.");
          send_to_char(victim, "Your affects are removed by %s's cleansing radiance!\r\n", GET_SHORT(ch));
        }
        base = 2000;
      }
      else if (IS_NEUTRAL(victim))
        base = 500;
      else
        base = 1;
      break;
    case SPELL_ELDRITCH_BLAST:
      to_char = "You unleash a crackling bolt of eldritch energy!";
      to_vict = "$n points at you and unleashes a crackling bolt of eldritch energy from $s outstreched hand!";
      base = 500;
      break;
    case SPELL_MAGIC_MISSILE:
      to_char = "A magic missile shoots from your fingertip!";
      to_vict = "$n shoots a magic missile from $s fingertips in your direction!";
      base = 100;
      break;
    case SPELL_FIREBALL:
      to_char = "You weave an incantation, flames gather and condense into a fireball!";
      to_vict = "$n weaves an incantion, flames gather and condense into a giant ball of fire directed at you!";
      base = 250;
      break;
    case SPELL_ENERGY_DRAIN:
      to_char = "You focus, channeling energy to drain the life force of $N";
      to_vict = "$n whispers an incantation and dark energy gathers around your body, seeking out your life force!";
      to_room = "$n channels dark magics and drains the life force from $N!";
      base = 2000;
      break;
    case SPELL_NIGHTMARE:
      to_char = "You call upon dark dreams, to torment the mind $N!";
      to_vict = "$n utters a dark prayer and a dark spirits swirl around you, tormenting your mind!";
      to_room = "$n utters a dark prayer and a swirling mass of dark spirits surround $N!";
      base = 3000;
      break;
    // Area spells have cast messages in mag_areas();
    case SPELL_MISSILE_SPRAY:
      base = level * 2;
      break;
    case SPELL_BARD_STORM:
      base = 1000;
      break;
    case SPELL_FIREBLAST:
      base = level * 4;
      break;
    case SPELL_SYMBOL_OF_PAIN:
      base = 800;
      break;
    case SPELL_EARTHQUAKE:
      base = 2000;
      break;
    case SPELL_CONCUSSIVE_WAVE:
      base = 1000;
      break;
    case SPELL_CHAIN_LIGHTNING:
      base = 1000;
      break;
    case SPELL_NOVA:
      base = 500;
      break;
    case SPELL_DIVINE_DECREE:
      base = 2000;
      break;
    case SPELL_ACID_BREATH:
    case SPELL_FIRE_BREATH:
    case SPELL_LIGHTNING_BREATH:
      base = 2500;
      break;
    default:
      base = 100;
      break;
    }

    base *= 10;
  }

  if (to_char != NULL)
    act(to_char, FALSE, ch, 0, victim, TO_CHAR);
  if (to_room != NULL)
    act(to_room, FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_SPELLS_OTHER));
  if (to_vict != NULL)
    act(to_vict, FALSE, ch, 0, victim, TO_VICT);

  /* and finally, inflict the damage */

  if (IS_NPC(ch))
  {
    if (!IS_NPC(victim))
    {
      dam = base + wdam + dice(mod, level / 10);
      damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
      check_spell_leech(ch, victim, spellnum, dam);
      return (1);
    }
    else
      return (0);
  }
  if (!IS_NPC(ch))
  {
    /*  Magical melody improves damage  */
    if (IS_BARD(ch))
    {
      if (rand_number(1, 101) > GET_SKILL(ch, SKILL_MAGICAL_MELODY))
        check_improve(ch, SKILL_MAGICAL_MELODY, FALSE);
      else
      {
        check_improve(ch, SKILL_MAGICAL_MELODY, TRUE);
        send_to_char(ch, "The magical melody greatly increases your damage!\n\r");

        mod += GET_SKILL(ch, SKILL_MAGICAL_MELODY) / 2;
      }
    }
    if (!IS_NPC(ch) && IS_AFFECTED(ch, AFF_DIRGE_OF_DEVILS))
      level += spells_damage(ch); // Dissonance allows double dipping on spells_damage 

    dam = base * (wdam + level);
/*  
    send_to_char(ch, "spellnum is %d, spellname is %s\r\n", spellnum, spell_info[spellnum].name);
    send_to_char(ch, "level is %d, wdam is %d, total is %d\r\n", level, wdam, wdam + level);
    send_to_char(ch, "base is %d\r\n", base);
    send_to_char(ch, "dam is %d\r\n", dam); 
*/

    /*
     * Wizards have unique spell skills:
     * A single spell can be a critical hit spell.
     * A single spell may be twinned and hit a second time with unique damage.
     * A twinned spell may be tripled and hit a third time with unique damage.
     */
    if (IS_WIZARD(ch))
    {
      if (GET_SKILL(ch, SKILL_SPELL_CRITICAL))
        check_critical_spell(ch, victim, spellnum, savetype, dam);
      else
      {
        send_to_char(ch, "Critical failed!\r\n");
/*         if (check_spell_penetration(ch, victim, spellnum) == TRUE)
          damage(ch, victim, dam, spellnum);
        else */
          damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
        check_spell_leech(ch, victim, spellnum, dam);
      }
      return (1);
    }
    else if (IS_KNIGHT(ch))
    {
      damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
      return (1);
    }
    else
    {
      damage(ch, victim, victim_savingthrow(victim, ch, savetype, spellnum, 0) ? dam / 2 : dam, spellnum);
      check_spell_leech(ch, victim, spellnum, dam);
      if (IS_BARD(ch) && spellnum == SPELL_BARD_STORM)
        call_magic(ch, victim, NULL, SPELL_FEEBLE, level, CAST_SPELL);
      return (1);
    }
  }
  return (1);
}

/* Every spell that does an affect comes through here.  This determines the
 * effect, whether it is added or replacement, whether it is legal or not, etc.
 * affect_join(vict, aff, add_dur, avg_dur, add_mod, avg_mod) */
#define MAX_SPELL_AFFECTS 10 /* change if more needed */

void mag_affects(int level, struct char_data *ch, struct char_data *victim,
                 int spellnum, int savetype)
{
  struct affected_type af[MAX_SPELL_AFFECTS];
  struct affected_type *afr;
  struct affected_type *invis;
  bool accum_affect = FALSE, accum_duration = FALSE;
  const char *to_vict = NULL, *to_room = NULL;
  const char *to_char = NULL;
  int i, j;
  int reveal = FALSE;
  int invis_type = 0;

  if (victim == NULL || ch == NULL)
    return;

  for (i = 0; i < MAX_SPELL_AFFECTS; i++)
  {
    new_affect(&(af[i]));
    af[i].spell = spellnum;
  }

  switch (spellnum)
  {

  case SPELL_DIVINE_AID:
    af[0].location = APPLY_RESIST_UNARMED;
    af[0].modifier = 50;
    af[0].duration = 0;

    af[1].location = APPLY_RESIST_SLASH;
    af[1].modifier = 50;
    af[1].duration = 0;

    af[2].location = APPLY_RESIST_PIERCE;
    af[2].modifier = 50;
    af[2].duration = 0;

    af[3].location = APPLY_RESIST_EXOTIC;
    af[3].modifier = 50;
    af[3].duration = 0;

    af[4].location = APPLY_RESIST_BLUNT;
    af[4].modifier = 50;
    af[4].duration = 0;

    af[5].location = APPLY_RESIST_MAGIC;
    af[5].modifier = 50;
    af[5].duration = 0;

    accum_affect = TRUE;
    accum_duration = FALSE;
    to_char = "The Most High has aided your defenses.";
    to_room = "The Most High has aided $n's defenses.";
    send_to_room(IN_ROOM(victim), "The Most High has aided %s's defenses.\r\n\r\n", GET_SHORT(victim));
    break;

  case SPELL_DIVINE_ARMOR:
    af[0].location = APPLY_AC;
    af[0].modifier = -50;
    af[0].duration = 0;

    accum_affect = TRUE;
    accum_duration = FALSE;
    to_char = "You glow with divine armor.";
    to_room = "$n becomes more resilient as $e glows with divine armor!";
    break;

  case SPELL_DIVINE_DECREE:
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    if (ch != victim)
    {
      af[0].duration = 0;
      af[0].location = APPLY_MANA_REGEN;
      af[0].modifier = 1000;
      SET_BIT_AR(af[0].bitvector, AFF_SILENCE);
    }
    break;

  case SPELL_SUPERIOR_INTELLECT:
    af[0].duration = level;
    af[0].location = APPLY_INT;
    af[0].modifier = 10;
    SET_BIT_AR(af[0].bitvector, AFF_INTELLECT);
    to_vict = "You feel smarter.";
    to_room = "$n looks smarter!";
    accum_duration = TRUE;
    accum_affect = FALSE;
    break;

  case SPELL_FEEBLE:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    af[0].duration = level;
    af[0].location = APPLY_AC;
    af[0].modifier = 100;
    SET_BIT_AR(af[0].bitvector, AFF_FEEBLE);

    af[1].duration = level;
    af[1].location = APPLY_STR;
    af[1].modifier = -10;
    SET_BIT_AR(af[1].bitvector, AFF_FEEBLE);

    af[2].duration = level;
    af[2].location = APPLY_CON;
    af[2].modifier = -10;
    SET_BIT_AR(af[3].bitvector, AFF_FEEBLE);

    af[3].duration = level;
    af[3].location = APPLY_DAMROLL;
    af[3].modifier = -10;
    SET_BIT_AR(af[2].bitvector, AFF_FEEBLE);

    af[4].duration = level;
    af[4].location = APPLY_HITROLL;
    af[4].modifier = -10;
    SET_BIT_AR(af[3].bitvector, AFF_FEEBLE);

    accum_duration = TRUE;
    to_vict = "Your body is enfeebled by magic!!";
    to_char = "Your magic enfeebles $N!";
    to_room = "$n's magic enfeebles $N!";
    break;

  case SPELL_ANGELIC_AURA:
    if (!IS_NPC(ch))
      return;
    if (IS_EVIL(victim) && !victim_savingthrow(victim, ch, SAVING_SPELL, SPELL_ANGELIC_AURA, 0))
    {
      af[0].duration = 1;
      af[0].modifier = -5;
      af[0].location = APPLY_RESIST_MAGIC;
      SET_BIT_AR(af[0].bitvector, AFF_SUNDER_SOUL);

      af[1].location = APPLY_DAMROLL;
      af[1].duration = 1;
      af[1].modifier = -5;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      af[2].location = APPLY_HITROLL;
      af[2].duration = 1;
      af[2].modifier = -5;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      af[3].location = APPLY_AC;
      af[3].duration = 1;
      af[3].modifier = +50;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      accum_duration = FALSE;
      accum_affect = TRUE;
      to_vict = "$N's holy aura burns the evil from your soul!";
      to_room = "$n's holy aura burns the evil from $N's soul!";
      send_to_char(ch, "%sYou sunder %s's soul!%s\r\n", BBLU, GET_NAME(victim), KNRM);
      GET_ALIGNMENT(victim) += 100;
      break;
    }
    else if (IS_NEUTRAL(victim))
    {
      af[0].duration = 1;
      af[0].modifier = -2;
      af[0].location = APPLY_RESIST_MAGIC;
      SET_BIT_AR(af[0].bitvector, AFF_SUNDER_SOUL);

      af[1].location = APPLY_DAMROLL;
      af[1].duration = 1;
      af[1].modifier = -2;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      af[2].location = APPLY_HITROLL;
      af[2].duration = 1;
      af[2].modifier = -2;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      af[3].location = APPLY_AC;
      af[3].duration = 1;
      af[3].modifier = +25;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      accum_duration = FALSE;
      accum_affect = TRUE;
      to_vict = "$N's holy aura draws you closer to the Most High!";
      to_room = "$n's holy aura draws $N closer to the Most High!";
      send_to_char(ch, "%sYou sunder %s's soul!%s\r\n", BBLU, GET_NAME(victim), KNRM);
      GET_ALIGNMENT(victim) += 50;
      break;
    }
    else if (IS_GOOD(victim))
    {
      if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
      {
        send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
        return;
      }
      af[0].duration = 1;
      af[0].modifier = -1;
      af[0].location = APPLY_RESIST_MAGIC;
      SET_BIT_AR(af[0].bitvector, AFF_SUNDER_SOUL);

      af[1].location = APPLY_DAMROLL;
      af[1].duration = 1;
      af[1].modifier = -1;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      af[2].location = APPLY_HITROLL;
      af[2].duration = 1;
      af[2].modifier = -1;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      af[3].location = APPLY_AC;
      af[3].duration = 1;
      af[3].modifier = +10;
      SET_BIT_AR(af[1].bitvector, AFF_SUNDER_SOUL);

      accum_duration = FALSE;
      accum_affect = TRUE;
      to_vict = "$N's holy aura makes you want to repent!";
      to_room = "$n's holy aura makes $N want to repent!";
      send_to_char(ch, "%sYou sunder %s's soul!%s\r\n", BBLU, GET_NAME(victim), KNRM);
      break;
    }
    break;
  case SPELL_FLAMES_OF_INSIGHT:
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      send_to_char(victim, "Your mental fortitude resists the flames of insight!\r\n");
      return;
    }
    else
    {
      af[0].duration = 1;
      af[0].modifier = 1;
      af[0].location = APPLY_SAVING_SPELL;
      SET_BIT_AR(af[0].bitvector, AFF_FLAMES_INSIGHT);
      accum_affect = TRUE;
      to_vict = "You are burning with insightful fire!";
      to_room = "$n is enveloped in a shield of fire!";
      break;
    }
    break;

  case SPELL_DISRUPT:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    else if (GET_POS(victim) > POS_DEAD)
    {
      af[0].duration = 1;
      af[0].modifier = 1;
      SET_BIT_AR(af[0].bitvector, AFF_DISRUPT);
      accum_affect = TRUE;
      to_vict = "Your soul is disrupted!";
      to_room = "$n's magic disrupts $N's soul!";
      send_to_char(ch, "%sYou disrupt %s's soul!%s\r\n", BBLU, GET_SHORT(victim), KNRM);
      break;
    }
    break;

  case SPELL_RITUAL:
    af[0].duration = 0;
    af[0].location = APPLY_HITROLL;
    af[0].modifier = 5;
    SET_BIT_AR(af[0].bitvector, AFF_RITUAL);
    accum_duration = TRUE;
    to_vict = "The battle ritual heightens your senses.";
    to_room = "$n is filled with the spirit of battle!";
    break;

  case SPELL_BARD_REGEN:
    af[0].duration = level;
    af[0].location = APPLY_HITP_REGEN;
    af[0].modifier = 50;
    SET_BIT_AR(af[0].bitvector, AFF_REGEN);

    af[1].duration = level;
    af[1].location = APPLY_MANA_REGEN;
    af[1].modifier = 50;
    SET_BIT_AR(af[0].bitvector, AFF_REGEN);

    af[2].duration = level;
    af[2].location = APPLY_MOVE_REGEN;
    af[2].modifier = 50;
    SET_BIT_AR(af[0].bitvector, AFF_REGEN);

    accum_duration = TRUE;
    to_vict = "Your skin briefly glows blue with wode as you begin to regenerate.";
    break;

  case SPELL_BARD_SANC:
    if (AFF_FLAGGED(victim, AFF_RANK_SANC))
    {
      send_to_char(ch, "%s has a more powerful sanctuary than you can provide!\r\n", GET_NAME(victim));
      return;
    }
    else
    {
      af[0].duration = level;
      accum_duration = TRUE;
      to_vict = "A white aura momentarily surrounds you.";
      SET_BIT_AR(af[0].bitvector, AFF_SANCTUARY);
    }
    break;

  case SPELL_BARD_BLESS:
    af[0].location = APPLY_HITROLL;
    af[0].modifier = 5;
    af[0].duration = level;

    af[1].location = APPLY_DAMROLL;
    af[1].modifier = 5;
    af[1].duration = level;

    af[2].location = APPLY_SAVING_SPELL;
    af[2].modifier = -5;
    af[2].modifier = level;

    accum_duration = TRUE;
    to_vict = "You feel inspired!";
    break;

  case SPELL_BARD_RESISTS:
    af[0].location = APPLY_RESIST_UNARMED;
    af[0].modifier = 5;
    af[0].duration = level;

    af[1].location = APPLY_RESIST_SLASH;
    af[1].modifier = 5;
    af[1].duration = level;

    af[2].location = APPLY_RESIST_PIERCE;
    af[2].modifier = 5;
    af[2].duration = level;

    af[3].location = APPLY_RESIST_EXOTIC;
    af[3].modifier = 5;
    af[3].duration = level;

    af[4].location = APPLY_RESIST_BLUNT;
    af[4].modifier = 5;
    af[4].duration = level;

    af[5].location = APPLY_RESIST_MAGIC;
    af[5].modifier = 5;
    af[5].duration = level;

    accum_duration = TRUE;
    to_vict = "You feel ready for battle!";
    break;

  case SPELL_CHILL_TOUCH:
    af[0].location = APPLY_STR;
    if (victim_savingthrow(victim, ch, savetype, SPELL_CHILL_TOUCH, 0))
      af[0].duration = 1;
    else
      af[0].duration = 4;
    af[0].modifier = -1;
    accum_duration = TRUE;
    to_vict = "You feel your strength wither!";
    to_room = "$n is chilled!";
    break;

  case SPELL_ARMOR:
    af[0].location = APPLY_AC;
    af[0].modifier = -10;
    af[0].duration = level;
    accum_duration = TRUE;
    to_vict = "You feel someone protecting you.";
    to_room = "$n is enveloped in a shield of magical power!";
    break;

  case SPELL_BLESS:
    af[0].location = APPLY_HITROLL;
    af[0].modifier = 5;
    af[0].duration = level;

    af[1].location = APPLY_SAVING_SPELL;
    af[1].modifier = -5;
    af[1].duration = level;

    accum_duration = TRUE;
    to_vict = "You feel righteous.";
    to_room = "$n looks more confident.";
    break;

  case SPELL_BLINDNESS:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_NOBLIND))
    {
      send_to_char(ch, "Your magic is not powerful enough to blind %s.\r\n", GET_SHORT(victim));
      return;
    }

    af[0].location = APPLY_HITROLL;
    af[0].modifier = -10;
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_BLIND);

    af[1].location = APPLY_AC;
    af[1].modifier = 40;
    af[1].duration = level;
    SET_BIT_AR(af[1].bitvector, AFF_BLIND);

    to_room = "$n seems to be blinded!";
    to_vict = "You have been blinded!";
    break;
  case SPELL_WITHER:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    af[0].location = APPLY_HITROLL;
    af[0].duration = level;
    af[0].modifier = -10;
    SET_BIT_AR(af[0].bitvector, AFF_WITHER);

    af[1].location = APPLY_DAMROLL;
    af[1].duration = level;
    af[1].modifier = -10;
    SET_BIT_AR(af[0].bitvector, AFF_WITHER);

    af[2].duration = level;
    af[2].location = APPLY_STR;
    af[2].modifier = -10;
    SET_BIT_AR(af[1].bitvector, AFF_FEEBLE);

    af[3].duration = level;
    af[3].location = APPLY_CON;
    af[3].modifier = -10;
    SET_BIT_AR(af[3].bitvector, AFF_FEEBLE);

    accum_duration = TRUE;
    to_room = "$n suddenly looks sickly and withered.";
    to_vict = "You feel sickly and withered.";
    break;

  case SPELL_SILENCE:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_NOSILENCE))
    {
      send_to_char(ch, "Your magic is not powerful enough to silence %s.\r\n", GET_SHORT(victim));
      return;
    }
    af[0].location = APPLY_MANA_REGEN;
    af[0].duration = 0;
    af[0].modifier = 1000;
    SET_BIT_AR(af[0].bitvector, AFF_SILENCE);
    accum_duration = TRUE;
    to_room = "$n is magically silenced!";
    to_vict = "You are suddenly silenced!.";
    break;

  case SPELL_PURGATORY:
    GET_PURGATORY(victim) = 1;
    SET_BIT_AR(AFF_FLAGS(victim), AFF_PURGATORY);
    break;

  case SPELL_DIVINE_SHIELD:
    af[0].location = APPLY_NONE;
    af[0].duration = 0;
    af[0].modifier = 0;
    SET_BIT_AR(af[0].bitvector, AFF_DIVINE_SHIELD);
    to_room = "$n is surrounded by a divine shield!";
    to_vict = "You are surrounded by an aura of holy protection.";
    break;

  case SPELL_AEGIS_OF_LIGHT:
    if (IS_GOOD(victim))
      if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
      {
        send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);

        return;
      }
    af[0].location = APPLY_HITROLL;
    af[0].duration = 0;
    af[0].modifier = -20;
    SET_BIT_AR(af[0].bitvector, AFF_AEGIS_LIGHT);
    accum_duration = FALSE;
    to_room = "$n is blinded by $N's brilliant shield of light!";
    to_vict = "You are blinded by $N's brilliant shield of light!";
    break;

  case SPELL_SHAMAN_CURSE:
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    af[0].location = APPLY_HITROLL;
    af[0].duration = 0;
    af[0].modifier = -10;
    SET_BIT_AR(af[0].bitvector, AFF_CURSE);

    af[1].location = APPLY_SAVING_SPELL;
    af[1].duration = 0;
    af[1].modifier = 10;
    SET_BIT_AR(af[1].bitvector, AFF_CURSE);

    af[2].location = APPLY_AC;
    af[2].duration = level;
    af[2].modifier = 100;
    SET_BIT_AR(af[2].bitvector, AFF_PARA);

    af[3].location = APPLY_DAMROLL;
    af[3].duration = 0;
    af[3].modifier = -10;
    SET_BIT_AR(af[3].bitvector, AFF_PARA);

    af[4].location = APPLY_AC;
    af[4].duration = 0;
    af[4].modifier = 100;
    SET_BIT_AR(af[4].bitvector, AFF_PARA);

    af[5].location = APPLY_SPELLS_DAMAGE;
    af[5].duration = 0;
    af[5].modifier = -100;
    SET_BIT_AR(af[5].bitvector, AFF_CURSE);

    af[6].location = APPLY_SPELLS_HEALING;
    af[6].duration = 0;
    af[6].modifier = -100;
    SET_BIT_AR(af[6].bitvector, AFF_CURSE);

    accum_duration = FALSE;
    to_room = "$n looks as if $e has seen better days!";
    to_vict = "You feel terrible";
    break;

  case SPELL_CURSE:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }
    af[0].location = APPLY_HITROLL;
    af[0].duration = level;
    af[0].modifier = -10;
    SET_BIT_AR(af[0].bitvector, AFF_CURSE);

    af[1].location = APPLY_SAVING_SPELL;
    af[1].duration = level;
    af[1].modifier = 10;
    SET_BIT_AR(af[1].bitvector, AFF_CURSE);
    af[2].location = APPLY_SAVING_PARA;
    af[2].duration = level;
    af[2].modifier = 10;
    SET_BIT_AR(af[2].bitvector, AFF_CURSE);

    af[3].location = APPLY_SAVING_PETRI;
    af[3].duration = level;
    af[3].modifier = 10;
    SET_BIT_AR(af[3].bitvector, AFF_CURSE);

    accum_duration = TRUE;
    to_room = "$n briefly glows red!";
    to_vict = "You feel very uncomfortable.";
    break;

  case SPELL_DETECT_ALIGN:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_DETECT_ALIGN);
    accum_duration = TRUE;
    to_vict = "Your eyes tingle.";
    to_room = "$n's eyes briefly glow red.";
    break;

  case SPELL_DETECT_INVIS:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_DETECT_INVIS);
    accum_duration = TRUE;
    to_vict = "Your eyes tingle.";
    to_room = "$n's eyes briefly glow red.";
    break;

  case SPELL_DETECT_MAGIC:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_DETECT_MAGIC);
    accum_duration = TRUE;
    to_vict = "Your eyes tingle.";
    to_room = "$n's eyes briefly glow red.";
    break;

  case SPELL_TRUESIGHT:
    if (AFF_FLAGGED(victim, AFF_RANK_TRUESIGHT))
      break;
    accum_duration = TRUE;
    to_vict = "Your eyes tingle.";
    to_room = "$n's eyes briefly glow yellow.";
    break;

  case SPELL_BARD_HASTE:
  case SPELL_HASTE:
    if (AFF_FLAGGED(victim, AFF_RANK_HASTE))
    {
      send_to_char(ch, "%s has a more powerful haste than you can provide!\r\n", GET_NAME(ch));
      return;
    }
    else
    {
      af[0].duration = level;
      af[0].location = APPLY_AC;
      af[0].modifier = -20;
      if (!IS_AFFECTED(victim, AFF_HASTE))
        SET_BIT_AR(af[0].bitvector, AFF_HASTE);
      accum_duration = TRUE;
      to_vict = "You feel yourself speed up.";
      to_room = "$n feels more agile.";
      break;
    }
    break;
  case SPELL_SLOW:
    if (!IS_NPC(ch))
    {
      if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
      {
        send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
        return;
      }
      if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
      {
        send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
        return;
      }
      if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
      {
        send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);

        return;
      }
      if (IS_AFFECTED(ch, AFF_RANK_HASTE))
        return;
      if (IS_AFFECTED(victim, AFF_HASTE))
      {
        REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_HASTE);
        affect_from_char(victim, AFF_HASTE);
        SET_BIT_AR(af[0].bitvector, AFF_SLOW);
        to_vict = "A morass of slowness engulfs you.";
        to_room = "$n is engulfed by magical slowness.";
      }
      af[0].duration = level;
      af[0].location = APPLY_AC;
      af[0].modifier = 20;
      SET_BIT_AR(af[0].bitvector, AFF_SLOW);
      accum_duration = TRUE;
      to_vict = "A morass of slowness engulfs you.";
      to_room = "$n is engulfed by magical slowness.";
      break;
    }
    else
    {
      if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
      {
        send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);

        return;
      }
      if (IS_AFFECTED(ch, AFF_RANK_HASTE))
        return;
      if (IS_AFFECTED(victim, AFF_HASTE))
      {
        REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_HASTE);
        affect_from_char(victim, AFF_HASTE);
        SET_BIT_AR(af[0].bitvector, AFF_SLOW);
        to_vict = "A morass of slowness engulfs you.";
        to_room = "$n is engulfed by magical slowness.";
      }
      af[0].duration = level;
      af[0].location = APPLY_AC;
      af[0].modifier = 20;
      SET_BIT_AR(af[0].bitvector, AFF_SLOW);
      accum_duration = TRUE;
      to_vict = "A morass of slowness engulfs you.";
      to_room = "$n is engulfed by magical slowness.";
      break;
    }
    break;

  case SPELL_FLY:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_FLYING);
    accum_duration = TRUE;
    to_vict = "You float above the ground.";
    to_room = "$n floats above the ground.";
    break;

  case SPELL_FURY:
    if (AFF_FLAGGED(victim, AFF_RANK_FURY))
    {
      send_to_char(victim, "You are already furious!\r\n");
      return;
    }
    else
    {
      af[0].duration = level;
      af[0].location = APPLY_AC;
      af[0].modifier = 100;
      SET_BIT_AR(af[0].bitvector, AFF_FURY);
      accum_duration = TRUE;
      to_vict = "You are filled with godly fury.";
      to_room = "$n is filled with godly fury.";
      break;
    }
    break;
  case SPELL_BARD_FURY:
    if (AFF_FLAGGED(victim, AFF_RANK_FURY))
    {
      af[0].duration = level;
      af[0].location = APPLY_AC;
      af[0].modifier = 10;
      af[1].duration = level;
      af[1].location = APPLY_DAMROLL;
      af[1].modifier = 5;
      af[2].duration = level;
      af[2].location = APPLY_HITROLL;
      af[2].modifier = 5;
      accum_duration = TRUE;
      to_vict = "Your battle prowess is amplified by a furious bard.";
      to_room = "$n is filled with the fury of the bards.";
      break;
    }
    else
    {
      af[0].duration = level;
      af[0].location = APPLY_AC;
      af[0].modifier = 10;
      af[1].duration = level;
      af[1].location = APPLY_DAMROLL;
      af[1].modifier = 5;
      af[2].duration = level;
      af[2].location = APPLY_HITROLL;
      af[2].modifier = 5;
      accum_duration = TRUE;
      to_vict = "The fury of the bards overtakes you.";
      to_room = "$n is filled with the fury of the bards.";
      SET_BIT_AR(af[0].bitvector, AFF_FURY);
      break;
    }
    break;

  case SPELL_BARD_SPELLS_H:
    af[0].duration = level;
    af[0].location = APPLY_SPELLS_HEALING;
    af[0].modifier = (int)(level / 10);
    SET_BIT_AR(af[0].bitvector, AFF_SUITE_OF_SERAPHIM);
    accum_duration = TRUE;
    to_vict = "Your healing magic is empowered by seraphim.";
    break;

  case SPELL_BARD_SPELLS_D:
    af[0].duration = level;
    af[0].location = APPLY_SPELLS_DAMAGE;
    af[0].modifier = (int)(level / 10);
    SET_BIT_AR(af[0].bitvector, AFF_DIRGE_OF_DEVILS);
    accum_duration = TRUE;
    to_vict = "Your offensive magic is empowered by devils.";
    break;

  case SPELL_BARD_ARMOR:
    af[0].location = APPLY_AC;
    af[0].modifier = -10;
    af[0].duration = level;
    accum_duration = TRUE;
    to_vict = "You feel someone protecting you.";
    break;

  case SPELL_BARD_FLY:
    af[0].location = APPLY_AC;
    af[0].modifier = -10;
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_FLYING);
    accum_duration = TRUE;
    to_vict = "You feel someone protecting you.";
    break;

  case SPELL_BARD_RALLY:
    if (!IS_NPC(victim))
    {
      af[0].location = APPLY_STR;
      af[0].modifier = 10;
      af[0].duration = 0;

      af[1].location = APPLY_LUCK;
      af[1].modifier = 10;
      af[1].duration = 0;

      SET_BIT_AR(af[0].bitvector, AFF_RALLY);
      accum_duration = FALSE;
      accum_affect = FALSE;
      //      act("$N's courage is boosted by your heroic rallying cry!", FALSE, ch, 0, victim, TO_CHAR);
    }
    break;

  case SPELL_HAYMAKER_DEBUFF:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    af[0].location = APPLY_HITROLL;
    af[0].modifier = -10;
    af[0].duration = 1;
    af[1].location = APPLY_DAMROLL;
    af[1].modifier = -10;
    af[1].duration = 1;
    accum_duration = TRUE;
    to_vict = "You are struck by a powerful haymaker!";
    to_room = "$n seems rattled by the haymaker!";
    break;

  case SPELL_PALMSTRIKE_DEBUFF:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    to_room = "$n needs a minute after being laid out by a clothesline.";
    to_vict = "You look for the referee after taking a clothesline from hell!";
    af[0].location = APPLY_AC;
    af[0].modifier = 100;
    af[0].duration = 1;
    accum_duration = TRUE;
    break;

  case SPELL_PASS_DOOR:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_PASS_DOOR);
    accum_duration = TRUE;
    to_vict = "You can pass through UNLOCKED doors.";
    to_room = "$n can now pass through UNLOCKED doors.";
    break;

  case SPELL_IMP_PASS_DOOR:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_IMP_PASS_DOOR);
    accum_duration = TRUE;
    to_vict = "You can pass through LOCKED doors.";
    to_room = "$n can now pass through LOCKED doors.";
    break;

  case SPELL_REGENERATION:
    af[0].duration = level;
    af[0].location = APPLY_HITP_REGEN;
    af[0].modifier = 100;
    SET_BIT_AR(af[0].bitvector, AFF_REGEN);

    af[1].duration = level;
    af[1].location = APPLY_MANA_REGEN;
    af[1].modifier = 100;
    SET_BIT_AR(af[0].bitvector, AFF_REGEN);

    af[2].duration = level;
    af[2].location = APPLY_MOVE_REGEN;
    af[2].modifier = 100;
    SET_BIT_AR(af[0].bitvector, AFF_REGEN);

    accum_duration = TRUE;
    to_vict = "You briefly glow yellow as you begin to regenerate.";
    to_room = "$n briefly glows yellow as $e begins to regenerate.";
    break;

  case SPELL_INFRAVISION:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_INFRAVISION);
    accum_duration = TRUE;
    to_vict = "Your eyes glow red.";
    to_room = "$n's eyes briefly glow red.";
    break;

  case SPELL_INVISIBLE:
    if (!victim)
      victim = ch;

    af[0].duration = level;
    af[0].modifier = -40;
    af[0].location = APPLY_AC;
    SET_BIT_AR(af[0].bitvector, AFF_INVISIBLE);
    accum_duration = TRUE;
    to_vict = "You vanish.";
    to_room = "$n slowly fades out of existence.";
    break;

  case SPELL_IMPROVED_INVIS:
    if (!victim)
      victim = ch;

    af[0].duration = 2;
    af[0].modifier = -40;
    af[0].location = APPLY_AC;
    SET_BIT_AR(af[0].bitvector, AFF_IMPROVED_INVIS);
    to_vict = "You vanish without a trace.";
    to_room = "$n vanishes from existence.";
    break;

  case SPELL_REAPPEAR:
    if (!victim)
      victim = ch;

    for (invis = victim->affected; invis; invis = invis->next)
    {
      if (invis->spell == spell_type(victim, SPELL_INVISIBLE))
      {
        affect_remove(victim, invis);
        REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_INVISIBLE);
        reveal = TRUE;
        invis_type = AFF_INVISIBLE;
      }
      if (invis->spell == spell_type(victim, SPELL_IMPROVED_INVIS))
      {
        affect_remove(victim, invis);
        REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_IMPROVED_INVIS);
        reveal = TRUE;
        invis_type = AFF_IMPROVED_INVIS;
      }
    }
    if (reveal == TRUE)
    {
      switch (invis_type)
      {
      case AFF_INVISIBLE:
        to_vict = "You reapper and are no longer invisible.";
        to_room = "$n reappears and is no longer invisible.";
        break;
      case AFF_IMPROVED_INVIS:
        to_vict = "You drop your improved invisibility and reapper.";
        to_room = "$n slowly reappars.";
        break;
      default:
        to_vict = "Test";
        to_room = "$n reappears and is no longer invisible.";
        break;
      }
    }
    break;

  case SPELL_POISON:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, savetype, SPELL_POISON, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[SPELL_POISON].name);
      return;
    }

    af[0].location = APPLY_STR;
    af[0].duration = level;
    af[0].modifier = -2;
    SET_BIT_AR(af[0].bitvector, AFF_POISON);

    af[1].location = APPLY_DAMROLL;
    af[1].duration = level;
    af[1].modifier = -10;
    SET_BIT_AR(af[1].bitvector, AFF_POISON);

    to_vict = "You feel very sick.";
    to_room = "$n gets violently ill!";
    break;

  case SPELL_RESIST_GOOD:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_RESIST_GOOD);
    accum_duration = TRUE;
    to_vict = "You are warded with holy magic!";
    to_room = "$n is surrounded by a holy aura.";
    break;
  case SPELL_RESIST_EVIL:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_RESIST_EVIL);
    accum_duration = TRUE;
    to_vict = "You are warded with evil magic!";
    to_room = "$n is surrounded by an evil aura.";
    break;

  case SPELL_SANCTUARY:
    if (AFF_FLAGGED(victim, AFF_RANK_SANC))
    {
      send_to_char(victim, "A more powerful sanctuary already affects you!\r\n");
      return;
    }
    else
    {
      af[0].duration = level;
      accum_duration = TRUE;
      to_vict = "A white aura momentarily surrounds you.";
      to_room = "$n is surrounded by a white aura.";
      SET_BIT_AR(af[0].bitvector, AFF_SANCTUARY);
    }
    break;

  case SPELL_BETRAYAL:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (AFF_FLAGGED(victim, AFF_RANK_SANC))
    {
      send_to_char(victim, "Your sanctuary cannot be betrayed!\r\n");
      return;
    }
    if (IS_AFFECTED(victim, AFF_SANCTUARY))
    {
      if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
      {
        send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
        if (IS_NPC(ch))
          send_to_char(victim, "%s tried to betray your sanctuary!\r\n", GET_SHORT(ch));
        return;
      }
      for (afr = victim->affected; afr; afr = afr->next)
      {
        if (afr->spell == spell_type(victim, SPELL_BARD_SANC))
          affect_remove(victim, afr);
        else if (afr->spell == spell_type(victim, SPELL_SANCTUARY))
          affect_remove(victim, afr);
      }
      REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_SANCTUARY);
      to_vict = "A black aura momentarily surrounds you before your sanctuary fades away.";
      to_room = "$n is surrounded by a black aura before $s sanctuary fades away.";
      affect_from_char(victim, SPELL_SANCTUARY);
      break;
    }
    break;

  case SPELL_CALM:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (AFF_FLAGGED(victim, AFF_RANK_FURY))
    {
      send_to_char(victim, "Your fury cannot be calmed!\r\n");
      return;
    }
    if (IS_AFFECTED(victim, AFF_FURY))
    {
      if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
      {
        send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);

        return;
      }
      for (afr = victim->affected; afr; afr = afr->next)
      {
        if (afr->spell == spell_type(victim, SPELL_BARD_FURY))
          affect_remove(victim, afr);
        if (afr->spell == spell_type(victim, SPELL_FURY))
          affect_remove(victim, afr);
      }
      REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_FURY);
      to_char = "You calm $n with some soothing words.";
      to_vict = "A feeling of peace overcomes you as your fury subsides.";
      to_room = "$n is calmed by soothing words from $N.";
      break;
    }
    else
      break;
  case SPELL_QUICKCAST:
    if (AFF_FLAGGED(victim, AFF_RANK_QUICKCAST))
      return;
    else
    {
      af[0].duration = level;
      af[0].location = APPLY_MANA_REGEN;
      af[0].modifier = 50;
      SET_BIT_AR(af[0].bitvector, AFF_QUICKCAST);
      accum_duration = TRUE;
      to_vict = "Your mental alacrity increases.";
      to_room = "$n's mental alacrity increases.";
      break;
    }
    break;

  case SPELL_SLEEP:
    if (!CONFIG_PK_ALLOWED && !IS_NPC(ch) && !IS_NPC(victim))
      return;
    if (MOB_FLAGGED(victim, MOB_NOSLEEP))
    {
      send_to_char(ch, "Your magic is not powerful enough to put %s. to sleep\r\n", GET_SHORT(victim));
      return;
    }
    if (victim_savingthrow(victim, ch, savetype, SPELL_SLEEP, 0))
      return;

    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_SLEEP);

    if (GET_POS(victim) > POS_SLEEPING)
    {
      send_to_char(victim, "You feel very sleepy...  Zzzz......\r\n");
      act("$n goes to sleep.", TRUE, victim, 0, 0, TO_ROOM);
      GET_POS(victim) = POS_SLEEPING;
    }
    break;

  case SPELL_STRENGTH:
    af[0].location = APPLY_STR;
    af[0].duration = level;
    af[0].modifier = 1 + (level > 18);
    accum_duration = TRUE;
    accum_affect = TRUE;
    to_vict = "You feel stronger!";
    to_room = "$n looks stronger!";
    break;

  case SPELL_SENSE_LIFE:
    to_vict = "Your feel your awareness improve.";
    to_room = "$n's awareness improves.";
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_SENSE_LIFE);
    accum_duration = TRUE;
    break;

  case SPELL_WATERWALK:
    af[0].duration = level;
    SET_BIT_AR(af[0].bitvector, AFF_WATERWALK);
    accum_duration = TRUE;
    to_vict = "You feel webbing between your toes.";
    to_room = "$n's feet seem to glide across the surface of the water.";
    break;

  case SPELL_STONE_SKIN:
    af[0].location = APPLY_RESIST_PIERCE;
    af[0].modifier = 5;
    af[0].duration = level;

    af[1].location = APPLY_RESIST_SLASH;
    af[1].modifier = 5;
    af[1].duration = level;
    accum_duration = TRUE;
    to_vict = "Your skin turns hard as stone.";
    to_room = "$n's skin turns hard as stone.";
    break;

  case SPELL_STEEL_SKIN:
    af[0].location = APPLY_RESIST_BLUNT;
    af[0].modifier = 5;
    af[0].duration = level;

    af[1].location = APPLY_RESIST_UNARMED;
    af[1].modifier = 5;
    af[1].duration = level;

    accum_duration = TRUE;
    to_vict = "Your skin turns hard as steel.";
    to_room = "$n's skin turns hard as steel.";
    break;

  case SPELL_MAGE_ARMOR:
    af[0].location = APPLY_AC;
    af[0].modifier = -30;
    af[0].duration = level;
    accum_duration = TRUE;
    to_vict = "You are armored in robes of magic.";
    to_room = "$n is armored in robes of magic.";
    break;

  case SPELL_REFRACTED_IMAGE:
    if (IS_AFFECTED(ch, AFF_MIRROR_IMAGES))
      break;
    if (!IS_NPC(ch))
      break;
    else
    {
      af[0].location = APPLY_MIRROR_IMAGE;
      af[0].modifier = 3333;
      af[0].duration = 3333;
      send_to_char(ch, "You refract the light around yourself!\n\r");
      to_room = "$n splits into many forms as $e refracts the light around $mself!";
      SET_BIT_AR(af[0].bitvector, AFF_MIRROR_IMAGES);
      break;
    }
  case SPELL_FIRESHIELD:
    af[0].location = APPLY_AC;
    af[0].modifier = -15;
    af[0].duration = level;
    accum_duration = TRUE;
    to_char = "You envelope $n in a shield of fire.";
    to_vict = "You are enveloped in a shield of fire!";
    to_room = "$n is enveloped in a shield of fire!";
    SET_BIT_AR(af[0].bitvector, AFF_FIRESHIELD);
    break;

  case SPELL_MANASHIELD:
    af[0].location = APPLY_AC;
    af[0].modifier = -15;
    af[0].duration = level;
    accum_duration = TRUE;
    send_to_char(ch, "You extend your magical power into a protective shield!\n\r");
    to_room = "$n is enveloped in a shield of magical power!";
    SET_BIT_AR(af[0].bitvector, AFF_MANASHIELD);
    break;

  case SPELL_MIRROR_IMAGE:
    if (IS_AFFECTED(ch, AFF_MIRROR_IMAGES))
      break;

    af[0].location = APPLY_MIRROR_IMAGE;
    SET_BIT_AR(af[0].bitvector, AFF_MIRROR_IMAGES);
    if (IS_NPC(ch))
    {
      af[0].modifier = GET_LEVEL(ch) + ch->mob_specials.mob_mult;
      af[0].duration = GET_LEVEL(ch) + ch->mob_specials.mob_mult;
    }
    else
    {
      af[0].modifier = level;
      af[0].duration = level;
      send_to_char(ch, "You are surrounded by %d mirror images of yourself!\n\r", level);
      to_room = "$n is surrounded by many mirror images of $mself!";
    }
    break;
  case SPELL_PARALYZE:
    if (MOB_FLAGGED(victim, MOB_NO_DEBUFF))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (MOB_FLAGGED(victim, MOB_CASTER) && IS_NPC(victim))
    {
      send_to_char(ch, "%s is immune to %s.\r\n", GET_SHORT(victim), spell_info[spellnum].name);
      return;
    }
    if (victim_savingthrow(victim, ch, SAVING_SPELL, spellnum, 0))
    {
      send_to_char(ch, "Your attempt at %s fails.\r\n", spell_info[spellnum].name);
      return;
    }

    af[0].location = APPLY_HITROLL;
    af[0].duration = level;
    af[0].modifier = -10;
    SET_BIT_AR(af[0].bitvector, AFF_PARA);

    af[1].location = APPLY_AC;
    af[1].duration = level;
    af[1].modifier = 100;
    SET_BIT_AR(af[1].bitvector, AFF_PARA);

    af[2].location = APPLY_DAMROLL;
    af[2].duration = level;
    af[2].modifier = -10;
    SET_BIT_AR(af[2].bitvector, AFF_PARA);

    accum_duration = TRUE;
    to_room = "$n's limbs stiffens as the paralysis sets in!";
    to_vict = "You feel absolutely paralyzed.";
    break;

  case SPELL_BARD_DANCE_W:
    af[0].location = APPLY_DAMROLL;
    af[0].duration = 0;
    af[0].modifier = 1;
    accum_duration = TRUE;
    accum_affect = TRUE;
    to_vict = "The war dance strengthens you!";
    break;

  case SPELL_BARD_DANCE_S:
    af[0].location = APPLY_MANA_REGEN;
    af[0].duration = 0;
    af[0].modifier = (int)(level / 10);
    af[1].location = APPLY_HITP_REGEN;
    af[1].duration = 0;
    af[1].modifier = (int)(level / 10);
    af[2].location = APPLY_SPELLS_HEALING;
    af[2].duration = 0;
    af[2].modifier = (int)(level / 10);
    accum_duration = TRUE;
    accum_affect = TRUE;
    to_vict = "The slow dance fortifies your soul.";
    break;
  }

  /* If this is a mob that has this affect set in its mob file, do not perform
   * the affect.  This prevents people from un-sancting mobs by sancting them
   * and waiting for it to fade, for example. */
  if (IS_NPC(victim) && !affected_by_spell(victim, spellnum))
  {
    for (i = 0; i < MAX_SPELL_AFFECTS; i++)
    {
      for (j = 1; j < NUM_AFF_FLAGS; j++)
      {
        if (IS_SET_AR(af[i].bitvector, j) && AFF_FLAGGED(victim, j))
        {
          send_to_char(ch, "%s", CONFIG_NOEFFECT);
          return;
        }
      }
    }
  }

  /* If the victim is already affected by this spell, and the spell does not
   * have an accumulative effect, then fail the spell. */
  if (affected_by_spell(victim, spellnum) && !(accum_duration || accum_affect))
  {
    send_to_char(ch, "%s", CONFIG_NOEFFECT);
    return;
  }

  for (i = 0; i < MAX_SPELL_AFFECTS; i++)
    if (af[i].bitvector[0] || af[i].bitvector[1] ||
        af[i].bitvector[2] || af[i].bitvector[3] ||
        (af[i].location != APPLY_NONE))
      affect_join(victim, af + i, accum_duration, FALSE, accum_affect, FALSE);

  if (to_vict != NULL)
    act(to_vict, FALSE, victim, 0, ch, TO_CHAR);
  if (to_room != NULL)
    act(to_room, TRUE, victim, 0, ch, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
}

/* This function is used to provide services to mag_groups.  This function is
 * the one you should change to add new group spells. */
static void perform_mag_groups(int level, struct char_data *ch,
                               struct char_data *tch, int spellnum, int savetype)
{
  switch (spellnum)
  {
  case SPELL_GROUP_HEAL:
    mag_points(level, ch, tch, SPELL_HEAL, savetype);
    break;
  case SPELL_GROUP_ARMOR:
    mag_affects(level, ch, tch, SPELL_ARMOR, savetype);
    break;
  case SPELL_GROUP_RECALL:
    spell_recall(level, ch, tch, NULL);
    break;
  case SPELL_GROUP_MIRACLE:
    mag_points(level, ch, tch, SPELL_MIRACLE, savetype);
    break;
  case SPELL_GROUP_CANCEL:
    spell_cancellation(level, ch, tch, NULL);
    break;
  case SPELL_GROUP_SATIATE:
    spell_satiate(level, ch, tch, NULL);
    break;
  case SPELL_GROUP_FLY:
    mag_affects(level, ch, tch, SPELL_FLY, savetype);
    break;
  case SPELL_GROUP_BLESS:
    mag_affects(level, ch, tch, SPELL_BLESS, savetype);
    break;
  case SPELL_GROUP_SUMMON:
    spell_summon(level, ch, tch, NULL);
    break;
  case SPELL_GROUP_FIRESHIELD:
    mag_affects(level, ch, tch, SPELL_FIRESHIELD, savetype);
    break;
  case SPELL_GROUP_POWERHEAL:
    mag_points(level, ch, tch, SPELL_POWERHEAL, savetype);
    break;
  case SPELL_GROUP_STONE_SKIN:
    mag_affects(level, ch, tch, SPELL_STONE_SKIN, savetype);
    break;
  case SPELL_GROUP_STEEL_SKIN:
    mag_affects(level, ch, tch, SPELL_STEEL_SKIN, savetype);
    break;
  case SPELL_GROUP_SANCTUARY:
    mag_affects(level, ch, tch, SPELL_SANCTUARY, savetype);
    break;
  case SPELL_GROUP_REGEN:
    mag_affects(level, ch, tch, SPELL_REGENERATION, savetype);
    break;
  case SPELL_GROUP_PASS_DOOR:
    mag_affects(level, ch, tch, SPELL_PASS_DOOR, savetype);
    break;
  }
}

/* Every spell that affects the group should run through here perform_mag_groups
 * contains the switch statement to send us to the right magic. Group spells
 * affect everyone grouped with the caster who is in the room, caster last. To
 * add new group spells, you shouldn't have to change anything in mag_groups.
 * Just add a new case to perform_mag_groups. */
void mag_groups(int level, struct char_data *ch, int spellnum, int savetype)
{
  struct char_data *tch;

  if (ch == NULL)
    return;

  if (!GROUP(ch))
    return;

  if (GROUP(ch) && GROUP(ch)->members && GROUP(ch)->members->iSize)
  {
    struct iterator_data Iterator;

    tch = (struct char_data *)merge_iterator(&Iterator, GROUP(ch)->members);
    for (; tch; tch = next_in_list(&Iterator))
    {
      if (IN_ROOM(tch) != IN_ROOM(ch) && spellnum != SPELL_GROUP_SUMMON)
        continue;
      if (tch == ch)
        continue;
      perform_mag_groups(level, ch, tch, spellnum, savetype);
    }
    remove_iterator(&Iterator);
    if (spellnum != SPELL_GROUP_SUMMON)
      perform_mag_groups(level, ch, ch, spellnum, savetype);
  }
}

/* Mass spells affect every creature in the room except the caster. */
void mag_masses(int level, struct char_data *ch, int spellnum, int savetype)
{
  struct char_data *tch, *tch_next;

  for (tch = world[IN_ROOM(ch)].people; tch; tch = tch_next)
  {
    tch_next = tch->next_in_room;
    if (tch == ch)
      continue;

    switch (spellnum)
    {
    }
  }
}

/* Mass spells affect every creature in the room including the caster. */
void mag_bard(int level, struct char_data *ch, int spellnum, int savetype, bool tone)
{
  struct char_data *tch, *tch_next;
  struct obj_data *inst;

  inst = GET_EQ(ch, WEAR_HOLD);
  if (spellnum == SPELL_BARD_RALLY)
  {
    send_to_char(ch, "You shout a courageous rallying cry and charge the enemy!\r\n");
    act("You are encouraged by $n's heroic rallying cry!", FALSE, ch, 0, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
  }

  if (!IS_NPC(ch))
    switch (spellnum)
    {
    case SPELL_BARD_HEAL:
      send_to_char(ch, "You play a soft minuet of mending on %s\r\n", GET_OBJ_SHORT(inst));
      act("$n plays a soft minuet on $p.", FALSE, ch, inst, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
      break;
    case SPELL_BARD_HEAL2:
      send_to_char(ch, "You play a hymn of healing on %s\r\n", GET_OBJ_SHORT(inst));
      act("$n plays a hymn of healing on $p.", FALSE, ch, inst, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
      break;
    case SPELL_BARD_HEAL3:
      send_to_char(ch, "You play a march of miracle on %s\r\n", GET_OBJ_SHORT(inst));
      act("$n plays a march of miracle on $p.", FALSE, ch, inst, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
      break;
    }
  else
    switch (spellnum)
    {
    case SPELL_BARD_HEAL:
      act("A soft minuet emanates from $n.", FALSE, ch, inst, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
      break;
    case SPELL_BARD_HEAL2:
      act("A hymn of healing emanates from $n.", FALSE, ch, inst, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
      break;
    case SPELL_BARD_HEAL3:
      act("A march of miracle emanates from $n.", FALSE, ch, inst, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
      break;
    }
  if (tone)
    send_to_char(ch, "Your tone mastery amplifies the song, filling the air with power!\r\n");

  for (tch = world[IN_ROOM(ch)].people; tch; tch = tch_next)
  {
    tch_next = tch->next_in_room;

    if (!IS_NPC(tch))
      if (PRF_FLAGGED(tch, PRF_NOHASSLE))
        continue;

    switch (spellnum)
    {
    case SPELL_DIVINE_DECREE:
      mag_affects(level, ch, tch, SPELL_DIVINE_DECREE, savetype);
      break;
    case SPELL_BARD_HASTE:
      mag_affects(level, ch, tch, SPELL_BARD_HASTE, savetype);
      break;
    case SPELL_BARD_BLESS:
      mag_affects(level, ch, tch, SPELL_BARD_BLESS, savetype);
      break;
    case SPELL_BARD_RESISTS:
      mag_affects(level, ch, tch, SPELL_BARD_RESISTS, savetype);
      break;
    case SPELL_BARD_HEAL:
      mag_points(level, ch, tch, SPELL_BARD_HEAL, savetype);
      break;
    case SPELL_BARD_HEAL2:
      mag_points(level, ch, tch, SPELL_BARD_HEAL2, savetype);
      break;
    case SPELL_BARD_HEAL3:
      mag_points(level, ch, tch, SPELL_BARD_HEAL3, savetype);
      break;
    case SPELL_BARD_FEAST:
      spell_satiate(level, ch, tch, NULL);
      break;
    case SPELL_BARD_RECALL:
      spell_recall(level, ch, tch, NULL);
      break;
    case SPELL_BARD_REGEN:
      mag_affects(level, ch, tch, SPELL_BARD_REGEN, savetype);
      break;
    case SPELL_BARD_SANC:
      mag_affects(level, ch, tch, SPELL_BARD_SANC, savetype);
      break;
    case SPELL_BARD_SPELLS_D:
      mag_affects(level, ch, tch, SPELL_BARD_SPELLS_D, savetype);
      break;
    case SPELL_BARD_SPELLS_H:
      mag_affects(level, ch, tch, SPELL_BARD_SPELLS_H, savetype);
      break;
    case SPELL_BARD_DANCE_S:
      mag_affects(level, ch, tch, SPELL_BARD_DANCE_S, savetype);
      break;
    case SPELL_BARD_DANCE_W:
      mag_affects(level, ch, tch, SPELL_BARD_DANCE_W, savetype);
      break;
    case SPELL_BARD_FURY:
      mag_affects(level, ch, tch, SPELL_BARD_FURY, savetype);
      break;
    case SPELL_BARD_ARMOR:
      mag_affects(level, ch, tch, SPELL_BARD_ARMOR, savetype);
      break;
    case SPELL_BARD_FLY:
      mag_affects(level, ch, tch, SPELL_BARD_FLY, savetype);
      break;
    case SPELL_BARD_RALLY:
      mag_affects(level, ch, tch, SPELL_BARD_RALLY, savetype);
      break;
    default:
      break;
    }
  }
}

/* Every spell that affects an area (room) runs through here.  These are
 * generally offensive spells.  This calls mag_damage to do the actual damage.
 * All spells listed here must also have a case in mag_damage() in order for
 * them to work. Area spells have limited targets within the room. */
void mag_areas(int level, struct char_data *ch, int spellnum, int savetype)
{
  struct char_data *tch, *next_tch;
  const char *to_char = NULL, *to_room = NULL;
  struct obj_data *inst = NULL;

  if (ch == NULL)
    return;

  if (!IS_NPC(ch))
  {
    level += spells_damage(ch);
    level += GET_SKILL(ch, spellnum);
  }

  /* to add spells just add the message here plus an entry in mag_damage for
   * the damaging part of the spell.   */
  switch (spellnum)
  {
  case SPELL_ANGELIC_AURA:
    to_char = "You are wrapped in the warm light of an angelic aura.";
    to_room = "$n is wrapped in the warm light of an angelic aura.";
    break;
  case SPELL_BARD_STORM:
    inst = GET_EQ(ch, WEAR_HOLD);
    to_char = "A storm of swords emanates from $p.";
    to_room = "$n plays note and a storm of swords burst from $p!";
    break;
  case SPELL_EARTHQUAKE:
    to_char = "You gesture and the earth begins to shake all around you!";
    to_room = "$n calls upon the spirits to violently shake the earth!";
    break;
  case SPELL_MISSILE_SPRAY:
    to_char = "You gesture, a flick of the wrist, missiles fire in every direction!";
    to_room = "$n gestures and fires magic missiles across the room!";
    break;
  case SPELL_FIREBLAST:
    to_char = "You gesture and flames erupt from your hands!";
    to_room = "$n gestures and and flames erupt from $s hands!";
    break;
  case SPELL_SYMBOL_OF_PAIN:
    to_char = "You channel divine wrath, a surge of pain strikes the heretic! ";
    to_room = "$n brandishes $s holy symbol, unleashing pain upon the wicked!";
    break;
  case SPELL_CHAIN_LIGHTNING:
    to_char = "Arcing bolts of lightning flare from your fingertips!";
    to_room = "Arcing bolts of lightning fly from the fingers of $n!";
    break;
  case SPELL_NOVA:
    to_char = "You explode in a shining nova of eldritch energy!";
    to_room = "You cover your eyes as $n explodes in a nova of eldritch energy!";
    break;
  case SPELL_ACID_BREATH:
    to_char = "You inhale and exhale a noxious cloud of corrosive acid!";
    to_room = "A cloud of corrosive acid erupts from the $n's jaws!";
    break;
  case SPELL_FIRE_BREATH:
    to_char = "You inhale and exhale a blazing breath of fire!";
    to_room = "$n exhales a blazing stream of fire that scorches everything in sight!";
    break;
  case SPELL_LIGHTNING_BREATH:
    to_char = "You exhale a shockwave of electrified breath!";
    to_room = "A storm of lightning blasts outward from $n's maw!";
    break;
  case SPELL_DIVINE_DECREE:
    //    inst = GET_EQ(ch, WEAR_HOLD);
    to_char = "Your voice booms a divine decree from the Most High!";
    act("Fanfare erupts as $n issues a divine proclaimation.", FALSE, ch, NULL, NULL, TO_NOTVICT | ACT_CAT(BRIEF_SONGS));
    break;
  default:
    break;
  }

  if (to_char != NULL)
    act(to_char, FALSE, ch, inst, 0, TO_CHAR);
  if (to_room != NULL)
    act(to_room, FALSE, ch, inst, 0, TO_NOTVICT | ACT_CAT(BRIEF_SPELLS_OTHER));

  for (tch = world[IN_ROOM(ch)].people; tch; tch = next_tch)
  {
    next_tch = tch->next_in_room;

    /* The skips: 1: the caster
     *            2: immortals
     *            3: if no pk on this mud, skips over all players
     *            4: pets (charmed NPCs)
     *            5: other players in the same group (if the spell is 'violent')
     *            6: Flying people if earthquake is the spell  
     *                       */
    if (tch == ch)
      continue;
    if (!IS_NPC(tch) && GET_LEVEL(tch) >= LVL_IMMORT)
      continue;
    if (!CONFIG_PK_ALLOWED && !IS_NPC(ch) && !IS_NPC(tch))
      continue;
    if (!IS_NPC(ch) && IS_NPC(tch) && AFF_FLAGGED(tch, AFF_CHARM))
      continue;
    if (!IS_NPC(tch) && spell_info[spellnum].violent && GROUP(tch) && GROUP(ch) && GROUP(ch) == GROUP(tch))
      continue;
    if ((spellnum == SPELL_EARTHQUAKE) && AFF_FLAGGED(tch, AFF_FLYING))
      continue;
    /* Doesn't matter if they die here so we don't check. -gg 6/24/98 */
    mag_damage(level, ch, tch, spellnum, 1);
    if (spellnum == SPELL_ANGELIC_AURA)
      mag_affects(level, ch, tch, spellnum, savetype);
  }
}

/*----------------------------------------------------------------------------*/
/* Begin Magic Summoning - Generic Routines and Local Globals */
/*----------------------------------------------------------------------------*/

/* Every spell which summons/gates/conjours a mob comes through here. */
/* These use act(), don't put the \r\n. */
static const char *mag_summon_msgs[] = {
    "\r\n",
    "$n makes a strange magical gesture; you feel a strong breeze!",
    "$n animates a corpse!",
    "$N appears from a cloud of thick blue smoke!",
    "$N appears from a cloud of thick green smoke!",
    "$N appears from a cloud of thick red smoke!",
    "$N disappears in a thick black cloud!"
    "As $n makes a strange magical gesture, you feel a strong breeze.",
    "As $n makes a strange magical gesture, you feel a searing heat.",
    "As $n makes a strange magical gesture, you feel a sudden chill.",
    "As $n makes a strange magical gesture, you feel the dust swirl.",
    "$n magically divides!",
    "$n animates a corpse!"};

/* Keep the \r\n because these use send_to_char. */
static const char *mag_summon_fail_msgs[] = {
    "\r\n",
    "There are no such creatures.\r\n",
    "Uh oh...\r\n",
    "Oh dear.\r\n",
    "Gosh durnit!\r\n",
    "The elements resist!\r\n",
    "You failed.\r\n",
    "There is no corpse!\r\n"};

/* Defines for Mag_Summons */
#define MOB_CLONE 1299 /**< vnum for the clone mob. */
#define OBJ_CLONE 1213 /**< vnum for clone material. */
#define MOB_ZOMBIE 1299  /**< vnum for the zombie mob. */
#define MOB_JUJU_ZOMBIE 1299
void mag_summons(int level, struct char_data *ch, struct obj_data *obj,
                 int spellnum, int savetype)
{
  struct char_data *mob = NULL;
  struct obj_data *tobj, *next_obj;
  int pfail = 0, msg = 0, fmsg = 0, num = 1, handle_corpse = FALSE, i;
  mob_vnum mob_num;

  if (ch == NULL)
    return;

  switch (spellnum)
  {
  case SPELL_CLONE:
    msg = 10;
    fmsg = rand_number(2, 6); /* Random fail message. */
    mob_num = MOB_CLONE;
    /*
     * We have designated the clone spell as the example for how to use the
     * mag_materials function.
     * In stock tbaMUD it checks to see if the character has item with
     * vnum 161 which is a set of sacrificial entrails. If we have the entrails
     * the spell will succeed,  and if not, the spell will fail 102% of the time
     * (prevents random success... see below).
     * The object is extracted and the generic cast messages are displayed.
     */
    if (!mag_materials(ch, OBJ_CLONE, NOTHING, NOTHING, TRUE, TRUE))
      pfail = 102; /* No materials, spell fails. */
    else
      pfail = 0; /* We have the entrails, spell is successfully cast. */
    break;

  case SPELL_ANIMATE_DEAD:
    if (obj == NULL || !IS_CORPSE(obj))
    {
      act(mag_summon_fail_msgs[7], FALSE, ch, 0, 0, TO_CHAR);
      return;
    }
    handle_corpse = TRUE;
    msg = 11;
    fmsg = rand_number(2, 6); /* Random fail message. */
    mob_num = MOB_JUJU_ZOMBIE;
    pfail = 10; /* 10% failure, should vary in the future. */
    break;

  case SPELL_SUMMON_REAPER:
  case SPELL_SUMMON_GOLEM:
  case SPELL_SUMMON_WRAITH:
  {
    int power, mastery, num_att, atk_x, atk_y, atk_z, hp;
    char sbuf[256], lbuf[256], dbuf[512];

    if (AFF_FLAGGED(ch, AFF_CHARM))
    {
      send_to_char(ch, "You are too giddy to command the dead!\r\n");
      return;
    }

    /* Replace any previously summoned undead pet cleanly */
    dismiss_necromancer_pets(ch, FALSE);

    if (!(mob = read_mobile(MOB_ZOMBIE, VIRTUAL)))
    {
      send_to_char(ch, "You fail to draw a servant from the realm of the dead.\r\n");
      return;
    }

    char_to_room(mob, IN_ROOM(ch));
    IS_CARRYING_W(mob) = 0;
    IS_CARRYING_N(mob) = 0;
    GET_EXP(mob) = 0;
    GET_GOLD(mob) = 0;
    GET_CLASS(mob) = NPC_CLASS_UNDEAD;
    GET_ALIGNMENT(mob) = -1000;
    GET_LEVEL(mob) = GET_LEVEL(ch);

    /* Strip aggressive/wimpy/scavenger flags and mark as a summoned undead pet */
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_AGGRESSIVE);
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_AGGR_EVIL);
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_AGGR_GOOD);
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_AGGR_NEUTRAL);
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_SCAVENGER);
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_WIMPY);
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_MEMORY);
    REMOVE_BIT_AR(MOB_FLAGS(mob), MOB_NOSUMMON);
    SET_BIT_AR(MOB_FLAGS(mob), MOB_SUMMONED);
    SET_BIT_AR(MOB_FLAGS(mob), MOB_NOCHARM);
    SET_BIT_AR(MOB_FLAGS(mob), MOB_NOSLEEP);
    SET_BIT_AR(MOB_FLAGS(mob), MOB_NO_DAZE);
    SET_BIT_AR(AFF_FLAGS(mob), AFF_CHARM);
    SET_BIT_AR(AFF_FLAGS(mob), AFF_INFRAVISION);
    SET_BIT_AR(AFF_FLAGS(mob), AFF_DETECT_INVIS);
    SET_BIT_AR(AFF_FLAGS(mob), AFF_SENSE_LIFE);

    mastery = IS_NPC(ch) ? 50 : GET_SKILL(ch, SKILL_UNDEAD_MASTERY);
    if (!IS_NPC(ch) && mastery > 0)
      check_improve(ch, SKILL_UNDEAD_MASTERY, TRUE);

    power = GET_LEVEL(ch) + (IS_NPC(ch) ? 0 : GET_RANK(ch)) +
            spells_damage(ch) + (spells_affects(ch) / 2);
    power = MAX(5, power);

    GET_MOB_MULT(mob) = MIN(200, MAX(1, (IS_NPC(ch) ? 1 : GET_RANK(ch)) + (GET_LEVEL(ch) / 20)));

    /* Base combat attributes scaled to keep pet accurate and resilient */
    mob->real_abils.str = MIN(100, 18 + GET_LEVEL(ch) / 3 + mastery / 10);
    mob->real_abils.dex = MIN(100, 16 + GET_LEVEL(ch) / 3 + mastery / 10);
    mob->real_abils.con = MIN(100, 18 + GET_LEVEL(ch) / 3 + mastery / 10);
    mob->real_abils.intel = MIN(100, 14 + GET_LEVEL(ch) / 4);
    mob->real_abils.wis = MIN(100, 14 + GET_LEVEL(ch) / 4);
    mob->real_abils.luck = MIN(100, 18 + GET_LEVEL(ch) / 3 + mastery / 8);
    mob->aff_abils = mob->real_abils;

    for (i = 0; i < MAX_ATTACKS; i++)
    {
      NPC_ATTACK_TYPE(mob, i) = 0;
      NPC_ATTACK_NUM(mob, i) = 0;
      NPC_ATTACK_X(mob, i) = 0;
      NPC_ATTACK_Y(mob, i) = 0;
      NPC_ATTACK_Z(mob, i) = 0;
      NPC_ATTACK_TG(mob, i) = 0;
    }

    if (spellnum == SPELL_SUMMON_REAPER)
    {
      /* Melee DPS Pet: high attack count, hard physical slashes, self-leech */
      mob->mob_specials.pet_role = NECRO_PET_REAPER;
      hp = MAX(200, (GET_MAX_HIT(ch) * 12 / 10) + power * 20);
      GET_AC(mob) = MAX(-400, 20 - power * 2);
      GET_HITROLL(mob) = 10 + power / 2;
      GET_DAMROLL(mob) = 5 + power / 2;

      num_att = 2 + (GET_LEVEL(ch) / 20) + (mastery >= 50 ? 1 : 0) + (mastery >= 90 ? 1 : 0);
      atk_x = MIN(30, MAX(2, 2 + power / 25));
      atk_y = MIN(40, MAX(6, 8 + GET_LEVEL(ch) / 5));
      atk_z = MIN(30000, (power * (100 + mastery / 2)) / 100);

      NPC_ATTACK_TYPE(mob, 0) = TYPE_SLASH - TYPE_HIT;
      NPC_ATTACK_NUM(mob, 0) = num_att;
      NPC_ATTACK_X(mob, 0) = atk_x;
      NPC_ATTACK_Y(mob, 0) = atk_y;
      NPC_ATTACK_Z(mob, 0) = atk_z;
      NPC_ATTACK_TG(mob, 0) = 0;
      SET_BIT_AR(MOB_FLAGS(mob), MOB_DODGE);

      snprintf(sbuf, sizeof(sbuf), "a dread reaper");
      snprintf(lbuf, sizeof(lbuf), "A dread reaper bound to %s hovers silently, scythe gleaming.\r\n", GET_NAME(ch));
      snprintf(dbuf, sizeof(dbuf), "Swathed in tattered grave-shrouds, this relentless undead reaper serves %s.\r\n", GET_NAME(ch));
      mob->player.name = strdup("reaper dread undead pet");
      mob->player.short_descr = strdup(sbuf);
      mob->player.long_descr = strdup(lbuf);
      mob->player.description = strdup(dbuf);

      act("Dark mists coil around you as $N rises, scythe in hand!", FALSE, ch, 0, mob, TO_CHAR);
      act("Dark mists coil around $n as $N rises from the shadows!", FALSE, ch, 0, mob, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
    }
    else if (spellnum == SPELL_SUMMON_GOLEM)
    {
      /* Tank / Protector Pet: huge HP, defenses, auto-rescues master */
      mob->mob_specials.pet_role = NECRO_PET_GOLEM;
      hp = MAX(400, (GET_MAX_HIT(ch) * 3) + power * 50);
      GET_AC(mob) = MAX(-600, -20 - power * 3);
      GET_HITROLL(mob) = 10 + power / 2;
      GET_DAMROLL(mob) = 4 + power / 3;

      num_att = 2 + (GET_LEVEL(ch) / 35) + (mastery >= 75 ? 1 : 0);
      atk_x = MIN(25, MAX(2, 2 + power / 30));
      atk_y = MIN(35, MAX(6, 7 + GET_LEVEL(ch) / 6));
      atk_z = MIN(30000, (power * (75 + mastery / 3)) / 100);

      NPC_ATTACK_TYPE(mob, 0) = TYPE_CRUSH - TYPE_HIT;
      NPC_ATTACK_NUM(mob, 0) = num_att;
      NPC_ATTACK_X(mob, 0) = atk_x;
      NPC_ATTACK_Y(mob, 0) = atk_y;
      NPC_ATTACK_Z(mob, 0) = atk_z;
      NPC_ATTACK_TG(mob, 0) = 0;
      SET_BIT_AR(MOB_FLAGS(mob), MOB_PARRY);
      SET_BIT_AR(MOB_FLAGS(mob), MOB_DODGE);
      for (i = 0; i < NUM_RESISTS; i++)
        GET_RESISTS(mob, i) = MIN(50, 15 + mastery / 4);

      snprintf(sbuf, sizeof(sbuf), "a bone golem");
      snprintf(lbuf, sizeof(lbuf), "A towering bone golem stands vigil over %s.\r\n", GET_NAME(ch));
      snprintf(dbuf, sizeof(dbuf), "Fused from ossified ribs and iron-hard skulls, this hulking golem shields %s.\r\n", GET_NAME(ch));
      mob->player.name = strdup("golem bone undead pet");
      mob->player.short_descr = strdup(sbuf);
      mob->player.long_descr = strdup(lbuf);
      mob->player.description = strdup(dbuf);

      act("Bones erupt from the earth and knit together into $N!", FALSE, ch, 0, mob, TO_CHAR);
      act("Bones erupt from the earth before $n, knitting together into $N!", FALSE, ch, 0, mob, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
    }
    else /* SPELL_SUMMON_WRAITH */
    {
      /* Magic / Drain Pet: ethereal strikes + shadow magic bolt each combat round */
      mob->mob_specials.pet_role = NECRO_PET_WRAITH;
      hp = MAX(180, GET_MAX_HIT(ch) + power * 18);
      GET_AC(mob) = MAX(-450, 10 - power * 2);
      GET_HITROLL(mob) = 12 + power / 2;
      GET_DAMROLL(mob) = 4 + power / 3;

      num_att = 2 + (GET_LEVEL(ch) / 25) + (mastery >= 60 ? 1 : 0);
      atk_x = MIN(25, MAX(2, 2 + power / 30));
      atk_y = MIN(35, MAX(5, 6 + GET_LEVEL(ch) / 6));
      atk_z = MIN(30000, (power * (80 + mastery / 2)) / 100);

      NPC_ATTACK_TYPE(mob, 0) = TYPE_CLAW - TYPE_HIT;
      NPC_ATTACK_NUM(mob, 0) = num_att;
      NPC_ATTACK_X(mob, 0) = atk_x;
      NPC_ATTACK_Y(mob, 0) = atk_y;
      NPC_ATTACK_Z(mob, 0) = atk_z;
      NPC_ATTACK_TG(mob, 0) = 0;
      SET_BIT_AR(MOB_FLAGS(mob), MOB_EVADE);
      SET_BIT_AR(AFF_FLAGS(mob), AFF_FLYING);

      snprintf(sbuf, sizeof(sbuf), "a shadow wraith");
      snprintf(lbuf, sizeof(lbuf), "A chilling shadow wraith floats beside %s.\r\n", GET_NAME(ch));
      snprintf(dbuf, sizeof(dbuf), "A spectral horror woven from grave-cold shadow, channeling dark magic for %s.\r\n", GET_NAME(ch));
      mob->player.name = strdup("wraith shadow undead pet");
      mob->player.short_descr = strdup(sbuf);
      mob->player.long_descr = strdup(lbuf);
      mob->player.description = strdup(dbuf);

      act("The air freezes as $N coalesces from shadow to serve you!", FALSE, ch, 0, mob, TO_CHAR);
      act("The air freezes as $N coalesces from shadow beside $n!", FALSE, ch, 0, mob, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
    }

    GET_MAX_HIT(mob) = hp;
    GET_HIT(mob) = hp;
    mob->mob_specials.damnodice = atk_x;
    mob->mob_specials.damsizedice = atk_y;

    load_mtrigger(mob);
    add_follower(mob, ch);
    if (GROUP(ch))
      join_group(mob, GROUP(ch));
    return;
  }

  default:
    return;
  }

  if (AFF_FLAGGED(ch, AFF_CHARM))
  {
    send_to_char(ch, "You are too giddy to have any followers!\r\n");
    return;
  }
  if (rand_number(0, 101) < pfail)
  {
    send_to_char(ch, "%s", mag_summon_fail_msgs[fmsg]);
    return;
  }
  for (i = 0; i < num; i++)
  {
    if (!(mob = read_mobile(mob_num, VIRTUAL)))
    {
      send_to_char(ch, "You don't quite remember how to make that creature.\r\n");
      return;
    }
    char_to_room(mob, IN_ROOM(ch));
    IS_CARRYING_W(mob) = 0;
    IS_CARRYING_N(mob) = 0;
    SET_BIT_AR(AFF_FLAGS(mob), AFF_CHARM);
    if (spellnum == SPELL_CLONE)
    {
      char desc[80];
      strcpy(desc, "A Clone of ");
      strcat(desc, GET_NAME(ch));
      strcat(desc, ".\n\r");
      send_to_char(ch, "%s\n\r", desc);
      /* Don't mess up the prototype; use new string copies. */
      mob->player.name = strdup(GET_NAME(ch));
      mob->player.short_descr = strdup(GET_NAME(ch));
      mob->player.long_descr = strdup(desc);
    }
    act(mag_summon_msgs[msg], FALSE, ch, 0, mob, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
    load_mtrigger(mob);
    add_follower(mob, ch);

    if (GROUP(ch) && GROUP_LEADER(GROUP(ch)) == ch)
      join_group(mob, GROUP(ch));
  }
  if (handle_corpse)
  {
    for (tobj = obj->contains; tobj; tobj = next_obj)
    {
      next_obj = tobj->next_content;
      obj_from_obj(tobj);
      obj_to_char(tobj, mob);
    }
    extract_obj(obj);
  }
}

/* Clean up the defines used for mag_summons. */
#undef MOB_CLONE
#undef OBJ_CLONE
#undef MOB_ZOMBIE

/*----------------------------------------------------------------------------*/
/* End Magic Summoning - Generic Routines and Local Globals */
/*----------------------------------------------------------------------------*/

void mag_points(int level, struct char_data *ch, struct char_data *victim,
                int spellnum, int savetype)
{
  int healing = 0;
  int skill = 0;
  int modifier = 0;
  bool dampen = FALSE;
  struct obj_data *inst;

  if (!IS_NPC(ch))
  {
    skill = GET_SKILL(ch, spellnum);
    skill += combat_power(ch);
  }
  else
  {
    skill = 1 + ch->mob_specials.mob_mult;
    skill *= 5;
  }

  if (IS_BARD(ch))
    inst = GET_EQ(ch, WEAR_HOLD);
  else
    inst = GET_EQ(ch, WEAR_HOLD);

  if (victim == NULL)
    return;

  switch (spellnum)
  {
  case SPELL_HEAL:
    modifier = 15;
    act("$n utters a prayer and $N is healed!", FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_HEALS_OTHER));
    act("You utter a prayer and $N is healed!", FALSE, ch, 0, victim, TO_CHAR);
    send_to_char(victim, "Your wounds are healed!\n\r");
    break;
  case SPELL_POWERHEAL:
    modifier = 25;
    act("$n utters a prayer and $N is powerfully healed!", FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_HEALS_OTHER));
    act("You utter a prayer and $N is powerfully healed!", FALSE, ch, 0, victim, TO_CHAR);
    send_to_char(victim, "Your wounds are powerfully healed!\n\r");
    break;
  case SPELL_MIRACLE:
    modifier = 50;
    act("$n utters a prayer and $N is miraculously healed!", FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_HEALS_OTHER));
    act("You utter a prayer and $N is miraculously healed!", FALSE, ch, 0, victim, TO_CHAR);
    send_to_char(victim, "Your wounds are miraculously healed!\n\r");
    break;
  case SPELL_BARD_HEAL:
    modifier = 10;
    act("Softly playing $p mends the wounds of $N.", FALSE, ch, inst, victim, TO_CHAR);
    send_to_char(victim, "You wounds are mended!\n\r");
    break;
  case SPELL_BARD_HEAL2:
    modifier = 20;
    act("Softly playing $p heals the wounds of $N.", FALSE, ch, inst, victim, TO_CHAR);
    send_to_char(victim, "You wounds are healed!\n\r");
    break;
  case SPELL_BARD_HEAL3:
    modifier = 45;
    act("Vigorously playing $p heals the wounds of $N!", FALSE, ch, inst, victim, TO_CHAR);
    send_to_char(victim, "You are miraculously healed!\n\r");
    break;
  case SPELL_HAND_OF_GOD:
    modifier = 1;
    act("The hand of God descends from heaven and bathes $N in healing light.", FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_HEALS_OTHER));
    act("You call upon the hand of God to touch $N with healing!", FALSE, ch, 0, victim, TO_CHAR);
    send_to_char(victim, "The hand of God descends from heaven and bathes you in healing light.\r\n");
    break;
  case SPELL_DIVINE_AID: /* dg spell, NPC only*/
    modifier = 1;
    send_to_room(IN_ROOM(victim), "\r\n");
    send_to_room(IN_ROOM(victim), "The Most High intervenes on the behalf of %s!\r\n", GET_SHORT(victim));
    send_to_char(victim, "The Most High intervenes on your behalf!\r\n");
    break;
  case SPELL_RESTORE:
    modifier = 1;
    send_to_char(victim, "You are fully restored by the Most High.\r\n");
    REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_PURGATORY);
    GET_PURGATORY(victim) = 0;
    break;

  default:
    modifier = 1;
    send_to_char(victim, "Default healing spell used on you!!\n\r");
    break;
  }

  if (!IS_NPC(ch))
  {
    if (spellnum == SPELL_BARD_HEAL3)
    {
      if (IS_NPC(victim))
      {
        modifier *= 25;
        healing = (level + skill) * modifier;
      }
      else
        healing = (level + skill) * modifier;
    }
    else if (spellnum == SPELL_BARD_HEAL2)
    {
      if (IS_NPC(victim))
      {
        modifier *= 15;
        healing = (level + skill) * modifier;
      }
      else
        healing = (GET_MAX_HIT(victim) / 20);
    }
    else if (spellnum == SPELL_BARD_HEAL)
    {
      if (IS_NPC(victim))
      {
        modifier *= 15;
        healing = (level + skill) * modifier;
      }
      else
        healing = (GET_MAX_HIT(victim) / 30);
    }
    if (!IS_NPC(ch) && GET_SKILL(ch, SKILL_MAGICAL_MELODY))
    {
      if (rand_number(1, 101) > GET_SKILL(ch, SKILL_MAGICAL_MELODY))
      {
        check_improve(ch, SKILL_MAGICAL_MELODY, FALSE);
      }
      else
      {
        check_improve(ch, SKILL_MAGICAL_MELODY, TRUE);
        if (GET_SKILL(ch, SKILL_MAGICAL_MELODY) > rand_number(1, 300))
        {
          send_to_char(ch, "The magical melody greatly increases your healing!\n\r");
          modifier += 2;
        }
        else
        {
          modifier += 1;
        }
      }
    }
    if (AFF_FLAGGED(ch, AFF_SUITE_OF_SERAPHIM))
    {
      send_to_char(ch, "Your harmonic chant warms %s's heart!\n\r", GET_NAME(victim));
      modifier += 5;
    }
    if (GET_SKILL(ch, SKILL_BEDSIDE_MANNER))
    {
      if (rand_number(1, 101) > GET_SKILL(ch, SKILL_BEDSIDE_MANNER))
      {
        check_improve(ch, SKILL_BEDSIDE_MANNER, FALSE);
      }
      else
      {
        send_to_char(ch, "Your bedside manner cheers %s up!\n\r", GET_NAME(victim));
        check_improve(ch, SKILL_BEDSIDE_MANNER, TRUE);
        modifier += 2;
      }
    }
    if (AFF_FLAGGED(ch, AFF_SLOW_DANCE)) // Slow Dance aff
    {
      modifier += 5;
      send_to_char(ch, "The slow dance makes healing %s easier!\n\r", GET_NAME(victim));
      send_to_char(victim, "The slow dance increases the healing from %s.\r\n", GET_NAME(ch));
    }
  }
  if (IS_NPC(ch))
    modifier *= 25;

  if (IS_NPC(ch))
  {
    if (spellnum == SPELL_HAND_OF_GOD || spellnum == SPELL_DIVINE_AID)
      healing = GET_MAX_HIT(victim);
    else
      healing = (level + skill) * modifier;
  }
  else if (!IS_NPC(ch))
  {
    if (spellnum == SPELL_HAND_OF_GOD)
    {
      if (IS_NPC(victim))
      {
        if (victim->master != NULL)
          healing = GET_MAX_HIT(victim);
        else
          healing = 0;
      }
      else
      {
        healing = GET_MAX_HIT(victim);
      }
    }
    else
      healing = (level + skill) * modifier;
  }
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_MAGIC_DAMPEN))
    dampen = TRUE;
  else if (ROOM_FLAGGED(IN_ROOM(victim), ROOM_MAGIC_DAMPEN))
    dampen = TRUE;

  if (dampen)
  {
    if (!IS_NPC(ch))
      healing /= 2;
  }
  if (spellnum == SPELL_RESTORE)
  {
    GET_HIT(victim) = GET_MAX_HIT(victim);
    GET_MANA(victim) = GET_MAX_MANA(victim);
    GET_MOVE(victim) = GET_MAX_MOVE(victim);
  }
  else
  {
    GET_HIT(victim) = MIN(GET_MAX_HIT(victim), GET_HIT(victim) + healing);
    GET_MOVE(victim) = MIN(GET_MAX_MOVE(victim), GET_MOVE(victim) + healing);
  }
  update_pos(victim);
}

void mag_unaffects(int level, struct char_data *ch, struct char_data *victim,
                   int spellnum, int type)
{
  int spell = 0, msg_not_affected = TRUE;
  const char *to_vict = NULL, *to_room = NULL;

  if (victim == NULL)
    return;

  switch (spellnum)
  {
  case SPELL_DIVINE_AID:
  case SPELL_RESTORE:
  case SPELL_HAND_OF_GOD:
  case SPELL_POWERHEAL:
  case SPELL_MIRACLE:
  case SPELL_HEAL:
    /* Heal also restores health, so don't give the "no effect" message if the
     * target isn't afflicted by the 'blindness' spell. */
    msg_not_affected = FALSE;
    /* fall-through */
  case SPELL_CURE_BLIND:
    spell = SPELL_BLINDNESS;
    to_vict = "Your vision returns!";
    to_room = "There's a momentary gleam in $n's eyes.";
    break;
  case SPELL_REMOVE_POISON:
    spell = SPELL_POISON;
    to_vict = "A warm feeling runs through your body!";
    to_room = "$n looks better.";
    break;
  case SPELL_REMOVE_CURSE:
    spell = SPELL_CURSE;
    to_vict = "You don't feel so unlucky.";
    to_room = "The curse on $n dissipates.";
    break;
  case SPELL_CURE_PARA:
    spell = SPELL_PARALYZE;
    to_vict = "You regain full control of your limbs.";
    to_room = "The paralysis on $n is cured.";
    break;
  case SPELL_CURE_SLOW:
    spell = SPELL_SLOW;
    to_vict = "You begin moving at your normal speed.";
    to_room = "$n begins moving at normal speed.";
    break;
  case SPELL_CURE_WITHER:
    spell = SPELL_WITHER;
    to_vict = "Your limbs are no longer withered.";
    to_room = "$n is no longer withered.";
    break;
  default:
    log("SYSERR: unknown spellnum %d passed to mag_unaffects.", spellnum);
    return;
  }

  if (!affected_by_spell(victim, spell))
  {
    if (msg_not_affected)
      send_to_char(ch, "%s", CONFIG_NOEFFECT);
    return;
  }

  affect_from_char(victim, spell);
  if (to_vict != NULL)
    act(to_vict, FALSE, victim, 0, ch, TO_CHAR);
  if (to_room != NULL)
    act(to_room, TRUE, victim, 0, ch, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
}

void mag_alter_objs(int level, struct char_data *ch, struct obj_data *obj,
                    int spellnum, int savetype)
{
  const char *to_char = NULL, *to_room = NULL;

  if (obj == NULL)
    return;

  switch (spellnum)
  {
  case SPELL_BLESS:
    if (!OBJ_FLAGGED(obj, ITEM_BLESS) &&
        (GET_OBJ_WEIGHT(obj) <= 5 * GET_LEVEL(ch)))
    {
      SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_BLESS);
      to_char = "$p glows briefly.";
    }
    break;
  case SPELL_CURSE:
    if (!OBJ_FLAGGED(obj, ITEM_NODROP))
    {
      SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_NODROP);
      if (GET_OBJ_TYPE(obj) == ITEM_WEAPON)
        GET_OBJ_VAL(obj, 2)
      --;
      to_char = "$p briefly glows red.";
    }
    break;
  case SPELL_INVISIBLE:
    if (!OBJ_FLAGGED(obj, ITEM_NOINVIS) && !OBJ_FLAGGED(obj, ITEM_INVISIBLE))
    {
      SET_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_INVISIBLE);
      to_char = "$p vanishes.";
    }
    break;
  case SPELL_POISON:
    if (((GET_OBJ_TYPE(obj) == ITEM_DRINKCON) ||
         (GET_OBJ_TYPE(obj) == ITEM_FOUNTAIN) ||
         (GET_OBJ_TYPE(obj) == ITEM_FOOD)) &&
        !GET_OBJ_VAL(obj, 3))
    {
      GET_OBJ_VAL(obj, 3) = 1;
      to_char = "$p steams briefly.";
    }
    break;
  case SPELL_REMOVE_CURSE:
    if (OBJ_FLAGGED(obj, ITEM_NODROP))
    {
      REMOVE_BIT_AR(GET_OBJ_EXTRA(obj), ITEM_NODROP);
      if (GET_OBJ_TYPE(obj) == ITEM_WEAPON)
        GET_OBJ_VAL(obj, 2)
      ++;
      to_char = "$p briefly glows blue.";
    }
    break;
  case SPELL_REMOVE_POISON:
    if (((GET_OBJ_TYPE(obj) == ITEM_DRINKCON) ||
         (GET_OBJ_TYPE(obj) == ITEM_FOUNTAIN) ||
         (GET_OBJ_TYPE(obj) == ITEM_FOOD)) &&
        GET_OBJ_VAL(obj, 3))
    {
      GET_OBJ_VAL(obj, 3) = 0;
      to_char = "$p steams briefly.";
    }
    break;
  }

  if (to_char == NULL)
    send_to_char(ch, "%s", CONFIG_NOEFFECT);
  else
    act(to_char, TRUE, ch, obj, 0, TO_CHAR);

  if (to_room != NULL)
    act(to_room, TRUE, ch, obj, 0, TO_ROOM);
  else if (to_char != NULL)
    act(to_char, TRUE, ch, obj, 0, TO_ROOM);
}

void mag_creations(int level, struct char_data *ch, int spellnum)
{
  struct obj_data *tobj;
  obj_vnum z;

  if (ch == NULL)
    return;
  /* level = MAX(MIN(level, LVL_IMPL), 1); - Hm, not used. */

  switch (spellnum)
  {
  case SPELL_CREATE_FOOD:
    z = 10;
    break;
  default:
    send_to_char(ch, "Spell unimplemented, it would seem.\r\n");
    return;
  }

  if (!(tobj = read_object(z, VIRTUAL)))
  {
    send_to_char(ch, "I seem to have goofed.\r\n");
    log("SYSERR: spell_creations, spell %d, obj %d: obj not found",
        spellnum, z);
    return;
  }
  obj_to_char(tobj, ch);
  act("$n creates $p.", FALSE, ch, tobj, 0, TO_ROOM | ACT_CAT(BRIEF_AFFECTS_OTHER));
  act("You create $p.", FALSE, ch, tobj, 0, TO_CHAR);
  load_otrigger(tobj);
}

void mag_rooms(int level, struct char_data *ch, int spellnum)
{
  room_rnum rnum;
  int duration = 0;
  bool failure = FALSE;
  event_id IdNum = eNULL;
  const char *msg = NULL;
  const char *room = NULL;

  rnum = IN_ROOM(ch);

  if (ROOM_FLAGGED(rnum, ROOM_NOMAGIC))
    failure = TRUE;

  switch (spellnum)
  {
  case SPELL_BLAZE_OF_INSIGHT:
    IdNum = eSPL_BLAZE_OF_INSIGHT;
    if (ROOM_FLAGGED(rnum, ROOM_BLAZE_INSIGHT))
    {
      send_to_char(ch, "The room is already ablaze with insight.\r\n");
      return;
    }
    if (!ROOM_FLAGGED(rnum, ROOM_BLAZE_INSIGHT))
    {
      perform_set_dg_var(ch, ch, "blaze 1");
      duration = GET_LEVEL(ch);
      SET_BIT_AR(ROOM_FLAGS(rnum), ROOM_BLAZE_INSIGHT);
      msg = "You channel your insight into a blazing ball of pure light!";
      room = "$n sets the room alight with blazing insight!";
    }
    break;

  case SPELL_AURA_OF_HEALING:
    IdNum = eSPL_AURA_OF_HEALING;
    if (ROOM_FLAGGED(rnum, ROOM_AURA_HEALING))
    {
      send_to_char(ch, "There is already an aura of healing in this room.\r\n");
      return;
    }
    if (!ROOM_FLAGGED(rnum, ROOM_AURA_HEALING))
    {
      perform_set_dg_var(ch, ch, "aura 1");
      duration = GET_LEVEL(ch);
      SET_BIT_AR(ROOM_FLAGS(rnum), ROOM_AURA_HEALING);
      msg = "You cast an shield the room in an aura of healing.";
      room = "$n shields the room in an aura of healing.";
    }
    break;

  case SPELL_DARKNESS:
    IdNum = eSPL_DARKNESS;
    if (ROOM_FLAGGED(rnum, ROOM_MAGICAL_DARKNESS))
      failure = TRUE;

    duration = 30;
    SET_BIT_AR(ROOM_FLAGS(rnum), ROOM_MAGICAL_DARKNESS);

    msg = "You cast a shroud of darkness upon the area.";
    //    room = "$n casts a shroud of darkness upon this area.";
    break;

  case SPELL_CONSECRATE:
    if (!IS_GOOD(ch))
    {
      send_to_char(ch, "You are not holy enough to consecrate this room!\r\n");
      return;
    }
    if (ROOM_FLAGGED(rnum, ROOM_CONSECRATE) || ROOM_FLAGGED(rnum, ROOM_DESECRATE))
    {
      send_to_char(ch, "You are unable to consecrate this room!\r\n");
      return;
    }
    else
    {
      IdNum = eSPL_CONSECRATE;
      if (IS_NPC(ch))
        duration = GET_LEVEL(ch) + ch->mob_specials.mob_mult;
      else
        duration = GET_LEVEL(ch) + GET_SKILL(ch, SPELL_CONSECRATE);
      SET_BIT_AR(ROOM_FLAGS(rnum), ROOM_CONSECRATE);
      msg = "You consecrate your immedite area with holy water and a benediction.";
      room = "$n consecrates the the room with some prayers and chanting.";
      break;
    }

  case SPELL_DESECRATE:
    if (!IS_EVIL(ch))
    {
      send_to_char(ch, "You are not evil enough to desecrate this room!\r\n");
      return;
    }
    if (ROOM_FLAGGED(rnum, ROOM_CONSECRATE) || ROOM_FLAGGED(rnum, ROOM_DESECRATE))
    {
      send_to_char(ch, "You are unable to desecrate this room!\r\n");
      return;
    }
    else
    {
      IdNum = eSPL_DESECRATE;
      if (IS_NPC(ch))
        duration = GET_LEVEL(ch) + ch->mob_specials.mob_mult;
      else
        duration = GET_LEVEL(ch) + GET_SKILL(ch, SPELL_DESECRATE);
      SET_BIT_AR(ROOM_FLAGS(rnum), ROOM_DESECRATE);
      msg = "You perform an unholy ritual and desecrate your immediate area.";
      room = "$n desecrates the the room with a dark ritual.";
      break;
    }
    if (failure || IdNum == eNULL)
    {
      send_to_char(ch, "You failed!\r\n");
      return;
    }
  }
  send_to_char(ch, "%s\r\n", msg);
  act(room, FALSE, ch, 0, 0, TO_ROOM);

  NEW_EVENT(IdNum, &world[rnum], NULL, duration * PASSES_PER_SEC);
}
