#include "desktop_layer.h"
#include "screen_compositor.h"
#include <cassert>
#include <cstdio>
#include <vector>
int main(){using namespace compositor;unsigned p[112*112];for(auto &v:p)v=0xffc08040;
 // Reproduce the user's diagnostic (a 640-pixel physical/logical gap).
 Rect a={0,0,2560,1440},b={3200,0,4213,1800};int x[]={783,3440,1004,3705,312,3920,1093,4101},y[]={1045,1666,721,1541,1015,1618,1129,1594};Tile t[8];for(int i=0;i<8;i++)t[i]={{x[i],y[i],x[i]+112,y[i]+112},p,1,i};
 for(auto screen:{a,b}){Rect box=bounds(screen,t,8);int w=box.r-box.l,h=box.b-box.t;std::vector<unsigned> out(w*h);compose(out.data(),w,box,t,8,nullptr,0);int hits=0;for(int i=0;i<8;i++)if(valid(intersect(screen,t[i].r))){hits++;assert(out[(y[i]-box.t)*w+x[i]-box.l]==p[0]);}assert(hits==4);int opaque=0;for(auto v:out)opaque+=v==p[0];assert(opaque==4*112*112);}
 // Pixel-perfect split across adjacent monitors, including negative coordinates.
 Tile edge={{-56,100,56,212},p,1,0};for(auto screen:{Rect{-1920,0,0,1080},Rect{0,0,1920,1080}}){auto box=bounds(screen,&edge,1);assert(box.r-box.l==56);std::vector<unsigned> out(60*112,0x1234);compose(out.data(),60,box,&edge,1,nullptr,0);for(int y=0;y<112;y++){for(int x=0;x<56;x++)assert(out[y*60+x]==p[0]);for(int x=56;x<60;x++)assert(out[y*60+x]==0x1234);}}
 // Partial occlusion, not whole-cat hiding. Cache reacts to motion and masks.
 Rect box={-56,100,56,212},mask={0,120,40,180};std::vector<unsigned> out(112*112);compose(out.data(),112,box,&edge,1,&mask,1);assert(out[0]==p[0]);assert(out[20*112+56]==0);assert(out[80*112+56]==p[0]);auto h=signature(box,&edge,1,&mask,1);edge.revision++;assert(signature(box,&edge,1,&mask,1)!=h);edge.revision--;mask.l++;assert(signature(box,&edge,1,&mask,1)!=h);assert(over(0x80804020,0xff000000)==0xff804020);
 puts("8 cats across exact diagnostic screens; split at shared edges, negative coordinates, partial occlusion, premultiplied alpha and dirty signatures passed.");}
