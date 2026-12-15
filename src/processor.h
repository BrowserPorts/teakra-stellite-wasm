#pragma once

#include <memory>
#include "common_types.h"
#include "core_timing.h"

namespace Teakra {

class MemoryInterface;
struct RegisterState;
class StateArchive;

class Processor {
public:
    Processor(CoreTiming& core_timing, MemoryInterface& memory_interface, bool use_jit);
    ~Processor();
    void Reset();
    void ClearOverrun();
    void Run(unsigned cycles);
    void SignalInterrupt(u32 i, s32 source_delay = 0);
    void SignalVectoredInterrupt(u32 address, bool context_switch, s32 source_delay = 0);

    RegisterState& GetRegisterState();
    const RegisterState& GetRegisterState() const;
    void Serialize(StateArchive& archive);

    static bool IsJitSupported();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace Teakra
