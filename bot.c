#include "game.h"
#include <string.h>
#include <float.h>
#include <stdlib.h>
static bool active(Role r){
    return r==DECLARER||r==JOINED;
}
static int random_bit(int mask,uint64_t *rng){
    int choices[HAND],n=0;
    for(int i=0;i<HAND;i++)if(mask&(1<<i))choices[n++]=i;
    return n?choices[rng_bounded(rng,n)]:0;
}
static int strength(int c,int trump){
    return rank_of(c)+(suit(c)==trump?18:0);
}
static int heuristic(const int *h,int n,const Play *t,int nt,int trump,int seat){
    int mask=legal_mask(h,n,t,nt,trump),best=-1,bscore=-1000;
    for(int i=0;i<n;i++)if(mask&(1<<i)){
        int c=h[i],s=strength(c,trump),score;
        if(!nt){
            score=suit(c)==trump?rank_of(c)+12:rank_of(c)*2-12;
        }else{
            Play temp[MAX_PLAYERS];
            memcpy(temp,t,nt*sizeof(Play));
            temp[nt]=(Play){
                c,seat
            };
            bool winning=trick_winner(temp,nt+1,trump)==seat;
            score=(winning?100:0)-s;
        }
        if(score>bscore){
            best=i;
            bscore=score;
        }
    }
    return best<0?0:best;
}
static double hand_strength(const View *v){
    double score=0;
    for(int i=0;i<v->count;i++){
        int c=v->hand[i],r=rank_of(c);
        if(suit(c)==v->trump)score+=0.7+(r-2)/11.0*0.75;
        else if(r==14)score+=0.8;
        else if(r==13)score+=0.35;
        else if(r>=11)score+=0.15;
    }
    return score;
}
static int exchange_mask(const View *v,bool hard){
    int mask=0;
    for(int i=0;i<v->count;i++){
        int c=v->hand[i],r=rank_of(c);
        if(suit(c)!=v->trump&&r<(hard?13:12))mask|=1<<i;
    }
    return mask;
}
/* Monte Carlo: sample hypothetical unseen hands only from the public/private view. */
static double simulate(const View *v,uint64_t *rng,int candidate,int swapmask,Role ourrole){
    int unseen[CARDS],nu=0,hand[MAX_PLAYERS][HAND],count[MAX_PLAYERS]={
        0
    }
    ,tricks[MAX_PLAYERS]={
        0
    };
    bool known[CARDS]={
        0
    };
    Role role[MAX_PLAYERS];
    if(v->trump_card>=0)known[v->trump_card]=true;
    for(int i=0;i<v->count;i++)known[v->hand[i]]=true;
    for(int i=0;i<v->history_count;i++)known[v->history[i].card]=true;
    for(int i=0;i<CARDS;i++)if(!known[i])unseen[nu++]=i;
    for(int i=nu-1;i>0;i--){
        int j=rng_bounded(rng,i+1),t=unseen[i];
        unseen[i]=unseen[j];
        unseen[j]=t;
    }
    int pos=0,participants=0;
    for(int s=0;s<v->n;s++){
        role[s]=s==v->seat?ourrole:v->roles[s];
        if(role[s]==UNDECIDED)role[s]=JOINED;
        if(!active(role[s]))continue;
        participants++;
        count[s]=v->counts[s];
        tricks[s]=v->tricks[s];
        if(s==v->seat)memcpy(hand[s],v->hand,count[s]*sizeof(int));
        else for(int i=0;i<count[s];i++){
            if(pos>=nu)return -100;
            hand[s][i]=unseen[pos++];
        }
    }
    if(participants<2)return 4;
    for(int i=0;i<count[v->seat];i++)if(swapmask&(1<<i)){
        if(pos>=nu)return -100;
        hand[v->seat][i]=unseen[pos++];
    }
    Play t[MAX_PLAYERS];
    int nt=v->trick_count;
    memcpy(t,v->trick,nt*sizeof(Play));
    int turn=v->phase==PLAY?v->seat:(v->declarer>=0?v->declarer:v->seat);
    int remain=v->completed;
    bool first=true;
    for(int step=0;step<24&&remain<HAND;step++){
        if(!active(role[turn])||count[turn]==0)return -100;
        int idx=(first&&candidate>=0&&turn==v->seat)?candidate:heuristic(hand[turn],count[turn],t,nt,v->trump,turn);
        first=false;
        if(idx<0||idx>=count[turn])return -100;
        int c=hand[turn][idx];
        memmove(hand[turn]+idx,hand[turn]+idx+1,(size_t)(count[turn]-idx-1)*sizeof(int));
        count[turn]--;
        t[nt++]=(Play){
            c,turn
        };
        if(nt==participants){
            turn=trick_winner(t,nt,v->trump);
            tricks[turn]++;
            nt=0;
            remain++;
        }else do{
            turn=(turn+1)%v->n;
        }while(!active(role[turn]));
    }
    if(remain!=HAND)return -100;
    return -game_score_delta(ourrole,tricks[v->seat],false);
}
static double expected(const View *v,uint64_t seed,int card,int mask,Role role,int runs){
    double sum=0;
    for(int i=0;i<runs;i++)sum+=simulate(v,&seed,card,mask,role);
    return sum/runs;
}
Action bot_decide(const View *v,uint64_t *rng,int *arg){
    *arg=0;
    Difficulty d=v->difficulty;
    double value=hand_strength(v);
    uint64_t seed=rng_next(rng);
    switch(v->phase){
        case BID:if(d==EASY)return rng_bounded(rng,5)==0?MAUSCHELN:PASS;
        if(d==EXPERT){
            double ev=expected(v,seed,-1,exchange_mask(v,true),DECLARER,64);
            return ev>=-1.0||value>3.7?MAUSCHELN:PASS;
        }
        return value>=(d==HARD?(v->points[v->seat]<=4?1.9:2.5):2.3)?MAUSCHELN:PASS;
        case JOIN:if(d==EASY)return rng_bounded(rng,3)?GO:FOLD;
        if(d==EXPERT)return expected(v,seed,-1,exchange_mask(v,true),JOINED,64)>-1.0?GO:FOLD;
        return value>=(d==HARD?(v->points[v->seat]<=3?0.65:1.15):0.85)?GO:FOLD;
        case EXCHANGE:if(d==EASY){
            for(int i=0;i<v->count;i++)if(suit(v->hand[i])!=v->trump&&rng_bounded(rng,2))*arg|=1<<i;
        }else if(d==EXPERT){
            double best=-DBL_MAX;
            for(int mask=0;mask<(1<<v->count);mask++){
                double ev=expected(v,seed,-1,mask,v->roles[v->seat],32);
                if(ev>best){
                    best=ev;
                    *arg=mask;
                }
            }
        }else *arg=exchange_mask(v,d==HARD);
        return SWAP;
        case PLAY:if(d==EASY)*arg=random_bit(v->legal,rng);
        else if(d==EXPERT){
            double best=-DBL_MAX;
            for(int i=0;i<v->count;i++)if(v->legal&(1<<i)){
                double ev=expected(v,seed,i,0,v->roles[v->seat],96);
                if(ev>best){
                    best=ev;
                    *arg=i;
                }
            }
        }else{
            *arg=heuristic(v->hand,v->count,v->trick,v->trick_count,v->trump,v->seat);
            if(d==HARD&&v->trick_count==0){
                int best=-1,score=-1000;
                for(int i=0;i<v->count;i++){
                    int c=v->hand[i],higher=0;
                    for(int j=c+1;j<((suit(c)+1)*13);j++){
                        bool seen=(j==v->trump_card);
                        for(int k=0;k<v->history_count;k++)seen|=v->history[k].card==j;
                        for(int k=0;k<v->count;k++)seen|=v->hand[k]==j;
                        if(!seen)higher++;
                    }
                    int value2=(suit(c)==v->trump?20:8)-higher*4+rank_of(c)/3;
                    if(value2>score){
                        score=value2;
                        best=i;
                    }
                }
                if(best>=0)*arg=best;
            }
        }
        return CARD;
        default:return PASS;
    }
}
