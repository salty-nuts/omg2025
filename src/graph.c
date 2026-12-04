/**************************************************************************
 *  File: graph.c                                           Part of tbaMUD *
 *  Usage: Various graph algorithms.                                       *
 *                                                                         *
 *  All rights reserved.  See license for complete information.            *
 *                                                                         *
 *  Copyright (C) 1993, 94 by the Trustees of the Johns Hopkins University *
 *  CircleMUD is based on DikuMUD, Copyright (C) 1990, 1991.               *
 ************************************************************************ */

#include "conf.h"
#include "sysdep.h"
#include "structs.h"
#include "utils.h"
#include "comm.h"
#include "interpreter.h"
#include "handler.h"
#include "db.h"
#include "spells.h"
#include "act.h" /* for the do_say command */
#include "constants.h"
#include "graph.h"
#include "fight.h"
#include "salty.h"

/* local functions */
static int VALID_EDGE(room_rnum x, int y);
static int find_first_step(room_rnum src, room_rnum target);

struct bfs_queue_struct
{
  room_rnum room;
  char dir;
};

static struct bfs_queue_struct *bfs_queue = NULL;
static unsigned int *bfs_visited = NULL;
static size_t bfs_capacity = 0;
static unsigned int bfs_gen = 0;

/* Utility macros */
#define MARK(room) (bfs_visited[(room)] = bfs_gen)
#define IS_MARKED(room) (bfs_visited[(room)] == bfs_gen)
#define TOROOM(x, y) (world[(x)].dir_option[(y)]->to_room)

static int VALID_EDGE(room_rnum x, int y)
{
  struct room_direction_data *exit_dir = world[x].dir_option[y];
  room_rnum to_room;

  if (exit_dir == NULL)
    return 0;
  to_room = exit_dir->to_room;
  if (to_room == NOWHERE || to_room > top_of_world)
    return 0;
  if (CONFIG_TRACK_T_DOORS == FALSE && EXIT_FLAGGED(exit_dir, EX_CLOSED))
    return 0;
  if (IS_MARKED(to_room) || ROOM_FLAGGED(to_room, ROOM_NOTRACK))
    return 0;

  return 1;
}

/* find_first_step: given a source room and a target room, find the first step
 * on the shortest path from the source to the target. Intended usage: in
 * mobile_activity, give a mob a dir to go if they're tracking another mob or a
 * PC.  Or, a 'track' skill for PCs. */
static int find_first_step(room_rnum src, room_rnum target)
{
  int curr_dir;
  size_t needed, head = 0, tail = 0;

  if (src == NOWHERE || target == NOWHERE || src > top_of_world || target > top_of_world)
  {
    log("SYSERR: Illegal value %d or %d passed to find_first_step. (%s)", src, target, __FILE__);
    return (BFS_ERROR);
  }
  if (src == target)
    return (BFS_ALREADY_THERE);

  needed = (size_t)top_of_world + 1;
  if (needed > bfs_capacity)
  {
    RECREATE(bfs_queue, struct bfs_queue_struct, needed);
    RECREATE(bfs_visited, unsigned int, needed);
    memset(bfs_visited, 0, needed * sizeof(*bfs_visited));
    bfs_capacity = needed;
    bfs_gen = 0;
  }

  if (++bfs_gen == 0)
  {
    memset(bfs_visited, 0, bfs_capacity * sizeof(*bfs_visited));
    bfs_gen = 1;
  }

  MARK(src);

  /* first, enqueue the first steps, saving which direction we're going. */
  for (curr_dir = 0; curr_dir < DIR_COUNT; curr_dir++)
  {
    if (VALID_EDGE(src, curr_dir))
    {
      room_rnum next_room = TOROOM(src, curr_dir);
      if (next_room == target)
        return (curr_dir);
      MARK(next_room);
      bfs_queue[tail].room = next_room;
      bfs_queue[tail].dir = curr_dir;
      tail++;
    }
  }

  /* now, do the classic BFS. */
  while (head < tail)
  {
    room_rnum curr_room = bfs_queue[head].room;
    int first_dir = bfs_queue[head].dir;
    head++;

    for (curr_dir = 0; curr_dir < DIR_COUNT; curr_dir++)
    {
      if (VALID_EDGE(curr_room, curr_dir))
      {
        room_rnum next_room = TOROOM(curr_room, curr_dir);
        if (next_room == target)
          return (first_dir);
        MARK(next_room);
        bfs_queue[tail].room = next_room;
        bfs_queue[tail].dir = first_dir;
        tail++;
      }
    }
  }

  return (BFS_NO_PATH);
}

void hunt_victim(struct char_data *ch)
{
  int dir;
  byte found;
  struct char_data *tmp;

  if (!ch || !HUNTING(ch) || FIGHTING(ch))
    return;

  /* make sure the char still exists */
  for (found = FALSE, tmp = character_list; tmp && !found; tmp = tmp->next)
    if (HUNTING(ch) == tmp)
      found = TRUE;

  if (!found)
  {
    char actbuf[MAX_INPUT_LENGTH] = "Damn!  My prey is gone!!";

    do_say(ch, actbuf, 0, 0);
    HUNTING(ch) = NULL;
    return;
  }
  if ((dir = find_first_step(IN_ROOM(ch), IN_ROOM(HUNTING(ch)))) < 0)
  {
    char buf[MAX_INPUT_LENGTH];

    snprintf(buf, sizeof(buf), "Damn!  I lost %s!", HMHR(HUNTING(ch)));
    do_say(ch, buf, 0, 0);
    HUNTING(ch) = NULL;
  }
  else
  {
    perform_move(ch, dir, 1);
    if (IN_ROOM(ch) == IN_ROOM(HUNTING(ch)))
      hit(ch, HUNTING(ch), TYPE_UNDEFINED);
  }
}

/* Functions and Commands which use the above functions. */
ACMD(do_track)
{
  char arg[MAX_INPUT_LENGTH];
  struct char_data *vict;
  int tries, dir;

  /* The character must have the track skill. */
  if (IS_NPC(ch) || !GET_SKILL(ch, SKILL_TRACK))
  {
    send_to_char(ch, "You have no idea how.\r\n");
    return;
  }
  one_argument(argument, arg);
  if (!*arg)
  {
    send_to_char(ch, "Whom are you trying to track?\r\n");
    return;
  }
  /* The person can't see the victim. */
  if (!(vict = get_char_vis(ch, arg, NULL, FIND_CHAR_ZONE)))
  {
    send_to_char(ch, "No one is around by that name.\r\n"); 
    return;
  }
  /* We can't track the victim. */
  if (AFF_FLAGGED(vict, AFF_NOTRACK))
  {
    send_to_char(ch, "You sense no trail.\r\n");
    return;
  }
  /* 101 is a complete failure, no matter what the proficiency. */
  if (rand_number(0, 101) >= GET_SKILL(ch, SKILL_TRACK))
  {
    /* Find a random direction. :) */
    tries = 10;
    do
    {
      dir = rand_number(0, DIR_COUNT - 1);
    } while (!CAN_GO(ch, dir) && --tries);
    send_to_char(ch, "You sense a trail %s from here!\r\n", dirs[dir]);
    check_improve(ch, SKILL_TRACK, FALSE);
    return;
  }
/* They passed the skill check. */
TRACK:
  dir = find_first_step(IN_ROOM(ch), IN_ROOM(vict));
  int roll, skill;
  roll = rand_number(0, 101);
  skill = GET_SKILL(ch, SKILL_HUNT);
  switch (dir)
  {
  case BFS_ERROR:
    send_to_char(ch, "Hmm.. something seems to be wrong.\r\n");
    break;
  case BFS_ALREADY_THERE:
    send_to_char(ch, "You're already in the same room!!\r\n");
    break;
  case BFS_NO_PATH:
    send_to_char(ch, "You can't sense a trail to %s from here.\r\n", HMHR(vict));
    break;
  default: /* Success! */
    send_to_char(ch, "You sense a trail %s from here!\r\n", dirs[dir]);
    if (skill > roll)
    {
      send_to_char(ch, "You are hunting down %s\n\r", GET_NAME(vict));
      perform_move(ch, dir, 1);
      check_improve(ch, SKILL_HUNT, TRUE);
      goto TRACK;
    }
    else
    {
      check_improve(ch, SKILL_HUNT, FALSE);
      break;
    }
    break;
  }
  check_improve(ch, SKILL_TRACK, TRUE);
}
