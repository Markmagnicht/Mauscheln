#ifndef GAME_H
#define GAME_H
#include <stdbool.h>
#include <stdint.h>
#define MAX_PLAYERS 6
#define HAND 4
#define CARDS 52
#define MAX_EVENTS 48
#define NAME_LEN 25
#define START_POINTS 15
#define NONE (-1)
typedef enum { LOBBY, BID, JOIN, EXCHANGE, PLAY, ROUND_END, GAME_OVER } Phase;
typedef enum { UNDECIDED, DECLARER, JOINED, FOLDED } Role;
typedef enum { EASY, MEDIUM, HARD, EXPERT } Difficulty;
typedef enum { PASS, MAUSCHELN, GO, FOLD, SWAP, CARD, NEXT } Action;
typedef struct { int card, seat; } Play;
typedef struct { char name[NAME_LEN]; bool human, present; uint64_t last_seen; int points, prev_points, tricks, count, hand[HAND]; Role role; } Player;
typedef struct { int n, dealer, turn, declarer, round, round_limit, trump, trump_card, deck[CARDS], top, bid_count, trick_count, last_count, last_winner, completed, winner_mask, no_bid; Phase phase; Difficulty difficulty; Player p[MAX_PLAYERS]; Play trick[MAX_PLAYERS], last[MAX_PLAYERS], history[HAND*MAX_PLAYERS]; int history_count; uint64_t rng; char events[MAX_EVENTS][128]; int event_count; } Game;
typedef struct { int n, seat, turn, dealer, trump, trump_card, declarer, completed, count, hand[HAND], counts[MAX_PLAYERS], points[MAX_PLAYERS], tricks[MAX_PLAYERS], legal, trick_count, history_count; Role roles[MAX_PLAYERS]; Play trick[MAX_PLAYERS], history[HAND*MAX_PLAYERS]; Phase phase; Difficulty difficulty; } View;
uint64_t rng_next(uint64_t *rng);
int rng_bounded(uint64_t *rng, int upper);
int suit(int card);
int rank_of(int card);
const char *card_name(int card, char *out, int size);
const char *phase_name(Phase phase);
void game_init(Game *g,int n,Difficulty d,uint64_t seed);
void game_start(Game *g);
int game_legal(const Game *g,int seat);
int legal_mask(const int *hand,int count,const Play *trick,int trick_count,int trump);
int trick_winner(const Play *trick,int count,int trump);
bool game_action(Game *g,int seat,Action action,int arg);
void game_view(const Game *g,int seat,View *v);
void game_bot_step(Game *g);
int game_score_delta(Role role,int tricks,bool alone);
void game_log(Game *g,const char *fmt,...);
Action bot_decide(const View *v,uint64_t *rng,int *arg);
#endif
