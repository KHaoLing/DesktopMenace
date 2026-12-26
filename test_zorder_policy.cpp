#include "zorder_policy.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
int main() {
    using namespace zorder;
    struct W { Kind kind; bool top = false; };
    W desktop{Barrier}, app{Barrier}, task{Barrier,true}, cat{Skip}, otherCat{Skip},
      hidden{Skip}, cloaked{Skip}, zero{Skip}, unknown{Unknown}, worker{Barrier};
    std::vector<W*> stack;
    auto next = [&](W* p) -> W* { auto i=std::find(stack.begin(),stack.end(),p); return i==stack.end() || ++i==stack.end()?nullptr:*i; };
    auto prev = [&](W* p) -> W* { auto i=std::find(stack.begin(),stack.end(),p); return i==stack.end() || i==stack.begin()?nullptr:*--i; };
    auto kind = [](W* p){return p->kind;};
    auto top = [](W* p){return p->top;};
    auto check = [&](){return above(&cat,&desktop,16384,next,kind,top);};
    auto insert = [&](){return insertion(&desktop,16384,prev,kind,top);};
    stack={&task,&app,&cat,&otherCat,&hidden,&cloaked,&zero,&desktop};
    assert(check().ok && insert().ok && insert().window==&app);
    stack={&task,&hidden,&cat,&cloaked,&desktop};
    assert(check().ok && insert().ok && !insert().window);
    stack={&task,&cat,&hidden,&app,&desktop};
    assert(!check().ok && check().window==&app && insert().window==&app);
    stack={&task,&cat,&hidden,&worker,&desktop};
    assert(!check().ok && check().window==&worker && insert().window==&worker);
    stack={&task,&cat,&unknown,&desktop};
    assert(!check().ok && check().window==&unknown && !insert().ok);
    stack={&task,&cat,&hidden,&desktop};
    hidden.kind=Barrier;
    assert(!check().ok && check().window==&hidden);
    hidden.kind=Skip;
    cat.top=true; assert(!check().ok); cat.top=false;
    stack={&task,&desktop,&cat}; assert(!check().ok);
    auto self=[](W* p){return p;};
    assert(!above(&cat,&desktop,16384,self,kind,top).ok);
    assert(!insertion(&desktop,16384,self,kind,top).ok);
    auto cycle=[&](W* p){return p==&hidden?&cloaked:&hidden;};
    assert(!above(&cat,&desktop,16,cycle,kind,top).ok);
    assert(!insertion(&desktop,16,cycle,kind,top).ok);
    std::vector<W> many(3000,W{Skip});
    stack={&task,&app,&cat}; for(auto& w:many)stack.push_back(&w); stack.push_back(&desktop);
    assert(check().ok && insert().ok && insert().window==&app);
    puts("Z-order policy: nonvisual gaps, visible barriers, unknown state, topmost, missing anchor, cycles, 3000 hidden windows passed.");
}
