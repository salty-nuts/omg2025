/*
Header file for salty.c

Salty
20 FEB 2024

*/
#include "utils.h" /* for the ACMD macro */

#define ROOM_OBJ_VOID 1299

#define MAX_STAT 50
#define MAX_STR_ADD 100

#define MAX_STR 50
#define MAX_INT 50
#define MAX_WIS 50
#define MAX_DEX 50
#define MAX_CON 50
#define MAX_LUCK 50
#define MAX_META_ATT 25

#define MAX_RESIST 100
#define MAX_TRAIN 100
#define MAX_COMBAT_POWER 200
// Function Prototypes for salty.c

const char* rank_name(struct char_data *ch);
bool rank_display(struct char_data *ch, char *arg);
bool is_tanking(struct char_data *ch);
void fight_sanity(struct char_data *ch, struct char_data *victim);


/* Mob attacks */
void mob_hit_group(struct char_data *mob, int type_attack, int num_attack, int x, int y, int z);
void mob_hit_attackers(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z);
void mob_hit_room(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z);
void mob_hit_tank(struct char_data *mob, struct char_data *victim, int type_attack, int num_attack, int x, int y, int z);
int wtype0_count(struct char_data *mob);
int wtype1_count(struct char_data *mob);
int wtype2_count(struct char_data *mob);
int wtype3_count(struct char_data *mob);
int wtype4_count(struct char_data *mob);
int compute_thaco(struct char_data *ch, struct char_data *vict);
bool check_enhanced_parry(struct char_data *ch, struct char_data *helping);
int perform_enhanced_parry(struct char_data *ch, struct char_data *helping);
 
/* Combat */
void mob_hit(struct char_data *ch, struct char_data *victim, int type, int x, int y, int z);
void check_improve(struct char_data *ch, int sn, bool success);
void check_unarmed_combat(struct char_data *ch, struct char_data *victim);
void headbutt_combat(struct char_data *ch, struct char_data *victim);
void kick_combat(struct char_data *ch, struct char_data *victim);
void tumble_combat(struct char_data *ch, struct char_data *victim);
void circle_combat(struct char_data *ch, struct char_data *victim);
void bash_combat(struct char_data *ch, struct char_data *victim);
void check_dirty_tricks(struct char_data *ch, struct char_data *victim);
void impale_combat(struct char_data *ch, struct char_data *victim);
void rend_combat(struct char_data *ch, struct char_data *victim);
void mince_combat(struct char_data *ch, struct char_data *victim);
void thrust_combat(struct char_data *ch, struct char_data *victim);
void check_acrobatics(struct char_data *ch, struct char_data *victim);
void right_hook_combat(struct char_data *ch, struct char_data *victim);
void left_hook_combat(struct char_data *ch, struct char_data *victim);
void sucker_punch_combat(struct char_data *ch, struct char_data *victim);
void uppercut_combat(struct char_data *ch, struct char_data *victim);
void haymaker_combat(struct char_data *ch, struct char_data *victim);
void clothesline_combat(struct char_data *ch, struct char_data *victim);
void piledriver_combat(struct char_data *ch, struct char_data *victim);
void palm_strike_combat(struct char_data *ch, struct char_data *victim);
void chop_combat(struct char_data *ch, struct char_data *victim);
void roundhouse_combat(struct char_data *ch, struct char_data *victim);
void trip_combat(struct char_data *ch, struct char_data *victim);
void knee_combat(struct char_data *ch, struct char_data *victim);
void elbow_combat(struct char_data *ch, struct char_data *victim);
void dirtkick_combat(struct char_data *ch, struct char_data *victim);
void weapon_punch_combat(struct char_data *ch, struct char_data *victim);
void shield_slam_combat(struct char_data *ch, struct char_data *victim);
void spinkick_combat(struct char_data *ch);
void rampage_combat(struct char_data *ch);
void check_disembowel(struct char_data *ch, struct char_data *target);
void check_sword_and_board(struct char_data *ch, struct char_data *victim);
void wardance_combat(struct char_data *ch, struct char_data *victim);
void scorn_combat(struct char_data *ch, struct char_data *victim);
void check_rallying_cry(struct char_data *ch, struct char_data *victim,int rc_num_attack,int rc_dw_num_att,int rc_sh_num_att,int rc_unarmed_num_att);
void stop_rally_cry(struct char_data *ch);
void check_priest_shepherd(struct char_data *ch);
int pierce_weapon(struct char_data *ch);
int spell_type(struct char_data *ch, int type);
int skill_mult(struct char_data *ch, int skillnum, int dam, int level);
int whirlwind_mult(int level);
int unarmed_combat_dam(struct char_data *ch, int dam, int skill);
double check_rogue_critical(struct char_data *ch);
int check_block(struct char_data *ch, struct char_data *victim);
int check_damage_reduction(struct char_data *ch, struct char_data *victim);

/* Race abilities */
int race_str(struct char_data *ch);
int race_int(struct char_data *ch);
int race_wis(struct char_data *ch);
int race_dex(struct char_data *ch);
int race_con(struct char_data *ch);
int race_luck(struct char_data *ch);

/* Meta */
int meta_hitp_roll(struct char_data *ch);
int smeta_hitp_roll(struct char_data *ch);
long meta_hitp_exp(struct char_data *ch);
int meta_mana_roll(struct char_data *ch);
int smeta_mana_roll(struct char_data *ch);
long meta_mana_exp(struct char_data *ch);
void list_meta(struct char_data *ch);
void list_train(struct char_data *ch);
int get_max_train(struct char_data *ch);

/* Rank */
int rank_level(struct char_data *ch, long total);
long rank_remaining(struct char_data *ch, long total);

ACMD(do_identify);
ACMD(do_rent);
ACMD(do_listrank);
ACMD(do_metagame);
ACMD(do_train);
ACMD(do_stalk);
ACMD(do_circle);
ACMD(do_backstab);
ACMD(do_multiclass);
ACMD(do_stance);
ACMD(do_assault);
ACMD(do_headbutt);
ACMD(do_tumble);
ACMD(do_taunt);
ACMD(do_rage);
ACMD(do_kick);
ACMD(do_bash);
ACMD(do_chant);
ACMD(do_testcmd);
ACMD(do_ritual);
ACMD(do_dirt_kick);
ACMD(do_garrotte);
ACMD(do_recover);
ACMD(do_dance);
ACMD(do_gateway);
ACMD(do_spin_kick);
ACMD(do_rampage);
ACMD(do_rescue);
ACMD(do_silent_rescue);
ACMD(do_teleport);
ACMD(do_testgroup);
ACMD(do_fury);
ACMD(do_relocate);
ACMD(do_recall);
ACMD(do_guard);
ACMD(do_scorn);
ACMD(do_shepherd);
ACMD(do_testxp);

#define NAME_RANK_1(ch)	(GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Sir":"Dame") : "Dame")
#define NAME_RANK_2(ch)	(GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Lord":"Lady") :"Lady")
#define NAME_RANK_3(ch)	(GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Baron":"Baroness") :"Baroness")
#define NAME_RANK_4(ch) (GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Count":"Countess") :"Countess")
#define NAME_RANK_5(ch) (GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Marquis":"Marquise") :"Marquise")
#define NAME_RANK_6(ch) (GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Duke":"Duchess") :"Duchess")
#define NAME_RANK_7(ch) (GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Prince":"Princess") :"Princess ")
#define NAME_RANK_8(ch) (GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Arch Duke":"Arch Duchess") :"Arch Duchess")
#define NAME_RANK_9(ch) (GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "King":"Queen") :"Queen")
#define NAME_RANK_10(ch) (GET_SEX(ch) ? (GET_SEX(ch)==SEX_MALE ? "Emperor":"Empress") :"Empress")
#define RANK1 2000000000
#define RANK2 4000000000
#define RANK3 8000000000
#define RANK4 16000000000
#define RANK5 32000000000
#define RANK6 64000000000
#define RANK7 128000000000
#define RANK8 256000000000
#define RANK9 512000000000
#define RANK10 1024000000000
#define RANK11 2048000000000
#define RANK12 4096000000000
#define RANK13 8192000000000
#define RANK14 16384000000000
#define RANK15 32768000000000
#define RANK16 65536000000000
#define RANK17 131072000000000
#define RANK18 262144000000000
#define RANK19 524288000000000
#define RANK20 1048576000000000