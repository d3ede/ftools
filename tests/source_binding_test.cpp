#include "sources/event_tap.hpp"
#include <windows.h>
#include <cassert>
#include <iostream>

namespace {
struct Context { unsigned calls=0, value=0; void* archive=nullptr; };
#ifdef _MSC_VER
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE __attribute__((noinline))
#endif
void record(void* pointer,unsigned value,void* archive,unsigned role) {
    auto& context=*static_cast<Context*>(pointer);
    ++context.calls;context.value=value+role;context.archive=archive;
}
NOINLINE void __thiscall hit(void* p,unsigned value,void* archive) {record(p,value,archive,0);}
NOINLINE void __thiscall death(void* p,unsigned value,void* archive) {record(p,value,archive,1);}
NOINLINE void __thiscall receipt(void* p,unsigned value,void* archive) {record(p,value,archive,2);}
NOINLINE void __thiscall deserialize(void* p,void* archive) {record(p,0,archive,3);}
NOINLINE void __thiscall money(void* p,unsigned value,void* archive) {record(p,value,archive,4);}
NOINLINE void __thiscall quantity(void* p,unsigned value,void* archive) {record(p,value,archive,5);}
NOINLINE void __thiscall experience(void* p,unsigned value,void* archive) {record(p,value,archive,6);}
NOINLINE void __thiscall itemUpdate(void* p,unsigned value,void* archive) {record(p,value,archive,7);}
}
int main() {
    using namespace ftools::source;
    std::uint32_t noPlayer=0;
    ClientLayout layout;
    layout.base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    layout.player=reinterpret_cast<std::uintptr_t>(&noPlayer);
    layout.handlers={reinterpret_cast<std::uintptr_t>(&hit),reinterpret_cast<std::uintptr_t>(&death),
        reinterpret_cast<std::uintptr_t>(&receipt),reinterpret_cast<std::uintptr_t>(&deserialize),
        reinterpret_cast<std::uintptr_t>(&money),reinterpret_cast<std::uintptr_t>(&quantity),
        reinterpret_cast<std::uintptr_t>(&experience),reinterpret_cast<std::uintptr_t>(&itemUpdate)};
    assert(startEventTap(layout));
    auto invoke=[&]() {
        for(unsigned i=0;i<layout.handlers.size();++i) {
            Context context;
            SetLastError(4321);
            if(i==3) {
                using Method=void (__thiscall*)(void*,void*);
                Method volatile method=reinterpret_cast<Method>(layout.handlers[i]);method(&context,nullptr);
            } else {
                using Method=void (__thiscall*)(void*,unsigned,void*);
                Method volatile method=reinterpret_cast<Method>(layout.handlers[i]);method(&context,19,nullptr);
            }
            assert(context.calls==1 && context.value==(i==3 ? 3 : 19+i) && !context.archive);
            assert(GetLastError()==4321);
        }
    };
    invoke();
    assert(!startEventTap(layout));
    stopEventTap();invoke();
    auto changed=layout;changed.handlers[0]=layout.handlers[1];assert(!startEventTap(changed));
    assert(startEventTap(layout));invoke();stopEventTap();
    std::cout<<"Resolved event targets: eight hooks, thiscall forwarding, last-error preservation, stop/restart and changed-binding rejection passed\n";
}
