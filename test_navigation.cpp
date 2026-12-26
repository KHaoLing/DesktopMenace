#include <cassert>
#include <random>
#include <iostream>
#include "navigation.h"
static Pos limit(Pos p){return {mn(1168,mx(0,p.x)),mn(608,mx(0,p.y))};}
int main(){
 // Eight directions incl. exact vertical and angular hysteresis.
 const float xx[8]={1,1,0,-1,-1,-1,0,1},yy[8]={0,1,1,1,0,-1,-1,-1};
 for(int k=0;k<8;k++)for(int old=0;old<8;old++)assert(heading(xx[k],yy[k],old)==k);
 assert(heading(1,.41f,0)==0);assert(heading(0,0,5)==5);
 assert(locomotion(0,2)==0&&locomotion(5,2)==0&&locomotion(100,2)==1&&locomotion(240,0)==2&&locomotion(170,2)==2);
 // New 16-way atlas mapping, exact direction and shortest-path turning.
 const float hx[16]={1,.9238795f,.7071068f,.3826834f,0,-.3826834f,-.7071068f,-.9238795f,-1,-.9238795f,-.7071068f,-.3826834f,0,.3826834f,.7071068f,.9238795f};
 const float hy[16]={0,.3826834f,.7071068f,.9238795f,1,.9238795f,.7071068f,.3826834f,0,-.3826834f,-.7071068f,-.9238795f,-1,-.9238795f,-.7071068f,-.3826834f};
 for(int i=0;i<16;i++){for(int j=0;j<16;j++)assert(heading16(hx[i],hy[i],j)==i);int f,d=rigDir(i,f);assert(d>=0&&d<=8);assert(f==(i>4&&i<12?-1:1));assert(strideLength16(i,false)>20&&strideLength16(i,true)>=36);}
 int f;assert(rigDir(4,f)==8&&rigDir(12,f)==0&&rigDir(0,f)==4&&rigDir(8,f)==4&&f==-1);
 assert(pose16(turn16(15.8f,0,.016f))==0);assert(turn16(0,8,.016f)<1);assert(approachSpeed(0,500,.016f)<30);assert(approachSpeed(500,0,.016f)<500);
 // Fixed waypoint route around a sleeping cat: no sideways flip and target reached.
 Pos p[2]={{100,300},{400,300}},target={750,300},way{};int turns=0,frames=0;bool routing=false;
 for(;frames<500&&pd(p[0],target)>2;frames++){
  if(routing&&pd(p[0],way)<.1f)routing=false;
  if(!routing){assert(routeWaypoint(p[0],target,p,2,0,limit,way));routing=true;turns++;}
  Pos old=p[0];p[0]=directMove(old,way,8,p,2,0,limit);assert(freePosition(p[0],p,2,0));assert(pd(old,p[0])<=8.001f);
 }
 assert(pd(p[0],target)<=2&&turns<=4);std::cout<<"Fixed obstacle bypass: "<<frames<<" steps, "<<turns<<" waypoints.\n";
 Pos blocked[2]={{286,300},{400,300}};assert(!routeWaypoint(blocked[0],blocked[1],blocked,2,0,limit,way));auto q=directMove(blocked[0],blocked[1],40,blocked,2,0,limit);assert(pd(q,blocked[0])<.01f);assert(locomotion(pd(q,blocked[0])/.016f,2)==0);
 // Blocked corner, no path; no micro-movement.
 Pos c[3]={{0,0},{114,0},{0,114}};assert(!routeWaypoint(c[0],{600,600},c,3,0,limit,way));
 std::mt19937 rng(44);std::uniform_real_distribution<float>x(0,1168),y(0,608);Pos a[8];for(int i=0;i<8;i++)a[i]={(float)(i%4*260),(float)(i/4*300)};
 int updates=0;for(int f=0;f<6000;f++){Pos target=f%300<100?Pos{0,0}:f%300<200?Pos{1168,608}:Pos{x(rng),y(rng)};for(int j=0;j<8;j++){int i=(j+f)%8;Pos dest;if(routeWaypoint(a[i],target,a,8,i,limit,dest))a[i]=directMove(a[i],dest,11,a,8,i,limit);for(int k=0;k<8;k++){assert(freePosition(a[k],a,8,k));assert(a[k].x>=0&&a[k].x<=1168&&a[k].y>=0&&a[k].y<=608);}updates++;}}
 std::cout<<updates<<" route/move updates; no overlap; heading and stationary gait tests passed.\n";
}
