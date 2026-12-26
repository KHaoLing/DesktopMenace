#include <cassert>
#include <cstdio>
#include "motion.h"
int main(){assert(pursuitSpeed(500,1)==520.f&&pursuitSpeed(500,2)==670.f&&pursuitSpeed(500,0)==330.f);assert(strideFrame(0,true)==0&&strideFrame(51,true)==3&&strideFrame(102,true)==0);int x,y;gazeVector(100,0,x,y);assert(x==16&&y==0);gazeVector(0,-100,x,y);assert(x==0&&y==-16);gazeVector(-100,100,x,y);assert(x==-11&&y==11);gazeVector(0,0,x,y);assert(x==0&&y==0);puts("Motion math: speed, stride, gaze passed (legacy sprite tests retired).");}
