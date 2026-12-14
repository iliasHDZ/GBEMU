#include "Z80.hpp"

#define MATCH_BITS(V, A, O) (((V) & (A)) == (O))

#define Z80_STR(...) \
    do { \
        if (shouldOutputInsName) str(__VA_ARGS__); \
    } while (0);
//#define Z80_STR(...)

void Z80::init() {
    std::optional<std::vector<u8>> data = readFile("boot.bin");
    if (!data || data.value().size() != 256) {
        pc = 0x100;
        isBootROMMapped = false;
        std::print("Not using boot ROM\n");
        return;
    }

    pc = 0x0;
    isBootROMMapped = true;
    std::memcpy(bootROM, data.value().data(), 256);
    std::print("Using boot ROM\n");
}

void Z80::run() {
    if (ei) {
        ime = true;
        ei = false;
    }

    if (stopped)
        return;

    checkInterruptsAndHandle();

    if (halted)
        return;

    insAddr = pc;
    ins = readIns();
    execute();
}

void Z80::checkInterruptsAndHandle() {
    if (!ime) return;

    u8 interrupt = (ieReg & ifReg) & 0x1f;
    if (!interrupt)
        return;

    u8 intNumber = 0;
    while (!(interrupt & (1 << intNumber)) && intNumber < 4)
        intNumber++;

    ifReg &= ~(1 << intNumber);
    ime = false;

    push(pc);
    pc = (intNumber << 3) + 0x40;
    halted = false;
}

static const char* r16memNames[] = {"[bc]", "[de]", "[hl+]", "[hl-]"};

void Z80::execute() {
    if (ins == 0b01110110) { // halt
        Z80_STR("halt");
        halted = true;
    } else if (ins >> 6 == 0b01) { // ld r, s
        writeRS(3, readRS(0));
        Z80_STR("ld", strRS(3), strRS(0));
    } else if (matchIns(0b11000111, 0b00000110)) { // ld r, n
        writeRS(3, readIns());
        Z80_STR("ld", strRS(3), strN8());
    } else if (matchIns(0b11000111, 0b00000010)) { // ld a <-> m
        u16 addr;
        u8 mem = (ins >> 4) & 0b11;
        switch (mem) {
        case 0b00: addr = bc; break;
        case 0b01: addr = de; break;
        case 0b10: addr = hl++; break;
        case 0b11: addr = hl--; break;
        }
        auto memName = r16memNames[mem];
        if ((ins >> 3) & 1) {
            Z80_STR("ld", "a", memName);
            a = read(addr);
        } else {
            Z80_STR("ld", memName, "a");
            write(addr, a);
        }
    } else if (ins == 0b11101010) { // ld (nn), a
        write(readIns16(), a);
        Z80_STR("ld", strN16(true), "a");
    } else if (ins == 0b11111010) { // ld a, (nn)
        a = read(readIns16());
        Z80_STR("ld", "a", strN16(true));
    } else if (ins == 0b11100000) { // ld (n), a
        write(readIns() + 0xff00, a);
        Z80_STR("ld", strN8(true), "a");
    } else if (ins == 0b11110000) { // ld a, (n)
        a = read(readIns() + 0xff00);
        Z80_STR("ld", "a", strN8(true));
    } else if (ins == 0b11100010) { // ld (c), a
        Z80_STR("ld", "[c]", "a");
        write(c + 0xff00, a);
    } else if (ins == 0b11110010) { // ld a, (c)
        Z80_STR("ld", "a", "[c]");
        a = read(c + 0xff00);
    } else if (matchIns(0b11001111, 0b00000001)) { // ld pp, nn
        insPP(4) = readIns16();
        Z80_STR("ld", strPP(4), strN16());
    } else if (ins == 0b00001000) { // ld (nn), sp
        write16(readIns16(), sp);
        Z80_STR("ld", strN16(), strPP(4));
    } else if (ins == 0b11111001) { // ld sp, hl
        Z80_STR("ld", "sp", "hl");
        sp = hl;
    } else if (matchIns(0b11001111, 0b11000001)) { // pop qq
        Z80_STR("pop", strQQ(4));
        insQQ(4) = pop();
    } else if (matchIns(0b11001111, 0b11000101)) { // push qq
        Z80_STR("push", strQQ(4));
        push(insQQ(4));
    } else if (matchIns(0b11001111, 0b00000011)) { // inc pp
        Z80_STR("inc", strPP(4));
        insPP(4)++;
    } else if (matchIns(0b11001111, 0b00001011)) { // dec pp
        Z80_STR("dec", strPP(4));
        insPP(4)--;
    } else if (matchIns(0b11001111, 0b00001001)) { // add hl, pp
        Z80_STR("add", "hl", strPP(4));
        hl = add(hl, insPP(4), false);
    } else if (ins == 0b11101000) { // add sp, e8
        sp = add(sp, (i16)(i8)readIns(), false);
        Z80_STR("add", "sp", strE8());
        setFlag(ZF, 0);
    } else if (ins == 0b11111000) { // ldhl sp, e8
        hl = add(sp, (i16)(i8)readIns(), false);
        Z80_STR("ldhl", "sp", strE8());
        setFlag(ZF, 0);
    } else if (matchIns(0b11000110, 0b00000100)) { // inc/dec a, r
        u8 value = readRS(3);
        Z80_STR((ins & 1) ? "dec" : "inc", strRS(3));
        if (ins & 1)
            value = sub(value, 1, false);
        else
            value = add(value, 1, true, false);
        writeRS(3, value);
    } else if (ins == 0b00101111) { // cpl
        Z80_STR("cpl");
        a = ~a;
        setFlag(NF, 1);
        setFlag(HF, 1);
    } else if (ins == 0b00100111) { // daa
        Z80_STR("daa");
        u8 adj = 0;
        if (getFlag(NF)) {
            if (getFlag(HF)) adj = 0x6;
            if (getFlag(CF)) adj = 0x60;
            a -= adj;
        } else {
            if (getFlag(HF) || (a & 0xf) > 9) adj = 0x6;
            if (getFlag(CF) || a > 0x99)      adj = 0x60;
            a += adj;
        }
        setFlag(ZF, a == 0);
        setFlag(HF, 0);
        setFlag(CF, getFlag(CF) || a > 0x99);
    } else if (ins == 0b00010000) { // stop n8
        Z80_STR("stop");
        stopped = readIns() == 0;
    } else if (ins == 0b00000000) { // nop
        Z80_STR("nop");
        // NOP //
    } else if (ins == 0x37) { // scf
        Z80_STR("scf");
        setFlag(NF, 0);
        setFlag(HF, 0);
        setFlag(CF, 1);
    } else if (ins == 0x3f) { // ccf
        Z80_STR("ccf");
        setFlag(NF, 0);
        setFlag(HF, getFlag(CF));
        setFlag(CF, !getFlag(CF));
    } else if (ins == 0b00011000) { // jr e8
        pc += (i16)(i8)readIns();
        Z80_STR("jr", strE8());
    } else if (matchIns(0b11100111, 0b00100000)) { // jr cc, e8
        auto offset = (i16)(i8)readIns();
        Z80_STR("jr", strCond(), strE8());
        if (isConditionTrue())
            pc += offset;
    } else if (matchIns(0b11100111, 0b00000111)) { // rlca/rrca/rla/rra
        u8 op = (ins >> 3) & 0b11;
        static const char* ops[] = {"rlca", "rrca", "rla", "rra"};
        Z80_STR(ops[op]);
        rot(op, a, false);
    } else if (ins & 0x80) {
        bool bit6 = ins & 0x40;
        bool isN8 = bit6 && (ins & 0b111) == 0b110;
        if (!bit6 || isN8) {
            u8 value = isN8 ? readIns() : readRS(0);
            std::string op2 = isN8 ? strN8() : strRS(0);
            if (ins & 0x20) { // and/xor/or/cp a, r/n8
                u8 op = (ins >> 3) & 0b11;
                static const char* ops[] = {"and", "xor", "or", "cp"};
                Z80_STR(ops[op], "a", op2);

                clearAllFlags();
                switch (op) {
                case 0b00: a &= value; setFlag(HF); break;
                case 0b01: a ^= value; break;
                case 0b10: a |= value; break;
                case 0b11: sub(a, value); break;
                }
                if (op != 0b11) setFlag(ZF, a == 0);
            } else { // add/sub a, r/n8
                static const char* ops[] = {"add", "adc", "sub", "sbc"};
                Z80_STR(ops[(ins >> 3) & 0b11], "a", op2);

                if ((ins & 0x8) && getFlag(CF))
                    value++;
                if (ins & 0b10000)
                    a = sub(a, value);
                else
                    a = add(a, value);
            }
        } else if (ins == 0xCB) {
            ins = readIns();
            executeCBIns();
        } else if (matchIns(0b11000111, 0b11000111)) { // rst vec
            Z80_STR("rst", "$" + hex8(ins & 0b111000));
            push(pc);
            pc = ins & 0b111000;
        } else if (ins == 0b11001101) { // call n16
            u16 addr = readIns16();
            Z80_STR("call", strN16());
            push(pc);
            pc = addr;
        } else if (matchIns(0b11100111, 0b11000100)) { // call cc, n16
            u16 addr = readIns16();
            Z80_STR("call", strCond(), strN16());
            if (isConditionTrue()) {
                push(pc);
                pc = addr;
            }
        } else if (ins == 0b11000011) { // jp n16
            pc = readIns16();
            Z80_STR("jp", strN16());
        } else if (ins == 0b11101001) { // jp hl
            Z80_STR("jp", "hl");
            pc = hl;
        } else if (matchIns(0b11100111, 0b11000010)) { // jp cc, n16
            u16 addr = readIns16();
            Z80_STR("jp", strCond(), strN16());
            if (isConditionTrue())
                pc = addr;
        } else if (ins == 0b11001001) { // ret
            Z80_STR("ret");
            pc = pop();
        } else if (matchIns(0b11100111, 0b11000000)) { // ret cc
            Z80_STR("ret", strCond());
            if (isConditionTrue())
                pc = pop();
        } else if (ins == 0b11011001) { // reti
            Z80_STR("reti");
            pc = pop();
            ime = true;
        } else if (ins == 0b11110011) { // di
            Z80_STR("di");
            ime = false;
        } else if (ins == 0b11111011) { // ei
            Z80_STR("ei");
            ei = true;
        } else
            invalidOpcode(ins);
    } else
        invalidOpcode(ins);
}

void Z80::invalidOpcode(u8 opcode) {
    std::print("INVALID OPCODE {} @ {}\n", hex8(ins), hex16(insAddr));
    stopped = true;
}

void Z80::executeCBIns() {
    if (ins >> 6 == 0b00) {
        u8 op    = (ins >> 3) & 0b11;
        u8 value = readRS(0);
        if ((ins & 0x20) == 0) { // rlc/rrc/rl/rr r
            static const char* ops[] = {"rlc", "rrc", "rl", "rr"};
            Z80_STR(ops[op], strRS(0));
            rot(op, value, true);
            writeRS(0, value);
            return;
        }
        
        static const char* ops[] = {"sla", "sra", "swap", "srl"};
        Z80_STR(ops[op], strRS(0));

        clearAllFlags();
        switch (op) { // sla/sra/swap/srl r
        case 0b00: setFlag(CF, value & 0x80); value <<= 1; break;
        case 0b01: setFlag(CF, value & 1); value = (value >> 1) | (value & 0x80); break;
        case 0b10: value = (value << 4) | (value >> 4); break;
        case 0b11: setFlag(CF, value & 1); value >>= 1; break;
        }
        setFlag(ZF, value == 0);
        writeRS(0, value);
    } else { // bit/res/set n3, r
        u8 value = readRS(0);
        u8 bit   = 1 << ((ins >> 3) & 0b111);

        static const char* ops[] = {"<INVALID>", "bit", "res", "set"};
        Z80_STR(ops[ins >> 6], std::to_string((ins >> 3) & 0b111), strRS(0));

        switch (ins >> 6) {
        case 0b01: setFlag(ZF, (value & bit) == 0); setFlag(NF, 0); setFlag(HF, 1); break;
        case 0b10: value &= ~bit; break;
        case 0b11: value |= bit; break;
        }
        if ((ins >> 6) != 0b01)
            writeRS(0, value);
    }
}