#include <cassert>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include "steering.h"
static Pos limit(Pos p){return {mn(1400,mx(0,p.x)),mn(800,mx(0,p.y))};}
int main(){
 // 180-degree reversal, from full speed. Turning must not count as collision.
 float h=0,v=670,blocked=.3f,t=0,first=-1,complete=-1;for(int i=0;i<40;i++){auto r=steer(h,8,v,670,1000,.016f);h=r.heading;v=r.speed;blocked=blockDuration(blocked,r.step,r.step,false,.016f);assert(blocked==0);assert(r.step>=0&&r.step<=670*.016f+.001f);if(r.step>.5f&&first<0)first=t+.016f;if(magnitude(angleDelta16(h,8))<.01f&&complete<0)complete=t+.016f;t+=.016f;}
 assert(complete<=.21f&&first<=.16f);printf("180-degree reversal: aligned in %.0f ms; movement resumes in %.0f ms\n",complete*1000,first*1000);
 // Simulate sharp target changes, with realistic timer intervals and max chase speed.
 Pos p[1]={{700,400}};float total=0;h=0;v=0;blocked=0;int updates=0;const float dts[]={.010f,.016f,.025f,.033f,.040f};const Pos targets[]={{1200,400},{200,400},{700,750},{700,50},{1250,700},{150,100}};
 for(int i=0;i<2400;i++){float dt=dts[i%5];Pos dest=targets[(i/14)%6],old=p[0];float d=pd(old,dest);float goal=live::heading(dest.x-old.x,dest.y-old.y,h);auto r=steer(h,goal,v,670,d,dt);h=r.heading;v=r.speed;p[0]=directMove(old,dest,r.step,p,1,0,limit);float moved=pd(old,p[0]);total+=moved;blocked=blockDuration(blocked,moved,r.step,false,dt);assert(blocked==0);assert(moved<=670*dt+.002f);assert(p[0].x>=0&&p[0].x<=1400&&p[0].y>=0&&p[0].y<=800);if(moved>.1f)assert(magnitude(angleDelta16(h,goal))<=2.001f);updates++;}
 assert(total>3000);printf("%d rapid-target updates; %.0f px moved; no false blocking\n",updates,total);
 // Real obstruction remains a block; no collision tunnelling at 670px/s.
 Pos obs[2]={{286,300},{400,300}};h=0;v=670;blocked=0;for(int i=0;i<50;i++){auto r=steer(h,0,v,670,114,.016f);v=r.speed;auto q=directMove(obs[0],obs[1],r.step,obs,2,0,limit);float moved=pd(q,obs[0]);assert(moved<.01f);blocked=blockDuration(blocked,moved,r.step,false,.016f);assert(freePosition(q,obs,2,0));}assert(blocked>.75f);
 // Projected stride length varies continuously and matches the actual live model.
 for(int i=0;i<1600;i++){float a=i*.01f;for(bool run:{false,true}){float s=continuousStride(a,run),next=continuousStride(a+.01f,run);assert(s>= (run?35.99f:20.99f)&&s<= (run?80.01f:36.01f));assert(std::abs(next-s)<.3f);}}
 puts("True obstruction detection, no tunnelling, continuous stride tests passed.");
}
