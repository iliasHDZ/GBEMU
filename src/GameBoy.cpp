#include "GameBoy.hpp"


void GameBoy::run() {
    u64 now = getMS();
    i64 cycles = (double)now / 1000.0 * SYSTEM_CLOCK_SPEED - (double)lastTime / 1000.0 * SYSTEM_CLOCK_SPEED;
    lastTime = now;

    u64 prev = getMS();

    while (cycles--)
        tickM();

    renderCallback(display);
}

#define TICKS_PER_DIV_COUNTS (SYSTEM_CLOCK_SPEED / DIV_COUNT_SPEED)

u32 tacClockSelect[] = {256, 4, 16, 64};

void GameBoy::tickM() {
    counter++;

    for (int i = 0; i < 4; i++)
        tickT();

    divTickCounter++;
    if (divTickCounter >= TICKS_PER_DIV_COUNTS) {
        divTickCounter -= TICKS_PER_DIV_COUNTS;
        div++;
    }

    if (counter % tacClockSelect[tac & 3] == 0 && (tac & 4)) {
        tima++;
        if (tima == 0) {
            tima = tma;
            cpu.interrupt(INT_TIMER);
        }
    }

    cpu.cycle();
    apu.tick();
}

void GameBoy::tickT() {
    ppu.tick();
}

u8 GameBoy::read(u16 address) {
    if (address == IO_DIV) return div;
    if (address == IO_TIMA) return tima;
    if (address == IO_TMA) return tma;
    if (address == IO_TAC) return tac;

    if (address == IO_JOYP) {
        u8 ret = 0;
        if ((joypadFlags & IO_JOYP_SELECT_DPAD) == 0)
            ret |= joypad & 0xf;
        if ((joypadFlags & IO_JOYP_SELECT_BUTTONS) == 0)
            ret |= joypad >> 4;
        return joypadFlags | (~(ret) & 0xf) | 0xc0;
    }

    if (address >= APU_START && address < APU_END)
        return apu.read(address);

    if (address >= HRAM_START && address < HRAM_END)
        return highRam[address - HRAM_START];
    if (address >= WRAM_START && address < WRAM_END)
        return workRam[address - WRAM_START];

    if (
        (address >= VRAM_START && address < VRAM_END) ||
        (address >= OAM_START && address < OAM_END) ||
        (address >= PPU_REGISTERS_START && address < PPU_REGISTERS_END)
    ) {
        return ppu.read(address);
    }

    if (
        (address >= ROM_START && address < ROM_END) ||
        (address >= SRAM_START && address < SRAM_END)
    ) {
        return cartridge.read(address);
    }

    if (address == IO_SB) return sb;

    return 0;
}

void GameBoy::write(u16 address, u8 value) {
    if (address == IO_DIV) { div = 0; return; }
    if (address == IO_TIMA) { tima = value; return; };
    if (address == IO_TMA) { tma = value; return; };
    if (address == IO_TAC) { tac = value & 0x7; return; };

    if (address == IO_JOYP) {
        joypadFlags = value & (IO_JOYP_SELECT_DPAD | IO_JOYP_SELECT_BUTTONS);
        return;
    }

    if (address == IO_DMA) {
        for (u16 i = 0; i < 0xa0; i++)
            ppu.write(OAM_START + i, read((value << 8) + i));
        return;
    }

    if (address >= APU_START && address < APU_END)
        apu.write(address, value);

    if (address >= HRAM_START && address < HRAM_END) {
        highRam[address - HRAM_START] = value;
        return;
    }

    if (address >= WRAM_START && address < WRAM_END) {
        workRam[address - WRAM_START] = value;
        return;
    }
    
    if (
        (address >= VRAM_START && address < VRAM_END) ||
        (address >= OAM_START && address < OAM_END) ||
        (address >= PPU_REGISTERS_START && address < PPU_REGISTERS_END)
    ) {
        ppu.write(address, value);
        return;
    }

    if (
        (address >= ROM_START && address < ROM_END) ||
        (address >= SRAM_START && address < SRAM_END)
    ) {
        cartridge.write(address, value);
        return;
    }
    
    if (address == IO_SB) sb = value;
}

static u32 colors[] = {
    0xffffffff,
    0xaaaaaaff,
    0x555555ff,
    0x000000ff
};

void GameBoy::setPixel(u8 x, u8 y, u8 color) {
    display[(u16)y * DISPLAY_WIDTH + (u16)x] = colors[color & 3];
}