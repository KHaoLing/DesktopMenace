#include <cassert>
#include <cwchar>
#include <cstdio>
#include "startup_command.h"
int main(){wchar_t out[261]={};const wchar_t* p=L"C:\\桌面小恶霸\\Desktop Menace.exe";assert(startup::quotePath(p,wcslen(p),out));assert(wcscmp(out,L"\"C:\\桌面小恶霸\\Desktop Menace.exe\"")==0);assert(!startup::quotePath(L"",0,out));assert(!startup::quotePath(L"a\"b",3,out));assert(!startup::quotePath(L"abcd",3,out));wchar_t longpath[260];for(int i=0;i<259;i++)longpath[i]=L'a';longpath[259]=0;assert(!startup::quotePath(longpath,259,out));longpath[258]=0;assert(startup::quotePath(longpath,258,out));assert(wcslen(out)==260);puts("Startup command: Unicode, spaces, quote handling, truncated path and length boundary passed.");}
