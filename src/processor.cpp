#include "execution_backend.h"
#include "processor.h"
#include "register.h"
#include "state_archive.h"

namespace Teakra {

struct Processor::Impl {
    Impl(CoreTiming& core_timing, MemoryInterface& memory_interface)
        : core_timing(core_timing), execution(core_timing, regs, memory_interface) {}
    CoreTiming& core_timing;
    RegisterState regs;
    Execution execution;
};

Processor::Processor(CoreTiming& core_timing, MemoryInterface& memory_interface)
    : impl(new Impl(core_timing, memory_interface)) {}
Processor::~Processor() = default;

void Processor::Reset() {
    impl->regs = RegisterState();
}

void Processor::Run(unsigned cycles) {
    impl->execution.Run(cycles);
}

void Processor::SignalInterrupt(u32 i) {
    impl->execution.SignalInterrupt(i);
}
void Processor::SignalVectoredInterrupt(u32 address, bool context_switch) {
    impl->execution.SignalVectoredInterrupt(address, context_switch);
}

Teakra::RegisterState& Processor::GetRegisterState() {
    return impl->regs;
}

const Teakra::RegisterState& Processor::GetRegisterState() const {
    return impl->regs;
}

void Processor::Serialize(StateArchive& archive) {
    archive(impl->regs);
    impl->execution.Serialize(archive);
}

} // namespace Teakra
