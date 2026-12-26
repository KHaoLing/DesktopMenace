#pragma once
// No CRT dependency. Screen-space movement and gaze math shared with tests.
static inline float mn(float x,float y){return x<y?x:y;}
static inline float mx(float x,float y){return x>y?x:y;}
static inline float norm(float x,float y){return __builtin_sqrtf(x*x+y*y);}
static inline float pursuitSpeed(float d,int level){float cap=level==0?330.f:level==2?670.f:520.f;return mn(cap,mx(120.f,(d-63.f)*4.8f));}
static inline int strideFrame(float travel,bool run){return (int)(travel*6.f/(run?102.f:36.f))%6;}
static inline void gazeVector(float x,float y,int &gx,int &gy){float n=mx(18.f,norm(x,y));float a=x*16/n,b=y*16/n;gx=(int)(a+(a>=0?.5f:-.5f));gy=(int)(b+(b>=0?.5f:-.5f));}
