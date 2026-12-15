#pragma once
#include <atomic>
#include <vector>
#include "core_timing.h"
#include "cycles.h"
#include "decoder.h"
#include "execution_backend.h"
#include "instruction_semantics.h"
#include "interrupt_requests.h"
#include "memory_interface.h"

namespace Teakra {

class Interpreter : public InstructionSemantics<MemoryInterface> {
    using Semantics = InstructionSemantics<MemoryInterface>;

public:
    Interpreter(CoreTiming& core_timing, RegisterState& regs, MemoryInterface& mem)
        : Semantics(regs, mem), core_timing(core_timing) {}

    void Run(u64 cycles) {
        idle = false;
        // Cycles that the previous Run went over are taken from this one.
        s64 remaining = static_cast<s64>(cycles) - overrun;
        while (remaining > 0) {
            requests.Collect();
            // Skipping while a request is on its way would delay its interrupt.
            if (idle && !requests.Any()) {
                u64 skipped = core_timing.Skip(remaining - 1);
                remaining -= skipped;

                // Skip additional tick so to let components fire interrupts
                if (remaining > 1) {
                    --remaining;
                    core_timing.Tick();
                }
                requests.Collect();
            }

            const u32 step_cycles = Step() + mem.TakeMmioAccesses() * Cycles::MmioAccess;
            core_timing.Tick(step_cycles);
            remaining -= step_cycles;

            // Requests raised while this instruction ran start counting after it.
            DeliverRequests(requests.Advance(step_cycles));
            requests.Collect();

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
                    interrupt_handled = true;
                    if (vinterrupt_context_switch) {
                        ContextStore();
                    }
                }
                if (interrupt_handled) {
                    core_timing.Tick(Cycles::InterruptEntry);
                    remaining -= Cycles::InterruptEntry;
                }
            }
        }
        overrun = -remaining;
    }

    void DeliverRequests(u32 arrived) {
        for (u32 i = 0; i < 3; ++i) {
            if (arrived & (1u << i)) {
                regs.ip[i] = 1;
            }
        }
        if (arrived & (1u << InterruptRequests::Vectored)) {
            regs.ipv = 1;
        }
    }

    void ClearOverrun() {
        overrun = 0;
    }

    void ResetInterruptRequests() {
        requests.Reset();
    }

    // Executes one instruction without interrupts or timing. Returns its cycles, not counting MMIO
    // accesses, which MemoryInterface counts.
    u32 Step() {
        instruction_cycles = 0;
        extra_cycles = 0;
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
        return (instruction_cycles ? instruction_cycles : (decoder.NeedExpansion() ? 2 : 1)) +
               extra_cycles;
    }

    void SignalInterrupt(u32 i, s32 source_delay = 0) {
        requests.Signal(i, source_delay);
    }
    void SignalVectoredInterrupt(u32 address, bool context_switch, s32 source_delay = 0) {
        vinterrupt_address = address;
        vinterrupt_context_switch = context_switch;
        requests.Signal(InterruptRequests::Vectored, source_delay);
    }

    ExecutionState CaptureState() const {
        ExecutionState state;
        state.idle = idle;
        state.overrun = overrun;
        state.requests = requests.CaptureState();
        state.vectored_context_switch = vinterrupt_context_switch.load(std::memory_order_relaxed);
        state.vectored_address = vinterrupt_address.load(std::memory_order_relaxed);
        return state;
    }

    void RestoreState(const ExecutionState& state) {
        idle = state.idle;
        overrun = state.overrun;
        requests.RestoreState(state.requests);
        vinterrupt_context_switch.store(state.vectored_context_switch, std::memory_order_relaxed);
        vinterrupt_address.store(state.vectored_address, std::memory_order_relaxed);
    }

private:
    CoreTiming& core_timing;

    InterruptRequests requests;
    std::atomic<bool> vinterrupt_context_switch{false};
    std::atomic<u32> vinterrupt_address{0};
    s64 overrun = 0;
    inline static const std::vector<Matcher<Semantics>> decoders = GetDecoderTable<Semantics>();
};

} // namespace Teakra
