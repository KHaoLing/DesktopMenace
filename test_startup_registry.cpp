#define API extern "C"
#include <cassert>
#include <cstdio>
#include "win_startup.h"
static bool marker=false,run=false,deny=false; static unsigned runWrites=0;
static bool equal(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static H runH=(H)1,settingsH=(H)2;
extern "C" {
L RegOpenKeyExW(H,const W*key,D,D,H*out){if(deny)return 5;*out=equal(key,startup::runKey)?runH:settingsH;return 0;}
L RegCreateKeyExW(H h,const W*k,D,W*,D,D acc,void*,H*out,D*){return RegOpenKeyExW(h,k,0,acc,out);}
L RegQueryValueExW(H h,const W*,D*,D*,unsigned char*,D*){return (h==runH?run:marker)?0:2;}
L RegSetValueExW(H h,const W*,D,D,const unsigned char*,D){if(deny)return 5;if(h==runH){run=true;runWrites++;}else marker=true;return 0;}
L RegDeleteValueW(H h,const W*){assert(h==runH);run=false;return 0;}
L RegCloseKey(H){return 0;}
D GetModuleFileNameW(H,W*out,D n){const W*path=L"C:\\Apps\\Desktop Menace.exe";D i=0;while(path[i]&&i+1<n){out[i]=path[i];i++;}out[i]=0;return i;}
}
int main(){assert(startup::firstLaunch()==1&&run&&marker&&runWrites==1);assert(startup::firstLaunch()==0&&runWrites==1);assert(startup::set(false)&&!run);assert(startup::firstLaunch()==0&&!run);assert(startup::set(true)&&runWrites==2);run=false;assert(startup::firstLaunch()==0&&!run);marker=false;run=true;assert(startup::firstLaunch()==0&&marker&&runWrites==2);deny=true;assert(startup::firstLaunch()==-1);puts("First launch default, manual opt-out, external removal, existing registration and registry failure passed.");}
