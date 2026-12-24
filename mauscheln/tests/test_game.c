#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void test_deal(void){
    for(int n=4;n<=6;n++){
        Game g;
        game_init(&g,n,MEDIUM,123);
        game_start(&g);
        bool visited[52]={
            0
        };
        for(int i=0;i<52;i++){
            assert(g.deck[i]>=0&&g.deck[i]<52);
            assert(!visited[g.deck[i]]);
            visited[g.deck[i]]=true;
        }
        memset(visited,0,sizeof visited);
        visited[g.trump_card]=true;
        assert(g.top==n*4+1);
        for(int i=0;i<n;i++){
            assert(g.p[i].count==4);
            assert(g.p[i].points==15);
            for(int j=0;j<4;j++){
                int c=g.p[i].hand[j];
                assert(!visited[c]);
                visited[c]=true;
            }
        }
        assert(game_action(&g,g.turn,MAUSCHELN,0));
        while(g.phase==JOIN)assert(game_action(&g,g.turn,GO,0));
        while(g.phase==EXCHANGE)assert(game_action(&g,g.turn,SWAP,15));
        assert(g.top==n*8+1);
        for(int i=0;i<n;i++)for(int j=0;j<4;j++){
            int c=g.p[i].hand[j];
            assert(!visited[c]);
            visited[c]=true;
        }
    }
}
static void test_rules(void){
    Play t[]={
        {
            13+9,0
        },{
            13+10,1
        }
    };
    int h[]={
        13+1,13+12,12,39
    };
    assert(legal_mask(h,4,t,2,0)==2);
    int h2[]={
        13+1,13+2,12,39
    };
    assert(legal_mask(h2,4,t,2,0)==3);
    int h3[]={
        9,12,29,39
    };
    assert(legal_mask(h3,4,t,2,0)==3);
    Play t2[]={
        {
            20,0
        },{
            10,1
        }
    };
    assert(legal_mask(h3,4,t2,2,0)==2);
    int h4[]={
        26,30,39,45
    };
    assert(legal_mask(h4,4,t2,2,0)==15);
    assert(trick_winner(t2,2,0)==1);
    Play t3[]={
        {
            20,0
        },{
            51,1
        },{
            25,2
        }
    };
    assert(trick_winner(t3,3,0)==2);
    assert(game_score_delta(FOLDED,0,false)==1);
    assert(game_score_delta(JOINED,0,false)==4);
    assert(game_score_delta(JOINED,1,false)==-1);
    assert(game_score_delta(DECLARER,0,false)==8);
    assert(game_score_delta(DECLARER,1,false)==4);
    assert(game_score_delta(DECLARER,3,false)==-3);
    assert(game_score_delta(DECLARER,4,true)==-4);
}
static void test_cases(void){
    Game g;
    game_init(&g,4,EASY,33);
    game_start(&g);
    int d=g.dealer;
    assert(!game_action(&g,(g.turn+1)%4,MAUSCHELN,0));
    for(int i=0;i<4;i++)assert(game_action(&g,g.turn,PASS,0));
    assert(g.no_bid&&g.phase==ROUND_END);
    for(int i=0;i<4;i++)assert(g.p[i].points==15);
    assert(game_action(&g,0,NEXT,0));
    assert(g.dealer==(d+1)%4);
    int ma=g.turn;
    g.p[ma].points=3;
    assert(game_action(&g,ma,MAUSCHELN,0));
    while(g.phase==JOIN)assert(game_action(&g,g.turn,FOLD,0));
    assert(g.phase==GAME_OVER);
    assert(g.winner_mask==(1<<ma));
    assert(g.p[ma].points==-1);
    for(int i=0;i<4;i++)if(i!=ma)assert(g.p[i].points==16);
}
static void test_limit(void){
    Game g;
    game_init(&g,4,EASY,99);
    g.round_limit=1;
    game_start(&g);
    for(int i=0;i<4;i++)assert(game_action(&g,g.turn,PASS,0));
    assert(g.phase==GAME_OVER);
    assert(g.winner_mask==15);
}
static void test_games(void){
    int complete=0;
    for(int d=0;d<4;d++)for(int n=4;n<=6;n++)for(int seed=1;seed<=(d==EXPERT?4:20);seed++){
        Game g;
        game_init(&g,n,(Difficulty)d,(uint64_t)(seed*19+n));
        game_start(&g);
        int steps=0;
        while(g.phase!=GAME_OVER&&steps++<12000){
            if(g.phase==ROUND_END){
                assert(game_action(&g,0,NEXT,0));
                continue;
            }
            assert(g.turn>=0&&g.turn<n);
            Phase prev=g.phase;
            int turn=g.turn,top=g.top,history=g.history_count,bid=g.bid_count;
            game_bot_step(&g);
            assert(g.phase!=prev||g.turn!=turn||g.top!=top||g.history_count!=history||g.bid_count!=bid);
            assert(g.top<=52);
            assert(g.history_count<=24);
            assert(g.completed<=4);
            if(g.phase==ROUND_END||g.phase==GAME_OVER){
                int sum=0;
                for(int i=0;i<n;i++)sum+=g.p[i].tricks;
                if(!g.no_bid)assert(sum==4);
            }
        }
        if(g.phase!=GAME_OVER){
            fprintf(stderr,"timeout d=%d n=%d seed=%d rounds=%d points:",d,n,seed,g.round);
            for(int i=0;i<n;i++)fprintf(stderr," %d",g.p[i].points);
            fprintf(stderr,"\n");
        }
        assert(g.phase==GAME_OVER);
        assert(g.winner_mask);
        complete++;
    }
    printf("%d complete bot matches\n",complete);
}
int main(void){
    test_deal();
    test_rules();
    test_cases();
    test_limit();
    test_games();
    puts("Game engine tests passed.");
    return 0;
}
