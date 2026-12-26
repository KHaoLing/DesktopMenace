#pragma once
#include "winmini.h"
#include "startup_command.h"
namespace startup {
// First successful launch enables startup once; subsequent changes are user-controlled.
API L RegOpenKeyExW(H,const W*,D,D,H*);
API L RegCreateKeyExW(H,const W*,D,W*,D,D,void*,H*,D*);
API L RegQueryValueExW(H,const W*,D*,D*,unsigned char*,D*);
API L RegSetValueExW(H,const W*,D,D,const unsigned char*,D);
API L RegDeleteValueW(H,const W*);
API L RegCloseKey(H);
inline H currentUser(){return (H)(LP)-2147483647LL;}
static const W runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const W entry[]=L"DesktopMenace";
// -1 = registry unavailable, 0 = not registered, 1 = registered.
inline int registered(){
    H key=nullptr; L result=RegOpenKeyExW(currentUser(),runKey,0,1,&key);
    if(result==2) return 0;
    if(result!=0) return -1;
    D type=0,bytes=0;result=RegQueryValueExW(key,entry,nullptr,&type,nullptr,&bytes);RegCloseKey(key);
    return result==0?1:result==2?0:-1;
}
inline bool set(bool enable){
    W path[259]={},command[261]={}; unsigned len=0;
    if(enable){len=GetModuleFileNameW(nullptr,path,259);if(!len||len>=259||!quotePath(path,len,command))return false;}
    H key=nullptr;L result=enable?RegCreateKeyExW(currentUser(),runKey,0,nullptr,0,2,nullptr,&key,nullptr):RegOpenKeyExW(currentUser(),runKey,0,2,&key);
    if(result==2&&!enable)return true;
    if(result!=0)return false;
    result=enable?RegSetValueExW(key,entry,0,1,(const unsigned char*)command,(D)((len+3)*sizeof(W))):RegDeleteValueW(key,entry);
    RegCloseKey(key);return result==0||(!enable&&result==2);
}
// A per-account marker independent of the portable INI preserves opt-outs
// across restarts, executable moves and version upgrades. Never rewrite an
// existing Run entry on automatic launch or re-add a removed entry later.
inline int firstLaunch(){
    H key=nullptr;L r=RegCreateKeyExW(currentUser(),L"Software\\DesktopMenace",0,nullptr,0,3,nullptr,&key,nullptr);
    if(r!=0)return -1;
    D type=0,bytes=0;r=RegQueryValueExW(key,L"StartupInitialized",nullptr,&type,nullptr,&bytes);
    if(r==0){RegCloseKey(key);return 0;}
    if(r!=2){RegCloseKey(key);return -1;}
    int prior=registered();if(prior<0){RegCloseKey(key);return -1;}
    // Write marker before attempting registration so denied permissions never
    // cause repeated automatic writes or re-enable an opt-out on next launch.
    unsigned marker=1;r=RegSetValueExW(key,L"StartupInitialized",0,4,(const unsigned char*)&marker,4);RegCloseKey(key);
    if(r!=0)return -1;
    if(prior==1)return 0;
    return set(true)?1:-1;
}
}
