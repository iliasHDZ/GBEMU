#pragma once

#include "common.hpp"
#include <functional>
#include <array>

using MemoryRead = std::function<u8(u16)>;
using MemoryWrite = std::function<void(u16, u8)>;

#define CF 0b00010000
#define HF 0b00100000
#define NF 0b01000000
#define ZF 0b10000000

#define INT_VBLANK 0
#define INT_LCD    1
#define INT_TIMER  2
#define INT_SERIAL 3
#define INT_JOYPAD 4

class Z80 {
public:
    inline Z80(MemoryRead read, MemoryWrite write)
        : readRaw(read), writeRaw(write)
    {
        init();
    }

    void init();

    inline void cycle() {
        run();
    }

    void run();

    inline void interrupt(u8 bit) {
        if (bit > 4) return;
        ifReg |= 1 << bit;
    }

private:
    inline u8& rs(u8 v) {
        switch (v) {
        case 0: return b;
        case 1: return c;
        case 2: return d;
        case 3: return e;
        case 4: return h;
        case 5: return l;
        default:
        case 7: return a;
        }
    }

    inline u16& pp(u8 v) {
        switch (v) {
        default:
        case 0: return bc;
        case 1: return de;
        case 2: return hl;
        case 3: return sp;
        }
    }

    inline u16& qq(u8 v) {
        switch (v) {
        default:
        case 0: return bc;
        case 1: return de;
        case 2: return hl;
        case 3: return af;
        }
    }

    inline std::string strN8(bool mem = false) {
        auto ret = "$" + (mem ? hex16(insOp + 0xff00) : hex8(insOp));
        if (mem) ret = "[" + ret + "]";
        return ret;
    }
    
    inline std::string strN16(bool mem = false) {
        auto ret = "$" + hex16(insOp);
        if (mem) ret = "[" + ret + "]";
        return ret;
    }

    inline std::string strE8() {
        return "$" + hex8(insOp, true);
    }

    inline std::string strCond() {
        u8 cc = (ins >> 3) & 0b11;
        static const char* conds[] = {"nz", "z", "nc", "c"};
        return conds[cc];
    }

    inline u8 readRS(u8 offset) {
        u8 op = (ins >> offset) & 0b111;
        if (op == 0b110) return read(hl);
        return rs(op);
    }

    inline void writeRS(u8 offset, u8 value) {
        u8 op = (ins >> offset) & 0b111;
        if (op == 0b110) write(hl, value);
        else rs(op) = value;
    }

    inline u16& insPP(u8 offset) {
        return pp((ins >> offset) & 0b11);
    }

    inline u16& insQQ(u8 offset) {
        return qq((ins >> offset) & 0b11);
    }

    inline std::string strRS(u8 offset) {
        static const char* names[] = {"b", "c", "d", "e", "h", "l", "[hl]", "a"};
        return names[(ins >> offset) & 0b111];
    }

    inline std::string strPP(u8 offset) {
        static const char* names[] = {"bc", "de", "hl", "sp"};
        return names[(ins >> offset) & 0b11];
    }

    inline std::string strQQ(u8 offset) {
        static const char* names[] = {"bc", "de", "hl", "af"};
        return names[(ins >> offset) & 0b11];
    }

    inline u16 read16(u16 addr) {
        return read(addr) | (read(addr + 1) << 8);
    }

    inline void write16(u16 addr, u16 value) {
        write(addr, value & 0xff);
        write(addr + 1, (value >> 8) & 0xff);
    }

    inline u8 readIns() {
        insOp = read(pc++);
        return insOp;
    }

    inline u16 readIns16() {
        insOp = read16(pc);
        pc += 2;
        return insOp;
    }

    void checkInterruptsAndHandle();
    
    void execute();

    void invalidOpcode(u8 opcode);

    void executeCBIns();

    inline void push(u16 value) {
        sp -= 2;
        write16(sp, value);
    }

    inline u16 pop() {
        u16 value = read16(sp);
        sp += 2;
        return value;
    }

    inline bool matchIns(u8 a, u8 o) {
        return ((ins & a) == o);
    }

    inline void setFlag(u8 flag, bool value = true) {
        if (value)
            f |= flag;
        else
            f &= ~flag;
    }

    inline bool getFlag(u8 flag) {
        return (f & flag) != 0;
    }

    inline u16 add(u16 a, u16 b, bool zero = true, bool carry = true) {
        u16 res = a + b;

        setFlag(HF, ((a & 0xf) + (b & 0xf)) >> 4);
        setFlag(NF, false);
        if (zero) setFlag(ZF, (res & 0xff) == 0);
        if (carry) setFlag(CF, ((a & 0xff) + (b & 0xff)) >> 8);

        return res;
    }

    inline u16 sub(u8 a, u8 b, bool borrow = true) {
        u16 res = a - b;

        setFlag(HF, (a & 0xf) < (b & 0xf));
        setFlag(NF, true);
        setFlag(ZF, (res & 0xff) == 0);
        if (borrow) setFlag(CF, a < b);

        return res;
    }

    inline void rl(u8& value) {
        u8 newCF = value >> 7;
        value = (value << 1) | (u8)getFlag(CF);
        setFlag(CF, newCF);
    }

    inline void rlc(u8& value) {
        value = (value << 1) | (value >> 7);
        setFlag(CF, value & 1);
    }

    inline void rr(u8& value) {
        u8 newCF = value & 1;
        value = (value >> 1) | ((u8)getFlag(CF) << 7);
        setFlag(CF, newCF);
    }

    inline void rrc(u8& value) {
        value = (value >> 1) | (value << 7);
        setFlag(CF, value >> 7);
    }

    inline void rot(u8 op, u8& value, bool zero) {
        switch (op) {
        case 0b00: rlc(value); break;
        case 0b01: rrc(value); break;
        case 0b10: rl(value); break;
        case 0b11: rr(value); break;
        }
        setFlag(NF, 0);
        setFlag(HF, 0);
        if (zero) setFlag(ZF, value == 0);
    }

    inline void clearAllFlags() {
        f &= 0xf;
    }

    inline bool isConditionTrue() {
        u8 cc = (ins >> 3) & 0b11;
        bool cond = (cc & 2) ? getFlag(CF) : getFlag(ZF);
        if ((cc & 1) == 0) cond = !cond;
        return cond;
    }

    inline u8 read(u16 addr) {
        if (addr < 0x100 && isBootROMMapped) return bootROM[addr];
        if (addr == 0xffff) return ieReg;
        if (addr == 0xff0f) return ifReg;
        u8 ret = readRaw(addr);
        return ret;
    }

    inline void write(u16 addr, u8 value) {
        if (addr < 0x100 && isBootROMMapped) bootROM[addr] = value;
        else if (addr == 0xff50) { isBootROMMapped = false; }
        else if (addr == 0xffff) ieReg = value;
        else if (addr == 0xff0f) ifReg = value;
        else writeRaw(addr, value);
    }

    inline void str(std::string name, std::string op1 = "", std::string op2 = "") {
        if (op1 != "") {
            name += " " + op1;
            if (op2 != "")
                name += ", " + op2;
        }
        lastInsName = std::format("{}: {} ", hex16(insAddr), name);
    }

public:
    inline void reset() {
        halted = stopped = shouldOutputInsName = false;
        isBootROMMapped = true;
        af = bc = de = hl = sp = pc = ieReg = ifReg = 0;
        ei = ime = false;
    }

public:
    MemoryRead readRaw;
    MemoryWrite writeRaw;

    bool halted  = false;
    bool stopped = false;

    bool shouldOutputInsName = false;
    std::string lastInsName;

    u8 ins;
    u16 insOp;

    bool isBootROMMapped = true;
    u8 bootROM[256];

    union {
        struct {
            u8 f, a;
        };
        u16 af;
    };
    union {
        struct {
            u8 c, b;
        };
        u16 bc;
    };
    union {
        struct {
            u8 e, d;
        };
        u16 de;
    };
    union {
        struct {
            u8 l, h;
        };
        u16 hl;
    };
    u16 sp;
    u16 pc;

    std::array<u16, 512> insAddrArray;

    u16 insAddr;

    bool ei = false;
    bool ime = false;

    u8 ieReg = 0;
    u8 ifReg = 0;

    friend class GameBoy;
};