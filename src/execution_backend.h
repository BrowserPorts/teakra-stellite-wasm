#pragma once
// SPDX-License-Identifier: MIT

#include <array>
#include <memory>
#include "common_types.h"
#include "instruction_exception.h"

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
};

class ExecutionBackend {
public:
    virtual ~ExecutionBackend() = default;
    virtual void Run(u64 cycles) = 0;
    virtual void SignalInterrupt(u32 index) = 0;
    virtual void SignalVectoredInterrupt(u32 address, bool context_switch) = 0;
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
    void SignalInterrupt(u32 index);
    void SignalVectoredInterrupt(u32 address, bool context_switch);
    void Serialize(StateArchive& archive);

private:
    std::unique_ptr<ExecutionBackend> backend;
};

} // namespace Teakra
