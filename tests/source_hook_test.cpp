#include "sources/client_source.hpp"
#include <windows.h>
#include <MinHook.h>
#include <cassert>
#include <iostream>

namespace {
using Handler = int (__thiscall*)(void*, unsigned, void*);
Handler trampoline = nullptr;
unsigned captured = 0;
#ifdef _MSC_VER
__declspec(noinline)
#else
__attribute__((noinline))
#endif
int __thiscall method(void* self, unsigned value, void* packet) {
    return static_cast<int>(*static_cast<unsigned*>(self) + value + *static_cast<unsigned*>(packet));
}
int __fastcall tap(void* self, void*, unsigned value, void* packet) {
    ++captured;
    return trampoline(self, value, packet);
}
}
int main() {
    using namespace ftools::source;
    Reader reader;
    assert(reader.connect(0) == Status::ProcessGone);
    assert(reader.connect(GetCurrentProcessId(), Mode::Events) == Status::Unsupported);
    Sample sample; sample.damage = 99;
    assert(reader.poll(sample) == Status::Waiting && sample.damage == 99);
    reader.disconnect();
    assert(MH_Initialize() == MH_OK);
    unsigned owner = 7, packet = 11;
    Handler volatile invoke = &method;
    assert(invoke(&owner, 3, &packet) == 21);
    assert(MH_CreateHook(reinterpret_cast<void*>(&method), reinterpret_cast<void*>(&tap), reinterpret_cast<void**>(&trampoline)) == MH_OK);
    assert(MH_QueueEnableHook(reinterpret_cast<void*>(&method)) == MH_OK && MH_ApplyQueued() == MH_OK);
    assert(invoke(&owner, 3, &packet) == 21 && captured == 1);
    assert(invoke(&owner, 5, &packet) == 23 && captured == 2);
    assert(MH_DisableHook(reinterpret_cast<void*>(&method)) == MH_OK);
    assert(invoke(&owner, 3, &packet) == 21 && captured == 2);
    assert(MH_RemoveHook(reinterpret_cast<void*>(&method)) == MH_OK && MH_Uninitialize() == MH_OK);
    std::cout << "Verified-source rejection, x86 calling convention, original forwarding and hook removal passed\n";
}
