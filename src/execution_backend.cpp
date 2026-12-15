// SPDX-License-Identifier: MIT

#include "execution_backend.h"
#include "state_archive.h"

namespace Teakra {

Execution::Execution(CoreTiming& core_timing, RegisterState& regs, MemoryInterface& memory)
    : backend(CreateExecutionBackend(core_timing, regs, memory)) {}

Execution::~Execution() = default;

void Execution::Run(u64 cycles) {
    backend->Run(cycles);
}

void Execution::Reset() {
    backend->Reset();
}

void Execution::ClearOverrun() {
    backend->ClearOverrun();
}

void Execution::SignalInterrupt(u32 index, s32 source_delay) {
    backend->SignalInterrupt(index, source_delay);
}

void Execution::SignalVectoredInterrupt(u32 address, bool context_switch, s32 source_delay) {
    backend->SignalVectoredInterrupt(address, context_switch, source_delay);
}

void Execution::Serialize(StateArchive& archive) {
    auto state = backend->CaptureState();
    archive(state.idle, state.interrupt_pending, state.vectored_pending,
            state.vectored_context_switch, state.vectored_address, state.overrun,
            state.requests.pending, state.requests.signalled, state.requests.countdown);
    if (archive.IsLoading())
        backend->RestoreState(state);
}

} // namespace Teakra
