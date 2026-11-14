#pragma once
#include <windows.h>
#include <array>
#include <cstddef>

namespace ftools {
// Own a per-object method table without modifying executable method bytes.
// The object must stay alive until restore; this table must outlive forwarding
// calls already in flight. NativeHost pins the module for that purpose.
class PresentationTable {
public:
    bool prepare(void* object,std::size_t count) noexcept {
        if(object_ || !object || !count || count>MethodCapacity) return false;
        SIZE_T copied=0;
        if(!ReadProcessMemory(GetCurrentProcess(),object,&original_,sizeof original_,&copied) || copied!=sizeof original_) return false;
        // The system DX9 implementation calls private virtual slots beyond the
        // public COM interface (SetRenderTarget uses slot 156 on the tested
        // runtime). Preserve a bounded extension and the RTTI prefix too.
        if(!ReadProcessMemory(GetCurrentProcess(),original_-1,table_.data(),sizeof table_,&copied) || copied!=sizeof table_) return false;
        MEMORY_BASIC_INFORMATION info{};
        if(!VirtualQuery(object,&info,sizeof info) || (info.Protect&(PAGE_GUARD|PAGE_NOACCESS)) ||
           !(info.Protect&(PAGE_READWRITE|PAGE_WRITECOPY|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY))) return false;
        object_=reinterpret_cast<void* volatile*>(object); count_=count;
        return true;
    }
    bool replace(std::size_t index,void* method) noexcept {
        if(!object_ || index>=count_ || !method) return false;
        table_[index+1]=method; return true;
    }
    bool install() noexcept {
        return object_ && InterlockedCompareExchangePointer(object_,table_.data()+1,original_)==original_;
    }
    void restore() noexcept {
        if(object_) InterlockedCompareExchangePointer(object_,original_,table_.data()+1);
        object_=nullptr; count_=0;
    }
    void* original(std::size_t index) const noexcept { return original_[index]; }
private:
    static constexpr std::size_t MethodCapacity=512;
    void* volatile* object_=nullptr;
    void** original_=nullptr;
    std::size_t count_=0;
    std::array<void*,MethodCapacity+1> table_{};
};
}
