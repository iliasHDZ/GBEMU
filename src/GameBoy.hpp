#pragma once

#include "common.hpp"
#include "Z80.hpp"

#include "PPU.hpp"
#include "APU.hpp"
#include "Cartridge.hpp"

#define HRAM_START 0xff80
#define HRAM_END   0xffff

#define WRAM_START 0xc000
#define WRAM_END   0xe000

#define IO_JOYP 0xff00
#define IO_SB   0xff01
#define IO_SC   0xff02
#define IO_DIV  0xff04
#define IO_TIMA 0xff05
#define IO_TMA  0xff06
#define IO_TAC  0xff07
#define IO_DMA  0xff46

#define IO_JOYP_SELECT_DPAD    0x10
#define IO_JOYP_SELECT_BUTTONS 0x20

using GetCurrentMS = u64(*)();
using RenderCallback = void(*)(const u32*);

#define SYSTEM_CLOCK_SPEED 1048576.0
// #define SYSTEM_CLOCK_SPEED 104857.0

#define DIV_COUNT_SPEED 16384.0

class GameBoy {
public:
    inline GameBoy(GetCurrentMS getMS, RenderCallback renderCallback)
        : getMS(getMS), renderCallback(renderCallback), lastTime(getMS()),
          cpu([this](u16 a){ return read(a); }, [this](u16 a, u8 v){ write(a, v); }),
          ppu(*this), apu(*this)
    {
        apu.init();
    }

    inline void load(std::string path) {
        reset();
        cartridge.load(path);
    }

    inline void save() {
        cartridge.save();
    }

    inline void setInputs(u8 input) {
        joypad = input;
    }

    void run();

    void tickM();

    void tickT();

    u8 read(u16 address);

    void write(u16 address, u8 value);

    void setPixel(u8 x, u8 y, u8 color);

    inline void reset() {
        cpu.reset();
        ppu.reset();
        apu.reset();
        memset(highRam, 0, sizeof(highRam));
        memset(workRam, 0, sizeof(workRam));
        memset(display, 0, sizeof(display));
        sb = div = counter = tima = tma = tac = joypad = joypadFlags = 0;
        divTickCounter = 0.0;
    }

private:
    Z80 cpu;
    PPU ppu;
    APU apu;
    Cartridge cartridge;

    u64 lastTime;

    u8 highRam[HRAM_END - HRAM_START] = {0};
    u8 workRam[WRAM_END - WRAM_START] = {0};

    u8 sb = 0;

    float divTickCounter = 0.0;
    u8 div = 0;

    u32 counter = 0;

    u8 tima = 0;
    u8 tma = 0;
    u8 tac = 0;

    u8 joypad = 0;
    u8 joypadFlags = 0;

    GetCurrentMS getMS;
    RenderCallback renderCallback;

    u32 display[DISPLAY_WIDTH * DISPLAY_HEIGHT];

    friend class PPU;
    friend class APU;
};