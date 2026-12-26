#pragma once
namespace startup {
// The Run key accepts at most 260 characters, including the command quotes.
// Return false rather than silently truncating a command or an executable path.
inline bool quotePath(const wchar_t* path, unsigned len, wchar_t (&out)[261]) {
    if (!len || len > 258 || path[len] != 0) return false;
    for (unsigned i=0;i<len;i++) if (!path[i] || path[i]==L'"') return false;
    out[0]=L'"';
    for (unsigned i=0;i<len;i++) out[i+1]=path[i];
    out[len+1]=L'"'; out[len+2]=0;
    return true;
}
}
