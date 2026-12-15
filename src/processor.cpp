#include "execution_backend.h"
#include "processor.h"
#include "register.h"
#include "state_archive.h"
#ifdef TEAKRA_ENABLE_JIT
#include <xbyak/xbyak_util.h>
#include "interpreter.h"
#include "jit_x64.h"
#endif

namespace Teakra {

struct Processor::Impl {
    Impl(CoreTiming& core_timing, MemoryInterface& memory_interface, bool use_jit)
        : core_timing(core_timing), execution(core_timing, regs, memory_interface) {
#ifdef TEAKRA_ENABLE_JIT
        if (use_jit && IsJitSupported()) {
            jit_interpreter = std::make_unique<Interpreter>(core_timing, regs, memory_interface);
            jit = std::make_unique<EmitX64>(core_timing, memory_interface, *jit_interpreter, regs);
        }
#else
        (void)use_jit;
#endif
    }
    CoreTiming& core_timing;
    RegisterState regs;
    Execution execution;
#ifdef TEAKRA_ENABLE_JIT
    std::unique_ptr<Interpreter> jit_interpreter;
    std::unique_ptr<EmitX64> jit;
#endif
};

Processor::Processor(CoreTiming& core_timing, MemoryInterface& memory_interface, bool use_jit)
    : impl(new Impl(core_timing, memory_interface, use_jit)) {}
Processor::~Processor() = default;

void Processor::Reset() {
    impl->regs = RegisterState();
    impl->execution.Reset();
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        impl->jit_interpreter->ClearOverrun();
        impl->jit_interpreter->ResetInterruptRequests();
        impl->jit->Reset();
    }
#endif
}

void Processor::ClearOverrun() {
    impl->execution.ClearOverrun();
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        impl->jit_interpreter->ClearOverrun();
        impl->jit->ClearOverrun();
    }
#endif
}

void Processor::Run(unsigned cycles) {
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        impl->jit->Run(cycles);
        return;
    }
#endif
    impl->execution.Run(cycles);
}

void Processor::SignalInterrupt(u32 i, s32 source_delay) {
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        impl->jit->SignalInterrupt(i, source_delay);
        return;
    }
#endif
    impl->execution.SignalInterrupt(i, source_delay);
}

void Processor::SignalVectoredInterrupt(u32 address, bool context_switch, s32 source_delay) {
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        impl->jit->SignalVectoredInterrupt(address, context_switch, source_delay);
        return;
    }
#endif
    impl->execution.SignalVectoredInterrupt(address, context_switch, source_delay);
}

Teakra::RegisterState& Processor::GetRegisterState() {
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        // The JIT keeps its own register layout. Its state is copied here and loaded back before
        // the next Run, so changes made through the reference are kept.
        impl->jit->SaveState();
    }
#endif
    return impl->regs;
}

const Teakra::RegisterState& Processor::GetRegisterState() const {
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        impl->jit->SaveState();
    }
#endif
    return impl->regs;
}

void Processor::Serialize(StateArchive& archive) {
#ifdef TEAKRA_ENABLE_JIT
    if (impl->jit) {
        impl->jit->SaveState();
    }
#endif
    archive(impl->regs);
    impl->execution.Serialize(archive);
}

bool Processor::IsJitSupported() {
#ifdef TEAKRA_ENABLE_JIT
    static const bool supported = [] {
        const Xbyak::util::Cpu cpu;
        return cpu.has(Xbyak::util::Cpu::tBMI2) && cpu.has(Xbyak::util::Cpu::tLZCNT);
    }();
    return supported;
#else
    return false;
#endif
}

} // namespace Teakra
