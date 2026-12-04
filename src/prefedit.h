/**************************************************************************
 *  File: prefedit.c                                        Part of tbaMUD *
 *  Usage: Player-level OLC for setting preferences and toggles            *
 *                                                                         *
 *  Created by Jamdog for tbaMUD 3.59                                      *
 *  All rights reserved.  See license for complete information.            *
 *                                                                         *
 *  Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University *
 *  CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.               *
 **************************************************************************/

/* Toggle structure held for OLC purposes */
struct prefs_data
{
  struct char_data *ch;          /* Pointer to char being edited         */
  int pref_flags[PR_ARRAY_MAX];  /* Copy of player's pref flags          */
  int brief_flags[BRF_ARRAY_MAX]; /* Copy of player's brief filter flags */
  int wimp_level;                /* Copy of player's wimp level          */
  int page_length;               /* Copy of player's pagelength          */
  int screen_width;              /* Copy of player's screenwidth         */
  bool started_in_brief;         /* TRUE if opened via 'briefedit'       */
};

/* Prefedit utility macros */

/** Get the character being edited */
#define PREFEDIT_GET_CHAR (OLC_PREFS(d)->ch ? (OLC_PREFS(d)->ch) : (d->character))

/** Get a pointer to the pref toggles of the character being edited   */
#define PREFEDIT_GET_FLAGS OLC_PREFS(d)->pref_flags

/** Get a pointer to the brief filter flags of the char being edited  */
#define PREFEDIT_GET_BRIEF_FLAGS OLC_PREFS(d)->brief_flags

/** Get the wimpy level of the character being edited                 */
#define PREFEDIT_GET_WIMP_LEV OLC_PREFS(d)->wimp_level

/** Get the page length of the character being edited                 */
#define PREFEDIT_GET_PAGELENGTH OLC_PREFS(d)->page_length

/** Get the screen width of the character being edited                */
#define PREFEDIT_GET_SCREENWIDTH OLC_PREFS(d)->screen_width

/** Get one of the flag array elements for the character being edited */
#define PREFEDIT_GET_FLAG(i) OLC_PREFS(d)->pref_flags[(i)]

/** Get the state of a flag (on/off) for the character being edited   */
#define PREFEDIT_FLAGGED(flag) (IS_SET_AR(PREFEDIT_GET_FLAGS, (flag)) != 0)

/** Get the state of a brief filter flag for the char being edited    */
#define PREFEDIT_BRIEF_FLAGGED(flag) (IS_SET_AR(PREFEDIT_GET_BRIEF_FLAGS, (flag)) != 0)

/* Prefedit OLC sub-modes */
#define PREFEDIT_MAIN_MENU 0
#define PREFEDIT_PROMPT 1
#define PREFEDIT_COLOR 2
#define PREFEDIT_PAGELENGTH 3
#define PREFEDIT_SCREENWIDTH 4
#define PREFEDIT_WIMPY 5
#define PREFEDIT_CONFIRM_SAVE 6
#define PREFEDIT_SYSLOG 7
#define PREFEDIT_TOGGLE_MENU 8
#define PREFEDIT_BRIEF_MENU 9

/* External Functions in prefedit.c */
void prefedit_Restore_Defaults(struct descriptor_data *d);
void prefedit_parse(struct descriptor_data *d, char *arg);
ACMD(do_oasis_prefedit);
ACMD(do_oasis_briefedit);
