/**************************************************************************
 * File: salty_bosses.c
 * Usage: Custom boss encounter commands (Michael, Jesus, Lucifer).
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

ACMD(do_xtgmichaelxtg)
{
  struct char_data *victim, *next_victim;
  char arg[MAX_INPUT_LENGTH];
  int level, spelldam;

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

  if (victim == ch || IS_NPC(victim) || IN_ROOM(ch) != IN_ROOM(victim))
    return;
  if (ROOM_FLAGGED(IN_ROOM(ch), ROOM_PEACEFUL))
    return;

  level = GET_LEVEL(ch) + ch->mob_specials.mob_mult;
  spelldam = dice(level, GET_LEVEL(ch)) + level;

  switch (rand_number(1, 7))
  {
  case 1:
    act("$n charges $N while lowering $s shield for a powerful bash!", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
    mob_hit(ch, victim, SKILL_BASH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    if (GET_LUCK(ch) > rand_number(1, 100))
    {
      mag_damage(spelldam, ch, victim, SPELL_CONCUSSIVE_WAVE, SAVING_PARA);
      if (!AFF_FLAGGED(victim, AFF_DAZED))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
    }
    break;

  case 2:
    act("$n raises the hilt of $s sword, aiming at $N's skull!", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
    mob_hit(ch, victim, SKILL_WEAPON_PUNCH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 3:
    act("$n pivots, looking for an opening to slam $s shield into into $N's chest!", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
    mob_hit(ch, victim, SKILL_SHIELD_SLAM, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 4:
    act("$n switches stances before $e thrusts a kick at $N's solar plexus! ", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
    mob_hit(ch, victim, SKILL_KICK, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 5:
    act("$n sidesteps and sends a quick punch directly at $N's temple!", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
    mob_hit(ch, victim, SKILL_PUNCH, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    break;

  case 6:
    act("$n steps forward and quickly grabs $N's head in $s hands.", TRUE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
    mob_hit(ch, victim, SKILL_HEADBUTT, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    if (rand_number(1, 400) < level + GET_LUCK(ch) + GET_STR(ch))
    {
      if (!AFF_FLAGGED(victim, AFF_DAZED))
        SET_BIT_AR(AFF_FLAGS(victim), AFF_DAZED);
      act("You noticed the dazed look on $N's face and grin.", FALSE, ch, 0, victim, TO_CHAR);
      act("$n looks you square in the face and smiles...", FALSE, ch, 0, victim, TO_VICT);
      act("$N looks dazed for a moment as $n studies $S face.", FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
      act("You look at the spot between $N's eyes and headbutt it again!", FALSE, ch, 0, victim, TO_CHAR);
      act("BAMM!!!! What was the license plate of that truck?!", FALSE, ch, 0, victim, TO_VICT);
      act("$n takes $N and crushes $M with $s head,...Blood Everywhere!!", FALSE, ch, 0, victim, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
      mob_hit(ch, victim, SKILL_HEADBUTT2, ch->mob_specials.damnodice, ch->mob_specials.damsizedice, GET_DAMROLL(ch));
    }
    break;

  case 7:
    act("$n switches stances and unleashes a powerful spin kick!", TRUE, ch, 0, NULL, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
    for (victim = world[IN_ROOM(ch)].people; victim; victim = next_victim)
    {
      next_victim = victim->next_in_room;
      if (victim == ch || IS_NPC(victim) || GET_LEVEL(victim) >= LVL_IMMORT)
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
  int spell_level;

  if (!IS_NPC(ch))
    return;

  spell_level = GET_LEVEL(ch) + GET_MOB_MULT(ch);

  for (victim = world[IN_ROOM(ch)].people; victim; victim = victim->next_in_room)
  {
    if (victim == ch || IS_NPC(victim))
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
  act("$n switches $s focus to $N.", FALSE, ch, NULL, weakest, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));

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

ACMD(do_xtgjesusxtg)
{
  struct char_data *vict, *next_v;

  if (!IS_NPC(ch))
    return;

  act("\r\n\r\n\r\nThe Most High answeres the prayer for His grace and forgiveness for your sins and trespasses.\r\n\r\n"
      "The brilliant light of the cathedral twists into an unnatural, suffocating darkness.\r\n"
      "The air grows impossibly still, charged with an oppressive silence that crushes all sound.\r\n",
      FALSE, ch, 0, 0, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));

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
      FALSE, ch, 0, 0, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));

  send_to_room(IN_ROOM(ch), "%s says, '\tcFather, into your hands, I commit my spirit.\tn'\r\n\r\n", GET_SHORT(ch));



  act("The radiant essence of the Son of the Most High ascends to Heaven in a blinding flash of pure spirit.\r\n\r\n",
      FALSE, ch, 0, 0, TO_NOTVICT | ACT_CAT(BRIEF_BOSS));
}

ACMD(do_lucifer)
{
  static const int clone_vnums[NUM_CLASSES] = {
    [CLASS_WIZARD]  = LUCIFER_CLONE_WIZARD,
    [CLASS_PRIEST]  = LUCIFER_CLONE_PRIEST,
    [CLASS_ROGUE]   = LUCIFER_CLONE_ROGUE,
    [CLASS_FIGHTER] = LUCIFER_CLONE_FIGHTER,
    [CLASS_KNIGHT]      = LUCIFER_CLONE_KNIGHT,
    [CLASS_BARD]        = LUCIFER_CLONE_BARD,
    [CLASS_NECROMANCER] = LUCIFER_CLONE_WIZARD
  };
  struct char_data *victim;
  struct char_data *clone = NULL;
  struct obj_data *wielded, *offhand, *wear;
  struct affected_type *victim_aff;
  char arg[MAX_INPUT_LENGTH];
  char clone_name[256];
  char clone_short[256];
  char clone_long[256];
  char clone_descr[256];
  int i, cls, clone_vnum, num_att = 1;

  one_argument(argument, arg);
  if (!(victim = get_char_vis(ch, arg, NULL, FIND_CHAR_ROOM)) || IS_NPC(victim))
    return;

  cls = GET_CLASS(victim);
  clone_vnum = (cls >= 0 && cls < NUM_CLASSES) ? clone_vnums[cls] : LUCIFER_CLONE_DEFAULT;

  if (!(clone = read_mobile(clone_vnum, VIRTUAL)))
  {
    send_to_char(ch, "You don't quite remember how clone %s.\r\n", GET_NAME(victim));
    return;
  }

  char_to_room(clone, IN_ROOM(ch));

  snprintf(clone_name, sizeof(clone_name), "%s clone", victim->player.name);
  clone->player.name = strdup(clone_name);

  snprintf(clone_short, sizeof(clone_short), "A clone of %s", GET_NAME(victim));
  clone->player.short_descr = strdup(clone_short);

  snprintf(clone_long, sizeof(clone_long), "A perfect clone of %s.\r\n", GET_NAME(victim));
  clone->player.long_descr = strdup(clone_long);

  snprintf(clone_descr, sizeof(clone_descr), "This is %s, you're pretty sure.  Yes, this is %s.\r\n", GET_NAME(victim), GET_NAME(victim));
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

  for (i = 0; i < NUM_AFF_FLAGS; i++)
  {
    if (AFF_FLAGGED(victim, i))
      SET_BIT_AR(AFF_FLAGS(clone), i);
  }

  for (victim_aff = victim->affected; victim_aff; victim_aff = victim_aff->next)
    affect_to_char(clone, victim_aff);

  for (i = 0; i < NUM_RESISTS; i++)
    GET_RESISTS(clone, i) = GET_RESISTS(victim, i);

  wielded = GET_EQ(victim, WEAR_WIELD);
  offhand = GET_EQ(victim, WEAR_OFFHAND);

  for (i = 0; i < NUM_WEARS; i++)
  {
    if (GET_EQ(victim, i) && GET_OBJ_RNUM(GET_EQ(victim, i)) != NOTHING)
    {
      wear = read_object(GET_OBJ_RNUM(GET_EQ(victim, i)), REAL);
      if (wear)
      {
        equip_char(clone, wear, i);
        SET_BIT_AR(GET_OBJ_EXTRA(wear), ITEM_CLONED);
        SET_BIT_AR(GET_OBJ_EXTRA(wear), ITEM_DECAYING);
        GET_OBJ_TIMER(wear) = 1;
      }
    }
  }

  for (i = 0; i < NUM_OF_SAVING_THROWS; i++)
    GET_SAVE(clone, i) = GET_SAVE(victim, i);

  if (IS_FIGHTER(victim))
  {
    num_att = 7;
    SET_BIT_AR(MOB_FLAGS(clone), MOB_PARRY);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_FIGHTER);
  }
  else if (IS_PRIEST(victim))
  {
    num_att = 3;
    SET_BIT_AR(MOB_FLAGS(clone), MOB_PARRY);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_PRIEST);
  }
  else if (IS_BARD(victim))
  {
    num_att = 3;
    SET_BIT_AR(MOB_FLAGS(clone), MOB_DODGE);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_BARD);
  }
  else if (IS_WIZARD(victim))
  {
    num_att = 1;
    SET_BIT_AR(MOB_FLAGS(clone), MOB_EVADE);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_WIZARD);
  }
  else if (IS_NECROMANCER(victim))
  {
    num_att = 1;
    SET_BIT_AR(MOB_FLAGS(clone), MOB_EVADE);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_NECROMANCER);
  }
  else if (IS_KNIGHT(victim))
  {
    num_att = 2;
    SET_BIT_AR(MOB_FLAGS(clone), MOB_PARRY);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_DODGE);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_EVADE);
    SET_BIT_AR(MOB_FLAGS(clone), MOB_KNIGHT);
  }
  else if (IS_ROGUE(victim))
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
  else if (IS_FIGHTER(victim))
  {
    NPC_ATTACK_X(clone, 0) = GET_STR(victim);
    NPC_ATTACK_Y(clone, 0) = GET_STR(victim) / 5;
    NPC_ATTACK_Z(clone, 0) = GET_DAMROLL(victim) + rand_number(str_app[STRENGTH_APPLY_INDEX(victim)].todam, GET_STR(victim));
  }
  else
  {
    NPC_ATTACK_X(clone, 0) = GET_STR(victim) / 5;
    NPC_ATTACK_Y(clone, 0) = GET_STR(victim) / 5;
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

ACMD(do_lucifer_clone_eq)
{
  struct char_data *victim, *clone;
  struct obj_data *wear;
  char player_name[MAX_INPUT_LENGTH];
  char clone_name[MAX_INPUT_LENGTH];
  int l;

  two_arguments(argument, player_name, clone_name);

  if (!(victim = get_char_vis(ch, player_name, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "I can't find that player.\r\n");
    return;
  }
  if (!(clone = get_char_vis(ch, clone_name, NULL, FIND_CHAR_ROOM)))
  {
    send_to_char(ch, "I can't find that clone.\r\n");
    return;
  }
  if (IS_NPC(victim) || !IS_NPC(clone))
  {
    send_to_char(ch, "You can't do this\r\n");
    return;
  }

  for (l = 0; l < NUM_WEARS; l++)
  {
    if (GET_EQ(victim, l) && GET_OBJ_RNUM(GET_EQ(victim, l)) != NOTHING)
    {
      wear = read_object(GET_OBJ_RNUM(GET_EQ(victim, l)), REAL);
      if (wear)
      {
        send_to_char(ch, "%s was loaded on clone\r\n", GET_OBJ_SHORT(wear));
        equip_char(clone, wear, l);
        SET_BIT_AR(GET_OBJ_EXTRA(wear), ITEM_CLONED);
      }
    }
  }
}
