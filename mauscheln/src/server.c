#include "game.h"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdarg.h>
#define ROOMS 32
#define OUT 65536
#define REQ 16384
typedef struct {
    bool used, local;
    char code[7], tokens[MAX_PLAYERS][33];
    Game g;
    uint64_t touched, bot_at;
}
Room;
static Room rooms[ROOMS];
static char output[OUT];
static size_t olen;
static uint64_t now_ms(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;
}
static bool secure_bytes(void *buf,size_t n){
    FILE *f=fopen("/dev/urandom","rb");
    if(!f)return false;
    bool ok=fread(buf,1,n,f)==n;
    fclose(f);
    return ok;
}
static bool token(char *buf){
    unsigned char b[16];
    if(!secure_bytes(b,sizeof b))return false;
    for(int i=0;i<16;i++)snprintf(buf+2*i,3,"%02x",b[i]);
    return true;
}
static void append(const char *fmt,...){
    if(olen>=OUT-1)return;
    va_list ap;
    va_start(ap,fmt);
    int n=vsnprintf(output+olen,OUT-olen,fmt,ap);
    va_end(ap);
    if(n>0)olen+=(size_t)n>=OUT-olen?OUT-olen-1:(size_t)n;
}
static void quoted(const char *s){
    append("\"");
    for(const unsigned char *p=(const unsigned char*)s;*p;p++){
        if(*p=='"'||*p=='\\')append("\\%c",*p);
        else if(*p<32)append("\\u%04x",*p);
        else append("%c",*p);
    }
    append("\"");
}
static void send_all(int fd,const char *p,size_t n){
    while(n){
        ssize_t k=send(fd,p,n,0);
        if(k<=0)return;
        p+=k;
        n-=(size_t)k;
    }
}
static void response(int fd,int status,const char *type,const char *body,size_t n){
    char h[1024];
    int k=snprintf(h,sizeof h,"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nContent-Security-Policy: default-src 'self'; style-src 'self'; script-src 'self'; connect-src 'self'; img-src 'self' data:; frame-ancestors 'none'\r\n\r\n",status,status==200?"OK":status==404?"Not Found":status==403?"Forbidden":"Bad Request",type,n);
    send_all(fd,h,(size_t)k);
    send_all(fd,body,n);
}
static void json(int fd,int status){
    response(fd,status,"application/json; charset=utf-8",output,olen);
}
static void error(int fd,int status,const char *msg){
    olen=0;
    append("{\"error\":");
    quoted(msg);
    append("}");
    json(fd,status);
}
static int hexval(char c){
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static bool param(const char *body,const char *key,char *out,size_t cap){
    size_t kl=strlen(key);
    out[0]=0;
    for(const char *p=body;*p;){
        const char *end=strchr(p,'&');
        if(!end)end=p+strlen(p);
        if((size_t)(end-p)>kl&&p[kl]=='='&&!strncmp(p,key,kl)){
            size_t n=0;
            p+=kl+1;
            while(p<end){
                unsigned char c=(unsigned char)*p++;
                if(c=='+' )c=' ';
                else if(c=='%'&&end-p>=2){
                    int a=hexval(p[0]),b=hexval(p[1]);
                    if(a<0||b<0)return false;
                    c=(unsigned char)(a*16+b);
                    p+=2;
                }
                if(c==0||n+1>=cap)return false;
                out[n++]=(char)c;
            }
            out[n]=0;
            return true;
        }
        p=*end?end+1:end;
    }
    return false;
}
static int number(const char *body,const char *key,int def){
    char v[32],*end;
    if(!param(body,key,v,sizeof v))return def;
    long n=strtol(v,&end,10);
    return *v&&!*end&&n>=-100000&&n<=100000?(int)n:def;
}
static void name_param(const char *body,const char *key,char *out,int seat){
    char name[NAME_LEN];
    if(!param(body,key,name,sizeof name)||!*name){
        snprintf(out,NAME_LEN,"Spieler %d",seat+1);
        return;
    }
    for(size_t i=0;name[i];i++)if((unsigned char)name[i]<32)name[i]=' ';
    snprintf(out,NAME_LEN,"%s",name);
}
static Room *find_room(const char *code){
    for(int i=0;i<ROOMS;i++)if(rooms[i].used&&!strcmp(rooms[i].code,code))return &rooms[i];
    return NULL;
}
static Room *new_room(void){
    uint64_t t=now_ms();
    for(int i=0;i<ROOMS;i++)if(!rooms[i].used||t-rooms[i].touched>7200000){
        Room *r=&rooms[i];
        memset(r,0,sizeof *r);
        unsigned int v;
        do{
            if(!secure_bytes(&v,sizeof v))return NULL;
            snprintf(r->code,sizeof r->code,"%06u",v%1000000);
        }while(find_room(r->code));
        r->used=true;
        r->touched=t;
        return r;
    }
    return NULL;
}
static int authorized(Room *r,const char *t){
    if(strlen(t)!=32)return -1;
    for(int i=0;i<r->g.n;i++)if(r->tokens[i][0]&&!strcmp(r->tokens[i],t))return i;
    return -1;
}
static void session(int fd,Room *r,int seat){
    olen=0;
    append("{\"code\":");
    quoted(r->code);
    append(",\"token\":");
    quoted(r->tokens[seat]);
    append(",\"seat\":%d,\"local\":%s}",seat,r->local?"true":"false");
    json(fd,200);
}
static void plays(Play *p,int n){
    append("[");
    for(int i=0;i<n;i++)append("%s{\"seat\":%d,\"card\":%d}",i?",":"",p[i].seat,p[i].card);
    append("]");
}
static void state(int fd,Room *r,int auth,int seat){
    Game *g=&r->g;
    uint64_t t=now_ms();
    if(g->phase!=LOBBY&&g->turn>=0&&!g->p[g->turn].human&&t>=r->bot_at){
        game_bot_step(g);
        r->bot_at=t+550;
    }
    olen=0;
    append("{\"code\":");
    quoted(r->code);
    append(",\"local\":%s,\"seat\":%d,\"host\":%s,\"n\":%d,\"phase\":",r->local?"true":"false",seat,auth==0?"true":"false",g->n);
    quoted(phase_name(g->phase));
    append(",\"turn\":%d,\"round\":%d,\"roundLimit\":%d,\"dealer\":%d,\"declarer\":%d,\"trump\":%d,\"trumpCard\":%d,\"completed\":%d,\"lastWinner\":%d,\"winnerMask\":%d,\"noBid\":%s,\"difficulty\":%d,\"legal\":%d,\"players\":[",g->turn,g->round,g->round_limit,g->dealer,g->declarer,g->trump,g->trump_card,g->completed,g->last_winner,g->winner_mask,g->no_bid?"true":"false",g->difficulty,game_legal(g,seat));
    for(int i=0;i<g->n;i++){
        Player *p=&g->p[i];
        append("%s{\"name\":",i?",":"");
        quoted(p->name);
        append(",\"human\":%s,\"present\":%s,\"points\":%d,\"prev\":%d,\"tricks\":%d,\"count\":%d,\"role\":%d,\"away\":%s}",p->human?"true":"false",p->present?"true":"false",p->points,p->prev_points,p->tricks,p->count,p->role,p->human&&p->last_seen&&t-p->last_seen>60000?"true":"false");
    }
    append("],\"hand\":[");
    if(seat>=0&&seat<g->n&&g->p[seat].human)for(int i=0;i<g->p[seat].count;i++)append("%s%d",i?",":"",g->p[seat].hand[i]);
    append("],\"trick\":");
    plays(g->trick,g->trick_count);
    append(",\"last\":");
    plays(g->last,g->last_count);
    append(",\"events\":[");
    for(int i=0;i<g->event_count;i++){
        if(i)append(",");
        quoted(g->events[i]);
    }
    append("]}");
    json(fd,200);
}
static void api(int fd,const char *path,const char *body){
    char code[16],tok[64];
    if(!strcmp(path,"/api/create")){
        int n=number(body,"n",4),d=number(body,"difficulty",1),local=number(body,"local",0),h=number(body,"humans",1),limit=number(body,"limit",50);
        if(n<4||n>6||d<0||d>3||h<1||h>n||(local!=0&&local!=1)||limit<0||limit>200){
            error(fd,400,"Ungültige Einstellungen.");
            return;
        }
        Room *r=new_room();
        if(!r){
            error(fd,400,"Keine freie Lobby verfügbar.");
            return;
        }
        uint64_t seed;
        if(!secure_bytes(&seed,sizeof seed)||!token(r->tokens[0])){
            r->used=false;
            error(fd,400,"Zufallsquelle nicht verfügbar.");
            return;
        }
        r->local=local;
        game_init(&r->g,n,(Difficulty)d,seed);
        r->g.round_limit=limit;
        for(int i=0;i<(local?h:1);i++){
            Player *p=&r->g.p[i];
            p->human=p->present=true;
            p->last_seen=now_ms();
            char key[16];
            snprintf(key,sizeof key,"name%d",i);
            name_param(body,key,p->name,i);
        }
        if(local)game_start(&r->g);
        session(fd,r,0);
        return;
    }
    if(!param(body,"code",code,sizeof code)){
        error(fd,400,"Lobby-Code fehlt.");
        return;
    }
    Room *r=find_room(code);
    if(!r){
        error(fd,404,"Lobby nicht gefunden.");
        return;
    }
    Game *g=&r->g;
    if(!strcmp(path,"/api/join")){
        if(r->local||g->phase!=LOBBY){
            error(fd,400,"Diese Lobby ist nicht offen.");
            return;
        }
        int s=-1;
        for(int i=1;i<g->n;i++)if(!g->p[i].human){
            s=i;
            break;
        }
        if(s<0){
            error(fd,400,"Die Lobby ist voll.");
            return;
        }
        if(!token(r->tokens[s])){
            error(fd,400,"Zufallsquelle nicht verfügbar.");
            return;
        }
        Player *p=&g->p[s];
        p->human=p->present=true;
        p->last_seen=now_ms();
        name_param(body,"name0",p->name,s);
        r->touched=now_ms();
        session(fd,r,s);
        return;
    }
    if(!param(body,"token",tok,sizeof tok)){
        error(fd,403,"Sitzung fehlt.");
        return;
    }
    int auth=authorized(r,tok);
    if(auth<0||!g->p[auth].human){
        error(fd,403,"Sitzung ungültig.");
        return;
    }
    int seat=r->local?number(body,"seat",auth):auth;
    if(seat<0||seat>=g->n||!g->p[seat].human){
        error(fd,400,"Ungültiger Sitzplatz.");
        return;
    }
    r->touched=now_ms();
    g->p[auth].last_seen=r->touched;
    g->p[seat].last_seen=r->touched;
    if(!strcmp(path,"/api/state")){
        state(fd,r,auth,seat);
        return;
    }
    if(!strcmp(path,"/api/start")){
        if(auth!=0||g->phase!=LOBBY){
            error(fd,400,"Start nicht möglich.");
            return;
        }
        game_start(g);
        r->bot_at=now_ms()+400;
        state(fd,r,auth,seat);
        return;
    }
    if(!strcmp(path,"/api/replace")){
        int target=number(body,"target",-1);
        if(r->local||auth!=0||target<=0||target>=g->n||!g->p[target].human||now_ms()-g->p[target].last_seen<60000){
            error(fd,400,"Nur inaktive Gäste (60 Sek.) können ersetzt werden.");
            return;
        }
        g->p[target].human=false;
        g->p[target].present=false;
        r->tokens[target][0]=0;
        snprintf(g->p[target].name,NAME_LEN,"Bot %d",target+1);
        game_log(g,"Ein inaktiver Spieler wurde durch einen Bot ersetzt.");
        state(fd,r,auth,seat);
        return;
    }
    if(!strcmp(path,"/api/action")){
        int a=number(body,"action",-1),arg=number(body,"arg",0);
        if(a<PASS||a>NEXT||!game_action(g,seat,(Action)a,arg)){
            error(fd,400,"Dieser Spielzug ist nicht erlaubt.");
            return;
        }
        r->bot_at=now_ms()+550;
        state(fd,r,auth,seat);
        return;
    }
    error(fd,404,"Unbekannte Aktion.");
}
static void static_file(int fd,const char *path){
    const char *file=NULL,*type=NULL;
    if(!strcmp(path,"/")||!strcmp(path,"/index.html")){
        file="web/index.html";
        type="text/html; charset=utf-8";
    }else if(!strcmp(path,"/style.css")){
        file="web/style.css";
        type="text/css; charset=utf-8";
    }else if(!strcmp(path,"/app.js")){
        file="web/app.js";
        type="application/javascript; charset=utf-8";
    }
    if(!file){
        error(fd,404,"Nicht gefunden.");
        return;
    }
    FILE *f=fopen(file,"rb");
    if(!f){
        error(fd,404,"Webdatei fehlt. Bitte Server im Projektordner starten.");
        return;
    }
    char b[OUT];
    size_t n=fread(b,1,sizeof b,f);
    bool more=!feof(f);
    fclose(f);
    if(more){
        error(fd,400,"Datei zu groß.");
        return;
    }
    response(fd,200,type,b,n);
}
static void request(int fd){
    struct timeval timeout={
        2,0
    };
    setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);
    setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
    char b[REQ];
    size_t n=0;
    char *sep=NULL;
    while(n<sizeof(b)-1){
        ssize_t k=recv(fd,b+n,sizeof(b)-1-n,0);
        if(k<=0)return;
        n+=(size_t)k;
        b[n]=0;
        sep=strstr(b,"\r\n\r\n");
        if(sep)break;
    }
    if(!sep){
        error(fd,400,"Ungültige HTTP-Anfrage.");
        return;
    }
    char method[12],path[256];
    if(sscanf(b,"%11s %255s",method,path)!=2){
        error(fd,400,"Ungültige Anfrage.");
        return;
    }
    if(!strcmp(method,"GET")){
        static_file(fd,path);
        return;
    }
    if(strcmp(method,"POST")||strncmp(path,"/api/",5)){
        error(fd,400,"Methode nicht unterstützt.");
        return;
    }
    size_t len=0;
    char *line=strstr(b,"\r\n");
    while(line&&line<sep){
        line+=2;
        if(!strncasecmp(line,"Content-Length:",15)){
            char *e;
            unsigned long v=strtoul(line+15,&e,10);
            if(e==line+15||v>4096){
                error(fd,400,"Anfrage zu groß.");
                return;
            }
            len=(size_t)v;
        }
        line=strstr(line,"\r\n");
    }
    size_t header=(size_t)(sep+4-b);
    if(header+len>=sizeof b){
        error(fd,400,"Anfrage zu groß.");
        return;
    }while(n<header+len){
        ssize_t k=recv(fd,b+n,sizeof(b)-1-n,0);
        if(k<=0)return;
        n+=(size_t)k;
    }
    b[header+len]=0;
    api(fd,path,b+header);
}
int main(int argc,char **argv){
    int port=8080;
    const char *address="127.0.0.1";
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--bind")&&i+1<argc)address=argv[++i];
        else if(!strcmp(argv[i],"--port")&&i+1<argc){
            char *end;
            long p=strtol(argv[++i],&end,10);
            if(*end||p<1||p>65535){
                fprintf(stderr,"Ungültiger Port\n");
                return 1;
            }
            port=(int)p;
        }else{
            fprintf(stderr,"Aufruf: %s [--bind IP] [--port PORT]\n",argv[0]);
            return 1;
        }
    }
    signal(SIGPIPE,SIG_IGN);
    int sock=socket(AF_INET,SOCK_STREAM,0);
    if(sock<0){
        perror("socket");
        return 1;
    }
    int one=1;
    setsockopt(sock,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    struct sockaddr_in a={
        0
    };
    a.sin_family=AF_INET;
    a.sin_port=htons((unsigned short)port);
    if(inet_pton(AF_INET,address,&a.sin_addr)!=1||bind(sock,(struct sockaddr*)&a,sizeof a)<0||listen(sock,32)<0){
        perror("bind/listen");
        close(sock);
        return 1;
    }
    printf("Mauscheln – 15 Owe | http://%s:%d\n",address,port);
    fflush(stdout);
    for(;;){
        int fd=accept(sock,NULL,NULL);
        if(fd<0){
            if(errno==EINTR)continue;
            perror("accept");
            break;
        }
        request(fd);
        close(fd);
    }
    close(sock);
    return 1;
}
