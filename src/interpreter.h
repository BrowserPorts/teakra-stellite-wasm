#pragma once
#include <atomic>
#include "core_timing.h"
#include "decoder.h"
#include "execution_backend.h"
#include "instruction_semantics.h"
#include "memory_interface.h"

namespace Teakra {

class Interpreter : public InstructionSemantics<MemoryInterface> {
    using Semantics = InstructionSemantics<MemoryInterface>;

public:
    Interpreter(CoreTiming& core_timing, RegisterState& regs, MemoryInterface& mem)
        : Semantics(regs, mem), core_timing(core_timing) {}

    void Run(u64 cycles) {
        idle = false;
        for (u64 i = 0; i < cycles; ++i) {
            if (idle) {
                u64 skipped = core_timing.Skip(cycles - i - 1);
                i += skipped;

                // Skip additional tick so to let components fire interrupts
                if (i < cycles - 1) {
                    ++i;
                    core_timing.Tick();
                }
            }

            for (std::size_t i = 0; i < 3; ++i) {
                if (interrupt_pending[i].exchange(false)) {
                    regs.ip[i] = 1;
                }
            }

            if (vinterrupt_pending.exchange(false)) {
                regs.ipv = 1;
            }

            u16 opcode = mem.ProgramRead((regs.pc++) | (regs.prpage << 18));
            auto& decoder = decoders[opcode];
            u16 expand_value = 0;
            if (decoder.NeedExpansion()) {
                expand_value = mem.ProgramRead((regs.pc++) | (regs.prpage << 18));
            }

            if (regs.rep) {
                if (regs.repc == 0) {
                    regs.rep = false;
                } else {
                    --regs.repc;
                    --regs.pc;
                }
            }

            if (regs.lp && regs.bkrep_stack[regs.bcn - 1].end + 1 == regs.pc) {
                if (regs.bkrep_stack[regs.bcn - 1].lc == 0) {
                    --regs.bcn;
                    regs.lp = regs.bcn != 0;
                } else {
                    --regs.bkrep_stack[regs.bcn - 1].lc;
                    regs.pc = regs.bkrep_stack[regs.bcn - 1].start;
                }
            }

            decoder.call(*this, opcode, expand_value);

            // I am not sure if a single-instruction loop is interruptable and how it is handled,
            // so just disable interrupt for it for now.
            if (regs.ie && !regs.rep) {
                bool interrupt_handled = false;
                for (u32 i = 0; i < regs.im.size(); ++i) {
                    if (regs.im[i] && regs.ip[i]) {
                        regs.ip[i] = 0;
                        regs.ie = 0;
                        PushPC();
                        regs.pc = 0x0006 + i * 8;
                        idle = false;
                        interrupt_handled = true;
                        if (regs.ic[i]) {
                            ContextStore();
                        }
                        break;
                    }
                }
                if (!interrupt_handled && regs.imv && regs.ipv) {
                    regs.ipv = 0;
                    regs.ie = 0;
                    PushPC();
                    regs.pc = vinterrupt_address;
                    idle = false;
                    if (vinterrupt_context_switch) {
                        ContextStore();
                    }
                }
            }

            core_timing.Tick();
        }
    }

    void SignalInterrupt(u32 i) {
        interrupt_pending[i] = true;
    }
    void SignalVectoredInterrupt(u32 address, bool context_switch) {
        vinterrupt_address = address;
        vinterrupt_pending = true;
        vinterrupt_context_switch = context_switch;
    }

    ExecutionState CaptureState() const {
        ExecutionState state;
        state.idle = idle;
        for (std::size_t i = 0; i < interrupt_pending.size(); ++i)
            state.interrupt_pending[i] = interrupt_pending[i].load(std::memory_order_relaxed);
        state.vectored_pending = vinterrupt_pending.load(std::memory_order_relaxed);
        state.vectored_context_switch = vinterrupt_context_switch.load(std::memory_order_relaxed);
        state.vectored_address = vinterrupt_address.load(std::memory_order_relaxed);
        return state;
    }

    void RestoreState(const ExecutionState& state) {
        idle = state.idle;
        for (std::size_t i = 0; i < interrupt_pending.size(); ++i)
            interrupt_pending[i].store(state.interrupt_pending[i], std::memory_order_relaxed);
        vinterrupt_pending.store(state.vectored_pending, std::memory_order_relaxed);
        vinterrupt_context_switch.store(state.vectored_context_switch, std::memory_order_relaxed);
        vinterrupt_address.store(state.vectored_address, std::memory_order_relaxed);
    }

private:
    CoreTiming& core_timing;
    std::array<std::atomic<bool>, 3> interrupt_pending{{false, false, false}};
    std::atomic<bool> vinterrupt_pending{false};
    std::atomic<bool> vinterrupt_context_switch{false};
    std::atomic<u32> vinterrupt_address{0};
    inline static const std::vector<Matcher<Semantics>> decoders = GetDecoderTable<Semantics>();
};

} // namespace Teakra
