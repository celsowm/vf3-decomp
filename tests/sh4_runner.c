#include "sh4_runner.h"

#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define RETURN_ADDRESS 0x0C00FFF0u
#define PR_BIT 0x00080000u
#define SZ_BIT 0x00100000u
#define FR_BIT 0x00200000u
#define DN_BIT 0x00040000u

void sh4_init(sh4_runner *cpu, uint8_t *ram)
{
    memset(cpu, 0, sizeof *cpu);
    cpu->ram = ram;
    cpu->fpscr = 0x00040001u; /* as the game runs: denormals are zero, round to zero */
}

int sh4_load_image(sh4_runner *cpu, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    const size_t room = SH4_RAM_SIZE - (SH4_IMAGE_BASE - SH4_RAM_BASE);
    const size_t got = fread(cpu->ram + (SH4_IMAGE_BASE - SH4_RAM_BASE), 1, room, file);
    fclose(file);
    return got > 0x1000u;
}

static unsigned hook_slot(uint32_t address)
{
    return address >> 1 & (SH4_FILTER - 1u);
}

static void add(sh4_runner *cpu, uint32_t address, sh4_hook run, sh4_watch before,
                sh4_watch after, void *user)
{
    if (cpu->hook_count == SH4_MAX_HOOKS) return;
    const unsigned i = cpu->hook_count++;
    cpu->hooks[i].address = address & 0x1FFFFFFFu;
    cpu->hooks[i].run = run;
    cpu->hooks[i].before = before;
    cpu->hooks[i].after = after;
    cpu->hooks[i].user = user;
    cpu->hook_filter[hook_slot(address)] = 1;
}

void sh4_add_hook(sh4_runner *cpu, uint32_t address, sh4_hook run, void *user)
{
    add(cpu, address, run, NULL, NULL, user);
}

void sh4_add_watch(sh4_runner *cpu, uint32_t address, sh4_watch before, sh4_watch after, void *user)
{
    add(cpu, address, NULL, before, after, user);
}

/* Runs the hooks at this address; returns nonzero when one stood in. */
static int run_hooks(sh4_runner *cpu, uint32_t at)
{
    for (unsigned i = 0; i < cpu->hook_count; ++i) {
        if (cpu->hooks[i].address != at) continue;
        if (cpu->hooks[i].run) {
            if (cpu->hooks[i].run(cpu, cpu->hooks[i].user)) return 1;
            continue;
        }
        if (cpu->hooks[i].before) cpu->hooks[i].before(cpu, cpu->hooks[i].user);
        if (cpu->hooks[i].after && cpu->call_depth < SH4_MAX_CALLS) {
            cpu->calls[cpu->call_depth].back = cpu->pr & 0x1FFFFFFFu;
            cpu->calls[cpu->call_depth].stack = cpu->r[15];
            cpu->calls[cpu->call_depth++].hook = i;
        }
    }
    return 0;
}

static void fail(sh4_runner *cpu, const char *why, uint32_t address)
{
    if (cpu->error) return;
    cpu->error = why;
    cpu->error_pc = cpu->pc;
    cpu->error_address = address;
}

uint8_t *sh4_at(sh4_runner *cpu, uint32_t address)
{
    const uint32_t at = (address & 0x1FFFFFFFu) - SH4_RAM_BASE;
    return at < SH4_RAM_SIZE ? cpu->ram + at : NULL;
}

uint32_t sh4_read(sh4_runner *cpu, uint32_t address, unsigned size)
{
    const uint8_t *p = (address >> 29) >= 7u ? NULL : sh4_at(cpu, address);
    if (!p || (address & (size - 1u))) {
        fail(cpu, p ? "misaligned read" : "read outside RAM", address);
        return 0;
    }
    uint32_t value = 0;
    memcpy(&value, p, size); /* little-endian hosts only, like the port */
    return value;
}

void sh4_write(sh4_runner *cpu, uint32_t address, uint32_t value, unsigned size)
{
    uint8_t *p = (address >> 29) >= 7u ? NULL : sh4_at(cpu, address);
    if (!p || (address & (size - 1u))) {
        fail(cpu, p ? "misaligned write" : "write outside RAM", address);
        return;
    }
    if (cpu->on_write) cpu->on_write(cpu, address, value, size, cpu->write_user);
    memcpy(p, &value, size);
}

/* ---- floating point ------------------------------------------------------ */

static float as_float(uint32_t bits)
{
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

static uint32_t as_bits(float f)
{
    uint32_t bits;
    memcpy(&bits, &f, 4);
    return bits;
}

static float get(const sh4_runner *cpu, unsigned n)
{
    uint32_t bits = cpu->fr[0][n];
    if ((cpu->fpscr & DN_BIT) && !(bits & 0x7F800000u)) bits &= 0x80000000u;
    return as_float(bits);
}

static void put(sh4_runner *cpu, unsigned n, float value)
{
    uint32_t bits = as_bits(value);
    if ((cpu->fpscr & DN_BIT) && !(bits & 0x7F800000u)) bits &= 0x80000000u;
    if ((bits & 0x7FFFFFFFu) > 0x7F800000u) bits = 0x7FBFFFFFu;
    cpu->fr[0][n] = bits;
}

static double get_double(const sh4_runner *cpu, unsigned n)
{
    const uint64_t bits = (uint64_t)cpu->fr[0][n & 14u] << 32 | cpu->fr[0][n | 1u];
    double value;
    memcpy(&value, &bits, 8);
    return value;
}

static void put_double(sh4_runner *cpu, unsigned n, double value)
{
    uint64_t bits;
    memcpy(&bits, &value, 8);
    cpu->fr[0][n & 14u] = (uint32_t)(bits >> 32);
    cpu->fr[0][n | 1u] = (uint32_t)bits;
}

static uint32_t to_int(double value)
{
    if (value != value) return 0x80000000u;
    if (value >= 2147483648.0) return 0x7FFFFFFFu;
    if (value <= -2147483648.0) return 0x80000000u;
    return (uint32_t)(int32_t)value;
}

/* A register pair of a 64-bit move: odd numbers name the other bank. */
static uint32_t *pair(sh4_runner *cpu, unsigned n)
{
    return &cpu->fr[n & 1u][n & 14u];
}

static void load(sh4_runner *cpu, unsigned n, uint32_t address)
{
    if (cpu->fpscr & SZ_BIT) {
        uint32_t *p = pair(cpu, n);
        p[0] = sh4_read(cpu, address, 4);
        p[1] = sh4_read(cpu, address + 4u, 4);
    } else {
        cpu->fr[0][n] = sh4_read(cpu, address, 4);
    }
}

static void store(sh4_runner *cpu, uint32_t address, unsigned n)
{
    if (cpu->fpscr & SZ_BIT) {
        const uint32_t *p = pair(cpu, n);
        sh4_write(cpu, address, p[0], 4);
        sh4_write(cpu, address + 4u, p[1], 4);
    } else {
        sh4_write(cpu, address, cpu->fr[0][n], 4);
    }
}

static void swap_banks(sh4_runner *cpu)
{
    uint32_t keep[16];
    memcpy(keep, cpu->fr[0], sizeof keep);
    memcpy(cpu->fr[0], cpu->fr[1], sizeof keep);
    memcpy(cpu->fr[1], keep, sizeof keep);
}

static void set_fpscr(sh4_runner *cpu, uint32_t value)
{
    if ((value ^ cpu->fpscr) & FR_BIT) swap_banks(cpu);
    cpu->fpscr = value & 0x003FFFFFu;
    fesetround((value & 3u) == 1u ? FE_TOWARDZERO : FE_TONEAREST);
}

static void float_op(sh4_runner *cpu, uint32_t op)
{
    const unsigned n = op >> 8 & 15u, m = op >> 4 & 15u;
    const unsigned width = (cpu->fpscr & SZ_BIT) ? 8u : 4u;
    uint32_t *r = cpu->r;
    const int wide = (cpu->fpscr & PR_BIT) != 0;

    switch (op & 15u) {
    case 0x0:
        if (wide) put_double(cpu, n, get_double(cpu, n) + get_double(cpu, m));
        else put(cpu, n, get(cpu, n) + get(cpu, m));
        return;
    case 0x1:
        if (wide) put_double(cpu, n, get_double(cpu, n) - get_double(cpu, m));
        else put(cpu, n, get(cpu, n) - get(cpu, m));
        return;
    case 0x2:
        if (wide) put_double(cpu, n, get_double(cpu, n) * get_double(cpu, m));
        else put(cpu, n, get(cpu, n) * get(cpu, m));
        return;
    case 0x3:
        if (wide) put_double(cpu, n, get_double(cpu, n) / get_double(cpu, m));
        else put(cpu, n, get(cpu, n) / get(cpu, m));
        return;
    case 0x4:
        cpu->t = wide ? get_double(cpu, n) == get_double(cpu, m) : get(cpu, n) == get(cpu, m);
        return;
    case 0x5:
        cpu->t = wide ? get_double(cpu, n) > get_double(cpu, m) : get(cpu, n) > get(cpu, m);
        return;
    case 0x6: load(cpu, n, r[0] + r[m]); return;
    case 0x7: store(cpu, r[0] + r[n], m); return;
    case 0x8: load(cpu, n, r[m]); return;
    case 0x9: load(cpu, n, r[m]); r[m] += width; return;
    case 0xA: store(cpu, r[n], m); return;
    case 0xB: r[n] -= width; store(cpu, r[n], m); return;
    case 0xC:
        if (cpu->fpscr & SZ_BIT) {
            const uint32_t high = pair(cpu, m)[0], low = pair(cpu, m)[1];
            pair(cpu, n)[0] = high;
            pair(cpu, n)[1] = low;
        } else {
            cpu->fr[0][n] = cpu->fr[0][m];
        }
        return;
    case 0xE: put(cpu, n, fmaf(get(cpu, 0), get(cpu, m), get(cpu, n))); return;
    default: break;
    }
    if ((op & 15u) != 0xDu) {
        fail(cpu, "unknown instruction", op);
        return;
    }
    switch (m) {
    case 0x0: cpu->fr[0][n] = cpu->fpul; return;
    case 0x1: cpu->fpul = cpu->fr[0][n]; return;
    case 0x2:
        if (wide) put_double(cpu, n, (double)(int32_t)cpu->fpul);
        else put(cpu, n, (float)(int32_t)cpu->fpul);
        return;
    case 0x3: cpu->fpul = to_int(wide ? get_double(cpu, n) : (double)get(cpu, n)); return;
    case 0x4: cpu->fr[0][wide ? n & 14u : n] ^= 0x80000000u; return;
    case 0x5: cpu->fr[0][wide ? n & 14u : n] &= 0x7FFFFFFFu; return;
    case 0x6:
        if (wide) put_double(cpu, n, sqrt(get_double(cpu, n)));
        else put(cpu, n, sqrtf(get(cpu, n)));
        return;
    case 0x7: put(cpu, n, (float)(1.0 / sqrt((double)get(cpu, n)))); return;
    case 0x8: cpu->fr[0][n] = 0; return;
    case 0x9: cpu->fr[0][n] = 0x3F800000u; return;
    case 0xA: put_double(cpu, n, (double)as_float(cpu->fpul)); return;
    case 0xB: cpu->fpul = as_bits((float)get_double(cpu, n)); return;
    case 0xE: { /* fipr fvm,fvn */
        const unsigned a = n & 12u, b = (n & 3u) << 2;
        double sum = 0;
        for (unsigned i = 0; i < 4; ++i)
            sum += (double)get(cpu, a + i) * (double)get(cpu, b + i);
        put(cpu, a + 3u, (float)sum);
        return;
    }
    case 0xF:
        if (op == 0xFBFDu) { /* frchg */
            swap_banks(cpu);
            cpu->fpscr ^= FR_BIT;
        } else if (op == 0xF3FDu) { /* fschg */
            cpu->fpscr ^= SZ_BIT;
        } else if ((n & 3u) == 1u) { /* ftrv xmtrx,fvn */
            const unsigned a = n & 12u;
            float in[4], out[4];
            for (unsigned i = 0; i < 4; ++i) in[i] = get(cpu, a + i);
            for (unsigned i = 0; i < 4; ++i) {
                double sum = 0;
                for (unsigned j = 0; j < 4; ++j)
                    sum += (double)as_float(cpu->fr[1][4 * j + i]) * (double)in[j];
                out[i] = (float)sum;
            }
            for (unsigned i = 0; i < 4; ++i) put(cpu, a + i, out[i]);
        } else if (!(n & 1u)) { /* fsca fpul,drn */
            /* volatile: compilers move arithmetic across a change of rounding */
            const int mode = fegetround();
            fesetround(FE_TONEAREST);
            volatile double angle = (double)(cpu->fpul & 0xFFFFu);
            angle = angle * (3.14159265358979323846 / 32768.0);
            volatile float sine = (float)sin(angle), cosine = (float)cos(angle);
            fesetround(mode);
            put(cpu, n, sine);
            put(cpu, n + 1u, cosine);
        } else {
            fail(cpu, "unknown instruction", op);
        }
        return;
    default: fail(cpu, "unknown instruction", op); return;
    }
}

/* ---- integer ------------------------------------------------------------- */

static uint32_t sext8(uint32_t v) { return (uint32_t)(int32_t)(int8_t)v; }
static uint32_t sext16(uint32_t v) { return (uint32_t)(int32_t)(int16_t)v; }

static uint32_t read_signed(sh4_runner *cpu, uint32_t address, unsigned size)
{
    const uint32_t v = sh4_read(cpu, address, size);
    return size == 1u ? sext8(v) : size == 2u ? sext16(v) : v;
}

static uint32_t shift(uint32_t value, uint32_t by, int arithmetic)
{
    if (!(by & 0x80000000u)) return value << (by & 31u);
    const unsigned right = (~by & 31u) + 1u;
    if (right == 32u) return arithmetic ? (uint32_t)((int32_t)value >> 31) : 0u;
    return arithmetic ? (uint32_t)((int32_t)value >> right) : value >> right;
}

static uint32_t sr_word(const sh4_runner *cpu)
{
    return 0x40000000u | cpu->m << 9 | cpu->q << 8 | cpu->s << 1 | cpu->t;
}

static void divide_step(sh4_runner *cpu, unsigned n, unsigned m)
{
    uint32_t *r = cpu->r;
    const uint32_t old_q = cpu->q, divisor = r[m];
    cpu->q = r[n] >> 31;
    r[n] = r[n] << 1 | cpu->t;
    const uint32_t before = r[n];
    uint32_t carry;
    if (old_q == cpu->m) {
        r[n] -= divisor;
        carry = r[n] > before;
    } else {
        r[n] += divisor;
        carry = r[n] < before;
    }
    /* q' = q ^ m ^ carry, t = (q' == m) */
    cpu->q = cpu->q ^ cpu->m ^ carry;
    cpu->t = cpu->q == cpu->m;
}

static void step(sh4_runner *cpu);

static void branch(sh4_runner *cpu, uint32_t target)
{
    cpu->pc += 2u;
    step(cpu); /* the delay slot */
    cpu->pc = target;
}

static void step(sh4_runner *cpu)
{
    const uint32_t pc = cpu->pc;
    const uint32_t op = sh4_read(cpu, pc, 2);
    uint32_t *r = cpu->r;
    const unsigned n = op >> 8 & 15u, m = op >> 4 & 15u, low = op & 15u;
    const uint32_t byte = op & 255u;
    uint32_t v;

    ++cpu->steps;
    switch (op >> 12) {
    case 0x0:
        switch (low) {
        case 0x2:
            switch (m) {
            case 0: r[n] = sr_word(cpu); break;
            case 1: r[n] = cpu->gbr; break;
            default: fail(cpu, "unknown instruction", op); break;
            }
            break;
        case 0x3:
            if (m == 0) { v = pc + 4u + r[n]; cpu->pr = pc + 4u; branch(cpu, v); return; }
            if (m == 2) { v = pc + 4u + r[n]; branch(cpu, v); return; }
            if (m == 8 || m == 9 || m == 10 || m == 11) break; /* pref, ocb* */
            if (m == 12) { sh4_write(cpu, r[n], r[0], 4); break; }
            fail(cpu, "unknown instruction", op);
            break;
        case 0x4: case 0x5: case 0x6: sh4_write(cpu, r[0] + r[n], r[m], 1u << (low - 4u)); break;
        case 0x7: cpu->macl = r[n] * r[m]; break;
        case 0x8:
            if (op == 0x0008u) cpu->t = 0;
            else if (op == 0x0018u) cpu->t = 1;
            else if (op == 0x0028u) cpu->mach = cpu->macl = 0;
            else if (op == 0x0048u) cpu->s = 0;
            else if (op == 0x0058u) cpu->s = 1;
            else fail(cpu, "unknown instruction", op);
            break;
        case 0x9:
            if (op == 0x0009u) break;
            if (op == 0x0019u) { cpu->m = cpu->q = cpu->t = 0; break; }
            if (m == 2) { r[n] = cpu->t; break; }
            fail(cpu, "unknown instruction", op);
            break;
        case 0xA:
            switch (m) {
            case 0: r[n] = cpu->mach; break;
            case 1: r[n] = cpu->macl; break;
            case 2: r[n] = cpu->pr; break;
            case 5: r[n] = cpu->fpul; break;
            case 6: r[n] = cpu->fpscr; break;
            default: fail(cpu, "unknown instruction", op); break;
            }
            break;
        case 0xB:
            if (op == 0x000Bu) { branch(cpu, cpu->pr); return; }
            fail(cpu, "unknown instruction", op);
            break;
        case 0xC: case 0xD: case 0xE: r[n] = read_signed(cpu, r[0] + r[m], 1u << (low - 12u)); break;
        case 0xF: {
            const int64_t a = (int32_t)sh4_read(cpu, r[n], 4);
            r[n] += 4u;
            const int64_t b = (int32_t)sh4_read(cpu, r[m], 4);
            r[m] += 4u;
            const uint64_t sum = ((uint64_t)cpu->mach << 32 | cpu->macl) + (uint64_t)(a * b);
            cpu->mach = (uint32_t)(sum >> 32);
            cpu->macl = (uint32_t)sum;
            break;
        }
        default: fail(cpu, "unknown instruction", op); break;
        }
        break;
    case 0x1: sh4_write(cpu, r[n] + low * 4u, r[m], 4); break;
    case 0x2:
        switch (low) {
        case 0x0: case 0x1: case 0x2: sh4_write(cpu, r[n], r[m], 1u << low); break;
        case 0x4: case 0x5: case 0x6:
            v = r[m];
            r[n] -= 1u << (low - 4u);
            sh4_write(cpu, r[n], v, 1u << (low - 4u));
            break;
        case 0x7: cpu->q = r[n] >> 31; cpu->m = r[m] >> 31; cpu->t = cpu->q ^ cpu->m; break;
        case 0x8: cpu->t = !(r[n] & r[m]); break;
        case 0x9: r[n] &= r[m]; break;
        case 0xA: r[n] ^= r[m]; break;
        case 0xB: r[n] |= r[m]; break;
        case 0xC:
            v = r[n] ^ r[m];
            cpu->t = !(v & 0xFFu) || !(v & 0xFF00u) || !(v & 0xFF0000u) || !(v & 0xFF000000u);
            break;
        case 0xD: r[n] = r[m] << 16 | r[n] >> 16; break;
        case 0xE: cpu->macl = (r[n] & 0xFFFFu) * (r[m] & 0xFFFFu); break;
        case 0xF: cpu->macl = sext16(r[n]) * sext16(r[m]); break;
        default: fail(cpu, "unknown instruction", op); break;
        }
        break;
    case 0x3:
        switch (low) {
        case 0x0: cpu->t = r[n] == r[m]; break;
        case 0x2: cpu->t = r[n] >= r[m]; break;
        case 0x3: cpu->t = (int32_t)r[n] >= (int32_t)r[m]; break;
        case 0x4: divide_step(cpu, n, m); break;
        case 0x5: {
            const uint64_t p = (uint64_t)r[n] * r[m];
            cpu->mach = (uint32_t)(p >> 32);
            cpu->macl = (uint32_t)p;
            break;
        }
        case 0x6: cpu->t = r[n] > r[m]; break;
        case 0x7: cpu->t = (int32_t)r[n] > (int32_t)r[m]; break;
        case 0x8: r[n] -= r[m]; break;
        case 0xA: {
            const uint32_t before = r[n], difference = before - r[m];
            r[n] = difference - cpu->t;
            cpu->t = before < r[m] || difference < cpu->t;
            break;
        }
        case 0xB: {
            const int64_t d = (int64_t)(int32_t)r[n] - (int32_t)r[m];
            r[n] = (uint32_t)d;
            cpu->t = d != (int32_t)d;
            break;
        }
        case 0xC: r[n] += r[m]; break;
        case 0xD: {
            const int64_t p = (int64_t)(int32_t)r[n] * (int32_t)r[m];
            cpu->mach = (uint32_t)((uint64_t)p >> 32);
            cpu->macl = (uint32_t)p;
            break;
        }
        case 0xE: {
            const uint32_t sum = r[n] + r[m], full = sum + cpu->t;
            cpu->t = sum < r[n] || full < sum;
            r[n] = full;
            break;
        }
        case 0xF: {
            const int64_t d = (int64_t)(int32_t)r[n] + (int32_t)r[m];
            r[n] = (uint32_t)d;
            cpu->t = d != (int32_t)d;
            break;
        }
        default: fail(cpu, "unknown instruction", op); break;
        }
        break;
    case 0x4:
        if (low == 0xCu || low == 0xDu) { r[n] = shift(r[n], r[m], low == 0xCu); break; }
        if (low == 0xFu) {
            const int32_t a = (int16_t)sh4_read(cpu, r[n], 2);
            r[n] += 2u;
            const int32_t b = (int16_t)sh4_read(cpu, r[m], 2);
            r[m] += 2u;
            const uint64_t sum = ((uint64_t)cpu->mach << 32 | cpu->macl) + (uint64_t)(int64_t)(a * b);
            cpu->mach = (uint32_t)(sum >> 32);
            cpu->macl = (uint32_t)sum;
            break;
        }
        switch (byte) {
        case 0x00: case 0x20: cpu->t = r[n] >> 31; r[n] <<= 1; break;
        case 0x01: cpu->t = r[n] & 1u; r[n] >>= 1; break;
        case 0x21: cpu->t = r[n] & 1u; r[n] = (uint32_t)((int32_t)r[n] >> 1); break;
        case 0x04: cpu->t = r[n] >> 31; r[n] = r[n] << 1 | cpu->t; break;
        case 0x05: cpu->t = r[n] & 1u; r[n] = r[n] >> 1 | cpu->t << 31; break;
        case 0x24: v = r[n] >> 31; r[n] = r[n] << 1 | cpu->t; cpu->t = v; break;
        case 0x25: v = r[n] & 1u; r[n] = r[n] >> 1 | cpu->t << 31; cpu->t = v; break;
        case 0x08: r[n] <<= 2; break;
        case 0x18: r[n] <<= 8; break;
        case 0x28: r[n] <<= 16; break;
        case 0x09: r[n] >>= 2; break;
        case 0x19: r[n] >>= 8; break;
        case 0x29: r[n] >>= 16; break;
        case 0x10: cpu->t = --r[n] == 0; break;
        case 0x11: cpu->t = (int32_t)r[n] >= 0; break;
        case 0x15: cpu->t = (int32_t)r[n] > 0; break;
        case 0x0B: v = r[n]; cpu->pr = pc + 4u; branch(cpu, v); return;
        case 0x2B: v = r[n]; branch(cpu, v); return;
        case 0x1B: v = sh4_read(cpu, r[n], 1); cpu->t = !v; sh4_write(cpu, r[n], v | 0x80u, 1); break;
        case 0x0A: cpu->mach = r[n]; break;
        case 0x1A: cpu->macl = r[n]; break;
        case 0x2A: cpu->pr = r[n]; break;
        case 0x5A: cpu->fpul = r[n]; break;
        case 0x6A: set_fpscr(cpu, r[n]); break;
        case 0x1E: cpu->gbr = r[n]; break;
        case 0x0E: cpu->t = r[n] & 1u; break;
        case 0x02: r[n] -= 4u; sh4_write(cpu, r[n], cpu->mach, 4); break;
        case 0x12: r[n] -= 4u; sh4_write(cpu, r[n], cpu->macl, 4); break;
        case 0x22: r[n] -= 4u; sh4_write(cpu, r[n], cpu->pr, 4); break;
        case 0x52: r[n] -= 4u; sh4_write(cpu, r[n], cpu->fpul, 4); break;
        case 0x62: r[n] -= 4u; sh4_write(cpu, r[n], cpu->fpscr, 4); break;
        case 0x13: r[n] -= 4u; sh4_write(cpu, r[n], cpu->gbr, 4); break;
        case 0x03: r[n] -= 4u; sh4_write(cpu, r[n], sr_word(cpu), 4); break;
        case 0x06: cpu->mach = sh4_read(cpu, r[n], 4); r[n] += 4u; break;
        case 0x16: cpu->macl = sh4_read(cpu, r[n], 4); r[n] += 4u; break;
        case 0x26: cpu->pr = sh4_read(cpu, r[n], 4); r[n] += 4u; break;
        case 0x56: cpu->fpul = sh4_read(cpu, r[n], 4); r[n] += 4u; break;
        case 0x66: set_fpscr(cpu, sh4_read(cpu, r[n], 4)); r[n] += 4u; break;
        case 0x17: cpu->gbr = sh4_read(cpu, r[n], 4); r[n] += 4u; break;
        case 0x07: cpu->t = sh4_read(cpu, r[n], 4) & 1u; r[n] += 4u; break;
        default: fail(cpu, "unknown instruction", op); break;
        }
        break;
    case 0x5: r[n] = sh4_read(cpu, r[m] + low * 4u, 4); break;
    case 0x6:
        switch (low) {
        case 0x0: case 0x1: case 0x2: r[n] = read_signed(cpu, r[m], 1u << low); break;
        case 0x3: r[n] = r[m]; break;
        case 0x4: case 0x5: case 0x6:
            v = read_signed(cpu, r[m], 1u << (low - 4u));
            if (n != m) r[m] += 1u << (low - 4u);
            r[n] = v;
            break;
        case 0x7: r[n] = ~r[m]; break;
        case 0x8: v = r[m]; r[n] = (v & 0xFFFF0000u) | (v & 255u) << 8 | (v >> 8 & 255u); break;
        case 0x9: v = r[m]; r[n] = v << 16 | v >> 16; break;
        case 0xA: { /* negc */
            const uint32_t d = 0u - r[m], full = d - cpu->t;
            cpu->t = d > 0u || d < full;
            r[n] = full;
            break;
        }
        case 0xB: r[n] = 0u - r[m]; break;
        case 0xC: r[n] = r[m] & 255u; break;
        case 0xD: r[n] = r[m] & 0xFFFFu; break;
        case 0xE: r[n] = sext8(r[m]); break;
        default: r[n] = sext16(r[m]); break;
        }
        break;
    case 0x7: r[n] += sext8(byte); break;
    case 0x8: {
        const uint32_t target = pc + 4u + (sext8(byte) << 1);
        switch (n) {
        case 0x0: sh4_write(cpu, r[m] + low, r[0], 1); break;
        case 0x1: sh4_write(cpu, r[m] + low * 2u, r[0], 2); break;
        case 0x4: r[0] = read_signed(cpu, r[m] + low, 1); break;
        case 0x5: r[0] = read_signed(cpu, r[m] + low * 2u, 2); break;
        case 0x8: cpu->t = r[0] == sext8(byte); break;
        case 0x9: if (cpu->t) { cpu->pc = target; return; } break;
        case 0xB: if (!cpu->t) { cpu->pc = target; return; } break;
        case 0xD: if (cpu->t) { branch(cpu, target); return; } break;
        case 0xF: if (!cpu->t) { branch(cpu, target); return; } break;
        default: fail(cpu, "unknown instruction", op); break;
        }
        break;
    }
    case 0x9: r[n] = read_signed(cpu, pc + 4u + byte * 2u, 2); break;
    case 0xA: case 0xB: {
        uint32_t d = op & 0xFFFu;
        if (d & 0x800u) d |= 0xFFFFF000u;
        if (op >> 12 == 0xBu) cpu->pr = pc + 4u;
        branch(cpu, pc + 4u + (d << 1));
        return;
    }
    case 0xC:
        switch (n) {
        case 0x0: case 0x1: case 0x2: sh4_write(cpu, cpu->gbr + (byte << n), r[0], 1u << n); break;
        case 0x4: case 0x5: case 0x6: r[0] = read_signed(cpu, cpu->gbr + (byte << (n - 4u)), 1u << (n - 4u)); break;
        case 0x7: r[0] = (pc & ~3u) + 4u + byte * 4u; break;
        case 0x8: cpu->t = !(r[0] & byte); break;
        case 0x9: r[0] &= byte; break;
        case 0xA: r[0] ^= byte; break;
        case 0xB: r[0] |= byte; break;
        default: fail(cpu, "unknown instruction", op); break;
        }
        break;
    case 0xD: r[n] = sh4_read(cpu, (pc & ~3u) + 4u + byte * 4u, 4); break;
    case 0xE: r[n] = sext8(byte); break;
    default: float_op(cpu, op); break;
    }
    cpu->pc = pc + 2u;
}

int sh4_call(sh4_runner *cpu, uint32_t address, const uint32_t *args, unsigned count,
             uint64_t budget)
{
    const int mode = fegetround();
    cpu->error = NULL;
    cpu->r[15] = SH4_STACK_TOP;
    for (unsigned i = 0; i < count && i < 4; ++i) cpu->r[4 + i] = args[i];
    cpu->pr = RETURN_ADDRESS;
    cpu->pc = address;
    set_fpscr(cpu, cpu->fpscr);
    cpu->call_depth = 0;
    while (!cpu->error) {
        const uint32_t at = cpu->pc & 0x1FFFFFFFu;
        while (cpu->call_depth && cpu->calls[cpu->call_depth - 1u].back == at &&
               cpu->calls[cpu->call_depth - 1u].stack == cpu->r[15]) {
            const unsigned hook = cpu->calls[--cpu->call_depth].hook;
            cpu->hooks[hook].after(cpu, cpu->hooks[hook].user);
        }
        if (at == RETURN_ADDRESS) break;
        if (!budget--) {
            fail(cpu, "too many steps", cpu->pc);
            break;
        }
        if (cpu->hook_filter[hook_slot(at)] && run_hooks(cpu, at)) cpu->pc = cpu->pr;
        else step(cpu);
    }
    fesetround(mode);
    return cpu->error != NULL;
}
