// SPDX-License-Identifier: MIT

#include "execution_backend.h"
#include "interpreter.h"

namespace Teakra {
namespace {

class NativeExecution final : public ExecutionBackend {
public:
    NativeExecution(CoreTiming& core_timing, RegisterState& regs, MemoryInterface& memory)
        : interpreter(core_timing, regs, memory) {}

    void Run(u64 cycles) override {
        interpreter.Run(cycles);
    }

    void Reset() override {
        interpreter.ClearOverrun();
        interpreter.ResetInterruptRequests();
    }

    void ClearOverrun() override {
        interpreter.ClearOverrun();
    }

    void SignalInterrupt(u32 index, s32 source_delay = 0) override {
        interpreter.SignalInterrupt(index, source_delay);
    }

    void SignalVectoredInterrupt(u32 address, bool context_switch,
                                 s32 source_delay = 0) override {
        interpreter.SignalVectoredInterrupt(address, context_switch, source_delay);
    }

    ExecutionState CaptureState() const override {
        return interpreter.CaptureState();
    }

    void RestoreState(const ExecutionState& state) override {
        interpreter.RestoreState(state);
    }

private:
    Interpreter interpreter;
};

} // namespace

std::unique_ptr<ExecutionBackend> CreateExecutionBackend(CoreTiming& core_timing, RegisterState& regs,
                                                       MemoryInterface& memory) {
    return std::make_unique<NativeExecution>(core_timing, regs, memory);
}

} // namespace Teakra
