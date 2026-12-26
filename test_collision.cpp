#include <cassert>
#include <random>
#include <iostream>
#include "collision.h"
static Pos limit(Pos p){return {mn(1168,mx(0,p.x)),mn(608,mx(0,p.y))};}
static void verify(Pos*p,int n){for(int i=0;i<n;i++){assert(p[i].x>=0&&p[i].x<=1168&&p[i].y>=0&&p[i].y<=608);assert(freePosition(p[i],p,n,i));}}
int main(){
 Pos a[2]={{0,100},{200,100}}; a[0]=safeMove(a[0],600,0,a,2,0,limit);assert(a[0].x<=86.001f);verify(a,2); // cannot tunnel through at high speed
 a[0]=safeMove(a[0],60,170,a,2,0,limit);verify(a,2);assert(a[0].y>200); // slide past
 Pos b[2]={{0,0},{114,0}};b[1]=safeMove(b[1],-100,0,b,2,1,limit);assert(b[1].x==114);verify(b,2); // contact and no overlap
 std::mt19937 rng(73);std::uniform_real_distribution<float> dx(-250,250),x(0,1168),y(0,608);
 Pos p[8];for(int i=0;i<8;i++)p[i]={(float)(i%4*250),(float)(i/4*300)};verify(p,8);
 for(int t=0;t<30000;t++){
  Pos goal=t%600<200?Pos{0,0}:t%600<400?Pos{1168,608}:Pos{x(rng),y(rng)};
  for(int j=0;j<8;j++){int i=(j+t)%8;float vx=goal.x-p[i].x,vy=goal.y-p[i].y,d=norm(vx,vy);if(t%3==0){vx=dx(rng);vy=dx(rng);}else if(d>1){vx*=mn(80.f,d)/d;vy*=mn(80.f,d)/d;}p[i]=safeMove(p[i],vx,vy,p,8,i,limit);verify(p,8);}
 }
 std::cout<<"240000 movement updates: eight cats, converging targets, corners, random motion, fast steps and sliding; zero overlapping sprite rectangles\n";
}
