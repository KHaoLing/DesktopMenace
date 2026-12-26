#pragma once
#include "motion.h"
// Use full sprite bounds, not just the torso, so paws/tails and effects never overlap.
inline float CAT_GAP=114.f;
struct Pos{float x,y;};
static inline float magnitude(float x){return x<0?-x:x;}
static inline bool overlaps(Pos a,Pos b){return magnitude(a.x-b.x)<CAT_GAP && magnitude(a.y-b.y)<CAT_GAP;}
static inline bool freePosition(Pos p,const Pos* others,int n,int self){for(int k=0;k<n;k++)if(k!=self&&overlaps(p,others[k]))return false;return true;}
// Subdivide long steps; try the complete motion first, then slide along an edge.
// Clamp callback supplies the current monitor bounds; no displacement is committed if occupied.
template<class Clamp> static inline Pos safeMove(Pos p,float dx,float dy,const Pos* others,int n,int self,Clamp clamp){
 int steps=(int)(mx(magnitude(dx),magnitude(dy))/5.f)+1;dx/=steps;dy/=steps;
 for(int k=0;k<steps;k++){
  Pos q=clamp(Pos{p.x+dx,p.y+dy});if(freePosition(q,others,n,self)){p=q;continue;}
  Pos a=clamp(Pos{p.x+dx,p.y}),b=clamp(Pos{p.x,p.y+dy});
  bool af=freePosition(a,others,n,self),bf=freePosition(b,others,n,self);
  if(af&&bf){p=magnitude(dx)>=magnitude(dy)?a:b;}else if(af)p=a;else if(bf)p=b;
 }
 return p;
}
