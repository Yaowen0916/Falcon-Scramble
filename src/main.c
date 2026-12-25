/* F16 Flight Model - original single-exe C version.
   Fictional aircraft and scenery. No Falcon game assets.
   Cockpit overlay PNG is embedded at build time (cockpit_png.h,
   generated locally from the supplied overlay image). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define clampf(v,a,b) ((v)<(a)?(a):((v)>(b)?(b):(v)))
#define deg2rad(d) ((d)*M_PI/180.0)

typedef struct { double x,y,z; } V3;
static V3 v3(double x,double y,double z){V3 v={x,y,z};return v;}
static V3 vadd(V3 a,V3 b){return v3(a.x+b.x,a.y+b.y,a.z+b.z);}
static V3 vsub(V3 a,V3 b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static double vlen(V3 a){return sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}

#define NENEMY 3
#define NAAA 5
typedef struct { V3 pos; double hp,respawn,phase; int alive; } Target;
typedef struct { V3 pos,vel; int alive; double life; } Missile;
typedef struct { V3 pos; double life; int score; } Floater;

typedef struct {
  V3 pos; double yaw,pitch,roll,speed_kt,throttle; /* throttle 0..1 */
  int view_cockpit; /* takeoff default: cockpit */
  int score,missiles,hull;
  Target enemy[NENEMY],aaa[NAAA];
  Missile msl[16];
  Floater flt[16];
  int designated; /* 0..2 enemy, 3..7 aaa, -1 none */
  double lock_prog; int locked;
  double gun_cool,aaa_cool[NAAA];
  double time;
} Game;

static Target* tgt(Game*g,int i){ return i<NENEMY?&g->enemy[i]:&g->aaa[i-NENEMY]; }
static void reset_game(Game*g){
  memset(g,0,sizeof(*g));
  g->pos=v3(0,3,-900); g->yaw=0; g->pitch=0; g->roll=0;
  g->speed_kt=0; g->throttle=0; g->view_cockpit=1;
  g->missiles=8; g->hull=100; g->designated=-1;
  for(int i=0;i<NENEMY;i++){g->enemy[i].alive=1;g->enemy[i].hp=6;
    g->enemy[i].phase=i*2.1;g->enemy[i].pos=v3(600*sin(i*2.1),260+60*i,600*cos(i*2.1));}
  double ax[NAAA]={-260,300,-420,520,180},az[NAAA]={-300,200,650,-650,900};
  for(int i=0;i<NAAA;i++){g->aaa[i].alive=1;g->aaa[i].hp=4;g->aaa[i].pos=v3(ax[i],4,az[i]);}
}
static V3 forward_vec(Game*g){
  double cp=cos(deg2rad(g->pitch));
  return v3(sin(deg2rad(g->yaw))*cp,sin(deg2rad(g->pitch)),cos(deg2rad(g->yaw))*cp);
}
/* Lock is player-controlled: never auto-abandoned. Only destruction
   or player switch (Tab/T, Xbox LB/RB, Viper Grip joy.cpl 27) changes it. */
static void switch_target(Game*g,int dir){
  int cur=g->designated;
  for(int k=1;k<=NENEMY+NAAA;k++){
    int i=((cur+dir*k)%(NENEMY+NAAA)+(NENEMY+NAAA))%(NENEMY+NAAA);
    if(tgt(g,i)->alive){g->designated=i;g->lock_prog=0;g->locked=0;return;}
  }
}
static int in_reticle(Game*g,int i){
  V3 d=vsub(tgt(g,i)->pos,g->pos); double L=vlen(d); if(L<1)return 0;
  V3 f=forward_vec(g);
  double dot=(d.x*f.x+d.y*f.y+d.z*f.z)/L;
  return dot>0.985;
}
static void kill_target(Game*g,int i){
  Target*t=tgt(g,i); t->alive=0; t->respawn=(i<NENEMY?6:10);
  g->score+=100;
  for(int k=0;k<16;k++) if(g->flt[k].life<=0){g->flt[k].pos=t->pos;g->flt[k].life=1.6;g->flt[k].score=100;break;}
  if(g->designated==i){g->designated=-1;g->locked=0;g->lock_prog=0;}
}
static int fire_missile(Game*g){
  if(!g->locked||g->designated<0||g->missiles<=0)return 0;
  for(int k=0;k<16;k++) if(!g->msl[k].alive){
    g->msl[k].alive=1;g->msl[k].life=12;g->msl[k].pos=g->pos;
    V3 f=forward_vec(g);g->msl[k].vel=v3(f.x*180,f.y*180,f.z*180);
    g->missiles--;return 1;}
  return 0;
}
static void fire_gun(Game*g){
  if(g->gun_cool>0)return; g->gun_cool=0.09;
  V3 f=forward_vec(g);
  for(int i=0;i<NENEMY+NAAA;i++){Target*t=tgt(g,i);if(!t->alive)continue;
    V3 d=vsub(t->pos,g->pos);double L=vlen(d);if(L>1600||L<1)continue;
    double dot=(d.x*f.x+d.y*f.y+d.z*f.z)/L;
    if(dot>0.9985){t->hp-=1;if(t->hp<=0)kill_target(g,i);return;}}
}
typedef struct{double pitch_in,roll_in,yaw_in,thr_delta,thr_set;int thr_set_valid,brake;} Input;
/* Keyboard mask bits (pure mapping, unit-tested): arrows/WASD, Q/E,
   Shift/Ctrl or PgUp/PgDn throttle, B brake. */
enum{KB_UP=1,KB_DOWN=2,KB_LEFT=4,KB_RIGHT=8,KB_Q=16,KB_E=32,
     KB_THR_UP=64,KB_THR_DN=128,KB_BRAKE=256};
static Input kb_input_from_mask(int m){
  Input in={0};
  in.pitch_in=((m&KB_UP)?1:0)-((m&KB_DOWN)?1:0);
  in.roll_in=((m&KB_RIGHT)?1:0)-((m&KB_LEFT)?1:0);
  in.yaw_in=((m&KB_E)?1:0)-((m&KB_Q)?1:0);
  in.thr_delta=0.7*(((m&KB_THR_UP)?1:0)-((m&KB_THR_DN)?1:0));
  in.brake=!!(m&KB_BRAKE);
  return in;
}
static void step_game(Game*g,Input in,double dt){
  g->time+=dt;
  if(in.thr_set_valid)g->throttle=clampf(in.thr_set,0,1);
  g->throttle=clampf(g->throttle+in.thr_delta*dt,0,1);
  double target_kt=g->throttle*262.0;
  g->speed_kt+=(target_kt-g->speed_kt)*clampf(dt*0.35,0,1);
  if(in.brake&&g->pos.y<10)g->speed_kt=fmax(0,g->speed_kt-90*dt);
  int airborne=g->pos.y>6||g->speed_kt>55;
  if(airborne){
    g->pitch=clampf(g->pitch+in.pitch_in*38*dt,-70,80);
    g->roll=clampf(g->roll+in.roll_in*95*dt,-120,120);
    if(in.roll_in==0)g->roll-=g->roll*clampf(dt*1.4,0,1);
    g->yaw+=in.yaw_in*22*dt - sin(deg2rad(g->roll))*26*dt;
    g->speed_kt-=sin(deg2rad(g->pitch))*22*dt;
  }else{ g->pitch=0;g->roll=0; g->yaw+=in.yaw_in*8*dt*(g->speed_kt>5?1:0); }
  double ms=g->speed_kt*0.514444;
  V3 f=forward_vec(g);
  g->pos=vadd(g->pos,v3(f.x*ms*dt,f.y*ms*dt,f.z*ms*dt));
  if(g->pos.y<3){g->pos.y=3; if(g->pitch<-12&&ms>40){reset_game(g);return;} g->pitch=fmax(g->pitch,0);}
  if(g->pos.y>12&&g->speed_kt<55)g->pos.y-=9*dt; /* stall sink */
  g->gun_cool=fmax(0,g->gun_cool-dt);
  for(int i=0;i<NENEMY;i++){Target*t=&g->enemy[i];
    if(!t->alive){t->respawn-=dt;if(t->respawn<=0){t->alive=1;t->hp=6;}continue;}
    t->phase+=dt*0.25;
    t->pos=v3(600*sin(t->phase),260+60*i+25*sin(g->time*0.7+i),600*cos(t->phase));}
  for(int i=0;i<NAAA;i++){Target*t=&g->aaa[i];
    if(!t->alive){t->respawn-=dt;if(t->respawn<=0){t->alive=1;t->hp=4;}continue;}
    g->aaa_cool[i]-=dt;
    double d=vlen(vsub(g->pos,t->pos));
    if(d<520&&g->pos.y>25&&g->aaa_cool[i]<=0){ /* AAA tuned down */
      g->aaa_cool[i]=0.84+0.5*((i*37+(int)(g->time*10))%10)/10.0;
      if(d<300&&((int)(g->time*7)+i)%4==0)g->hull-=2;
      if(g->hull<=0){reset_game(g);return;}
    }}
  if(g->designated<0){
    for(int i=0;i<NENEMY+NAAA;i++) if(tgt(g,i)->alive&&in_reticle(g,i)){g->designated=i;break;}
  }
  if(g->designated>=0){
    if(!tgt(g,g->designated)->alive){g->designated=-1;g->locked=0;g->lock_prog=0;}
    else if(in_reticle(g,g->designated)){
      g->lock_prog+=dt/0.85; if(g->lock_prog>=1){g->lock_prog=1;g->locked=1;}
    } /* else: hold designation and progress, never auto-abandon */
  }
  for(int k=0;k<16;k++){Missile*m=&g->msl[k];if(!m->alive)continue;
    m->life-=dt;if(m->life<=0){m->alive=0;continue;}
    if(g->designated>=0&&tgt(g,g->designated)->alive){
      V3 d=vsub(tgt(g,g->designated)->pos,m->pos);double L=vlen(d);
      if(L<22){int di=g->designated;m->alive=0;kill_target(g,di);continue;}
      V3 want=v3(d.x/L*330,d.y/L*330,d.z/L*330);
      m->vel=vadd(m->vel,v3((want.x-m->vel.x)*dt*2.2,(want.y-m->vel.y)*dt*2.2,(want.z-m->vel.z)*dt*2.2));
    }
    m->pos=vadd(m->pos,v3(m->vel.x*dt,m->vel.y*dt,m->vel.z*dt));}
  for(int k=0;k<16;k++) if(g->flt[k].life>0)g->flt[k].life-=dt;
}

#ifdef F16_TEST
int main(void){
  Game g; reset_game(&g);
  if(!g.view_cockpit){puts("FAIL cockpit default");return 1;}
  /* throttle targets */
  Input in={0}; in.thr_set=1; in.thr_set_valid=1;
  for(int i=0;i<1200;i++)step_game(&g,in,1.0/120);
  if(g.speed_kt<200){printf("FAIL speed %.1f\n",g.speed_kt);return 1;}
  /* lock hold: designate, lock, move away, must keep */
  reset_game(&g); g.pos=v3(0,260,-900); g.speed_kt=180; g.throttle=0.7;
  g.enemy[0].pos=v3(0,260,0); g.yaw=0; g.pitch=0;
  Input z={0};
  for(int i=0;i<240;i++){g.enemy[0].pos=v3(0,260,0);step_game(&g,z,1.0/120);}
  if(!g.locked){puts("FAIL lock");return 1;}
  g.yaw=90;
  for(int i=0;i<360;i++)step_game(&g,z,1.0/120);
  if(!g.locked||g.designated!=0){puts("FAIL lock hold");return 1;}
  switch_target(&g,1);
  if(g.designated==0){puts("FAIL switch");return 1;}
  /* missile kill +100 */
  reset_game(&g); g.pos=v3(0,260,-500); g.speed_kt=180; g.throttle=0.7;
  g.designated=0; g.locked=1; g.lock_prog=1;
  if(!fire_missile(&g)){puts("FAIL fire");return 1;}
  for(int i=0;i<1200&&g.score==0;i++){g.enemy[0].pos=v3(0,260,0);step_game(&g,z,1.0/120);}
  if(g.score!=100){printf("FAIL score %d\n",g.score);return 1;}
  /* keyboard mapping: W+Right+Shift, S+Q+Ctrl+B */
  {Input k=kb_input_from_mask(KB_UP|KB_RIGHT|KB_THR_UP);
   if(k.pitch_in!=1||k.roll_in!=1||k.thr_delta<=0){puts("FAIL kb1");return 1;}
   k=kb_input_from_mask(KB_DOWN|KB_Q|KB_THR_DN|KB_BRAKE);
   if(k.pitch_in!=-1||k.yaw_in!=-1||k.thr_delta>=0||!k.brake){puts("FAIL kb2");return 1;}
   /* keyboard throttle actually moves the aircraft */
   reset_game(&g); Input th=kb_input_from_mask(KB_THR_UP);
   for(int i=0;i<600;i++)step_game(&g,th,1.0/120);
   if(g.throttle<0.9||g.speed_kt<50){puts("FAIL kb throttle");return 1;}}
  puts("F16_C_TEST_PASS");
  return 0;
}
#endif

#if defined(_WIN32) && !defined(F16_TEST)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <wincodec.h>
#include "cockpit_png.h"

#define W 1280
#define H 720
static unsigned int fb[W*H];
static unsigned char *overlay_bgra=NULL;
static int ov_w=0,ov_h=0;
static Game G;
static int keys[256];
static double joy_thr_prev=-1;

static void px(int x,int y,unsigned int c){
  if(x>=0&&x<W&&y>=0&&y<H)fb[y*W+x]=c;
}
static void blend_px(int x,int y,unsigned int c,int a){
  if(x<0||x>=W||y<0||y>=H||a<=0)return;
  if(a>=255){fb[y*W+x]=c;return;}
  unsigned int d=fb[y*W+x];
  unsigned int r=(((c>>16)&255)*a+((d>>16)&255)*(255-a))/255;
  unsigned int gg=(((c>>8)&255)*a+((d>>8)&255)*(255-a))/255;
  unsigned int b=((c&255)*a+(d&255)*(255-a))/255;
  fb[y*W+x]=(r<<16)|(gg<<8)|b;
}
static void line2d(int x0,int y0,int x1,int y1,unsigned int c){
  int dx=abs(x1-x0),dy=-abs(y1-y0),sx=x0<x1?1:-1,sy=y0<y1?1:-1,e=dx+dy;
  for(;;){px(x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*e;
    if(e2>=dy){e+=dy;x0+=sx;} if(e2<=dx){e+=dx;y0+=sy;}}
}
static void rect2d(int x,int y,int w,int h,unsigned int c){
  line2d(x,y,x+w,y,c);line2d(x+w,y,x+w,y+h,c);line2d(x+w,y+h,x,y+h,c);line2d(x,y+h,x,y,c);
}
static void fill_tri(int x0,int y0,int x1,int y1,int x2,int y2,unsigned int c){
  int miny=y0,maxy=y0; if(y1<miny)miny=y1; if(y2<miny)miny=y2;
  if(y1>maxy)maxy=y1; if(y2>maxy)maxy=y2;
  if(maxy<0||miny>=H)return; if(miny<0)miny=0; if(maxy>=H)maxy=H-1;
  for(int y=miny;y<=maxy;y++){
    int xs[3],n=0;
    int X[3]={x0,x1,x2},Y[3]={y0,y1,y2};
    for(int i=0;i<3;i++){int j=(i+1)%3;
      if((Y[i]<=y&&Y[j]>y)||(Y[j]<=y&&Y[i]>y))
        xs[n++]=X[i]+(y-Y[i])*(X[j]-X[i])/(Y[j]-Y[i]);}
    if(n>=2){int a=xs[0],b=xs[1];if(a>b){int t=a;a=b;b=t;}
      if(a<0)a=0; if(b>=W)b=W-1;
      for(int x=a;x<=b;x++)fb[y*W+x]=c;}
  }
}
/* camera projection; cockpit reticle centre is above screen centre */
static V3 cam_pos; static double cyaw,cpitch,croll;
static V3 to_cam(V3 p){
  V3 d=vsub(p,cam_pos);
  double syaw=sin(deg2rad(cyaw)),cy=cos(deg2rad(cyaw));
  double x1=d.x*cy-d.z*syaw, z1=d.x*syaw+d.z*cy, y1=d.y;
  double sp=sin(deg2rad(cpitch)),cp=cos(deg2rad(cpitch));
  double y2=y1*cp-z1*sp, z2=y1*sp+z1*cp;
  double sr=sin(deg2rad(croll)),cr=cos(deg2rad(croll));
  return v3(x1*cr-y2*sr, x1*sr+y2*cr, z2);
}
static int project_cam(V3 c,int*sx,int*sy,double*depth){
  if(c.z<2)return 0;
  double f=620.0;
  int cx=W/2, cyy=G.view_cockpit?(int)(H*0.30):H/2;
  *sx=cx+(int)(c.x*f/c.z); *sy=cyy-(int)(c.y*f/c.z); *depth=c.z;
  return 1;
}
static int project(V3 p,int*sx,int*sy,double*depth){
  return project_cam(to_cam(p),sx,sy,depth);
}
typedef struct{int x[8],y[8];double z;unsigned int c;int n;} Poly;
static Poly polys[8192]; static int npoly;
/* Sutherland-Hodgman clip against near plane z>=2 in camera space.
   Previously a polygon with ANY vertex behind the camera was dropped
   whole, which deleted the foreground ground tiles and left sky-blue
   below the horizon with buildings apparently floating. */
static void add_poly(V3*a,int n,unsigned int c){
  if(npoly>=8192||n<3)return;
  V3 in[8],out[8]; int ni=n,no=0;
  for(int i=0;i<n;i++)in[i]=to_cam(a[i]);
  for(int i=0;i<ni;i++){
    V3 cur=in[i],nxt=in[(i+1)%ni];
    int cin=cur.z>=2, nin=nxt.z>=2;
    if(cin)out[no++]=cur;
    if(cin!=nin){
      double t=(2.0-cur.z)/(nxt.z-cur.z);
      out[no++]=v3(cur.x+(nxt.x-cur.x)*t,cur.y+(nxt.y-cur.y)*t,2.0);
    }
  }
  if(no<3)return;
  Poly*p=&polys[npoly]; p->n=no; p->c=c; p->z=0;
  for(int i=0;i<no;i++){double d;
    if(!project_cam(out[i],&p->x[i],&p->y[i],&d))return; p->z+=d;}
  p->z/=no; npoly++;
}
static void add_box(double cx,double cy,double cz,double sx,double sy,double sz,unsigned int c,unsigned int ct){
  V3 v[8];
  for(int i=0;i<8;i++)v[i]=v3(cx+((i&1)?sx:-sx),cy+((i&2)?sy:-sy),cz+((i&4)?sz:-sz));
  int f[6][4]={{0,1,3,2},{4,6,7,5},{0,4,5,1},{2,3,7,6},{0,2,6,4},{1,5,7,3}};
  for(int i=0;i<6;i++){V3 q[4];for(int j=0;j<4;j++)q[j]=v[f[i][j]];
    add_poly(q,4,i==3?ct:c);}
}
static int cmp_poly(const void*a,const void*b){
  double d=((Poly*)b)->z-((Poly*)a)->z; return d>0?1:d<0?-1:0;
}
static void draw_world(void){
  /* sky only: the ground is real clipped geometry below, so the
     horizon follows pitch/roll instead of a fixed screen midline. */
  for(int y=0;y<H;y++)for(int x=0;x<W;x++)fb[y*W+x]=0x7fb2d9;
  npoly=0;
  /* base ground plane to the horizon (under terrain tiles) */
  {V3 q[4]={v3(-20000,-0.1,-20000),v3(20000,-0.1,-20000),
            v3(20000,-0.1,20000),v3(-20000,-0.1,20000)};
   add_poly(q,4,0x6a7d4a);}
  /* terrain tiles */
  for(int ix=-8;ix<8;ix++)for(int iz=-8;iz<8;iz++){
    double x=ix*300,z=iz*300;
    V3 q[4]={v3(x,0,z),v3(x+300,0,z),v3(x+300,0,z+300),v3(x,0,z+300)};
    add_poly(q,4,((ix+iz)&1)?0x718355:0x7d8f5a);
  }
  /* runway */
  {V3 q[4]={v3(-25,0.2,-1100),v3(25,0.2,-1100),v3(25,0.2,1100),v3(-25,0.2,1100)};
   add_poly(q,4,0x3a3f44);}
  /* mountains */
  for(int i=0;i<10;i++){double a=i*0.63;add_box(2600*sin(a),180,2600*cos(a),420,190,420,0x8a97a5,0xdfe8ee);}
  /* buildings: hangars, tower, radar, tanks, city */
  for(int i=0;i<3;i++)add_box(180,22,-500+i*260,55,22,80,0x9aa3a8,0x6e777d);
  add_box(-170,55,-200,18,55,18,0xb8bfc4,0x4a6a7a);
  add_box(-420,26,650,40,26,40,0xa8b0a0,0xe8ece8);
  for(int i=0;i<4;i++)add_box(520,16,-650+i*90,34,16,34,0xcacfc8,0xe2e6e0);
  for(int i=0;i<34;i++){
    double x=900+(i%6)*130, z=-700+(i/6)*240, h=35+((i*53)%90);
    add_box(x,h/2,z,42,h/2,42,0x8f9aa8,0x707a88);
  }
  for(int i=0;i<NAAA;i++)if(G.aaa[i].alive)
    add_box(G.aaa[i].pos.x,8,G.aaa[i].pos.z,14,8,14,0x5a6248,0x767e5c);
  for(int i=0;i<NENEMY;i++)if(G.enemy[i].alive){
    V3 p=G.enemy[i].pos;
    /* ground shadow, grows/fades with altitude (ACE-style) */
    {double sc=1+fmin(p.y,300)*0.0038;
     V3 q[4]={v3(p.x-16*sc,0.3,p.z-6*sc),v3(p.x+16*sc,0.3,p.z-6*sc),
              v3(p.x+16*sc,0.3,p.z+6*sc),v3(p.x-16*sc,0.3,p.z+6*sc)};
     add_poly(q,4,p.y>300?0x718355:0x4c5a3c);}
    add_box(p.x,p.y,p.z,16,3,5,0x9a8a6a,0xb8a888);
    add_box(p.x,p.y+4,p.z-2,3,6,3,0x8a7a5a,0xa89878);
    add_box(p.x,p.y+3,p.z+2,3,2,5,0x2a3a4a,0x3a4a5a); /* dark canopy */
  }
  if(!G.view_cockpit){ /* F-16 chase model, simplified polygons */
    V3 f=forward_vec(&G);
    V3 base=vadd(G.pos,v3(-f.x*26,6,-f.z*26));
    add_box(base.x,base.y,base.z,3,2,11,0x9aa4ae,0xb4bec8);
    add_box(base.x,base.y,base.z-2,11,0.7,4,0x8a949e,0xa4aeb8);
    add_box(base.x,base.y+4,base.z-9,0.7,5,3,0x7a848e,0x949ea8);
  }
  qsort(polys,npoly,sizeof(Poly),cmp_poly);
  for(int i=0;i<npoly;i++){Poly*p=&polys[i];
    for(int k=1;k+1<p->n;k++)
      fill_tri(p->x[0],p->y[0],p->x[k],p->y[k],p->x[k+1],p->y[k+1],p->c);
  }
  /* missiles */
  for(int k=0;k<16;k++)if(G.msl[k].alive){int x,y;double d;
    if(project(G.msl[k].pos,&x,&y,&d))rect2d(x-2,y-2,4,4,0xffffff);}
}
/* overlay cover transform: image 1672x941 scaled to cover W x H */
static void ov_transform(double*scale,double*ox,double*oy){
  double s=fmax((double)W/ov_w,(double)H/ov_h);
  *scale=s; *ox=(W-ov_w*s)/2; *oy=(H-ov_h*s)/2;
}
static void draw_overlay(void){
  if(!overlay_bgra)return;
  double s,ox,oy; ov_transform(&s,&ox,&oy);
  for(int y=0;y<H;y++){
    int iy=(int)((y-oy)/s); if(iy<0||iy>=ov_h)continue;
    for(int x=0;x<W;x++){
      int ix=(int)((x-ox)/s); if(ix<0||ix>=ov_w)continue;
      unsigned char*p=overlay_bgra+(iy*ov_w+ix)*4;
      unsigned int c=(p[2]<<16)|(p[1]<<8)|p[0];
      blend_px(x,y,c,p[3]);
    }
  }
}
static void ov_rect(double ix,double iy,double iw,double ih,int*x,int*y,int*w,int*h){
  double s,ox,oy;ov_transform(&s,&ox,&oy);
  *x=(int)(ox+ix*s);*y=(int)(oy+iy*s);*w=(int)(iw*s);*h=(int)(ih*s);
}
static void draw_mfds(HDC dc){
  if(!G.view_cockpit||!overlay_bgra)return;
  int x,y,w,h; char buf[64];
  /* left radar 466,588 140x141 */
  ov_rect(466,588,140,141,&x,&y,&w,&h);
  for(int j=0;j<h;j++)for(int i=0;i<w;i++)px(x+i,y+j,0x03140a);
  rect2d(x,y,w,h,0x20ff60);
  for(int i=0;i<NENEMY+NAAA;i++){Target*t=tgt(&G,i);if(!t->alive)continue;
    double dx=t->pos.x-G.pos.x,dz=t->pos.z-G.pos.z;
    double a=deg2rad(G.yaw);
    double rx=dx*cos(a)-dz*sin(a), rz=dx*sin(a)+dz*cos(a);
    int px_ = x+w/2+(int)(rx/1600.0*w/2), py_=y+h-(int)(rz/1600.0*h);
    if(px_>x&&px_<x+w&&py_>y&&py_<y+h){
      unsigned int c=i<NENEMY?0xffe040:0xff9020;
      rect2d(px_-3,py_-3,6,6,c);
      if(i==G.designated)rect2d(px_-6,py_-6,12,12,G.locked?0xff3030:0xffe040);
    }}
  /* centre round attitude 839,734 r 50x52 */
  ov_rect(789,682,100,104,&x,&y,&w,&h);
  int cx=x+w/2,cy=y+h/2;
  for(int j=0;j<h;j++)for(int i=0;i<w;i++){
    double nx=(i-w/2.0)/(w/2.0),ny=(j-h/2.0)/(h/2.0);
    if(nx*nx+ny*ny>1)continue;
    double r=deg2rad(G.roll);
    double ly=nx*sin(r)+ny*cos(r)+G.pitch/60.0;
    px(x+i,y+j,ly<0?0x2a7ac8:0x8a6a3a);
  }
  line2d(cx-16,cy,cx-4,cy,0xffe040);line2d(cx+4,cy,cx+16,cy,0xffe040);
  sprintf(buf,"%03d",(int)((int)G.yaw%360+360)%360);
  SetTextColor(dc,RGB(80,255,120));SetBkMode(dc,TRANSPARENT);
  TextOutA(dc,cx-12,cy+h/2-16,buf,3);
  /* right airport map 1043,618 140x121 */
  ov_rect(1043,618,140,121,&x,&y,&w,&h);
  for(int j=0;j<h;j++)for(int i=0;i<w;i++)px(x+i,y+j,0x04140c);
  rect2d(x,y,w,h,0x20ff60);
  line2d(x+w/2,y+6,x+w/2,y+h-6,0xcccccc); /* runway */
  for(int i=0;i<NENEMY+NAAA;i++){Target*t=tgt(&G,i);if(!t->alive)continue;
    int px_=x+w/2+(int)(t->pos.x/2400.0*w), py_=y+h/2-(int)(t->pos.z/2400.0*h);
    if(px_>x&&px_<x+w&&py_>y&&py_<y+h)rect2d(px_-2,py_-2,4,4,i<NENEMY?0xffe040:0xff9020);}
  {int px_=x+w/2+(int)(G.pos.x/2400.0*w),py_=y+h/2-(int)(G.pos.z/2400.0*h);
   rect2d(px_-3,py_-3,6,6,0x40ff70);}
}
static double hud_sx=1,hud_sy=1;
static void draw_hud(HDC dc){
  char buf[128];
  int cx=W/2, cy=G.view_cockpit?(int)(H*0.30):H/2;
  unsigned int gr=0x40ff70;
  line2d(cx-26,cy,cx-8,cy,gr);line2d(cx+8,cy,cx+26,cy,gr);
  line2d(cx,cy-26,cx,cy-8,gr);line2d(cx,cy+8,cx,cy+26,gr);
  if(G.designated>=0&&tgt(&G,G.designated)->alive){
    int x,y;double d;
    if(project(tgt(&G,G.designated)->pos,&x,&y,&d))
      rect2d(x-16,y-16,32,32,G.locked?0xff3030:0xffe040);
  }
  SetTextColor(dc,RGB(80,255,120));SetBkMode(dc,TRANSPARENT);
  /* HUD text inside the glass (cx+-125), scaled to client size */
  #define HT(xx,yy) (int)((xx)*hud_sx),(int)((yy)*hud_sy)
  sprintf(buf,"%d KT",(int)G.speed_kt); TextOutA(dc,HT(cx-122,cy-8),buf,strlen(buf));
  sprintf(buf,"%d FT",(int)(G.pos.y*3.28)); TextOutA(dc,HT(cx+72,cy-8),buf,strlen(buf));
  sprintf(buf,"THR %d%%",(int)(G.throttle*100)); TextOutA(dc,HT(cx-122,cy+72),buf,strlen(buf));
  sprintf(buf,"MSL %d %d HULL %d%%",G.missiles,G.score,G.hull);
  TextOutA(dc,HT(cx-20,cy+72),buf,strlen(buf));
  #undef HT
  if(G.locked){SetTextColor(dc,RGB(255,60,60));TextOutA(dc,(int)((cx-18)*hud_sx),(int)((cy+36)*hud_sy),"LOCK",4);}
  else if(G.designated>=0){sprintf(buf,"%d%%",(int)(G.lock_prog*100));
    TextOutA(dc,(int)((cx-12)*hud_sx),(int)((cy+36)*hud_sy),buf,strlen(buf));}
  for(int k=0;k<16;k++)if(G.flt[k].life>0){int x,y;double d;
    if(project(G.flt[k].pos,&x,&y,&d)){SetTextColor(dc,RGB(255,230,80));
      TextOutA(dc,x,y-30,"+100",4);}}
}
static int decode_overlay(void){
  IWICImagingFactory*fac=NULL; IWICStream*st=NULL;
  IWICBitmapDecoder*dec=NULL; IWICBitmapFrameDecode*fr=NULL;
  IWICFormatConverter*cv=NULL;
  CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
  if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
      &IID_IWICImagingFactory,(void**)&fac)))return 0;
  fac->lpVtbl->CreateStream(fac,&st);
  st->lpVtbl->InitializeFromMemory(st,(BYTE*)cockpit_png,cockpit_png_len);
  fac->lpVtbl->CreateDecoderFromStream(fac,(IStream*)st,NULL,WICDecodeMetadataCacheOnLoad,&dec);
  dec->lpVtbl->GetFrame(dec,0,&fr);
  fr->lpVtbl->GetSize(fr,(UINT*)&ov_w,(UINT*)&ov_h);
  fac->lpVtbl->CreateFormatConverter(fac,&cv);
  cv->lpVtbl->Initialize(cv,(IWICBitmapSource*)fr,&GUID_WICPixelFormat32bppBGRA,
    WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom);
  overlay_bgra=malloc(ov_w*ov_h*4);
  cv->lpVtbl->CopyPixels(cv,NULL,ov_w*4,ov_w*ov_h*4,overlay_bgra);
  return overlay_bgra!=NULL;
}
static LRESULT CALLBACK wndproc(HWND hw,UINT msg,WPARAM wp,LPARAM lp){
  if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
  if(msg==WM_KEYDOWN){keys[wp&255]=1;
    if(wp==VK_ESCAPE)PostQuitMessage(0);
    if(wp=='C')G.view_cockpit=!G.view_cockpit;
    if(wp=='R')reset_game(&G);
    if(wp==VK_TAB||wp=='T')switch_target(&G,(GetKeyState(VK_SHIFT)&0x8000)?-1:1);
    if(wp==VK_RETURN||wp=='F')fire_missile(&G);
    return 0;}
  if(msg==WM_KEYUP){keys[wp&255]=0;return 0;}
  if(msg==WM_LBUTTONDOWN||msg==WM_ACTIVATE){SetFocus(hw);return 0;}
  if(msg==WM_KILLFOCUS){memset(keys,0,sizeof(keys));return 0;}
  return DefWindowProc(hw,msg,wp,lp);
}
int WINAPI WinMain(HINSTANCE hi,HINSTANCE hp,LPSTR cmd,int show){
  (void)hp;(void)cmd;
  reset_game(&G);
  decode_overlay();
  WNDCLASSA wc={0}; wc.lpfnWndProc=wndproc; wc.hInstance=hi;
  wc.lpszClassName="F16FlightModel"; wc.hCursor=LoadCursor(NULL,IDC_ARROW);
  RegisterClassA(&wc);
  RECT wr={0,0,W,H}; AdjustWindowRect(&wr,WS_OVERLAPPEDWINDOW,FALSE);
  HWND hw=CreateWindowA(wc.lpszClassName,"F16 Flight Model",
    WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,
    wr.right-wr.left,wr.bottom-wr.top,NULL,NULL,hi,NULL);
  ShowWindow(hw,show); UpdateWindow(hw);
  SetForegroundWindow(hw); SetFocus(hw); /* keyboard focus from start */
  BITMAPINFO bi={0}; bi.bmiHeader.biSize=sizeof(bi.bmiHeader);
  bi.bmiHeader.biWidth=W; bi.bmiHeader.biHeight=-H; bi.bmiHeader.biPlanes=1;
  bi.bmiHeader.biBitCount=32; bi.bmiHeader.biCompression=BI_RGB;
  DWORD last=GetTickCount(); int prev_btn=0;
  for(;;){
    MSG m; while(PeekMessage(&m,NULL,0,0,PM_REMOVE)){
      if(m.message==WM_QUIT)return 0; TranslateMessage(&m);DispatchMessage(&m);}
    DWORD now=GetTickCount(); double dt=(now-last)/1000.0; last=now;
    if(dt>0.05)dt=0.05; if(dt<=0)dt=0.001;
    /* Keyboard: poll GetAsyncKeyState while foreground (robust even
       if a WM_KEYDOWN was missed), plus WM_KEYDOWN edge actions. */
    int fg=(GetForegroundWindow()==hw);
    #define KD(vk) (fg&&((GetAsyncKeyState(vk)&0x8000)||keys[(vk)&255]))
    int kbm=0;
    if(KD(VK_UP)||KD('W'))kbm|=KB_UP;
    if(KD(VK_DOWN)||KD('S'))kbm|=KB_DOWN;
    if(KD(VK_LEFT)||KD('A'))kbm|=KB_LEFT;
    if(KD(VK_RIGHT)||KD('D'))kbm|=KB_RIGHT;
    if(KD('Q'))kbm|=KB_Q;
    if(KD('E'))kbm|=KB_E;
    if(KD(VK_SHIFT)||KD(VK_PRIOR))kbm|=KB_THR_UP;
    if(KD(VK_CONTROL)||KD(VK_NEXT))kbm|=KB_THR_DN;
    if(KD('B'))kbm|=KB_BRAKE;
    Input in=kb_input_from_mask(kbm);
    if(KD(VK_SPACE))fire_gun(&G);
    #undef KD
    /* Viper / SOL-R1 via winmm: gun joy.cpl 24, missile 25, Grip 27 */
    JOYINFOEX ji={0}; ji.dwSize=sizeof(ji); ji.dwFlags=JOY_RETURNALL;
    if(joyGetPosEx(JOYSTICKID1,&ji)==JOYERR_NOERROR){
      double jx=(ji.dwXpos-32767)/32767.0, jy=(ji.dwYpos-32767)/32767.0;
      if(fabs(jx)>0.12)in.roll_in+=jx;
      if(fabs(jy)>0.12)in.pitch_in-=jy;
      double thr=1.0-ji.dwZpos/65535.0;
      if(joy_thr_prev>=0&&fabs(thr-joy_thr_prev)>0.01){in.thr_set=thr;in.thr_set_valid=1;}
      joy_thr_prev=thr;
      int b=ji.dwButtons;
      if(b&(1u<<23))fire_gun(&G);                    /* joy.cpl 24 */
      if((b&(1u<<24))&&!(prev_btn&(1u<<24)))fire_missile(&G); /* 25 */
      if((b&(1u<<26))&&!(prev_btn&(1u<<26)))switch_target(&G,1); /* Grip 27 */
      if((b&(1u<<2))&&!(prev_btn&(1u<<2)))G.view_cockpit=!G.view_cockpit;
      prev_btn=b;
    }
    step_game(&G,in,dt);
    cam_pos=G.pos; cyaw=G.yaw; cpitch=G.pitch; croll=G.roll;
    if(!G.view_cockpit){
      V3 f=forward_vec(&G);
      cam_pos=vadd(G.pos,v3(-f.x*34,10,-f.z*34));
    }
    draw_world();
    if(G.view_cockpit)draw_overlay();
    HDC dc=GetDC(hw); RECT rc; GetClientRect(hw,&rc);
    draw_mfds(dc); /* into framebuffer before blit */
    StretchDIBits(dc,0,0,rc.right,rc.bottom,0,0,W,H,fb,&bi,DIB_RGB_COLORS,SRCCOPY);
    hud_sx=rc.right/(double)W; hud_sy=rc.bottom/(double)H;
    draw_hud(dc);
    ReleaseDC(hw,dc);
    Sleep(8);
  }
}
#endif
