#include "desktop_layer.h"
#include <cassert>
#include <cstdio>
int main(){using namespace deskLayer;
 Candidate c[]={{{0,0,2560,1440},false,true,false,false,false},{{0,0,2560,1440},true,true,false,true,false},{{0,0,2560,1440},true,true,true,false,false},{{0,0,2560,1440},true,true,false,false,false},{{-1920,0,0,1080},true,true,false,false,false}};
 assert(reference(c,5,{120,1258,232,1370})==3); // screenshot, external-only
 assert(reference(c,5,{-1500,500,-1388,612})==4); // negative coordinate
 assert(reference(c,5,{-50,500,62,612})==3); // center crosses edge
 assert(reference(c,5,{2550,500,2662,612})==3); // intersects edge
 assert(reference(c,5,{3000,500,3112,612})==-1);
 c[3].visible=false;assert(reference(c,5,{120,1258,232,1370})==-1);
 c[3].visible=true;c[3].minimized=true;assert(reference(c,5,{120,1258,232,1370})==-1);
 assert(canPresent(false,true,true));assert(!canPresent(true,true,true));assert(!canPresent(false,false,true));assert(!canPresent(false,true,false));
 puts("Top-level desktop reference: external-only 2560x1440, negative screen, edge, topmost/cloaked/minimized filtering, fail-closed passed.");
}
