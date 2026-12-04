/**************************************************************************
 *  File: ban.c                                             Part of tbaMUD *
 *  Usage: Banning/unbanning/checking sites and player names.              *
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
#include "interpreter.h"
#include "handler.h"
#include "db.h"
#include "ban.h"

/* global variables locally defined, used externally */
struct ban_list_element *ban_list = NULL;
int num_invalid = 0;

/* Local (file) scope variables */
#define MAX_INVALID_NAMES 200
static char *invalid_list[MAX_INVALID_NAMES];

/* local utility functions */
static void write_ban_list(void);
static void _write_one_node(FILE *fp, struct ban_list_element *node);

static const char *ban_types[] = {
    "no",
    "new",
    "select",
    "all",
    "ERROR"};

void load_banned(void)
{
  FILE *fl;
  int i, date;
  char site_name[BANNED_SITE_LENGTH + 1], ban_type[100];
  char name[MAX_NAME_LENGTH + 1];
  struct ban_list_element *next_node;

  ban_list = 0;

  if (!(fl = fopen(BAN_FILE, "r")))
  {
    if (errno != ENOENT)
    {
      log("SYSERR: Unable to open banfile '%s': %s", BAN_FILE, strerror(errno));
    }
    else
      log("   Ban file '%s' doesn't exist.", BAN_FILE);
    return;
  }
  while (fscanf(fl, " %s %s %d %s ", ban_type, site_name, &date, name) == 4)
  {
    CREATE(next_node, struct ban_list_element, 1);
    strncpy(next_node->site, site_name, BANNED_SITE_LENGTH); /* strncpy: OK (n_n->site:BANNED_SITE_LENGTH+1) */
    next_node->site[BANNED_SITE_LENGTH] = '\0';
    strncpy(next_node->name, name, MAX_NAME_LENGTH); /* strncpy: OK (n_n->name:MAX_NAME_LENGTH+1) */
    next_node->name[MAX_NAME_LENGTH] = '\0';
    next_node->date = date;

    for (i = BAN_NOT; i <= BAN_ALL; i++)
      if (!strcmp(ban_type, ban_types[i]))
        next_node->type = i;

    next_node->next = ban_list;
    ban_list = next_node;
  }

  fclose(fl);
}

int isbanned(char *hostname)
{
  int i;
  struct ban_list_element *banned_node;
  char *nextchar;

  if (!hostname || !*hostname)
    return (0);

  i = 0;
  for (nextchar = hostname; *nextchar; nextchar++)
    *nextchar = LOWER(*nextchar);

  for (banned_node = ban_list; banned_node; banned_node = banned_node->next)
    if (strstr(hostname, banned_node->site)) /* if hostname is a substring */
      i = MAX(i, banned_node->type);

  return (i);
}

static void _write_one_node(FILE *fp, struct ban_list_element *node)
{
  if (node)
  {
    _write_one_node(fp, node->next);
    fprintf(fp, "%s %s %ld %s\n", ban_types[node->type],
            node->site, (long)node->date, node->name);
  }
}

static void write_ban_list(void)
{
  FILE *fl;

  if (!(fl = fopen(BAN_FILE, "w")))
  {
    perror("SYSERR: Unable to open '" BAN_FILE "' for writing");
    return;
  }
  _write_one_node(fl, ban_list); /* recursively write from end to start */
  fclose(fl);
  return;
}

#define BAN_LIST_FORMAT "%-25.25s  %-8.8s  %-15.15s  %-16.16s\r\n"
ACMD(do_ban)
{
  char flag[MAX_INPUT_LENGTH], site[MAX_INPUT_LENGTH], *nextchar;
  char timestr[16];
  int i;
  struct ban_list_element *ban_node;

  if (!*argument)
  {
    if (!ban_list)
    {
      send_to_char(ch, "No sites are banned.\r\n");
      return;
    }
    send_to_char(ch, BAN_LIST_FORMAT,
                 "Banned Site Name",
                 "Ban Type",
                 "Banned On",
                 "Banned By");
    send_to_char(ch, BAN_LIST_FORMAT,
                 "---------------------------------",
                 "---------------------------------",
                 "---------------------------------",
                 "---------------------------------");

    for (ban_node = ban_list; ban_node; ban_node = ban_node->next)
    {
      if (ban_node->date)
      {
        strftime(timestr, sizeof(timestr), "%a %b %d %Y", localtime(&(ban_node->date)));
      }
      else
        strcpy(timestr, "Unknown"); /* strcpy: OK (strlen("Unknown") < 16) */

      send_to_char(ch, BAN_LIST_FORMAT, ban_node->site, ban_types[ban_node->type], timestr, ban_node->name);
    }
    return;
  }

  two_arguments(argument, flag, site);
  if (!*site || !*flag)
  {
    send_to_char(ch, "Usage: ban {all | select | new} site_name\r\n");
    return;
  }
  if (!(!str_cmp(flag, "select") || !str_cmp(flag, "all") || !str_cmp(flag, "new")))
  {
    send_to_char(ch, "Flag must be ALL, SELECT, or NEW.\r\n");
    return;
  }
  for (ban_node = ban_list; ban_node; ban_node = ban_node->next)
  {
    if (!str_cmp(ban_node->site, site))
    {
      send_to_char(ch, "That site has already been banned -- unban it to change the ban type.\r\n");
      return;
    }
  }

  CREATE(ban_node, struct ban_list_element, 1);
  strncpy(ban_node->site, site, BANNED_SITE_LENGTH); /* strncpy: OK (b_n->site:BANNED_SITE_LENGTH+1) */
  ban_node->site[BANNED_SITE_LENGTH] = '\0';
  for (nextchar = ban_node->site; *nextchar; nextchar++)
    *nextchar = LOWER(*nextchar);
  strncpy(ban_node->name, GET_NAME(ch), MAX_NAME_LENGTH); /* strncpy: OK (b_n->size:MAX_NAME_LENGTH+1) */
  ban_node->name[MAX_NAME_LENGTH] = '\0';
  ban_node->date = time(0);

  for (i = BAN_NEW; i <= BAN_ALL; i++)
    if (!str_cmp(flag, ban_types[i]))
      ban_node->type = i;

  ban_node->next = ban_list;
  ban_list = ban_node;

  mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "%s has banned %s for %s players.",
         GET_NAME(ch), site, ban_types[ban_node->type]);
  send_to_char(ch, "Site banned.\r\n");
  write_ban_list();
}
#undef BAN_LIST_FORMAT

ACMD(do_unban)
{
  char site[MAX_INPUT_LENGTH];
  struct ban_list_element *ban_node, *temp;
  int found = 0;

  one_argument(argument, site);
  if (!*site)
  {
    send_to_char(ch, "A site to unban might help.\r\n");
    return;
  }
  ban_node = ban_list;
  while (ban_node && !found)
  {
    if (!str_cmp(ban_node->site, site))
      found = 1;
    else
      ban_node = ban_node->next;
  }

  if (!found)
  {
    send_to_char(ch, "That site is not currently banned.\r\n");
    return;
  }
  REMOVE_FROM_LIST(ban_node, ban_list, next);
  send_to_char(ch, "Site unbanned.\r\n");
  mudlog(NRM, MAX(LVL_GOD, GET_INVIS_LEV(ch)), TRUE, "%s removed the %s-player ban on %s.",
         GET_NAME(ch), ban_types[ban_node->type], ban_node->site);

  free(ban_node);
  write_ban_list();
}

/* Check for invalid names (i.e., profanity, etc.) Written by Sharon P Garza. */
int valid_name(char *newname)
{
  int i, vowels = 0;
  struct descriptor_data *dt;
  char tempname[MAX_INPUT_LENGTH];

  /* Make sure someone isn't trying to create this same name.  We want to do a
   * 'str_cmp' so people can't do 'Bob' and 'BoB'.  The creating login will not
   * have a character name yet and other people sitting at the prompt won't
   * have characters yet. New, unindexed characters (i.e., characters who are
   * in the process of creating) will have an idnum of -1, set by clear_char()
   * in db.c.  If someone is creating a character by the same name as the one
   * we are checking, then the name is invalid, to prevent character duping.
   * THIS SHOULD FIX THE 'invalid name' if disconnected from OLC-bug - Welcor */
  for (dt = descriptor_list; dt; dt = dt->next)
    if (dt->character && GET_NAME(dt->character) && !str_cmp(GET_NAME(dt->character), newname))
      if (GET_IDNUM(dt->character) == -1)
        return (IS_PLAYING(dt));

  /* count vowels */
  for (i = 0; newname[i]; i++)
  {
    if (strchr("aeiouyAEIOUY", newname[i]))
      vowels++;
  }

  /* return invalid if no vowels */
  if (!vowels)
    return (0);

  /* check spaces */
  if (strchr(newname, ' '))
    return (0);

  /* return valid if list doesn't exist */
  if (num_invalid < 1)
    return (1);

  /* change to lowercase */
  strlcpy(tempname, newname, sizeof(tempname));
  for (i = 0; tempname[i]; i++)
    tempname[i] = LOWER(tempname[i]);

  /* Does the desired name contain a string in the invalid list? */
  for (i = 0; i < num_invalid; i++)
    if (strstr(tempname, invalid_list[i]))
      return (0);

  return (1);
}

void free_invalid_list(void)
{
  int invl;

  for (invl = 0; invl < num_invalid; invl++)
    free(invalid_list[invl]);

  num_invalid = 0;
}

void read_invalid_list(void)
{
  FILE *fp;
  char temp[256];

  if (!(fp = fopen(XNAME_FILE, "r")))
  {
    perror("SYSERR: Unable to open '" XNAME_FILE "' for reading");
    return;
  }

  num_invalid = 0;
  while (get_line(fp, temp) && num_invalid < MAX_INVALID_NAMES)
    invalid_list[num_invalid++] = strdup(temp);

  if (num_invalid >= MAX_INVALID_NAMES)
  {
    log("SYSERR: Too many invalid names; change MAX_INVALID_NAMES in ban.c");
    exit(1);
  }

  fclose(fp);
}

/* =========================================================================
 * Auto-Whitelisting & Scanner / Bot Guard
 * ========================================================================= */

#define MAX_SCANNER_ENTRIES 2048
#define SCAN_STRIKE_WINDOW (10 * 60) /* 10-minute rolling window for soft strikes */
#define SCAN_PERSIST_MIN_SEC (60 * 60)

struct whitelist_entry
{
  char ip[46];
  char name[MAX_NAME_LENGTH + 1];
  time_t added;
  time_t last_seen;
  struct whitelist_entry *next;
};

struct scanner_entry
{
  char ip[46];
  char reason[32];
  time_t ban_until;
  time_t last_seen;
  time_t window_start;
  int strikes;
  int hits;
  bool used;
};

static struct whitelist_entry *ip_whitelist = NULL;
static struct scanner_entry scanner_table[MAX_SCANNER_ENTRIES];

static void save_whitelist(void);
static void save_autobans(void);
static struct scanner_entry *scanner_find(const char *ip);
static struct scanner_entry *scanner_find_or_alloc(const char *ip, time_t now);
static void scanner_clear_ip(const char *ip);

static bool is_loopback_ip(const char *ip)
{
  if (!ip || !*ip)
    return FALSE;
  return (!strcmp(ip, "127.0.0.1") || !strcmp(ip, "::1"));
}

static bool has_prefix_ci(const char *str, const char *prefix)
{
  while (*prefix)
  {
    if (!*str || LOWER(*str) != LOWER(*prefix))
      return FALSE;
    str++;
    prefix++;
  }
  return TRUE;
}

static void save_whitelist(void)
{
  FILE *fl;
  struct whitelist_entry *e;

  if (!(fl = fopen(WHITELIST_FILE, "w")))
  {
    log("SYSERR: Unable to open whitelist file '%s' for writing: %s", WHITELIST_FILE, strerror(errno));
    return;
  }

  for (e = ip_whitelist; e; e = e->next)
  {
    fprintf(fl, "%s %ld %ld %s\n",
            e->ip, (long)e->added, (long)e->last_seen,
            e->name[0] ? e->name : "unknown");
  }

  fclose(fl);
}

void load_whitelist(void)
{
  FILE *fl;
  char ip[64], name[64];
  long added, last_seen;
  struct whitelist_entry *e;
  int count = 0;

  while (ip_whitelist)
  {
    e = ip_whitelist;
    ip_whitelist = e->next;
    free(e);
  }

  if (!(fl = fopen(WHITELIST_FILE, "r")))
  {
    if (errno != ENOENT)
      log("SYSERR: Unable to open whitelist file '%s': %s", WHITELIST_FILE, strerror(errno));
    else
      log("   Whitelist file '%s' doesn't exist yet (will be created on first login).", WHITELIST_FILE);
    return;
  }

  while (fscanf(fl, " %63s %ld %ld %63s ", ip, &added, &last_seen, name) == 4)
  {
    if (is_whitelisted(ip))
      continue;
    CREATE(e, struct whitelist_entry, 1);
    strlcpy(e->ip, ip, sizeof(e->ip));
    strlcpy(e->name, name, sizeof(e->name));
    e->added = (time_t)added;
    e->last_seen = (time_t)last_seen;
    e->next = ip_whitelist;
    ip_whitelist = e;
    count++;
  }

  fclose(fl);
  log("   Loaded %d whitelisted IP%s.", count, count == 1 ? "" : "s");
}

int is_whitelisted(const char *ip)
{
  struct whitelist_entry *e;

  if (!ip || !*ip)
    return 0;

  if (is_loopback_ip(ip))
    return 1;

  for (e = ip_whitelist; e; e = e->next)
    if (!strcmp(e->ip, ip))
      return 1;

  return 0;
}

void whitelist_record_login(const char *ip, const char *char_name)
{
  struct whitelist_entry *e;
  time_t now = time(0);
  const char *safe_name = (char_name && *char_name) ? char_name : "unknown";

  if (!ip || !*ip)
    return;

  /* Always clear any scanner strikes or auto-ban on a verified login */
  scanner_clear_ip(ip);

  if (is_loopback_ip(ip))
    return;

  for (e = ip_whitelist; e; e = e->next)
  {
    if (!strcmp(e->ip, ip))
    {
      bool dirty = (now - e->last_seen >= 3600) || strcmp(e->name, safe_name) != 0;
      e->last_seen = now;
      strlcpy(e->name, safe_name, sizeof(e->name));
      if (dirty)
        save_whitelist();
      return;
    }
  }

  CREATE(e, struct whitelist_entry, 1);
  strlcpy(e->ip, ip, sizeof(e->ip));
  strlcpy(e->name, safe_name, sizeof(e->name));
  e->added = now;
  e->last_seen = now;
  e->next = ip_whitelist;
  ip_whitelist = e;

  save_whitelist();
  log("WHITELIST: Auto-whitelisted %s (%s)", e->ip, e->name);
}

static bool whitelist_remove_ip(const char *ip)
{
  struct whitelist_entry *e, *prev = NULL;

  for (e = ip_whitelist; e; prev = e, e = e->next)
  {
    if (!strcmp(e->ip, ip))
    {
      if (prev)
        prev->next = e->next;
      else
        ip_whitelist = e->next;
      free(e);
      save_whitelist();
      return TRUE;
    }
  }
  return FALSE;
}

static void save_autobans(void)
{
  FILE *fl;
  time_t now = time(0);
  int i;

  if (!(fl = fopen(AUTOBAN_FILE, "w")))
  {
    log("SYSERR: Unable to open autoban file '%s' for writing: %s", AUTOBAN_FILE, strerror(errno));
    return;
  }

  for (i = 0; i < MAX_SCANNER_ENTRIES; i++)
  {
    struct scanner_entry *e = &scanner_table[i];
    if (!e->used || e->ban_until <= now)
      continue;
    if (e->ban_until - now < SCAN_PERSIST_MIN_SEC)
      continue;
    fprintf(fl, "%s %ld %ld %d %s\n",
            e->ip, (long)e->ban_until, (long)e->last_seen, e->hits,
            e->reason[0] ? e->reason : "PROBE");
  }

  fclose(fl);
}

void load_autobans(void)
{
  FILE *fl;
  char ip[64], reason[64];
  long ban_until, last_seen;
  int hits, count = 0;
  time_t now = time(0);

  memset(scanner_table, 0, sizeof(scanner_table));

  if (!(fl = fopen(AUTOBAN_FILE, "r")))
  {
    if (errno != ENOENT)
      log("SYSERR: Unable to open autoban file '%s': %s", AUTOBAN_FILE, strerror(errno));
    return;
  }

  while (fscanf(fl, " %63s %ld %ld %d %63s ", ip, &ban_until, &last_seen, &hits, reason) == 5)
  {
    struct scanner_entry *e;
    if ((time_t)ban_until <= now || is_whitelisted(ip))
      continue;
    e = scanner_find_or_alloc(ip, now);
    e->ban_until = (time_t)ban_until;
    e->last_seen = (time_t)last_seen;
    e->hits = hits;
    strlcpy(e->reason, reason, sizeof(e->reason));
    count++;
  }

  fclose(fl);
  if (count > 0)
    log("   Loaded %d persistent scanner autoban%s.", count, count == 1 ? "" : "s");
}

static struct scanner_entry *scanner_find(const char *ip)
{
  int i;
  for (i = 0; i < MAX_SCANNER_ENTRIES; i++)
  {
    if (scanner_table[i].used && !strcmp(scanner_table[i].ip, ip))
      return &scanner_table[i];
  }
  return NULL;
}

static struct scanner_entry *scanner_find_or_alloc(const char *ip, time_t now)
{
  struct scanner_entry *e = scanner_find(ip);
  int i, free_idx = -1, expired_idx = -1, lru_idx = 0;
  time_t oldest = 0;

  if (e)
    return e;

  for (i = 0; i < MAX_SCANNER_ENTRIES; i++)
  {
    if (!scanner_table[i].used)
    {
      free_idx = i;
      break;
    }
    if (scanner_table[i].ban_until <= now &&
        (now - scanner_table[i].last_seen) > SCAN_STRIKE_WINDOW)
    {
      if (expired_idx < 0 || scanner_table[i].last_seen < scanner_table[expired_idx].last_seen)
        expired_idx = i;
    }
    if (oldest == 0 || scanner_table[i].last_seen < oldest)
    {
      oldest = scanner_table[i].last_seen;
      lru_idx = i;
    }
  }

  if (free_idx >= 0)
    e = &scanner_table[free_idx];
  else if (expired_idx >= 0)
    e = &scanner_table[expired_idx];
  else
    e = &scanner_table[lru_idx];

  memset(e, 0, sizeof(*e));
  e->used = TRUE;
  strlcpy(e->ip, ip, sizeof(e->ip));
  e->last_seen = now;
  e->window_start = now;
  return e;
}

static void scanner_clear_ip(const char *ip)
{
  struct scanner_entry *e = scanner_find(ip);
  bool had_long_ban;

  if (!e)
    return;

  had_long_ban = (e->ban_until > time(0) + SCAN_PERSIST_MIN_SEC);
  memset(e, 0, sizeof(*e));
  if (had_long_ban)
    save_autobans();
}

int scanner_is_banned(const char *ip)
{
  struct scanner_entry *e;
  time_t now;

  if (!ip || !*ip || is_whitelisted(ip))
    return 0;

  e = scanner_find(ip);
  if (!e || e->ban_until == 0)
    return 0;

  now = time(0);
  if (e->ban_until > now)
  {
    e->hits++;
    e->last_seen = now;
    return 1;
  }

  /* Expired */
  e->ban_until = 0;
  e->strikes = 0;
  return 0;
}

void scanner_ban_ip(const char *ip, int duration_sec, const char *reason)
{
  struct scanner_entry *e;
  time_t now = time(0);
  time_t new_until = now + duration_sec;
  const char *safe_reason = (reason && *reason) ? reason : "PROBE";

  if (!ip || !*ip || is_whitelisted(ip))
    return;

  e = scanner_find_or_alloc(ip, now);
  if (new_until > e->ban_until)
    e->ban_until = new_until;
  e->last_seen = now;
  e->hits++;
  strlcpy(e->reason, safe_reason, sizeof(e->reason));

  log("SCANNER_DROP: %s (%s, banned %ldm)", ip, safe_reason, (long)(duration_sec / 60));

  if (duration_sec >= SCAN_PERSIST_MIN_SEC)
    save_autobans();
}

void scanner_record_strike(const char *ip, const char *reason, int threshold)
{
  struct scanner_entry *e;
  time_t now = time(0);

  if (!ip || !*ip || is_whitelisted(ip))
    return;

  e = scanner_find_or_alloc(ip, now);
  if (e->ban_until > now)
    return;

  if (now - e->window_start > SCAN_STRIKE_WINDOW)
  {
    e->strikes = 0;
    e->window_start = now;
  }

  e->strikes++;
  e->last_seen = now;

  if (e->strikes >= threshold)
  {
    e->strikes = 0;
    scanner_ban_ip(ip, SCAN_BAN_SOFT, reason);
  }
}

const char *scanner_check_raw_probe(const char *buf, ssize_t len)
{
  ssize_t i = 0;
  int nul_bytes = 0, ctrl_bytes = 0;

  if (!buf || len <= 0)
    return NULL;

  /* TLS / SSL ClientHello (0x16 0x03 0x00..0x04) */
  if (len >= 3 &&
      (unsigned char)buf[0] == 0x16 &&
      (unsigned char)buf[1] == 0x03 &&
      (unsigned char)buf[2] <= 0x04)
    return "TLS";

  /* RDP / TPKT header (0x03 0x00 ..) */
  if (len >= 4 &&
      (unsigned char)buf[0] == 0x03 &&
      (unsigned char)buf[1] == 0x00 &&
      (unsigned char)buf[3] >= 0x0b)
    return "RDP";

  /* Scan raw bytes while skipping valid Telnet IAC sequences */
  while (i < len)
  {
    unsigned char c = (unsigned char)buf[i];

    if (c == 0xFF) /* Telnet IAC */
    {
      if (i + 1 >= len)
        break;
      unsigned char cmd = (unsigned char)buf[i + 1];
      if (cmd == 0xFA) /* IAC SB ... IAC SE */
      {
        i += 2;
        while (i + 1 < len && !((unsigned char)buf[i] == 0xFF && (unsigned char)buf[i + 1] == 0xF0))
          i++;
        i += 2;
        continue;
      }
      else if (cmd >= 0xFB && cmd <= 0xFE) /* WILL/WONT/DO/DONT <opt> */
      {
        i += 3;
        continue;
      }
      else
      {
        i += 2;
        continue;
      }
    }

    if (c == 0x00)
      nul_bytes++;
    else if (c < 0x20 && c != '\r' && c != '\n' && c != '\t' && c != '\b' &&
             c != 0x03 && c != 0x04 && c != 0x1B)
      ctrl_bytes++;

    i++;
  }

  if (nul_bytes >= 2 || ctrl_bytes >= 3)
    return "BINARY";

  return NULL;
}

const char *scanner_check_text_probe(const char *line)
{
  if (!line)
    return NULL;

  while (*line == ' ' || *line == '\t')
    line++;

  if (!*line)
    return NULL;

  /* Unambiguous HTTP request lines */
  if (has_prefix_ci(line, "GET /") || has_prefix_ci(line, "GET http") ||
      has_prefix_ci(line, "POST /") || has_prefix_ci(line, "POST http") ||
      has_prefix_ci(line, "HEAD /") || has_prefix_ci(line, "HEAD http") ||
      has_prefix_ci(line, "PUT /") || has_prefix_ci(line, "PUT http") ||
      has_prefix_ci(line, "DELETE /") || has_prefix_ci(line, "PATCH /") ||
      has_prefix_ci(line, "OPTIONS /") || has_prefix_ci(line, "OPTIONS *") ||
      has_prefix_ci(line, "TRACE /") || has_prefix_ci(line, "CONNECT ") ||
      has_prefix_ci(line, "PRI * HTTP") ||
      strstr(line, "HTTP/1.") != NULL || strstr(line, "HTTP/2") != NULL)
    return "HTTP";

  /* SSH banner */
  if (has_prefix_ci(line, "SSH-"))
    return "SSH";

  /* SMTP probes */
  if (has_prefix_ci(line, "EHLO ") || has_prefix_ci(line, "HELO ") ||
      has_prefix_ci(line, "MAIL FROM:") || has_prefix_ci(line, "RCPT TO:"))
    return "SMTP";

  /* Misc protocol probes (RTSP, SIP, Masscan/Censys probes) */
  if (has_prefix_ci(line, "RTSP/") || has_prefix_ci(line, "SIP/") ||
      has_prefix_ci(line, "MGLNDD_"))
    return "PROBE";

  return NULL;
}

ACMD(do_whitelist)
{
  char action[MAX_INPUT_LENGTH], arg1[MAX_INPUT_LENGTH], arg2[MAX_INPUT_LENGTH];
  char *rest;
  time_t now = time(0);

  rest = one_argument(argument, action);
  rest = one_argument(rest, arg1);
  one_argument(rest, arg2);

  if (!*action || is_abbrev(action, "list"))
  {
    struct whitelist_entry *e;
    int wl_count = 0, ban_count = 0, i;
    char tbuf[32];

    for (i = 0; i < MAX_SCANNER_ENTRIES; i++)
      if (scanner_table[i].used && scanner_table[i].ban_until > now)
        ban_count++;

    send_to_char(ch, "Whitelisted IPs (127.0.0.1 is always implicitly whitelisted):\r\n");
    send_to_char(ch, "%-18s %-16s %s\r\n", "IP Address", "Last Char/Note", "Last Seen");
    send_to_char(ch, "------------------------------------------------------------\r\n");

    for (e = ip_whitelist; e; e = e->next)
    {
      strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M", localtime(&e->last_seen));
      send_to_char(ch, "%-18s %-16s %s\r\n", e->ip, e->name, tbuf);
      wl_count++;
    }

    if (!wl_count)
      send_to_char(ch, "  (none yet - player IPs are added automatically on login)\r\n");

    send_to_char(ch, "\r\nTotal whitelisted: %d | Active scanner auto-bans: %d\r\n", wl_count, ban_count);
    send_to_char(ch, "Usage: whitelist [list | add <ip> [note] | del <ip> | bans | unban <ip> | clearbans]\r\n");
    return;
  }

  if (is_abbrev(action, "add"))
  {
    if (!*arg1)
    {
      send_to_char(ch, "Usage: whitelist add <ip> [note]\r\n");
      return;
    }
    whitelist_record_login(arg1, *arg2 ? arg2 : GET_NAME(ch));
    send_to_char(ch, "Whitelisted IP %s (and cleared any scanner auto-ban).\r\n", arg1);
    mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "%s whitelisted IP %s", GET_NAME(ch), arg1);
    return;
  }

  if (is_abbrev(action, "del") || is_abbrev(action, "remove"))
  {
    if (!*arg1)
    {
      send_to_char(ch, "Usage: whitelist del <ip>\r\n");
      return;
    }
    if (whitelist_remove_ip(arg1))
    {
      send_to_char(ch, "Removed %s from the IP whitelist.\r\n", arg1);
      mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "%s removed IP %s from whitelist", GET_NAME(ch), arg1);
    }
    else
      send_to_char(ch, "IP %s was not found in the whitelist.\r\n", arg1);
    return;
  }

  if (is_abbrev(action, "bans"))
  {
    int i, count = 0;

    send_to_char(ch, "Active Scanner Auto-Bans:\r\n");
    send_to_char(ch, "%-18s %-12s %-12s %s\r\n", "IP Address", "Reason", "Remaining", "Blocked Hits");
    send_to_char(ch, "------------------------------------------------------------\r\n");

    for (i = 0; i < MAX_SCANNER_ENTRIES; i++)
    {
      struct scanner_entry *e = &scanner_table[i];
      long rem;
      char rbuf[32];

      if (!e->used || e->ban_until <= now)
        continue;

      rem = (long)(e->ban_until - now);
      if (rem >= 86400)
        snprintf(rbuf, sizeof(rbuf), "%ldd %ldh", rem / 86400, (rem % 86400) / 3600);
      else if (rem >= 3600)
        snprintf(rbuf, sizeof(rbuf), "%ldh %ldm", rem / 3600, (rem % 3600) / 60);
      else
        snprintf(rbuf, sizeof(rbuf), "%ldm", (rem + 59) / 60);

      send_to_char(ch, "%-18s %-12s %-12s %d\r\n", e->ip, e->reason, rbuf, e->hits);
      count++;
    }

    if (!count)
      send_to_char(ch, "  (no active scanner auto-bans)\r\n");
    else
      send_to_char(ch, "\r\nTotal active scanner auto-bans: %d\r\n", count);
    return;
  }

  if (is_abbrev(action, "unban"))
  {
    if (!*arg1)
    {
      send_to_char(ch, "Usage: whitelist unban <ip>\r\n");
      return;
    }
    if (scanner_find(arg1))
    {
      scanner_clear_ip(arg1);
      send_to_char(ch, "Removed scanner auto-ban for %s.\r\n", arg1);
      mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "%s cleared scanner autoban for %s", GET_NAME(ch), arg1);
    }
    else
      send_to_char(ch, "No scanner auto-ban found for %s.\r\n", arg1);
    return;
  }

  if (!str_cmp(action, "clearbans"))
  {
    memset(scanner_table, 0, sizeof(scanner_table));
    save_autobans();
    send_to_char(ch, "Cleared all scanner auto-bans.\r\n");
    mudlog(NRM, MAX(LVL_GRGOD, GET_INVIS_LEV(ch)), TRUE, "%s cleared all scanner autobans", GET_NAME(ch));
    return;
  }

  send_to_char(ch, "Usage: whitelist [list | add <ip> [note] | del <ip> | bans | unban <ip> | clearbans]\r\n");
}
