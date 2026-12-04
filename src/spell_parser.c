/**************************************************************************
 *  File: spell_parser.c                                    Part of tbaMUD *
 *  Usage: Top-level magic routines; outside points of entry to magic sys. *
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
#include "interpreter.h"
#include "spells.h"
#include "handler.h"
#include "comm.h"
#include "db.h"
#include "dg_scripts.h"
#include "fight.h" /* for hit() */
#include "salty.h"

#define SINFO spell_info[spellnum]

/* Global Variables definitions, used elsewhere */
struct spell_info_type spell_info[TOP_SPELL_DEFINE + 1];
char cast_arg2[MAX_INPUT_LENGTH];
const char *unused_spellname = "!UNUSED!"; /* So we can get &unused_spellname */

/* Local (File Scope) Function Prototypes */
static void say_spell(struct char_data *ch, int spellnum, struct char_data *tch, struct obj_data *tobj);
static void spello(int spl, const char *name, int max_mana, int min_mana, int mana_change, int minpos, int targets, int violent, int routines, const char *wearoff);
static int mag_manacost(struct char_data *ch, int spellnum);

/* Local (File Scope) Variables */
struct syllable
{
  const char *org;
  size_t org_len;
  const char *news;
  size_t news_len;
};
#define SYL(o, n) { o, sizeof(o) - 1, n, sizeof(n) - 1 }
static const struct syllable syls[] = {
    SYL(" ", " "),
    SYL("ar", "abra"),
    SYL("ate", "i"),
    SYL("cau", "kada"),
    SYL("blind", "nose"),
    SYL("bur", "mosa"),
    SYL("cu", "judi"),
    SYL("de", "oculo"),
    SYL("dis", "mar"),
    SYL("ect", "kamina"),
    SYL("en", "uns"),
    SYL("gro", "cra"),
    SYL("light", "dies"),
    SYL("lo", "hi"),
    SYL("magi", "kari"),
    SYL("mon", "bar"),
    SYL("mor", "zak"),
    SYL("move", "sido"),
    SYL("ness", "lacri"),
    SYL("ning", "illa"),
    SYL("per", "duda"),
    SYL("ra", "gru"),
    SYL("re", "candus"),
    SYL("son", "sabru"),
    SYL("tect", "infra"),
    SYL("tri", "cula"),
    SYL("ven", "nofo"),
    SYL("word of", "inset"),
    SYL("a", "i"),
    SYL("b", "v"),
    SYL("c", "q"),
    SYL("d", "m"),
    SYL("e", "o"),
    SYL("f", "y"),
    SYL("g", "t"),
    SYL("h", "p"),
    SYL("i", "u"),
    SYL("j", "y"),
    SYL("k", "t"),
    SYL("l", "r"),
    SYL("m", "w"),
    SYL("n", "b"),
    SYL("o", "a"),
    SYL("p", "s"),
    SYL("q", "d"),
    SYL("r", "f"),
    SYL("s", "g"),
    SYL("t", "h"),
    SYL("u", "e"),
    SYL("v", "z"),
    SYL("w", "x"),
    SYL("x", "n"),
    SYL("y", "l"),
    SYL("z", "k"),
    SYL("", "")};
#undef SYL

static int mag_manacost(struct char_data *ch, int spellnum)
{
  return MAX(SINFO.mana_max - (SINFO.mana_change * (GET_LEVEL(ch) - SINFO.min_level[(int)GET_CLASS(ch)])), SINFO.mana_min);
}

static void say_spell(struct char_data *ch, int spellnum, struct char_data *tch,
                      struct obj_data *tobj)
{
  char buf[256], buf1[256], buf2[256];
  const char *format, *sname;
  struct char_data *i;
  bool has_listener = FALSE, need_garbled = FALSE;
  bool notify_vict = (tch != NULL && tch != ch && IN_ROOM(tch) == IN_ROOM(ch));

  /* Quick scan: skip all formatting/translation if nobody awake can hear */
  for (i = world[IN_ROOM(ch)].people; i; i = i->next_in_room)
  {
    if (i == ch || i == tch || !i->desc || !AWAKE(i))
      continue;
    has_listener = TRUE;
    if (GET_CLASS(ch) != GET_CLASS(i))
      need_garbled = TRUE;
  }

  if (notify_vict && tch->desc && AWAKE(tch) && GET_CLASS(ch) != GET_CLASS(tch))
    need_garbled = TRUE;

  if (!has_listener && !notify_vict)
    return;

  sname = skill_name(spellnum);
  buf[0] = '\0';

  if (need_garbled)
  {
    size_t ofs = 0, out = 0;
    int j;

    while (sname[ofs])
    {
      for (j = 0; syls[j].org_len > 0; j++)
      {
        if (!strncmp(syls[j].org, sname + ofs, syls[j].org_len))
        {
          if (out + syls[j].news_len < sizeof(buf))
          {
            memcpy(buf + out, syls[j].news, syls[j].news_len);
            out += syls[j].news_len;
          }
          ofs += syls[j].org_len;
          break;
        }
      }
      if (syls[j].org_len == 0)
      {
        log("No entry in syllable table for substring of '%s'", sname);
        ofs++;
      }
    }
    buf[out] = '\0';
  }

  if (has_listener)
  {
    if (tch != NULL && IN_ROOM(tch) == IN_ROOM(ch))
    {
      if (tch == ch)
        format = "$n closes $s eyes and utters the words, '%s'.";
      else
        format = "$n stares at $N and utters the words, '%s'.";
    }
    else if (tobj != NULL &&
             ((IN_ROOM(tobj) == IN_ROOM(ch)) || (tobj->carried_by == ch)))
      format = "$n stares at $p and utters the words, '%s'.";
    else
      format = "$n utters the words, '%s'.";

    snprintf(buf1, sizeof(buf1), format, sname);
    if (need_garbled)
      snprintf(buf2, sizeof(buf2), format, buf);

    for (i = world[IN_ROOM(ch)].people; i; i = i->next_in_room)
    {
      if (i == ch || i == tch || !i->desc || !AWAKE(i))
        continue;
      if (BRIEF_FLAGGED(i, BRIEF_OWN_SYLLABLES))
        continue;
      if (GET_CLASS(ch) == GET_CLASS(i))
        perform_act(buf1, ch, tobj, tch, i);
      else
        perform_act(buf2, ch, tobj, tch, i);
    }
  }

  if (notify_vict && !BRIEF_FLAGGED(tch, BRIEF_OWN_SYLLABLES))
  {
    snprintf(buf1, sizeof(buf1), "$n stares at you and utters the words, '%s'.",
             GET_CLASS(ch) == GET_CLASS(tch) ? sname : buf);
    act(buf1, FALSE, ch, NULL, tch, TO_VICT);
  }
}

/* This function should be used anytime you are not 100% sure that you have
 * a valid spell/skill number.  A typical for() loop would not need to use
 * this because you can guarantee > 0 and <= TOP_SPELL_DEFINE. */
const char *skill_name(int num)
{
  if (num > 0 && num <= TOP_SPELL_DEFINE)
    return (spell_info[num].name);
  else if (num == -1)
    return ("UNUSED");
  else
    return ("UNDEFINED");
}

int find_skill_num(char *name)
{
  int skindex;
  bool has_space;
  char first_char;

  if (!name)
    return -1;

  skip_spaces(&name);
  if (!*name)
    return -1;

  first_char = LOWER(*name);
  has_space = (strchr(name, ' ') != NULL || strchr(name, '\t') != NULL);

  for (skindex = 1; skindex <= TOP_SPELL_DEFINE; skindex++)
  {
    const char *sname = spell_info[skindex].name;

    if (!sname || sname == unused_spellname || LOWER(*sname) != first_char)
      continue;

    if (is_abbrev(name, sname))
      return skindex;

    if (has_space)
    {
      int ok = TRUE;
      char *temp, *temp2;
      char first[256], first2[256], tempbuf[256];

      strlcpy(tempbuf, sname, sizeof(tempbuf));
      temp = any_one_arg(tempbuf, first);
      temp2 = any_one_arg(name, first2);
      while (*first && *first2 && ok)
      {
        if (!is_abbrev(first2, first))
          ok = FALSE;
        temp = any_one_arg(temp, first);
        temp2 = any_one_arg(temp2, first2);
      }

      if (ok && !*first2)
        return skindex;
    }
  }

  return -1;
}

/* This function is the very heart of the entire magic system.  All invocations
 * of all types of magic -- objects, spoken and unspoken PC and NPC spells, the
 * works -- all come through this function eventually. This is also the entry
 * point for non-spoken or unrestricted spells. Spellnum 0 is legal but silently
 * ignored here, to make callers simpler. */
int call_magic(struct char_data *caster, struct char_data *cvict,
               struct obj_data *ovict, int spellnum, int level, int casttype)
{
  int savetype;
  bool tone = FALSE;

  if (spellnum < 1 || spellnum > TOP_SPELL_DEFINE)
    return (0);

  if (!cast_wtrigger(caster, cvict, ovict, spellnum))
    return 0;
  if (!cast_otrigger(caster, ovict, spellnum))
    return 0;
  if (!cast_mtrigger(caster, cvict, spellnum))
    return 0;

  send_to_char(caster, "\r\n");
  if (AFF_FLAGGED(caster, AFF_SILENCE))
  {
    send_to_char(caster, "Your spell falters as silence chokes your magic, the words trapped in your throat!\r\n");
    act("$n is silenced and cannot call upon magic!", FALSE, caster, 0, 0, TO_ROOM);
    return (0);
  }
  if (ROOM_FLAGGED(IN_ROOM(caster), ROOM_NOMAGIC))
  {
    send_to_char(caster, "Your magic fizzles out and dies.\r\n");
    act("$n's magic fizzles out and dies.", FALSE, caster, 0, 0, TO_ROOM);
    return (0);
  }
  if (ROOM_FLAGGED(IN_ROOM(caster), ROOM_PEACEFUL) &&
      (SINFO.violent || IS_SET(SINFO.routines, MAG_DAMAGE)))
  {
    send_to_char(caster, "A flash of white light fills the room, dispelling your violent magic!\r\n");
    act("White light from no particular source suddenly fills the room, then vanishes.", FALSE, caster, 0, 0, TO_ROOM);
    return (0);
  }
  if (cvict && MOB_FLAGGED(cvict, MOB_NOKILL))
  {
    send_to_char(caster, "This mob is protected.\r\n");
    return (0);
  }

  if (IS_BARD(caster) && GET_SKILL(caster, SKILL_TONE_MASTERY))
  {
    if ((GET_SKILL(caster, SKILL_TONE_MASTERY) + GET_INT(caster) + GET_WIS(caster) ) > rand_number(1, 150))
    {
      level += GET_SKILL(caster, SKILL_TONE_MASTERY);
      tone = TRUE;
      check_improve(caster, SKILL_TONE_MASTERY, TRUE);
    }
    else
      check_improve(caster, SKILL_TONE_MASTERY, FALSE);
  }
  /* determine the type of saving throw */
  switch (casttype)
  {
  case CAST_STAFF:
  case CAST_SCROLL:
  case CAST_POTION:
  case CAST_WAND:
    savetype = SAVING_ROD;
    break;
  case CAST_SPELL:
    savetype = SAVING_SPELL;
    break;
  default:
    savetype = SAVING_BREATH;
    break;
  }
  if (spellnum == SPELL_PARALYZE)
    savetype = SAVING_PARA;

  if (IS_SET(SINFO.routines, MAG_DAMAGE))
    if (mag_damage(level, caster, cvict, spellnum, savetype) == -1)
      return (-1); /* Successful and target died, don't cast again. */

  if (IS_SET(SINFO.routines, MAG_POINTS))
    mag_points(level, caster, cvict, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_BARD))
    mag_bard(level, caster, spellnum, savetype, tone);

  if (IS_SET(SINFO.routines, MAG_ROOMS))
    mag_rooms(level, caster, spellnum);

  if (IS_SET(SINFO.routines, MAG_AFFECTS))
    mag_affects(level, caster, cvict, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_UNAFFECTS))
    mag_unaffects(level, caster, cvict, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_ALTER_OBJS))
    mag_alter_objs(level, caster, ovict, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_GROUPS))
    mag_groups(level, caster, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_MASSES))
    mag_masses(level, caster, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_AREAS))
    mag_areas(level, caster, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_SUMMONS))
    mag_summons(level, caster, ovict, spellnum, savetype);

  if (IS_SET(SINFO.routines, MAG_CREATIONS))
    mag_creations(level, caster, spellnum);

  if (IS_SET(SINFO.routines, MAG_MANUAL))
    switch (spellnum)
    {
    case SPELL_FEAR:
      MANUAL_SPELL(spell_fear);
      break;
    case SPELL_NPC_DISARM:
      MANUAL_SPELL(spell_npc_disarm);
      break;
    case SPELL_CHARM:
      MANUAL_SPELL(spell_charm);
      break;
    case SPELL_CREATE_WATER:
      MANUAL_SPELL(spell_create_water);
      break;
    case SPELL_DETECT_POISON:
      MANUAL_SPELL(spell_detect_poison);
      break;
    case SPELL_ENCHANT_WEAPON:
      MANUAL_SPELL(spell_enchant_weapon);
      break;
    case SPELL_ENCHANT_ARMOR:
      MANUAL_SPELL(spell_enchant_armor);
      break;
    case SPELL_IDENTIFY:
      MANUAL_SPELL(spell_identify);
      break;
    case SPELL_LOCATE_OBJECT:
      MANUAL_SPELL(spell_locate_object);
      break;
    case SPELL_SUMMON:
      MANUAL_SPELL(spell_summon);
      break;
    case SPELL_WORD_OF_RECALL:
      MANUAL_SPELL(spell_recall);
      break;
    case SPELL_TELEPORT:
      MANUAL_SPELL(spell_teleport);
      break;
    case SPELL_RELOCATION:
      MANUAL_SPELL(spell_relocate);
      break;
    case SPELL_CANCELLATION:
      MANUAL_SPELL(spell_cancellation);
      break;
    case SPELL_HEAL_THE_WORLD:
      MANUAL_SPELL(spell_heal_the_world);
      break;
    case SPELL_ASTRAL_WALK:
      MANUAL_SPELL(spell_astral_walk);
      break;
    case SPELL_BLOOD_MANA:
      MANUAL_SPELL(spell_blood_mana);
      break;
    case SPELL_SATIATE:
      MANUAL_SPELL(spell_satiate);
      break;
    case SPELL_LOCATE_CHARACTER:
      MANUAL_SPELL(spell_locate_char);
      break;
    case SPELL_ENERGIZE:
      MANUAL_SPELL(spell_energize);
      break;
    case SPELL_MANA_TRANSFER:
      MANUAL_SPELL(spell_mana_transfer);
      break;
    case SPELL_PORTAL:
      MANUAL_SPELL(spell_portal);
      break;
    case SPELL_CLONE_OBJECT:
      MANUAL_SPELL(spell_clone_object);
      break;
    case SPELL_MEND_UNDEAD:
      MANUAL_SPELL(spell_mend_undead);
      break;
    case SPELL_UNHOLY_FRENZY:
      MANUAL_SPELL(spell_unholy_frenzy);
      break;
    case SPELL_DARK_PACT:
      MANUAL_SPELL(spell_dark_pact);
      break;
    case SPELL_CORPSE_EXPLOSION:
      MANUAL_SPELL(spell_corpse_explosion);
      break;
    }

  return (1);
}

/* mag_objectmagic: This is the entry-point for all magic items.  This should
 * only be called by the 'quaff', 'use', 'recite', etc. routines.
 * For reference, object values 0-3:
 * staff  - [0]	level	[1] max charges	[2] num charges	[3] spell num
 * wand   - [0]	level	[1] max charges	[2] num charges	[3] spell num
 * scroll - [0]	level	[1] spell num	[2] spell num	[3] spell num
 * potion - [0] level	[1] spell num	[2] spell num	[3] spell num
 * Staves and wands will default to level 14 if the level is not specified; the
 * DikuMUD format did not specify staff and wand levels in the world files */
void mag_objectmagic(struct char_data *ch, struct obj_data *obj,
                     char *argument)
{
  char arg[MAX_INPUT_LENGTH];
  int i, k;
  struct char_data *tch = NULL, *next_tch;
  struct obj_data *tobj = NULL;

  one_argument(argument, arg);

  k = generic_find(arg, FIND_CHAR_ROOM | FIND_OBJ_INV | FIND_OBJ_ROOM | FIND_OBJ_EQUIP, ch, &tch, &tobj);

  switch (GET_OBJ_TYPE(obj))
  {
  case ITEM_STAFF:
    act("You tap $p three times on the ground.", FALSE, ch, obj, 0, TO_CHAR);
    if (obj->action_description)
      act(obj->action_description, FALSE, ch, obj, 0, TO_ROOM);
    else
      act("$n taps $p three times on the ground.", FALSE, ch, obj, 0, TO_ROOM);

    if (GET_OBJ_VAL(obj, 2) <= 0)
    {
      send_to_char(ch, "It seems powerless.\r\n");
      act("Nothing seems to happen.", FALSE, ch, obj, 0, TO_ROOM);
    }
    else
    {
      GET_OBJ_VAL(obj, 2)
      --;
      GET_WAIT_STATE(ch) = PULSE_VIOLENCE;
      /* Level to cast spell at. */
      k = GET_OBJ_VAL(obj, 0) ? GET_OBJ_VAL(obj, 0) : DEFAULT_STAFF_LVL;

      /* Area/mass spells on staves can cause crashes. So we use special cases
       * for those spells spells here. */
      if (HAS_SPELL_ROUTINE(GET_OBJ_VAL(obj, 3), MAG_MASSES | MAG_AREAS))
      {
        for (i = 0, tch = world[IN_ROOM(ch)].people; tch; tch = tch->next_in_room)
          i++;
        while (i-- > 0)
          call_magic(ch, NULL, NULL, GET_OBJ_VAL(obj, 3), k, CAST_STAFF);
      }
      else
      {
        for (tch = world[IN_ROOM(ch)].people; tch; tch = next_tch)
        {
          next_tch = tch->next_in_room;
          if (ch != tch)
            call_magic(ch, tch, NULL, GET_OBJ_VAL(obj, 3), k, CAST_STAFF);
        }
      }
    }
    break;
  case ITEM_WAND:
    if (k == FIND_CHAR_ROOM)
    {
      if (tch == ch)
      {
        act("You point $p at yourself.", FALSE, ch, obj, 0, TO_CHAR);
        act("$n points $p at $mself.", FALSE, ch, obj, 0, TO_ROOM);
      }
      else
      {
        act("You point $p at $N.", FALSE, ch, obj, tch, TO_CHAR);
        if (obj->action_description)
          act(obj->action_description, FALSE, ch, obj, tch, TO_ROOM);
        else
          act("$n points $p at $N.", TRUE, ch, obj, tch, TO_ROOM);
      }
    }
    else if (tobj != NULL)
    {
      act("You point $p at $P.", FALSE, ch, obj, tobj, TO_CHAR);
      if (obj->action_description)
        act(obj->action_description, FALSE, ch, obj, tobj, TO_ROOM);
      else
        act("$n points $p at $P.", TRUE, ch, obj, tobj, TO_ROOM);
    }
    else if (IS_SET(spell_info[GET_OBJ_VAL(obj, 3)].routines, MAG_AREAS | MAG_MASSES))
    {
      /* Wands with area spells don't need to be pointed. */
      act("You point $p outward.", FALSE, ch, obj, NULL, TO_CHAR);
      act("$n points $p outward.", TRUE, ch, obj, NULL, TO_ROOM);
    }
    else
    {
      act("At what should $p be pointed?", FALSE, ch, obj, NULL, TO_CHAR);
      return;
    }

    if (GET_OBJ_VAL(obj, 2) <= 0)
    {
      send_to_char(ch, "It seems powerless.\r\n");
      act("Nothing seems to happen.", FALSE, ch, obj, 0, TO_ROOM);
      return;
    }
    GET_OBJ_VAL(obj, 2)
    --;
    GET_WAIT_STATE(ch) = PULSE_VIOLENCE;
    if (GET_OBJ_VAL(obj, 0))
      call_magic(ch, tch, tobj, GET_OBJ_VAL(obj, 3),
                 GET_OBJ_VAL(obj, 0), CAST_WAND);
    else
      call_magic(ch, tch, tobj, GET_OBJ_VAL(obj, 3),
                 DEFAULT_WAND_LVL, CAST_WAND);
    break;
  case ITEM_SCROLL:
    if (*arg)
    {
      if (!k)
      {
        act("There is nothing to here to affect with $p.", FALSE,
            ch, obj, NULL, TO_CHAR);
        return;
      }
    }
    else
      tch = ch;

    act("You recite $p which dissolves.", TRUE, ch, obj, 0, TO_CHAR);
    if (obj->action_description)
      act(obj->action_description, FALSE, ch, obj, tch, TO_ROOM);
    else
      act("$n recites $p.", FALSE, ch, obj, NULL, TO_ROOM);

    GET_WAIT_STATE(ch) = PULSE_VIOLENCE;
    for (i = 1; i <= 3; i++)
      if (call_magic(ch, tch, tobj, GET_OBJ_VAL(obj, i),
                     GET_OBJ_VAL(obj, 0), CAST_SCROLL) <= 0)
        break;

    if (obj != NULL)
      extract_obj(obj);
    break;
  case ITEM_POTION:
    tch = ch;

    if (!consume_otrigger(obj, ch, OCMD_QUAFF)) /* check trigger */
      return;

    act("You quaff $p.", FALSE, ch, obj, NULL, TO_CHAR);
    if (obj->action_description)
      act(obj->action_description, FALSE, ch, obj, NULL, TO_ROOM);
    else
      act("$n quaffs $p.", TRUE, ch, obj, NULL, TO_ROOM);

    GET_WAIT_STATE(ch) = PULSE_VIOLENCE;
    for (i = 1; i <= 3; i++)
      if (call_magic(ch, ch, NULL, GET_OBJ_VAL(obj, i),
                     GET_OBJ_VAL(obj, 0), CAST_POTION) <= 0)
        break;

    if (obj != NULL)
      extract_obj(obj);
    break;
  default:
    log("SYSERR: Unknown object_type %d in mag_objectmagic.",
        GET_OBJ_TYPE(obj));
    break;
  }
}

/* cast_spell is used generically to cast any spoken spell, assuming we already
 * have the target char/obj and spell number.  It checks all restrictions,
 * prints the words, etc. Entry point for NPC casts.  Recommended entry point
 * for spells cast by NPCs via specprocs. */
int cast_spell(struct char_data *ch, struct char_data *tch,
               struct obj_data *tobj, int spellnum)
{
  int level = GET_LEVEL(ch);
  if (spellnum < 0 || spellnum > TOP_SPELL_DEFINE)
  {
    log("SYSERR: cast_spell trying to call spellnum %d/%d.", spellnum,
        TOP_SPELL_DEFINE);
    return (0);
  }

  if (GET_POS(ch) < SINFO.min_position)
  {
    switch (GET_POS(ch))
    {
    case POS_SLEEPING:
      send_to_char(ch, "You dream about great magical powers.\r\n");
      break;
    case POS_RESTING:
      send_to_char(ch, "You cannot concentrate while resting.\r\n");
      break;
    case POS_SITTING:
      send_to_char(ch, "You can't do this sitting!\r\n");
      break;
    case POS_FIGHTING:
      send_to_char(ch, "Impossible!  You can't concentrate enough!\r\n");
      break;
    default:
      send_to_char(ch, "You can't do much of anything like this!\r\n");
      break;
    }
    return (0);
  }
  if (AFF_FLAGGED(ch, AFF_CHARM) && (ch->master == tch))
  {
    send_to_char(ch, "You are afraid you might hurt your master!\r\n");
    return (0);
  }
  if ((tch != ch) && IS_SET(SINFO.targets, TAR_SELF_ONLY))
  {
    send_to_char(ch, "You can only target this spell upon yourself!\r\n");
    return (0);
  }
  if ((tch == ch) && IS_SET(SINFO.targets, TAR_NOT_SELF))
  {
    send_to_char(ch, "You cannot cast this spell upon yourself!\r\n");
    return (0);
  }
  if (IS_SET(SINFO.routines, MAG_GROUPS) && !GROUP(ch))
  {
    send_to_char(ch, "You can't cast this spell if you're not in a group!\r\n");
    return (0);
  }
  if (IS_SET(SINFO.routines, MAG_DAMAGE))
  {
    if (!CONFIG_PK_ALLOWED && !IS_NPC(ch) && !IS_NPC(tch))
    {   
      send_to_char(ch, "You cannot damage players!\r\n");
      return (0);
    }
    else
      level += spells_damage(ch);
  }
  else if (IS_SET(SINFO.routines, MAG_AFFECTS))
    level += spells_affects(ch);
  else if (IS_SET(SINFO.routines, MAG_POINTS))
    level += spells_healing(ch);
  else if (IS_SET(SINFO.routines, MAG_UNAFFECTS))
    level += spells_affects(ch);
  else if (IS_SET(SINFO.routines, MAG_GROUPS))
    level += (int)((spells_healing(ch) + spells_affects(ch)) / 2);
  else if (IS_SET(SINFO.routines, MAG_ALTER_OBJS))
    level += spells_affects(ch);
  else if (IS_SET(SINFO.routines, MAG_AREAS))
    level += spells_damage(ch);


  if (IS_NPC(ch))
  {
    level += ch->mob_specials.mob_mult;
    if (MOB_FLAGGED(ch, MOB_CASTER) || MOB_FLAGGED(ch, MOB_HEALER))
      level += ch->mob_specials.mob_mult;
  }
  say_spell(ch, spellnum, tch, tobj);

  return (call_magic(ch, tch, tobj, spellnum, level, CAST_SPELL));
}

/* do_cast is the entry point for PC-casted spells.  It parses the arguments,
 * determines the spell number and finds a target, throws the die to see if
 * the spell can be cast, checks for sufficient mana and subtracts it, and
 * passes control to cast_spell(). */
ACMD(do_cast)
{
  struct char_data *tch = NULL;
  struct obj_data *tobj = NULL;
  char *s, *t;
  int number, mana, spellnum, i, target = 0;
  /* int mana_reduction = 0; */
  int wait = PULSE_CASTING;
  if (IS_NPC(ch))
    return;

  /* get: blank, spell name, target name */
  s = strtok(argument, "'");

  if (s == NULL)
  {
    send_to_char(ch, "Cast what where?\r\n");
    return;
  }
  s = strtok(NULL, "'");
  if (s == NULL)
  {
    send_to_char(ch, "Spell names must be enclosed in the Holy Magic Symbols: '\r\n");
    return;
  }
  t = strtok(NULL, "\0");

  skip_spaces(&s);

  /* spellnum = search_block(s, spells, 0); */
  spellnum = find_skill_num(s);

  if ((spellnum < 1) || (spellnum > MAX_SPELLS) || !*s)
  {
    send_to_char(ch, "Cast what?!?\r\n");
    return;
  }
  if (GET_SKILL(ch, spellnum) == 0)
  {
    send_to_char(ch, "You are unfamiliar with that spell.\r\n");
    return;
  }

  /* Find the target */
  if (t != NULL)
  {
    char arg[MAX_INPUT_LENGTH];

    strlcpy(arg, t, sizeof(arg));
    one_argument(arg, t);
    skip_spaces(&t);

    /* Copy target to global cast_arg2, for use in spells like locate object */
    strcpy(cast_arg2, t);
  }
  if (IS_SET(SINFO.targets, TAR_IGNORE))
  {
    target = TRUE;
  }
  else if (t != NULL && *t)
  {
    number = get_number(&t);
    if (!target && (IS_SET(SINFO.targets, TAR_CHAR_ROOM)))
    {
      if ((tch = get_char_vis(ch, t, &number, FIND_CHAR_ROOM)) != NULL)
        target = TRUE;
    }
    if (!target && IS_SET(SINFO.targets, TAR_CHAR_WORLD))
      if ((tch = get_char_vis(ch, t, &number, FIND_CHAR_WORLD)) != NULL)
        target = TRUE;

    if (!target && IS_SET(SINFO.targets, TAR_OBJ_INV))
      if ((tobj = get_obj_in_list_vis(ch, t, &number, ch->carrying)) != NULL)
        target = TRUE;

    if (!target && IS_SET(SINFO.targets, TAR_OBJ_EQUIP))
    {
      for (i = 0; !target && i < NUM_WEARS; i++)
        if (GET_EQ(ch, i) && isname(t, GET_EQ(ch, i)->name))
        {
          tobj = GET_EQ(ch, i);
          target = TRUE;
        }
    }
    if (!target && IS_SET(SINFO.targets, TAR_OBJ_ROOM))
      if ((tobj = get_obj_in_list_vis(ch, t, &number, world[IN_ROOM(ch)].contents)) != NULL)
        target = TRUE;

    if (!target && IS_SET(SINFO.targets, TAR_OBJ_WORLD))
      if ((tobj = get_obj_vis(ch, t, &number)) != NULL)
        target = TRUE;
  }
  else
  { /* if target string is empty */
    if (!target && IS_SET(SINFO.targets, TAR_FIGHT_SELF))
      if (FIGHTING(ch) != NULL)
      {
        tch = ch;
        target = TRUE;
      }
    if (!target && IS_SET(SINFO.targets, TAR_FIGHT_VICT))
      if (FIGHTING(ch) != NULL)
      {
        tch = FIGHTING(ch);
        target = TRUE;
      }
    /* if no target specified, and the spell isn't violent, default to self */
    if (!target && IS_SET(SINFO.targets, TAR_CHAR_ROOM) && !SINFO.violent)
    {
      tch = ch;
      target = TRUE;
    }
    if (!target)
    {
      send_to_char(ch, "Upon %s should the spell be cast?\r\n",
                   IS_SET(SINFO.targets, TAR_OBJ_ROOM | TAR_OBJ_INV | TAR_OBJ_WORLD | TAR_OBJ_EQUIP) ? "what" : "who");
      return;
    }
  }

  if (target && (tch == ch) && SINFO.violent)
  {
    send_to_char(ch, "You shouldn't cast that on yourself -- could be bad for your health!\r\n");
    return;
  }
  if (!target)
  {
    send_to_char(ch, "Cannot find the target of your spell!\r\n");
    return;
  }
  mana = mag_manacost(ch, spellnum);
/*   if (IS_SET(SINFO.routines, MAG_DAMAGE) && mana > spells_damage(ch))
    mana_reduction = spells_damage(ch);

  else if (IS_SET(SINFO.routines, MAG_POINTS) && mana > spells_healing(ch))
    mana_reduction = spells_healing(ch);

  else if (IS_SET(SINFO.routines, MAG_AFFECTS) && mana > spells_affects(ch))
    mana_reduction = spells_affects(ch);

  mana -= mana_reduction; */

  if ((mana > 0) && (GET_MANA(ch) < mana) && (GET_LEVEL(ch) < LVL_IMMORT))
  {
    send_to_char(ch, "You haven't the energy to cast that spell!\r\n");
    return;
  }

  /* You throws the dice and you takes your chances.. 101% is total failure */
  if (rand_number(0, 101) > GET_SKILL(ch, spellnum))
  {

    if (IS_AFFECTED(ch, PLR_RANK_QUICKCAST) || IS_AFFECTED(ch, AFF_RANK_QUICKCAST))
      wait /= 2;


    GET_WAIT_STATE(ch) = wait;

    if (SINFO.violent && tch && IS_NPC(tch))
    {
      send_to_char(ch, "You fumble around and your %s backfires!\r\n", spell_info[spellnum].name);
      skill_message(0, ch, tch, spellnum);
      hit(tch, ch, spellnum);
    }
    else
    {
      if (!tch || !skill_message(0, ch, tch, spellnum))
        send_to_char(ch, "You lost your concentration!\r\n");
    }
    if (mana > 0)
      GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - (mana / 2)));

    check_improve(ch, spellnum, FALSE);
  }
  else
  { /* cast spell returns 1 on success; subtract mana & set waitstate */
    if (cast_spell(ch, tch, tobj, spellnum))
    {
     if (IS_AFFECTED(ch, PLR_RANK_QUICKCAST) || IS_AFFECTED(ch, AFF_RANK_QUICKCAST))
      wait /= 2;

    GET_WAIT_STATE(ch) = wait;
    check_improve(ch, spellnum, TRUE);

    if (mana > 0)
      GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - mana));
    }
  }
}

ACMD(do_sing)
{
  struct char_data *tch = NULL;
  struct obj_data *tobj = NULL;
  {
      /* data */
  };

  char *s, *t;
  int number, mana, spellnum, i, target = 0;
  /* int mana_reduction = 0; */
  int wait = PULSE_CASTING;

  if (IS_NPC(ch))
    return;

  /* get: blank, spell name, target name */
  s = strtok(argument, "'");

  if (GET_CLASS(ch) != CLASS_BARD && GET_LEVEL(ch) < LVL_IMMORT)
  {
    send_to_char(ch, "You don't know how to carry a tune.\n\r");
    return;
  }
  if (!IS_NPC(ch) && !GET_EQ(ch, WEAR_HOLD))
  {
    send_to_char(ch, "You must be holding a bardic instrument.\n\r");
    return;
  }
  if (GET_EQ(ch, WEAR_HOLD))
  {
    if (GET_OBJ_TYPE(GET_EQ(ch, WEAR_HOLD)) != ITEM_BARD)
    {
      send_to_char(ch, "You must be holding a bardic instrument.\n\r");
      return;
    }
  }
  if (s == NULL)
  {
    send_to_char(ch, "Sing what song?\r\n");
    return;
  }
  s = strtok(NULL, "'");
  if (s == NULL)
  {
    send_to_char(ch, "Song names must be enclosed in the Holy Title Symbols: '\r\n");
    return;
  }
  t = strtok(NULL, "\0");

  skip_spaces(&s);

  /* spellnum = search_block(s, spells, 0); */
  spellnum = find_skill_num(s);

  if ((spellnum < ZERO_SONGS) || (spellnum > ZERO_SONGS + NUM_SONGS) || !*s)
  {
    send_to_char(ch, "Sing what?!?\r\n");
    return;
  }
  if (GET_SKILL(ch, spellnum) == 0)
  {
    send_to_char(ch, "You don't know that song.\r\n");
    return;
  }

  /* Find the target */
  if (t != NULL)
  {
    char arg[MAX_INPUT_LENGTH];

    strlcpy(arg, t, sizeof(arg));
    one_argument(arg, t);
    skip_spaces(&t);

    /* Copy target to global cast_arg2, for use in spells like locate object */
    strcpy(cast_arg2, t);
  }
  if (IS_SET(SINFO.targets, TAR_IGNORE))
  {
    target = TRUE;
  }
  else if (t != NULL && *t)
  {
    number = get_number(&t);
    if (!target && (IS_SET(SINFO.targets, TAR_CHAR_ROOM)))
    {
      if ((tch = get_char_vis(ch, t, &number, FIND_CHAR_ROOM)) != NULL)
        target = TRUE;
    }
    if (!target && IS_SET(SINFO.targets, TAR_CHAR_WORLD))
      if ((tch = get_char_vis(ch, t, &number, FIND_CHAR_WORLD)) != NULL)
        target = TRUE;

    if (!target && IS_SET(SINFO.targets, TAR_OBJ_INV))
      if ((tobj = get_obj_in_list_vis(ch, t, &number, ch->carrying)) != NULL)
        target = TRUE;

    if (!target && IS_SET(SINFO.targets, TAR_OBJ_EQUIP))
    {
      for (i = 0; !target && i < NUM_WEARS; i++)
        if (GET_EQ(ch, i) && isname(t, GET_EQ(ch, i)->name))
        {
          tobj = GET_EQ(ch, i);
          target = TRUE;
        }
    }
    if (!target && IS_SET(SINFO.targets, TAR_OBJ_ROOM))
      if ((tobj = get_obj_in_list_vis(ch, t, &number, world[IN_ROOM(ch)].contents)) != NULL)
        target = TRUE;

    if (!target && IS_SET(SINFO.targets, TAR_OBJ_WORLD))
      if ((tobj = get_obj_vis(ch, t, &number)) != NULL)
        target = TRUE;
  }
  else
  { /* if target string is empty */
    if (!target && IS_SET(SINFO.targets, TAR_FIGHT_SELF))
      if (FIGHTING(ch) != NULL)
      {
        tch = ch;
        target = TRUE;
      }
    if (!target && IS_SET(SINFO.targets, TAR_FIGHT_VICT))
      if (FIGHTING(ch) != NULL)
      {
        tch = FIGHTING(ch);
        target = TRUE;
      }
    /* if no target specified, and the spell isn't violent, default to self */
    if (!target && IS_SET(SINFO.targets, TAR_CHAR_ROOM) && !SINFO.violent)
    {
      tch = ch;
      target = TRUE;
    }
    if (!target)
    {
      send_to_char(ch, "%s are you singing to?\r\n",
                   IS_SET(SINFO.targets, TAR_OBJ_ROOM | TAR_OBJ_INV | TAR_OBJ_WORLD | TAR_OBJ_EQUIP) ? "What" : "Who");
      return;
    }
  }

  if (target && (tch == ch) && SINFO.violent)
  {
    send_to_char(ch, "You shouldn't sing that to yourself -- could be bad for your mental health!\r\n");
    return;
  }
  if (!target)
  {
    send_to_char(ch, "Cannot find who you are singing to!\r\n");
    return;
  }
  mana = mag_manacost(ch, spellnum);

/*   if (IS_SET(SINFO.routines, MAG_DAMAGE) && mana > spells_damage(ch))
    mana_reduction = spells_damage(ch);

  else if (IS_SET(SINFO.routines, MAG_POINTS) && mana > spells_healing(ch))
    mana_reduction = spells_healing(ch);

  else if (IS_SET(SINFO.routines, MAG_AFFECTS) && mana > spells_affects(ch))
    mana_reduction = spells_affects(ch);

  mana -= mana_reduction; */

  if ((mana > 0) && (GET_MANA(ch) < mana) && (GET_LEVEL(ch) < LVL_IMMORT))
  {
    send_to_char(ch, "You haven't the energy to sing that song!\r\n");
    return;
  }

  /* You throws the dice and you takes your chances.. 101% is total failure */
  if (rand_number(0, 101) > GET_SKILL(ch, spellnum))
  {
    if (IS_AFFECTED(ch, PLR_RANK_QUICKCAST) || IS_AFFECTED(ch, AFF_RANK_QUICKCAST))
      wait /= 2;
    if (IS_AFFECTED(ch, AFF_HASTE) || IS_AFFECTED(ch, AFF_RANK_HASTE))
      wait /= 2;

    GET_WAIT_STATE(ch) = wait;

    if (!tch || !skill_message(0, ch, tch, spellnum))
      send_to_char(ch, "You lost the tune, the song failed!\r\n");
    check_improve(ch, spellnum, FALSE);
    if (mana > 0)
      GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - (mana / 2)));
    if (SINFO.violent && tch && IS_NPC(tch))
      hit(tch, ch, TYPE_UNDEFINED);
  }
  else
  { /* cast spell returns 1 on success; subtract mana & set waitstate */
    if (cast_spell(ch, tch, tobj, spellnum))
    {
      if (IS_AFFECTED(ch, PLR_RANK_QUICKCAST) || IS_AFFECTED(ch, AFF_RANK_QUICKCAST))
        wait /= 2;
      if (IS_AFFECTED(ch, AFF_HASTE) || IS_AFFECTED(ch, AFF_RANK_HASTE))
        wait /= 2;

      GET_WAIT_STATE(ch) = wait;
      check_improve(ch, spellnum, TRUE);

      if (mana > 0)
        GET_MANA(ch) = MAX(0, MIN(GET_MAX_MANA(ch), GET_MANA(ch) - mana));
    }
  }
}

void spell_level(int spell, int chclass, int level)
{
  //  int bad = 0;
  bool bad = FALSE;
  if (spell < 0 || spell > TOP_SPELL_DEFINE)
  {
    log("SYSERR: attempting assign to illegal spellnum %d/%d", spell, TOP_SPELL_DEFINE);
    return;
  }

  if (chclass < 0 || chclass >= NUM_CLASSES)
  {
    log("SYSERR: assigning '%s' to illegal class %d/%d.", skill_name(spell),
        chclass, NUM_CLASSES - 1);
    //    bad = 1;
    bad = TRUE;
  }

  if (level < 1 || level > LVL_IMPL)
  {
    log("SYSERR: assigning '%s' to illegal level %d/%d.", skill_name(spell),
        level, LVL_IMPL);
    //    bad = 1;
    bad = TRUE;
  }

  if (bad == FALSE)
    spell_info[spell].min_level[chclass] = level;
}

/* Assign the spells on boot up */
static void spello(int spl, const char *name, int max_mana, int min_mana,
                   int mana_change, int minpos, int targets, int violent, int routines, const char *wearoff)
{
  int i;

  for (i = 0; i < NUM_CLASSES; i++)
    spell_info[spl].min_level[i] = LVL_IMMORT;
  spell_info[spl].mana_max = max_mana;
  spell_info[spl].mana_min = min_mana;
  spell_info[spl].mana_change = mana_change;
  spell_info[spl].min_position = minpos;
  spell_info[spl].targets = targets;
  spell_info[spl].violent = violent;
  spell_info[spl].routines = routines;
  spell_info[spl].name = name;
  spell_info[spl].wear_off_msg = wearoff;
}

void unused_spell(int spl)
{
  int i;

  for (i = 0; i < NUM_CLASSES; i++)
    spell_info[spl].min_level[i] = LVL_IMPL + 1;
  spell_info[spl].mana_max = 0;
  spell_info[spl].mana_min = 0;
  spell_info[spl].mana_change = 0;
  spell_info[spl].min_position = 0;
  spell_info[spl].targets = 0;
  spell_info[spl].violent = 0;
  spell_info[spl].routines = 0;
  spell_info[spl].name = unused_spellname;
}

#define skillo(skill, name) spello(skill, name, 0, 0, 0, 0, 0, 0, 0, NULL);
/* Arguments for spello calls:
 * spellnum, maxmana, minmana, manachng, minpos, targets, violent?, routines.
 * spellnum:  Number of the spell.  Usually the symbolic name as defined in
 *  spells.h (such as SPELL_HEAL).
 * spellname: The name of the spell.
 * maxmana :  The maximum mana this spell will take (i.e., the mana it
 *  will take when the player first gets the spell).
 * minmana :  The minimum mana this spell will take, no matter how high
 *  level the caster is.
 * manachng:  The change in mana for the spell from level to level.  This
 *  number should be positive, but represents the reduction in mana cost as
 *  the caster's level increases.
 * minpos  :  Minimum position the caster must be in for the spell to work
 *  (usually fighting or standing).
 * targets :  A "list" of the valid targets for the spell, joined with bitwise OR ('|').
 * violent :  TRUE or FALSE, depending on if this is considered a violent
 *  spell and should not be cast in PEACEFUL rooms or on yourself.  Should be
 *  set on any spell that inflicts damage, is considered aggressive (i.e.
 *  charm, curse), or is otherwise nasty.
 * routines:  A list of magic routines which are associated with this spell
 *  if the spell uses spell templates.  Also joined with bitwise OR ('|').
 * See the documentation for a more detailed description of these fields. You
 * only need a spello() call to define a new spell; to decide who gets to use
 * a spell or skill, look in class.c.  -JE */
void mag_assign_spells(void)
{
  int i;

  /* Do not change the loop below. */
  for (i = 0; i <= TOP_SPELL_DEFINE; i++)
    unused_spell(i);
  /* Do not change the loop above. */

  spello(SPELL_REFRACTED_IMAGE, "refracted light", 100, 50, 10, POS_FIGHTING, TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS, "The refracted light surrounding you fades.");

  spello(SPELL_SOULFIRE_LANCE, "soulfire lance", 100, 100, 100, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE, NULL);

  spello(SPELL_ANGELIC_AURA, "angelic aura", 500, 100, 50, POS_FIGHTING, TAR_IGNORE, FALSE, MAG_AREAS | MAG_AFFECTS, "The angelic aura surrounding you fades.");

  spello(SPELL_RITUAL, "battle ritual", 100, 25, 10, POS_FIGHTING, TAR_IGNORE, FALSE, MAG_AFFECTS, NULL);

  spello(SPELL_BOLSTER_ALLIES, "battle resolve", 100, 25, 10, POS_FIGHTING, TAR_IGNORE, FALSE, MAG_AFFECTS, "Your battle resolve wanes.");

  spello(SPELL_ENERGIZE, "energize", 250, 100, 20, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_CONSECRATE, "consecrate", 200, 100, 20, POS_STANDING, TAR_IGNORE, FALSE,
         MAG_ROOMS | MAG_AFFECTS, NULL);

  spello(SPELL_DESECRATE, "desecrate", 200, 100, 20, POS_STANDING, TAR_IGNORE, FALSE,
         MAG_ROOMS | MAG_AFFECTS, NULL);

  spello(SPELL_REND, "rend", 100, 50, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT,
         TRUE, MAG_AFFECTS, NULL);

  spello(SPELL_FEEBLE, "enfeeble", 100, 50, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT,
         FALSE, MAG_AFFECTS, NULL);

  spello(SPELL_BARD_SCORN, "bard scorn", 100, 50, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT,
         TRUE, MAG_AFFECTS, NULL);

  spello(SPELL_BARD_RALLY, "rallying cry", 200, 100, 50, POS_FIGHTING, TAR_IGNORE,
         FALSE, MAG_BARD | MAG_AFFECTS, "You no longer hear the rallying cry.");
         
  spello(SPELL_BARD_FLY, "winged waltz", 200, 100, 50, POS_FIGHTING, TAR_IGNORE,
         FALSE, MAG_BARD | MAG_AFFECTS, "You no longer have magical wings.");

  spello(SPELL_CHAIN_LIGHTNING, "chain lightning", 250, 100, 5, POS_FIGHTING, TAR_IGNORE,
         TRUE, MAG_AREAS, NULL);

  spello(SPELL_FIRESHIELD, "fireshield", 100, 50, 5, POS_STANDING, TAR_CHAR_ROOM,
         FALSE, MAG_AFFECTS, "Your fireshield burns itself out.");

  spello(SPELL_MANASHIELD, "manashield", 100, 50, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_SELF_ONLY,
         FALSE, MAG_AFFECTS, "Your mana shield flickers and disappears.");

  spello(SPELL_SUPERIOR_INTELLECT, "intellect", 100, 50, 5, POS_STANDING, TAR_CHAR_ROOM | TAR_SELF_ONLY,
         FALSE, MAG_AFFECTS, "Your superior intellect fades.");

  spello(SPELL_SUMMON_REAPER, "summon reaper", 60, 30, 3, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_SUMMONS, NULL);

  spello(SPELL_SUMMON_GOLEM, "summon golem", 70, 35, 3, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_SUMMONS, NULL);

  spello(SPELL_SUMMON_WRAITH, "summon wraith", 80, 40, 3, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_SUMMONS, NULL);

  spello(SPELL_MEND_UNDEAD, "mend undead", 50, 20, 2, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_MANUAL, NULL);

  spello(SPELL_UNHOLY_FRENZY, "unholy frenzy", 80, 40, 3, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_MANUAL, "The unholy frenzy fades from your body.");

  spello(SPELL_DARK_PACT, "dark pact", 10, 5, 1, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_MANUAL, NULL);

  spello(SPELL_CORPSE_EXPLOSION, "corpse explosion", 90, 45, 3, POS_FIGHTING,
         TAR_OBJ_ROOM, TRUE, MAG_MANUAL, NULL);
         
  
  spello(SPELL_ANIMATE_DEAD, "animate dead", 35, 10, 3, POS_STANDING,
         TAR_OBJ_ROOM, FALSE, MAG_SUMMONS,
         NULL);

  spello(SPELL_BARD_FURY, "furious fanfare", 500, 250, 20, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "The furious fanfare dissapates.");

  spello(SPELL_BARD_SANC, "sanctuary sonata", 500, 250, 50, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "The white aura around your body fades.");

  spello(SPELL_BARD_REGEN, "rebirth refrain", 200, 100, 20, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "The regenerative affects of the refrain leave you.");

  spello(SPELL_BARD_RECALL, "recall refrain", 100, 50, 5, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD,
         NULL);

  spello(SPELL_BARD_FEAST, "banquet bop", 100, 25, 10, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         NULL);

  spello(SPELL_BARD_BLESS, "ballad of bless", 50, 25, 10, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "You feel less inspired.");

  spello(SPELL_BARD_RESISTS, "resistance rock", 50, 25, 10, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "You feel less ready for battle");

  spello(SPELL_BARD_HEAL, "minuet of mending", 200, 100, 10, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_POINTS,
         NULL);

  spello(SPELL_BARD_HEAL2, "hymn of heal", 500, 200, 25, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_POINTS,
         NULL);

  spello(SPELL_BARD_HEAL3, "march of miracle", 500, 250, 50, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_POINTS,
         NULL);

  spello(SPELL_BARD_STORM, "storm of swords", 500, 200, 20, POS_FIGHTING,
         TAR_IGNORE, TRUE, MAG_AREAS | MAG_AFFECTS,
         NULL);

  spello(SPELL_BARD_ARMOR, "anthem of armor", 50, 25, 10, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "You feel less protected.");

  spello(SPELL_BARD_SPELLS_H, "suite of seraphim", 100, 50, 10, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "The seraphic feeling leaves you.");

  spello(SPELL_BARD_SPELLS_D, "dirge of devils", 100, 50, 10, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "The devilish feeling leaves you.");

  spello(SPELL_BARD_DANCE_W, "war dance", 500, 100, 15, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "The affect of the war dance is gone.");

  spello(SPELL_BARD_DANCE_S, "slow dance", 500, 100, 15, POS_FIGHTING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS,
         "The affect of the slow dance is gone.");

  spello(SPELL_ARMOR, "armor", 30, 15, 3, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_AFFECTS,
         "You feel less protected.");

  spello(SPELL_BLESS, "bless", 35, 5, 3, POS_STANDING,
         TAR_CHAR_ROOM | TAR_OBJ_INV, FALSE, MAG_AFFECTS | MAG_ALTER_OBJS,
         "You feel less righteous.");

  spello(SPELL_BLINDNESS, "blindness", 35, 25, 1, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_NOT_SELF, FALSE, MAG_AFFECTS,
         "You feel a cloak of blindness dissolve.");

  spello(SPELL_BURNING_HANDS, "burning hands", 30, 10, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_CALL_LIGHTNING, "call lightning", 40, 25, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_CHARM, "charm person", 75, 50, 2, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_NOT_SELF, FALSE, MAG_MANUAL,
         "You feel more self-confident.");

  spello(SPELL_CHILL_TOUCH, "chill touch", 30, 10, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE | MAG_AFFECTS,
         "You feel your strength return.");

  /*   spello(SPELL_CLONE, "clone", 80, 65, 5, POS_STANDING,
           TAR_IGNORE, FALSE, MAG_SUMMONS,
           NULL); */

  spello(SPELL_COLOR_SPRAY, "color spray", 30, 15, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_CONTROL_WEATHER, "control weather", 75, 25, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_CREATE_FOOD, "create food", 30, 5, 4, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_CREATIONS,
         NULL);

  spello(SPELL_CREATE_WATER, "create water", 30, 5, 4, POS_STANDING,
         TAR_OBJ_INV | TAR_OBJ_EQUIP, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_CURE_BLIND, "cure blind", 30, 5, 2, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_UNAFFECTS,
         NULL);
  spello(SPELL_CURE_PARA, "cure paralysis", 50, 25, 5, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_UNAFFECTS,
         NULL);
  spello(SPELL_CURE_WITHER, "cure wither", 50, 25, 5, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_UNAFFECTS,
         NULL);
  spello(SPELL_CURE_SLOW, "cure slowness", 50, 25, 5, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_UNAFFECTS,
         NULL);

  spello(SPELL_CURE_CRITIC, "cure critic", 30, 10, 2, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS,
         NULL);

  spello(SPELL_CURE_LIGHT, "cure light", 20, 5, 2, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS,
         NULL);

  spello(SPELL_SLOW, "slow", 50, 25, 5, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_NOT_SELF | TAR_FIGHT_VICT, FALSE, MAG_AFFECTS,
         "You are no longer slowed by magic.");

  spello(SPELL_DIVINE_SHIELD, "divine shield", 100, 100, 100, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_SELF, FALSE, MAG_AFFECTS,
         "Your divine shield dissipates.");

  spello(SPELL_DIVINE_ARMOR, "divine armor", 100, 100, 100, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_SELF, FALSE, MAG_AFFECTS,
         "Your divine armor dissipates.");

  spello(SPELL_AURA_OF_HEALING, "aura of healing", 100, 100, 100, POS_STANDING, TAR_IGNORE, FALSE,
         MAG_ROOMS | MAG_AFFECTS, NULL);

  spello(SPELL_BLAZE_OF_INSIGHT, "blaze of insight", 100, 100, 100, POS_STANDING, TAR_IGNORE, FALSE,
         MAG_ROOMS | MAG_AFFECTS, NULL);

  spello(SPELL_CURSE, "curse", 25, 10, 5, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_OBJ_INV | TAR_NOT_SELF | TAR_FIGHT_VICT, FALSE, MAG_AFFECTS | MAG_ALTER_OBJS,
         "You feel more optimistic.");

  spello(SPELL_WITHER, "wither", 70, 35, 5, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_NOT_SELF | TAR_FIGHT_VICT, FALSE, MAG_AFFECTS,
         "With a surge of power, you off the withering effects!");

  spello(SPELL_PARALYZE, "paralyze", 100, 50, 5, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_NOT_SELF | TAR_FIGHT_VICT, FALSE, MAG_AFFECTS,
         "You regain control of your limbs.");

  spello(SPELL_SILENCE, "silence", 100, 50, 5, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_NOT_SELF | TAR_FIGHT_VICT, FALSE, MAG_AFFECTS,
         "You regain the ability to speak!");

  spello(SPELL_DARKNESS, "shroud of darkness", 30, 5, 4, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_ROOMS,
         NULL);

  spello(SPELL_NPC_DISARM, "npc_disarm", 0, 0, 0, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_MANUAL, NULL);
  spello(SPELL_FEAR, "fear", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_MANUAL, NULL);
  spello(SPELL_SHAMAN_CURSE, "shamanic curse", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_AFFECTS, NULL);
  spello(SPELL_AEGIS_OF_LIGHT, "aegis of light", 100, 100, 100, POS_FIGHTING, TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_AFFECTS,
         "As the blinding holy aura dissipates, you can see again!");

  spello(SPELL_DETECT_ALIGN, "detect alignment", 20, 10, 2, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "You feel less aware.");

  spello(SPELL_DETECT_INVIS, "detect invis", 20, 10, 2, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "Your eyes stop tingling.");

  spello(SPELL_DETECT_MAGIC, "detect magic", 20, 10, 2, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "The detect magic wears off.");

  spello(SPELL_DETECT_POISON, "detect poison", 15, 5, 1, POS_STANDING,
         TAR_CHAR_ROOM | TAR_OBJ_INV | TAR_OBJ_ROOM, FALSE, MAG_MANUAL,
         "The detect poison wears off.");

  spello(SPELL_DISPEL_EVIL, "dispel evil", 40, 25, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_PURGATORY, "purgatory", 40, 25, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, FALSE, MAG_AFFECTS,
         "The oppressive spiritual burden of Purgatory lifts.");

  spello(SPELL_DISPEL_GOOD, "dispel good", 40, 25, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_EARTHQUAKE, "earthquake", 40, 25, 3, POS_FIGHTING,
         TAR_IGNORE, TRUE, MAG_AREAS,
         NULL);

  spello(SPELL_ACID_BREATH, "acid breath", 1000, 100, 100, POS_FIGHTING, TAR_IGNORE, TRUE, MAG_AREAS, NULL);
  spello(SPELL_FIRE_BREATH, "fire breath", 1000, 100, 100, POS_FIGHTING, TAR_IGNORE, TRUE, MAG_AREAS, NULL);
  spello(SPELL_LIGHTNING_BREATH, "lightning breath", 1000, 100, 100, POS_FIGHTING, TAR_IGNORE, TRUE, MAG_AREAS, NULL);

  spello(SPELL_DIVINE_DECREE, "divine decree", 1000, 100, 100, POS_FIGHTING, TAR_IGNORE, FALSE, MAG_BARD | MAG_AREAS, "The divine decree stops ringing in your head.");

  spello(SPELL_ENCHANT_WEAPON, "enchant weapon", 100, 50, 10, POS_STANDING,
         TAR_OBJ_INV, FALSE, MAG_MANUAL,
         NULL);
  spello(SPELL_ENCHANT_ARMOR, "enchant armor", 100, 50, 10, POS_STANDING,
         TAR_OBJ_INV, FALSE, MAG_MANUAL,
         NULL);
  spello(SPELL_CLONE_OBJECT, "clone object", 100, 50, 10, POS_STANDING,
         TAR_OBJ_INV, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_ENERGY_DRAIN, "energy drain", 40, 25, 1, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE | MAG_MANUAL,
         NULL);

  spello(SPELL_GROUP_ARMOR, "group armor", 50, 30, 2, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS,
         NULL);

  spello(SPELL_GROUP_RECALL, "group recall", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS,
         NULL);

  spello(SPELL_GROUP_SUMMON, "group summon", 200, 100, 10, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS,
         NULL);

  spello(SPELL_GROUP_SATIATE, "group satiate", 50, 25, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS,
         NULL);

  spello(SPELL_GROUP_CANCEL, "group cancel", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS,
         NULL);

  spello(SPELL_GROUP_FIRESHIELD, "group fireshield", 100, 50, 5, POS_STANDING, 
        TAR_IGNORE, FALSE, MAG_GROUPS, "Your fireshield burns itself out.");         


  spello(SPELL_FIREBALL, "fireball", 50, 35, 2, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_FLY, "fly", 40, 20, 2, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_AFFECTS,
         "You drift slowly to the ground.");

  spello(SPELL_FURY, "fury", 100, 50, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS, "You calm down.");
  spello(SPELL_GAIN_ADVANTAGE, "gain advantage", 100, 50, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS, "You no longer identify the advantage.");
  spello(SPELL_MAGE_ARMOR, "mage armor", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS, "Your magic armor fades.");
  spello(SPELL_HASTE, "haste", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM, FALSE, MAG_AFFECTS, "You slow down.");
  spello(SPELL_REGENERATION, "regeneration", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS, "Your regeneration fades.");
  spello(SPELL_STONE_SKIN, "stone skin", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM, FALSE, MAG_AFFECTS, "Your skin no longer feels like stone.");
  spello(SPELL_STEEL_SKIN, "steel skin", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM, FALSE, MAG_AFFECTS, "Your skin no longer feels like steel.");
  spello(SPELL_QUICKCAST, "quickcast", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS, "Your mental alacrity recedes.");
  spello(SPELL_MIRROR_IMAGE, "mirror image", 100, 50, 10, POS_STANDING, TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS, "No mirrors images remain.");

  spello(SPELL_TRUESIGHT, "truesight", 50, 25, 5, POS_FIGHTING, TAR_CHAR_ROOM, FALSE, MAG_AFFECTS, "Your truesight fades.");

  spello(SPELL_PASS_DOOR, "pass door", 50, 10, 2, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "You are unable to through locked doors any longer.");
  spello(SPELL_IMP_PASS_DOOR, "imp pass door", 100, 50, 2, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "You are unable to through unlocked doors any longer.");

  spello(SPELL_BARD_HASTE, "hasty harmony", 100, 50, 10, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_BARD | MAG_AFFECTS, NULL);

  spello(SPELL_GROUP_STEEL_SKIN, "group steel skin", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS, NULL);
  spello(SPELL_GROUP_STONE_SKIN, "group stone skin", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS, NULL);
  spello(SPELL_GROUP_PASS_DOOR, "group pass dooor", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS, NULL);
  spello(SPELL_GROUP_SANCTUARY, "group sanctuary", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS, NULL);
  spello(SPELL_GROUP_BLESS, "group bless", 50, 25, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS, NULL);
  spello(SPELL_GROUP_FLY, "group fly", 25, 5, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS, NULL);

  spello(SPELL_GROUP_MIRACLE, "group miracle", 400, 200, 50, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_POINTS,
         NULL);

  spello(SPELL_GROUP_HEAL, "group heal", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_POINTS,
         NULL);

  spello(SPELL_GROUP_POWERHEAL, "group powerheal", 250, 100, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_POINTS,
         NULL);

  spello(SPELL_HARM, "harm", 50, 25, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_CONCUSSIVE_WAVE, "concussive wave", 100, 50, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_INFRAVISION, "infravision", 25, 10, 1, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "Your night vision seems to fade.");

  spello(SPELL_INVISIBLE, "invisibility", 35, 25, 1, POS_STANDING,
         TAR_CHAR_ROOM | TAR_OBJ_INV | TAR_OBJ_ROOM, FALSE, MAG_AFFECTS | MAG_ALTER_OBJS,
         "You feel yourself exposed.");

  spello(SPELL_IMPROVED_INVIS, "improved invis", 100, 50, 10, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "Your improved invisibility fades.");

  spello(SPELL_REAPPEAR, "reappear", 50, 25, 10, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         NULL);

  spello(SPELL_LIGHTNING_BOLT, "lightning bolt", 30, 15, 1, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_LOCATE_OBJECT, "locate object", 25, 20, 1, POS_STANDING,
         TAR_OBJ_WORLD, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_MAGIC_MISSILE, "magic missile", 25, 5, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_ELDRITCH_BLAST, "eldritch blast", 100, 50, 10, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_DISRUPT, "disruption", 500, 500, 50, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE/*  | MAG_AFFECTS */,
         NULL);

  spello(SPELL_FLAMES_OF_INSIGHT, "burning mind", 100, 100, 100, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE | MAG_AFFECTS, "The flames of insight extinguish.");

  spello(SPELL_POISON, "poison", 50, 20, 3, POS_STANDING,
         TAR_CHAR_ROOM | TAR_NOT_SELF | TAR_OBJ_INV, TRUE,
         MAG_AFFECTS | MAG_ALTER_OBJS,
         "You feel less sick.");

  spello(SPELL_RESIST_EVIL, "resist evil", 50, 25, 3, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "Your resistance from evil fades.");

  spello(SPELL_RESIST_GOOD, "resist good", 50, 25, 3, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "Your resistance from good fades.");

  spello(SPELL_REMOVE_CURSE, "remove curse", 30, 15, 5, POS_STANDING,
         TAR_CHAR_ROOM | TAR_OBJ_INV | TAR_OBJ_EQUIP, FALSE,
         MAG_UNAFFECTS | MAG_ALTER_OBJS,
         NULL);

  spello(SPELL_REMOVE_POISON, "remove poison", 30, 15, 4, POS_STANDING,
         TAR_CHAR_ROOM | TAR_OBJ_INV | TAR_OBJ_ROOM, FALSE, MAG_UNAFFECTS | MAG_ALTER_OBJS,
         NULL);

  spello(SPELL_SANCTUARY, "sanctuary", 50, 25, 5, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_AFFECTS,
         "The white aura around your body fades.");

  spello(SPELL_BETRAYAL, "betrayal", 100, 50, 10, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_NOT_SELF | TAR_FIGHT_VICT, FALSE, MAG_AFFECTS,
         NULL);

  spello(SPELL_CALM, "calm", 100, 50, 10, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT | TAR_NOT_SELF, FALSE, MAG_AFFECTS,
         NULL);

  spello(SPELL_SATIATE, "satiate", 20, 5, 5, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_SENSE_LIFE, "sense life", 20, 5, 2, POS_STANDING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_AFFECTS,
         "You feel less aware of your surroundings.");

  spello(SPELL_SHOCKING_GRASP, "shocking grasp", 20, 5, 3, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_SLEEP, "sleep", 20, 5, 5, POS_STANDING,
         TAR_CHAR_ROOM, TRUE, MAG_AFFECTS,
         "You feel less tired.");

  spello(SPELL_STRENGTH, "strength", 20, 5, 1, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_AFFECTS,
         "You feel weaker.");

  spello(SPELL_SUMMON, "summon", 50, 25, 3, POS_STANDING,
         TAR_CHAR_WORLD | TAR_NOT_SELF, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_TELEPORT, "teleport", 50, 25, 3, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_WATERWALK, "waterwalk", 20, 5, 2, POS_STANDING,
         TAR_CHAR_ROOM, FALSE, MAG_AFFECTS,
         "Your feet seem less buoyant.");

  spello(SPELL_WORD_OF_RECALL, "word of recall", 20, 10, 2, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_IDENTIFY, "identify", 20, 10, 5, POS_STANDING,
         TAR_CHAR_ROOM | TAR_OBJ_INV | TAR_OBJ_ROOM, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_RELOCATION, "relocate", 75, 50, 5, POS_STANDING,
         TAR_CHAR_WORLD | TAR_NOT_SELF, FALSE, MAG_MANUAL, NULL);

  spello(SPELL_ASTRAL_WALK, "astral walk", 100, 50, 5, POS_STANDING,
         TAR_CHAR_WORLD | TAR_NOT_SELF, FALSE, MAG_MANUAL | MAG_AFFECTS, NULL);

  spello(SPELL_PORTAL, "portal", 500, 250, 20, POS_STANDING,
         TAR_CHAR_WORLD | TAR_NOT_SELF, FALSE, MAG_MANUAL | MAG_AFFECTS, NULL);

  spello(SPELL_MIRACLE, "miracle", 500, 400, 5, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS | MAG_UNAFFECTS,
         NULL);

  spello(SPELL_HEAL, "heal", 100, 75, 5, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS | MAG_UNAFFECTS,
         NULL);

  spello(SPELL_POWERHEAL, "powerheal", 250, 200, 5, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS | MAG_UNAFFECTS,
         NULL);

  spello(SPELL_HAND_OF_GOD, "hand of god", 1000, 1000, 100, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS | MAG_UNAFFECTS,
         NULL);
  spello(SPELL_DIVINE_AID, "divine aid", 1000, 1000, 100, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS | MAG_UNAFFECTS | MAG_AFFECTS,
         "The divine armor fades away.");

  spello(SPELL_RESTORE, "restore", 1000, 1000, 100, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_POINTS | MAG_UNAFFECTS,
         NULL);

  spello(SPELL_CANCELLATION, "cancellation", 20, 10, 2, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_HEAL_THE_WORLD, "heal the world", 10000, 10000, 0, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_MISSILE_SPRAY, "missile spray", 100, 50, 25, POS_FIGHTING,
         TAR_IGNORE, TRUE, MAG_AREAS,
         NULL);

  spello(SPELL_FIREBLAST, "fireblast", 200, 100, 25, POS_FIGHTING,
         TAR_IGNORE, TRUE, MAG_AREAS,
         NULL);
  spello(SPELL_NOVA, "nova", 500, 250, 25, POS_FIGHTING,
         TAR_IGNORE, TRUE, MAG_AREAS,
         NULL);
  spello(SPELL_BLOOD_MANA, "blood mana", 50, 25, 10, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_SELF_ONLY, FALSE, MAG_MANUAL, NULL);

  spello(SPELL_MANA_TRANSFER, "mana transfer", 1000, 1000, 0, POS_FIGHTING,
         TAR_CHAR_ROOM, FALSE, MAG_MANUAL, NULL);

  /* NON-castable spells should appear below here. */
  spello(SPELL_IDENTIFY, "identify", 0, 0, 0, POS_STANDING,
         TAR_CHAR_ROOM | TAR_OBJ_INV | TAR_OBJ_ROOM, FALSE, MAG_MANUAL,
         NULL);

  spello(SPELL_SYMBOL_OF_PAIN, "symbol of pain", 200, 100, 30, POS_FIGHTING,
         TAR_IGNORE, TRUE, MAG_AREAS,
         NULL);

  spello(SPELL_NIGHTMARE, "nightmare", 100, 50, 5, POS_FIGHTING,
         TAR_CHAR_ROOM | TAR_FIGHT_VICT, TRUE, MAG_DAMAGE,
         NULL);

  spello(SPELL_GROUP_REGEN, "group regen", 100, 50, 5, POS_STANDING,
         TAR_IGNORE, FALSE, MAG_GROUPS | MAG_AFFECTS, NULL);

  spello(SPELL_LOCATE_CHARACTER, "locate char", 25, 5, 5, POS_STANDING, TAR_CHAR_WORLD, FALSE, MAG_MANUAL, NULL);

  spello(SPELL_HAYMAKER_DEBUFF, "haymaker debuff", 100, 75, 5, POS_FIGHTING,
         TAR_CHAR_ROOM, TRUE, MAG_AFFECTS,
         "You recover from the haymaker.");

  spello(SPELL_PALMSTRIKE_DEBUFF, "palmstrike debuff", 100, 75, 5, POS_FIGHTING,
         TAR_CHAR_ROOM, TRUE, MAG_AFFECTS,
         "You can feel your feet again.");

  /* you might want to name this one something more fitting to your theme -Welcor*/
  spello(SPELL_DG_AFFECT, "trigger spell", 0, 0, 0, POS_SITTING,
         TAR_IGNORE, TRUE, 0,
         NULL);

  /* Declaration of skills - this actually doesn't do anything except set it up
   * so that immortals can use these skills by default.  The min level to use
   * the skill for other classes is set up in class.c. */
  skillo(SKILL_BACKSTAB, "backstab");
  skillo(SKILL_BASH, "bash");
  skillo(SKILL_HIDE, "hide");
  skillo(SKILL_KICK, "kick");
  skillo(SKILL_PICK_LOCK, "pick lock");
  skillo(SKILL_RESCUE, "rescue");
  skillo(SKILL_SNEAK, "sneak");
  skillo(SKILL_STEAL, "steal");
  skillo(SKILL_TRACK, "track");
  skillo(SKILL_WHIRLWIND, "whirlwind");
  skillo(SKILL_BANDAGE, "bandage");
  skillo(SKILL_SECOND_ATTACK, "2nd attack");
  skillo(SKILL_THIRD_ATTACK, "3rd attack");
  skillo(SKILL_FOURTH_ATTACK, "4th attack");
  skillo(SKILL_FIFTH_ATTACK, "5th attack");
  skillo(SKILL_PARRY, "parry");
  skillo(SKILL_DODGE, "dodge");
  skillo(SKILL_EVADE, "evade");
  skillo(SKILL_PUNCH, "punch");
  skillo(SKILL_CIRCLE, "circle");
  skillo(SKILL_DOUBLE_BACKSTAB, "double backstab");
  skillo(SKILL_ENHANCED_DAMAGE, "enhanced damage");
  skillo(SKILL_FOCUS, "focus");
  skillo(SKILL_CRITICAL_HIT, "critical hit");
  skillo(SKILL_DEFENSIVE_STANCE, "defensive stance");
  skillo(SKILL_OFFENSIVE_STANCE, "offensive stance");
  skillo(SKILL_DUAL_WIELD, "dual wield");
  skillo(SKILL_SHIELD_MASTER, "shield master");
  skillo(SKILL_HUNT, "advanced track");
  skillo(SKILL_STALK, "stalk");
  skillo(SKILL_HEALTH_RECOVERY, "health recovery");
  skillo(SKILL_MAGIC_RECOVERY, "magic recovery");
  skillo(SKILL_DAMAGE_REDUCTION, "damage reduction");
  skillo(SKILL_ENHANCED_PARRY, "enhanced parry");
  skillo(SKILL_ASSAULT, "assault");
  skillo(SKILL_HEADBUTT, "headbutt");
  skillo(SKILL_TUMBLE, "tumble");
  skillo(SKILL_TAUNT, "taunt");
  skillo(SKILL_EXECUTE, "execute");
  skillo(SKILL_RAGE, "rage");
  skillo(SKILL_UNARMED_COMBAT, "unarmed combat");
  skillo(SKILL_LUCKY_STRIKE, "lucky strike");
  skillo(SKILL_CHANT, "chant");
  skillo(SKILL_BATTLE_RYTHM, "battle rythm");
  skillo(SKILL_IMPALE, "impale");
  skillo(SKILL_REND, "rend");
  skillo(SKILL_MINCE, "mince");
  skillo(SKILL_THRUST, "thrust");
  skillo(SKILL_ACROBATICS, "acrobatics");
  skillo(SKILL_TWO_HAND, "2H Weapons");
  skillo(SKILL_L_HOOK, "left hook");
  skillo(SKILL_R_HOOK, "right hook");
  skillo(SKILL_SUCKER_PUNCH, "sucker punch");
  skillo(SKILL_UPPERCUT, "uppercut");
  skillo(SKILL_HAYMAKER, "haymaker");
  skillo(SKILL_CLOTHESLINE, "clothesline");
  skillo(SKILL_PILEDRIVER, "piledriver");
  skillo(SKILL_PALM_STRIKE, "palm strike");
  skillo(SKILL_BARD_RITUAL, "ritual");
  skillo(SKILL_BLOODBATH, "bloodbath");
  skillo(SKILL_SPELL_PENETRATION, "spell penetration");
  skillo(SKILL_BEDSIDE_MANNER, "bedside manner");
  skillo(SKILL_GARROTTE, "garrotte");
  skillo(SKILL_DIRT_KICK, "dirt kick");
  skillo(SKILL_ELBOW, "elbow");
  skillo(SKILL_CHOP, "chop");
  skillo(SKILL_TRIP, "trip");
  skillo(SKILL_KNEE, "knee");
  skillo(SKILL_ROUNDHOUSE, "roundhouse");
  skillo(SKILL_ADRENALINE_RUSH, "adrenaline rush");
  skillo(SKILL_BLAST_TWINNING, "blast twinning");
  skillo(SKILL_BLAST_TRIPLING, "blast tripling");
  skillo(SKILL_SPELL_CRITICAL, "blast critical");
  skillo(SKILL_ANATOMY_LESSONS, "anatomy lessons");
  skillo(SKILL_WEAPON_PUNCH, "weapon punch");
  skillo(SKILL_SHIELD_SLAM, "shield slam");
  skillo(SKILL_TWIST_OF_FATE, "twist of fate");
  skillo(SKILL_WAR_DANCE, "war dance");
  skillo(SKILL_SLOW_DANCE, "slow dance");
  skillo(SKILL_RIPOSTE, "riposte");
  skillo(SKILL_SHIELD_BLOCK, "shield block");
  skillo(SKILL_SPIN_KICK, "spinkick");
  skillo(SKILL_RAMPAGE, "rampage");
  skillo(SKILL_MAGICAL_MELODY, "magical melody");
  skillo(SKILL_HEADBUTT2, "headbutt2");
  skillo(SKILL_SIXTH_ATTACK, "6th attack");
  skillo(SKILL_SEVENTH_ATTACK, "7th attack");
  skillo(SKILL_DISEMBOWEL, "disembowel");
  skillo(SKILL_SWORD_AND_BOARD, "sword and board");
  skillo(SKILL_GUARD, "guard");
  skillo(SKILL_SCORN, "scorn");
  skillo(SKILL_SHEPHERD, "shepherd");
  skillo(SKILL_TONE_MASTERY, "tone mastery");
  skillo(SKILL_BOLSTER_ALLIES, "bolster allies");
  skillo(SKILL_BLAST, "blast");
  skillo(SKILL_UNDEAD_MASTERY, "undead mastery");
}
