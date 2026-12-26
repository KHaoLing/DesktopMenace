#include <cassert>
#include <cstdio>
#include "screens.h"
static void walk(ScreenLayout &s,Pos a,Pos b,const Pos* o=nullptr,int n=0){assert(s.valid(a)&&s.valid(b));int steps=0;Pos next=a;while(pd(a,b)>1&&steps<3000){if(pd(a,next)<1){assert(s.route(a,b,o,n,-1,next));}Pos q=s.move(a,next,14,o,n,-1);assert(s.segment(a,q));assert(freePosition(q,o,n,-1));assert(pd(a,q)<=14.01f);assert(pd(a,q)>.001f);a=q;steps++;}assert(pd(a,b)<=1);}
int main(){ScreenLayout s;
 s.add({0,0,1920,1040},{0,0,1920,1080});s.add({-1280,200,0,1000},{-1280,200,0,1000});s.build();assert(s.n==2&&s.m==3);assert(s.segment({300,400},{-900,400}));walk(s,{300,0},{-900,600});walk(s,{-900,600},{300,0});assert(!s.segment({300,0},{-900,200-18}));assert(!s.valid({-500,0}));assert(s.valid(s.clamp({-500,0})));Pos o[]={{-150,400}};walk(s,{300,400},{-900,400},o,1);
 ScreenLayout t;t.add({0,0,1920,1040},{0,0,1920,1080});t.add({1920,-240,3200,800},{1920,-240,3200,800});t.build();walk(t,{500,900},{2400,-100});walk(t,{2400,-100},{500,900});
 ScreenLayout u;u.add({0,0,1920,1040},{0,0,1920,1080});u.add({300,-900,1580,0},{300,-900,1580,0});u.build();walk(u,{100,700},{700,-500});walk(u,{700,-500},{100,700});
 ScreenLayout v;v.add({0,0,1920,1040},{0,0,1920,1080});v.add({1920,1080,3200,1800},{1920,1080,3200,1800});v.build();Pos next;assert(!v.route({100,100},{2300,1300},nullptr,0,-1,next));assert(!v.segment({100,100},{2300,1300}));
 ScreenLayout down;down.add({0,0,1920,1040},{0,0,1920,1080});down.add({200,1080,1480,1800},{200,1080,1480,1800});down.build();walk(down,{800,400},{600,1400});walk(down,{600,1400},{800,400});
 // Three-monitor L, with the middle monitor bridging the outer two.
 ScreenLayout l;l.add({0,0,1000,960},{0,0,1000,1000});l.add({1000,0,2000,1000},{1000,0,2000,1000});l.add({1000,-1000,2000,0},{1000,-1000,2000,0});l.build();walk(l,{100,700},{1400,-800});
 // Single display: exactly original work-area clamping margins.
 ScreenLayout one;one.add({0,0,1920,1040},{0,0,1920,1080});one.build();Pos p=one.clamp({-50,1200});assert(p.x==-7&&p.y==942);puts("Left/right/up/offset/L layouts, obstacle detour, gap rejection, screen clamp passed.");}
