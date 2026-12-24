#include "game.h"
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
uint64_t rng_next(uint64_t *s){
    uint64_t x=*s;
    if(!x)x=0x9e3779b97f4a7c15ULL;
    x^=x>>12;
    x^=x<<25;
    x^=x>>27;
    *s=x;
    return x*2685821657736338717ULL;
}
int rng_bounded(uint64_t *s,int upper){
    if(upper<=1)return 0;
    uint64_t b=(uint64_t)upper, threshold=(0-b)%b,x;
    do{
        x=rng_next(s);
    }while(x<threshold);
    return (int)(x%b);
}
int suit(int c){
    return c/13;
}
int rank_of(int c){
    return c%13+2;
}
const char *card_name(int c,char *out,int size){
    static const char *r[]={
        "2","3","4","5","6","7","8","9","10","B","D","K","A"
    };
    static const char *s[]={
        "Herz","Karo","Pik","Kreuz"
    };
    if(c<0||c>=52)snprintf(out,(size_t)size,"–");
    else snprintf(out,(size_t)size,"%s %s",s[suit(c)],r[c%13]);
    return out;
}
const char *phase_name(Phase p){
    static const char *names[]={
        "lobby","bid","join","exchange","play","round_end","game_over"
    };
    return names[p];
}
void game_log(Game *g,const char *fmt,...){
    if(g->event_count==MAX_EVENTS){
        memmove(g->events,g->events+1,sizeof(g->events[0])*(MAX_EVENTS-1));
        g->event_count--;
    }
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(g->events[g->event_count++],128,fmt,ap);
    va_end(ap);
}
static bool active(Role r){
    return r==DECLARER||r==JOINED;
}
static int next(const Game *g,int s){
    return (s+1)%g->n;
}
static int active_count(const Game *g){
    int n=0;
    for(int i=0;i<g->n;i++)n+=active(g->p[i].role);
    return n;
}
static int next_active(const Game *g,int s){
    for(int i=0;i<g->n;i++){
        s=next(g,s);
        if(active(g->p[s].role))return s;
    }
    return NONE;
}
static bool beats(int a,int b,int lead,int trump){
    int sa=suit(a),sb=suit(b);
    if(sa==sb)return rank_of(a)>rank_of(b);
    if(sa==trump)return true;
    if(sb==trump)return false;
    return sa==lead&&sb!=lead;
}
int trick_winner(const Play *t,int n,int trump){
    if(!n)return NONE;
    int best=0;
    for(int i=1;i<n;i++)if(beats(t[i].card,t[best].card,suit(t[0].card),trump))best=i;
    return t[best].seat;
}
int legal_mask(const int *h,int count,const Play *t,int n,int trump){
    if(!count)return 0;
    int all=(1<<count)-1;
    if(!n)return all;
    int lead=suit(t[0].card),follow=0,trumps=0;
    for(int i=0;i<count;i++){
        if(suit(h[i])==lead)follow|=1<<i;
        if(suit(h[i])==trump)trumps|=1<<i;
    }
    int allowed=follow?follow:trumps?trumps:all;
    int winner=trick_winner(t,n,trump),best=t[0].card;
    for(int i=0;i<n;i++)if(t[i].seat==winner)best=t[i].card;
    int higher=0;
    for(int i=0;i<count;i++)if((allowed&(1<<i))&&beats(h[i],best,lead,trump))higher|=1<<i;
    return higher?higher:allowed;
}
static void sort_hand(Player *p){
    for(int i=1;i<p->count;i++){
        int x=p->hand[i],j=i;
        while(j>0&&p->hand[j-1]>x){
            p->hand[j]=p->hand[j-1];
            j--;
        }
        p->hand[j]=x;
    }
}
void game_init(Game *g,int n,Difficulty d,uint64_t seed){
    memset(g,0,sizeof(*g));
    g->n=n;
    g->round_limit=50;
    g->rng=seed;
    g->difficulty=d;
    g->phase=LOBBY;
    g->dealer=-1;
    g->turn=NONE;
    g->declarer=NONE;
    g->trump_card=NONE;
    g->last_winner=NONE;
    for(int i=0;i<n;i++){
        g->p[i].points=START_POINTS;
        g->p[i].prev_points=START_POINTS;
        snprintf(g->p[i].name,NAME_LEN,"Bot %d",i+1);
    }
}
void game_start(Game *g){
    g->round++;
    g->dealer=next(g,g->dealer);
    g->declarer=NONE;
    g->turn=next(g,g->dealer);
    g->bid_count=0;
    g->top=0;
    g->trick_count=g->last_count=g->completed=g->history_count=0;
    g->last_winner=NONE;
    g->winner_mask=0;
    g->no_bid=0;
    g->event_count=0;
    for(int i=0;i<CARDS;i++)g->deck[i]=i;
    for(int i=CARDS-1;i>0;i--){
        int j=rng_bounded(&g->rng,i+1),temp=g->deck[i];
        g->deck[i]=g->deck[j];
        g->deck[j]=temp;
    }
    for(int i=0;i<g->n;i++){
        Player *p=&g->p[i];
        p->count=p->tricks=0;
        p->role=UNDECIDED;
        p->prev_points=p->points;
    }
    for(int pass=0;pass<2;pass++){
        for(int k=1;k<=g->n;k++){
            int i=(g->dealer+k)%g->n;
            Player *p=&g->p[i];
            p->hand[p->count++]=g->deck[g->top++];
            p->hand[p->count++]=g->deck[g->top++];
        }
        if(pass==0){
            g->trump_card=g->deck[g->top++];
            g->trump=suit(g->trump_card);
        }
    }
    for(int i=0;i<g->n;i++)sort_hand(&g->p[i]);
    g->phase=BID;
    char c[32];
    game_log(g,"Runde %d · Trumpf: %s",g->round,card_name(g->trump_card,c,sizeof c));
}
int game_score_delta(Role r,int t,bool alone){
    if(r==FOLDED)return 1;
    if(r==DECLARER){
        if(alone)return -4;
        if(t==0)return 8;
        if(t==1)return 4;
        return -t;
    }
    if(r==JOINED)return t?-t:4;
    return 0;
}
static void score(Game *g,bool alone){
    int min=1000000;
    for(int i=0;i<g->n;i++){
        Player *p=&g->p[i];
        p->points+=game_score_delta(p->role,p->tricks,alone);
        if(p->points<min)min=p->points;
    }
    g->turn=NONE;
    g->phase=(min<=0||(g->round_limit>0&&g->round>=g->round_limit))?GAME_OVER:ROUND_END;
    if(g->phase==GAME_OVER){
        for(int i=0;i<g->n;i++)if(g->p[i].points==min)g->winner_mask|=1<<i;
    }
    game_log(g,"Runde beendet. Punkte wurden verrechnet.");
}
int game_legal(const Game *g,int s){
    if(s<0||s>=g->n||g->phase!=PLAY||s!=g->turn)return 0;
    return legal_mask(g->p[s].hand,g->p[s].count,g->trick,g->trick_count,g->trump);
}
bool game_action(Game *g,int s,Action a,int arg){
    if(a==NEXT&&g->phase==ROUND_END){
        if(s<0||s>=g->n)return false;
        game_start(g);
        return true;
    }
    if(s<0||s>=g->n||s!=g->turn)return false;
    Player *p=&g->p[s];
    switch(g->phase){
        case BID:if(a==MAUSCHELN){
            p->role=DECLARER;
            g->declarer=s;
            g->turn=next(g,s);
            g->phase=JOIN;
            game_log(g,"%s mauschelt.",p->name);
            return true;
        }
        if(a!=PASS)return false;
        g->bid_count++;
        game_log(g,"%s gibt weiter.",p->name);
        if(g->bid_count==g->n){
            g->no_bid=1;
            g->turn=NONE;
            g->phase=ROUND_END;
            game_log(g,"Niemand mauschelt – keine Punkteänderung.");
            if(g->round_limit>0&&g->round>=g->round_limit){
                int min=g->p[0].points;
                for(int i=1;i<g->n;i++)if(g->p[i].points<min)min=g->p[i].points;
                for(int i=0;i<g->n;i++)if(g->p[i].points==min)g->winner_mask|=1<<i;
                g->phase=GAME_OVER;
            }
        }else g->turn=next(g,s);
        return true;
        case JOIN:if(a!=GO&&a!=FOLD)return false;
        p->role=a==GO?JOINED:FOLDED;
        game_log(g,"%s %s.",p->name,a==GO?"geht mit":"steigt aus");
        g->turn=next(g,s);
        if(g->turn==g->declarer){
            if(active_count(g)==1){
                g->p[g->declarer].tricks=4;
                score(g,true);
            }else{
                g->phase=EXCHANGE;
                g->turn=g->declarer;
            }
        }
        return true;
        case EXCHANGE:if(a!=SWAP||arg<0||arg>=1<<HAND)return false;
        {
            int swapped=0;
            for(int i=0;i<HAND;i++)if(arg&(1<<i))swapped++;
            if(g->top+swapped>CARDS)return false;
            for(int i=0;i<HAND;i++)if(arg&(1<<i))p->hand[i]=g->deck[g->top++];
            sort_hand(p);
            game_log(g,"%s tauscht %d Karte(n).",p->name,swapped);
            g->turn=next_active(g,s);
            if(g->turn==g->declarer)g->phase=PLAY;
            return true;
        }
        case PLAY:if(a!=CARD||arg<0||arg>=p->count||!(game_legal(g,s)&(1<<arg)))return false;
        {
            int c=p->hand[arg];
            memmove(p->hand+arg,p->hand+arg+1,(size_t)(p->count-arg-1)*sizeof(int));
            p->count--;
            Play played={
                c,s
            };
            g->trick[g->trick_count++]=played;
            g->history[g->history_count++]=played;
            char label[32];
            game_log(g,"%s spielt %s.",p->name,card_name(c,label,sizeof label));
            if(g->trick_count==active_count(g)){
                int w=trick_winner(g->trick,g->trick_count,g->trump);
                g->p[w].tricks++;
                g->last_count=g->trick_count;
                memcpy(g->last,g->trick,sizeof(Play)*g->last_count);
                g->last_winner=w;
                g->trick_count=0;
                g->completed++;
                game_log(g,"%s gewinnt Stich %d.",g->p[w].name,g->completed);
                if(g->completed==HAND)score(g,false);
                else g->turn=w;
            }else g->turn=next_active(g,s);
            return true;
        }
        default:return false;
    }
}
void game_view(const Game *g,int s,View *v){
    memset(v,0,sizeof(*v));
    v->n=g->n;
    v->seat=s;
    v->turn=g->turn;
    v->dealer=g->dealer;
    v->declarer=g->declarer;
    v->trump=g->trump;
    v->trump_card=g->trump_card;
    v->completed=g->completed;
    v->phase=g->phase;
    v->difficulty=g->difficulty;
    v->count=g->p[s].count;
    memcpy(v->hand,g->p[s].hand,v->count*sizeof(int));
    v->legal=game_legal(g,s);
    v->trick_count=g->trick_count;
    v->history_count=g->history_count;
    memcpy(v->trick,g->trick,v->trick_count*sizeof(Play));
    memcpy(v->history,g->history,v->history_count*sizeof(Play));
    for(int i=0;i<g->n;i++){
        v->counts[i]=g->p[i].count;
        v->points[i]=g->p[i].points;
        v->tricks[i]=g->p[i].tricks;
        v->roles[i]=g->p[i].role;
    }
}
void game_bot_step(Game *g){
    if(g->turn<0||g->p[g->turn].human)return;
    int s=g->turn;
    View v;
    game_view(g,s,&v);
    int arg=0;
    Action a=bot_decide(&v,&g->rng,&arg);
    if(!game_action(g,s,a,arg)){
        if(g->phase==BID)game_action(g,s,PASS,0);
        else if(g->phase==JOIN)game_action(g,s,FOLD,0);
        else if(g->phase==EXCHANGE)game_action(g,s,SWAP,0);
        else if(g->phase==PLAY){
            int m=game_legal(g,s);
            for(int i=0;i<HAND;i++)if(m&(1<<i)){
                game_action(g,s,CARD,i);
                break;
            }
        }
    }
}
