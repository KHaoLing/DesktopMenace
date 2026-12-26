#include <cassert>
#include <cstdio>
#include <initializer_list>
#include "live_rig.h"
static live::Rig rig;
static unsigned a[224*224], b[224*224];
int main() {
    int x=100,y=100,j=y*live::Rig::N+x;
    rig.id[j]=5; rig.depth[j]=20;
    rig.layeredHiss=true;
    assert(!rig.fxVisible(x,y,30,true));
    assert(rig.fxVisible(x,y,10,false));
    rig.layeredHiss=false;
    assert(rig.fxVisible(x,y,30,true));
    assert(!rig.fxVisible(x,y,10,false));
    int diff=0;
    for(int size: {112,224}) {
        for(int i=0;i<360;++i) {
            float h=i*16.f/360;
            auto pose=live::makePose(live::Hiss,0,h,.5f,0);
            assert(pose.hissFx==1.f);
            rig.layeredHiss=true; rig.renderPose(a,live::Ginger,pose,h,56,45,false,size);
            rig.layeredHiss=false; rig.renderPose(b,live::Ginger,pose,h,56,45,false,size);
            for(int j=0;j<size*size;++j) {
                unsigned alpha=b[j]>>24;
                assert((b[j]&255)<=alpha && ((b[j]>>8)&255)<=alpha && ((b[j]>>16)&255)<=alpha);
                diff+=a[j]!=b[j];
                if(j%size==0||j%size==size-1||j/size==0||j/size==size-1)
                    assert(alpha==0);
            }
        }
    }
    assert(diff>0);
    puts("Hiss A/B depth, continuous 360-degree views and alpha passed.");
}
