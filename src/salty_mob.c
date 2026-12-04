/**************************************************************************
 * File: salty_mob.c
 * Usage: NPC combat routines, multi-target attacks, enhanced parry,
 *        THAC0, mob target switching, and NPC disarm.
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
#include "dg_scripts.h"
#include "salty.h"

void fight_sanity(struct char_data *ch, struct char_data *victim)
{
  if (!FIGHTING(victim))
    set_fighting(victim, ch);
  if (!FIGHTING(ch))
    set_fighting(ch, victim);
}

int wtype_count(struct char_data *mob, int slot)
{
  int count;

  if (!IS_NPC(mob) || slot < 0 || slot >= MAX_ATTACKS)
    return 0;

  count = NPC_ATTACK_NUM(mob, slot);
  if (count > 0)
  {
    if (IS_AFFECTED(mob, AFF_HASTE))
      count++;
    if (IS_AFFECTED(mob, AFF_SLOW))
      count--;
    if (IS_AFFECTED(mob, AFF_WITHER))
      count--;
  }

  return MAX(0, count);
}

static void mob_strike_target(struct char_data *mob, struct char_data *tank,
                              struct char_data *target, int type_attack,
                              int num_attack, int x, int y, int z)
{
  int i;

  for (i = 0; i < num_attack; i++)
  {
    if (GET_POS(mob) != POS_FIGHTING || GET_POS(target) <= POS_DEAD)
      break;

    if (tank && GET_POS(tank) == POS_FIGHTING && AFF_FLAGGED(tank, AFF_DEFENSE))
    {
      if (perform_enhanced_parry(tank, target))
        continue;

      mob_hit(mob, target, type_attack, x, y, z);
      check_improve(tank, SKILL_ENHANCED_PARRY, FALSE);
      fight_sanity(mob, tank);
    }
    else
    {
      mob_hit(mob, target, type_attack, x, y, z);
    }
  }
}

void mob_hit_tank(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z)
{
  int n, attacks;

  if (!IS_NPC(mob) || GET_POS(mob) != POS_FIGHTING)
    return;

  /* Default if mob is not set with advanced attacks */
  if (NPC_ATTACK_X(mob, 0) == 0)
    x = mob->mob_specials.damnodice;
  if (NPC_ATTACK_Y(mob, 0) == 0)
    y = mob->mob_specials.damsizedice;
  if (NPC_ATTACK_Z(mob, 0) == 0)
    z = GET_DAMROLL(mob);

  attacks = MIN(num_attack, 25);
  for (n = 0; n < attacks; n++)
  {
    if (GET_POS(mob) != POS_FIGHTING || GET_POS(victim) <= POS_DEAD)
      break;
    mob_hit(mob, victim, type_attack, x, y, z);
  }
}

void mob_hit_room(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z)
{
  struct char_data *tch, *next_tch;
  struct char_data *tank;

  if (!IS_NPC(mob) || (IS_NPC(victim) && !AFF_FLAGGED(victim, AFF_CHARM)) || GET_POS(mob) != POS_FIGHTING)
    return;

  tank = FIGHTING(mob);

  for (tch = world[IN_ROOM(victim)].people; tch; tch = next_tch)
  {
    next_tch = tch->next_in_room;
    if (GET_POS(mob) != POS_FIGHTING)
      break;
    if ((IS_NPC(tch) && !AFF_FLAGGED(tch, AFF_CHARM)) || tch == mob || PRF_FLAGGED(tch, PRF_NOHASSLE))
      continue;

    mob_strike_target(mob, tank, tch, type_attack, num_attack, x, y, z);
  }
}

void mob_hit_attackers(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z)
{
  struct char_data *tank, *tch, *next_tch;

  if (!IS_NPC(mob) || GET_POS(mob) != POS_FIGHTING)
    return;

  tank = FIGHTING(mob);

  for (tch = world[IN_ROOM(victim)].people; tch; tch = next_tch)
  {
    next_tch = tch->next_in_room;
    if (GET_POS(mob) != POS_FIGHTING)
      break;
    if ((IS_NPC(tch) && !AFF_FLAGGED(tch, AFF_CHARM)) || tch == mob || IN_ROOM(mob) != IN_ROOM(tch) || PRF_FLAGGED(tch, PRF_NOHASSLE))
      continue;

    if (FIGHTING(tch) == mob)
      mob_strike_target(mob, tank, tch, type_attack, num_attack, x, y, z);
  }
}

void mob_hit_group(struct char_data *mob, int type_attack, int num_attack, int x, int y, int z)
{
  struct char_data *groupie;
  struct char_data *tank;
  struct iterator_data Iterator;

  if (!IS_NPC(mob) || GET_POS(mob) != POS_FIGHTING)
    return;

  tank = FIGHTING(mob);
  if (!tank || !GROUP(tank) || !GROUP(tank)->members || !GROUP(tank)->members->iSize)
    return;

  groupie = (struct char_data *)merge_iterator(&Iterator, GROUP(tank)->members);
  for (; groupie; groupie = next_in_list(&Iterator))
  {
    if (GET_POS(mob) != POS_FIGHTING)
      break;
    if ((IS_NPC(groupie) && !AFF_FLAGGED(groupie, AFF_CHARM)) || IN_ROOM(mob) != IN_ROOM(groupie) || PRF_FLAGGED(groupie, PRF_NOHASSLE))
      continue;

    mob_strike_target(mob, tank, groupie, type_attack, num_attack, x, y, z);
  }
  remove_iterator(&Iterator);
}

int perform_enhanced_parry(struct char_data *ch, struct char_data *helping)
{
  struct char_data *mob = FIGHTING(ch);
  char buf[256];
  int skill, chance;

  if (ch == helping || !mob)
    return FALSE;

  skill = GET_SKILL(ch, SKILL_ENHANCED_PARRY) + GET_LUCK(ch) + GET_DEX(ch);
  chance = rand_number(1, 600);

  if (skill >= chance)
  {
    snprintf(buf, sizeof(buf), "%s lunges and parries %s's attack directed at %s!",
             GET_NAME(ch), GET_NAME(mob), GET_NAME(helping));
    act(buf, FALSE, ch, 0, mob, TO_NOTVICT | ACT_CAT(BRIEF_COMBAT_OTHER));
    act("$n group parries your attack!", FALSE, ch, 0, mob, TO_VICT);
    snprintf(buf, sizeof(buf), "You lunge and parry the attack directed at %s!",
             GET_NAME(helping));
    act(buf, FALSE, ch, 0, mob, TO_CHAR);
    check_improve(ch, SKILL_ENHANCED_PARRY, TRUE);

    if (GET_SKILL(ch, SKILL_RIPOSTE) > 0)
    {
      if (GET_SKILL(ch, SKILL_RIPOSTE) + GET_STR(ch) + GET_LUCK(ch) >= rand_number(1, 200))
      {
        check_improve(ch, SKILL_RIPOSTE, TRUE);
        hit(ch, mob, SKILL_RIPOSTE);
      }
      else
        check_improve(ch, SKILL_RIPOSTE, FALSE);
    }

    return TRUE;
  }

  return FALSE;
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
    calc_thaco -= (GET_HITROLL(ch) + (combat_power(ch) / 10)); /* Don't add more here or else NPC armor has to get below -1000 at endgame */

    if (GET_CLASS(ch) == CLASS_WIZARD || GET_CLASS(ch) == CLASS_NECROMANCER)
      calc_thaco -= GET_INT(ch); /* Intelligence helps! */
    else if (GET_CLASS(ch) == CLASS_PRIEST)
      calc_thaco -= GET_WIS(ch); /* So does wisdom */

    if (IS_FIGHTER(ch) && GET_SKILL(ch, SKILL_UNARMED_COMBAT))
    {
      if (is_fighter_unarmed(ch))
        calc_thaco -= str_app[STRENGTH_APPLY_INDEX(ch)].tohit;
    }
    else if (GET_EQ(ch, WEAR_WIELD))
    {
      calc_thaco -= GET_OBJ_VAL(GET_EQ(ch, WEAR_WIELD), 0);
    }
  }
  else
  {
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

  /* Calculate the raw armor including magic armor. Lower AC is better for defender. */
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
            skill = GET_SKILL(victim, SPELL_MIRROR_IMAGE) + GET_INT(victim) + GET_LUCK(victim) + aff->modifier;
            threshold = rand_number(50, 1000);
            if (skill >= threshold)
            {
              if (aff->modifier > 0)
              {
                act("$N is fooled and attacks a mirror image of $n!", FALSE, victim, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_DEFENSE_OTHER));
                act("You are fooled by another of $n's mirror images!", FALSE, victim, 0, ch, TO_VICT | ACT_CAT(BRIEF_OWN_DEFENSE));
                act("You smile and watch $N attack a mirror image of you!", FALSE, victim, 0, ch, TO_CHAR | ACT_CAT(BRIEF_OWN_DEFENSE));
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
          act("$n evades $N's attack!", FALSE, victim, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_DEFENSE_OTHER));
          act("$n evades your attack!", FALSE, victim, 0, ch, TO_VICT | ACT_CAT(BRIEF_OWN_DEFENSE));
          act("You evade $N's attack!", FALSE, victim, 0, ch, TO_CHAR | ACT_CAT(BRIEF_OWN_DEFENSE));
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          check_improve(victim, SKILL_EVADE, TRUE);
          return;
        }
        else
          check_improve(victim, SKILL_EVADE, FALSE);
      }

      if (GET_SKILL(victim, SKILL_SHIELD_BLOCK) > 0 && GET_EQ(victim, WEAR_SHIELD) && !AFF_FLAGGED(victim, AFF_OFFENSE))
      {
        skill = GET_SKILL(victim, SKILL_SHIELD_BLOCK) + GET_STR(victim) + GET_LUCK(victim) + GET_CON(victim);
        if (AFF_FLAGGED(victim, AFF_DEFENSE))
          skill += GET_SKILL(victim, SKILL_DEFENSIVE_STANCE);
        test = rand_number(50, 1000);
        if (skill >= test)
        {
          act("$n blocks $N's attack with $s shield!", FALSE, victim, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_DEFENSE_OTHER));
          act("$n blocks your attack with $s shield!", FALSE, victim, 0, ch, TO_VICT | ACT_CAT(BRIEF_OWN_DEFENSE));
          act("You block $N's attack with your shield!", FALSE, victim, 0, ch, TO_CHAR | ACT_CAT(BRIEF_OWN_DEFENSE));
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
        skill = GET_SKILL(victim, SKILL_PARRY) + GET_STR(victim) + GET_LUCK(victim);
        if (AFF_FLAGGED(victim, AFF_DEFENSE))
          skill += GET_SKILL(victim, SKILL_DEFENSIVE_STANCE);
        test = rand_number(50, 1000);
        if (skill >= test)
        {
          act("$n parries $N's attack!", FALSE, victim, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_DEFENSE_OTHER));
          act("$n parries your attack!", FALSE, victim, 0, ch, TO_VICT | ACT_CAT(BRIEF_OWN_DEFENSE));
          act("You parry $N's attack!", FALSE, victim, 0, ch, TO_CHAR | ACT_CAT(BRIEF_OWN_DEFENSE));
          if (GET_POS(victim) != POS_FIGHTING)
            set_fighting(victim, ch);
          check_improve(victim, SKILL_PARRY, TRUE);
          if (GET_SKILL(victim, SKILL_RIPOSTE) > 0)
          {
            if (GET_SKILL(victim, SKILL_RIPOSTE) + GET_STR(victim) + GET_LUCK(victim) >= rand_number(1, 200))
            {
              check_improve(victim, SKILL_RIPOSTE, TRUE);
              hit(victim, ch, SKILL_RIPOSTE);
            }
            else
              check_improve(victim, SKILL_RIPOSTE, FALSE);
          }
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
          act("$n dodges $N's attack!", FALSE, victim, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_DEFENSE_OTHER));
          act("$n dodges your attack!", FALSE, victim, 0, ch, TO_VICT | ACT_CAT(BRIEF_OWN_DEFENSE));
          act("You dodge $N's attack!", FALSE, victim, 0, ch, TO_CHAR | ACT_CAT(BRIEF_OWN_DEFENSE));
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
    dam += dice(x, y) + z;
    dam += str_app[STRENGTH_APPLY_INDEX(ch)].todam;
    dam += GET_DAMROLL(ch);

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
        act("$n's mana shield absorbs $N's attack!", FALSE, victim, 0, ch, TO_NOTVICT | ACT_CAT(BRIEF_DEFENSE_OTHER));
        act("$n absorbs your attack with $s mana shield!", FALSE, victim, 0, ch, TO_VICT | ACT_CAT(BRIEF_OWN_DEFENSE));
        act("You absorb $N's attack with your mana shield!", FALSE, victim, 0, ch, TO_CHAR | ACT_CAT(BRIEF_OWN_DEFENSE));
        if (GET_POS(victim) != POS_FIGHTING)
          set_fighting(victim, ch);
        check_improve(victim, SKILL_EVADE, TRUE);
        return;
      }
      else
      {
        struct affected_type *mana, *next_mana;
        send_to_char(victim, "Your mana shield cannot protect you anymore.\r\n");
        for (mana = victim->affected; mana; mana = next_mana)
        {
          next_mana = mana->next;
          if (mana->spell == spell_type(victim, SPELL_MANASHIELD))
          {
            affect_remove(victim, mana);
            REMOVE_BIT_AR(AFF_FLAGS(victim), AFF_MANASHIELD);
          }
        }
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

  if (!(victim = get_char_vis(ch, buf, NULL, FIND_CHAR_ROOM)))
    return;

  if (GET_EQ(victim, WEAR_WIELD))
    obj_to_char(unequip_char(victim, WEAR_WIELD), victim);

  if (GET_MOB_VNUM(ch) == 2110) /* Xolotl */
  {
    send_to_char(victim, "%s%s savagely bites your arm, resulting in a fountain of blood!%s\n\r", CCRED(victim, C_SPR), GET_SHORT(ch), CCNRM(victim, C_SPR));
    act("$n savagely bites $N's arm, resulting in a fountain of blood!", FALSE, ch, NULL, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
  }
  else
    send_to_char(victim, "NPC DISARM\r\n");
}

void check_mob_switch(struct char_data *ch)
{
  struct char_data *victim;

  if (!IS_NPC(ch) || !MOB_FLAGGED(ch, MOB_SWITCHES) || GET_POS(ch) != POS_FIGHTING)
    return;

  for (victim = world[IN_ROOM(ch)].people; victim; victim = victim->next_in_room)
  {
    if (victim == ch || IS_NPC(victim) || FIGHTING(ch) == victim)
      continue;

    if (FIGHTING(victim) == ch && !rand_number(0, 10))
    {
      send_to_char(ch, "You switch your target to %s!\r\n", GET_NAME(victim));
      send_to_char(victim, "%s%s begins attacking you instead!%s\r\n", CBRED(victim, C_NRM), GET_SHORT(ch), CCNRM(victim, C_NRM));
      act("$n switches $s target to $N.", FALSE, ch, NULL, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
      FIGHTING(victim) = ch;
      FIGHTING(ch) = victim;
      mob_hit(ch, victim, TYPE_UNDEFINED, NPC_ATTACK_X(ch, 0), NPC_ATTACK_Y(ch, 0), NPC_ATTACK_Z(ch, 0));
      fight_sanity(ch, victim);
      return;
    }
  }
}
