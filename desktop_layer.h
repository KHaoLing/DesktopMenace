#pragma once
// Pure policy, independent of Win32. All candidates are top-level windows.
// A desktop reference determines z-order only; never becomes a parent.
namespace deskLayer {
struct Rect { int l,t,r,b; };
inline bool contains(Rect r,int x,int y){return x>=r.l&&x<r.r&&y>=r.t&&y<r.b;}
inline bool overlaps(Rect a,Rect b){return a.l<b.r&&b.l<a.r&&a.t<b.b&&b.t<a.b;}
struct Candidate {Rect rect; bool desktop,visible,topmost,cloaked,minimized;};
inline bool eligible(const Candidate& c){return c.desktop&&c.visible&&!c.topmost&&!c.cloaked&&!c.minimized;}
// Input is actual top-to-bottom Z order. First choose a desktop surface
// containing the center; if straddling an edge, allow an intersecting one.
inline int reference(const Candidate* c,int n,Rect sprite){
 int x=sprite.l+(sprite.r-sprite.l)/2,y=sprite.t+(sprite.b-sprite.t)/2;
 for(int i=0;i<n;i++)if(eligible(c[i])&&contains(c[i].rect,x,y))return i;
 for(int i=0;i<n;i++)if(eligible(c[i])&&overlaps(c[i].rect,sprite))return i;
 return -1;
}
// If no verified reference, never raise a cat above arbitrary applications.
inline bool canPresent(bool paused,bool validReference,bool surfaceReady){return !paused&&validReference&&surfaceReady;}
}
