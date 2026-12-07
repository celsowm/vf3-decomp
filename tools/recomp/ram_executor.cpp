#include "ram_executor.h"

#include <algorithm>
#include <cstring>

#include "dream/runtime/devinterp/interpreter.h"
#include "dream/runtime/sh4/abi.h"
#include "dream/runtime/sh4/ops.h"

namespace {
struct BusFault {
    uint32_t address;
    unsigned width;
    vf3_ram_operation operation;
};
struct Unsupported {};

class BorrowedBus final : public dream::Memory {
public:
    explicit BorrowedBus(const vf3_ram_bus& bus) : bus_(bus) {}

    uint8_t read8(uint32_t a) override { return static_cast<uint8_t>(read(a, 1)); }
    uint16_t read16(uint32_t a) override { return static_cast<uint16_t>(read(a, 2)); }
    uint32_t read32(uint32_t a) override { return static_cast<uint32_t>(read(a, 4)); }
    uint64_t read64(uint32_t a) override { return read(a, 8); }
    void write8(uint32_t a, uint8_t v) override { write(a, 1, v); }
    void write16(uint32_t a, uint16_t v) override { write(a, 2, v); }
    void write32(uint32_t a, uint32_t v) override { write(a, 4, v); }
    void write64(uint32_t a, uint64_t v) override { write(a, 8, v); }
    void sq_write32(uint32_t a, uint32_t v) override {
        if (!bus_.sq_write || !bus_.sq_write(bus_.context, a, v))
            throw BusFault{a, 4, VF3_RAM_SQ_WRITE};
    }
    void sq_flush(uint32_t a) override {
        if (!bus_.sq_flush || !bus_.sq_flush(bus_.context, a))
            throw BusFault{a, 32, VF3_RAM_SQ_FLUSH};
    }

private:
    const vf3_ram_bus& bus_;
    uint64_t read(uint32_t a, unsigned width) {
        uint64_t value = 0;
        if (!bus_.read(bus_.context, a, width, &value)) throw BusFault{a, width, VF3_RAM_READ};
        return value;
    }
    void write(uint32_t a, unsigned width, uint64_t value) {
        if (!bus_.write(bus_.context, a, width, value)) throw BusFault{a, width, VF3_RAM_WRITE};
    }
};

class ExecutorHooks final : public dream::sh4::Hooks {
public:
    explicit ExecutorHooks(bool stop_at_rte) : stop_at_rte_(stop_at_rte) {
        dream::sh4::set_hooks(this);
    }
    ~ExecutorHooks() override { dream::sh4::set_hooks(nullptr); }
    void on_poll(dream::sh4::Ctx& c, dream::Memory&) override { c.next_event = UINT64_MAX; }
    void on_trapa(dream::sh4::Ctx&, dream::Memory&, uint32_t) override { throw Unsupported{}; }
    void on_rte(dream::sh4::Ctx&, dream::Memory&) override {}
    void on_untranslated(dream::sh4::Ctx&, dream::Memory&, uint32_t) override { throw Unsupported{}; }
    bool in_exception_frame() const noexcept override { return stop_at_rte_; }

private:
    bool stop_at_rte_;
};

// Copy by field so the C interface is independent of the runtime's layout.
template<class A, class B>
void copy_guest_words(A& to, const B& from)
{
    static_assert(sizeof to.fr == sizeof from.fr && sizeof to.xf == sizeof from.xf);
    std::copy_n(from.r, 16, to.r);
    std::memcpy(to.fr, from.fr, sizeof to.fr);
    std::memcpy(to.xf, from.xf, sizeof to.xf);
    to.pc = from.pc; to.pr = from.pr; to.gbr = from.gbr; to.vbr = from.vbr;
    to.ssr = from.ssr; to.spc = from.spc; to.sgr = from.sgr; to.dbr = from.dbr;
    to.mach = from.mach; to.macl = from.macl; to.fpul = from.fpul; to.fpscr = from.fpscr;
    to.cycles = from.cycles;
}
}  // namespace

vf3_ram_stop vf3_ram_execute(vf3_ram_cpu *cpu, const vf3_ram_bus *bus,
                             uint32_t return_pc, uint64_t instruction_limit,
                             int exception_frame, vf3_ram_report *report)
{
    if (!report) return VF3_RAM_BAD_ARGUMENT;
    *report = {};
    if (!cpu || !bus || !bus->read || !bus->write || !instruction_limit)
        return VF3_RAM_BAD_ARGUMENT;
    if (dream::sh4::hooks()) return VF3_RAM_RUNTIME_BUSY;

    dream::sh4::Ctx ctx{};
    copy_guest_words(ctx, *cpu);
    std::copy_n(cpu->bank, 8, ctx.r_bank);
    ctx.sr = cpu->sr;
    ctx.t = cpu->sr & dream::sh4::SR_T;
    ExecutorHooks hooks(exception_frame != 0);
    BorrowedBus memory(*bus);
    dream::devinterp::Options options;
    options.call_translated = false;
    options.max_instructions = instruction_limit;
    dream::devinterp::Stats stats;
    vf3_ram_stop result;
    try {
        const auto stop = dream::devinterp::run(ctx, memory, return_pc, options, &stats);
        if (stop == dream::devinterp::Stop::Returned) {
            ctx.pc = return_pc;
            result = VF3_RAM_RETURNED;
        } else if (stop == dream::devinterp::Stop::Rte) {
            result = VF3_RAM_RTE;
        } else {
            result = VF3_RAM_LIMIT;
        }
    } catch (const BusFault& fault) {
        report->fault_address = fault.address;
        report->fault_width = fault.width;
        report->fault_operation = fault.operation;
        result = VF3_RAM_BUS_FAULT;
    } catch (...) {
        result = VF3_RAM_CPU_FAULT;
    }
    copy_guest_words(*cpu, ctx);
    std::copy_n(ctx.r_bank, 8, cpu->bank);
    cpu->sr = dream::sh4::read_sr(ctx);
    report->instructions = stats.instructions;
    return result;
}
