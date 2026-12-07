#include "game.h"
#include <cstdio>
using namespace bm;
int main(){
 int stuckPlayer=0,tunnel=0,stretch=0,oob=0,jit=0,nan=0,heldBad=0,tipSolid=0,stuckTime=0; float maxSpeed=0;
 for(int seed=1;seed<=40;seed++){
  World w; w.rng.s=seed*7919u; w.init(); int lv=1+seed%10; for(int l=2;l<=lv;l++) w.setLevel(l); w.hp=w.maxHp=9999;
  Rng r; r.s=seed*31337u; int aimMode=-1; bool aimOn=false; float ax_=0,ay_=0; Input in; float px=w.pos.x; int still=0; V2 prev=w.pos; float lastDx=0; int flips=0;
  for(int f=0;f<3600;f++){
   if(f%20==0){ in.ax=r.f()<0.25?0:(r.f()<0.5?-1.f:1.f); in.ay=r.f()<0.6?0:(r.f()<0.5?-1.f:1.f); if(r.f()<0.4) in.ax=1; }
   Input c=in; c.jump=r.f()<0.02; c.atk=r.f()<0.04; c.grab=r.f()<0.03; c.eat=r.f()<0.03; c.ab1=r.f()<0.004; c.ab2=r.f()<0.004; c.ab3=r.f()<0.003; if(f%90==0){ aimMode=r.f()<0.5?-1:(r.f()<0.5?-2:(int)(r.f()*w.nT)); aimOn=r.f()<0.6; ax_=w.pos.x+r.r(-90,90); ay_=w.pos.y+r.r(-90,60);} c.aimOn=aimOn; c.aimIdx=aimMode<=-1?(aimMode==-1?-2:-2):aimMode; c.aimX=ax_; c.aimY=ay_;
   w.update(1/60.f,c); w.hp=w.maxHp; if(w.state!=0) w.state=0;
   if(!std::isfinite(w.pos.x)||!std::isfinite(w.pos.y)||!std::isfinite(w.vel.x)){nan++;break;}
   if(w.solidPx(w.pos)) stuckPlayer++;
   if(w.pos.x<0||w.pos.y<0||w.pos.x>MAPW*16||w.pos.y>MAPH*16) oob++;
   maxSpeed=std::max(maxSpeed,len(w.vel));
   for(int i=0;i<w.nT;i++){ auto&t=w.t[i]; for(int j=0;j<=10;j++){ if(len(t.p[j]-w.pos)>w.reach*1.6f+10){stretch++;break;} }
     if(w.solidPx(t.p[5])) tipSolid++; }
   for(auto&b:w.bodies){ if(!b.alive)continue; if(w.solidPx(b.pos)) tunnel++; if(b.pos.y>MAPH*16||b.pos.x<0||b.pos.x>MAPW*16){oob++;} }
   if(w.held>=0 && (w.held>=(int)w.bodies.size()||!w.bodies[w.held].alive)) heldBad++;
   float dx=w.pos.x-prev.x; if(dx*lastDx<-0.0001f&&std::fabs(dx)>0.4f) flips++; if(dx!=0) lastDx=dx; prev=w.pos;
   if(std::fabs(in.ax)>0&&std::fabs(w.pos.x-px)<0.05f) still++; else {still=0; px=w.pos.x;} if(still>180) {stuckTime++; still=0;}
  }
  jit+=flips;
 }
 printf("stuckPlayer=%d bodiesInSolid=%d stretch=%d tipSolid=%d oob=%d nan=%d heldBad=%d jitterFlips=%d stuckTime=%d maxSpeed=%.0f\n",stuckPlayer,tunnel,stretch,tipSolid,oob,nan,heldBad,jit,stuckTime,maxSpeed);
}
