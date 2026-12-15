#pragma once
// SPDX-License-Identifier: MIT

#include <array>
#include <memory>
#include "common_types.h"
#include "instruction_exception.h"
#include "interrupt_requests.h"

namespace Teakra {

class CoreTiming;
class MemoryInterface;
struct RegisterState;
class StateArchive;

struct ExecutionState {
    bool idle = false;
    std::array<bool, 3> interrupt_pending{};
    bool vectored_pending = false;
    bool vectored_context_switch = false;
    u32 vectored_address = 0;
    s64 overrun = 0;
    InterruptRequests::Snapshot requests{};
};

class ExecutionBackend {
public:
    virtual ~ExecutionBackend() = default;
    virtual void Run(u64 cycles) = 0;
    virtual void Reset() {}
    virtual void ClearOverrun() {}
    virtual void SignalInterrupt(u32 index, s32 source_delay = 0) = 0;
    virtual void SignalVectoredInterrupt(u32 address, bool context_switch,
                                         s32 source_delay = 0) = 0;
    virtual ExecutionState CaptureState() const = 0;
    virtual void RestoreState(const ExecutionState& state) = 0;
};

// Exactly one backend factory is linked into an executable.
std::unique_ptr<ExecutionBackend> CreateExecutionBackend(CoreTiming& core_timing, RegisterState& regs,
                                                       MemoryInterface& memory);

class Execution {
public:
    Execution(CoreTiming& core_timing, RegisterState& regs, MemoryInterface& memory);
    ~Execution();
    void Run(u64 cycles);
    void Reset();
    void ClearOverrun();
    void SignalInterrupt(u32 index, s32 source_delay = 0);
    void SignalVectoredInterrupt(u32 address, bool context_switch, s32 source_delay = 0);
    void Serialize(StateArchive& archive);

private:
    std::unique_ptr<ExecutionBackend> backend;
};

} // namespace Teakra
