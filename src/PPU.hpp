#pragma once

#include "common.hpp"

#define TILES_PER_BLOCK 128
#define TILE_SIZE       16

#define LCDC_BG_WIN_ENABLE    0x01
#define LCDC_OBJ_ENABLE       0x02
#define LCDC_OBJ_SIZE         0x04
#define LCDC_BG_TILE_AREA     0x08
#define LCDC_BG_WIN_TILE_AREA 0x10
#define LCDC_WIN_ENABLE       0x20
#define LCDC_WIN_TILE_AREA    0x40
#define LCDC_LCD_ENABLE       0x80

#define IO_LCDC     0xff40
#define IO_LCD_STAT 0xff41
#define IO_LYC      0xff45

#define LCD_STAT_MODE0   0b00001000
#define LCD_STAT_MODE1   0b00010000
#define LCD_STAT_MODE2   0b00100000
#define LCD_STAT_LYC_SEL 0b01000000

#define VRAM_START 0x8000
#define VRAM_END   0xa000

#define OAM_START 0xfe00
#define OAM_END   0xfe9f

#define OAM_FLAG_PRIORITY 0b10000000
#define OAM_FLAG_Y_FLIP   0b01000000
#define OAM_FLAG_X_FLIP   0b00100000

#define PPU_REGISTERS_START 0xff40
#define PPU_REGISTERS_END   0xff4c

#define TILE_DATA_START 0x8000
#define TILE_DATA_END   0x9800

#define TILE_MAP_START  0x9800
#define TILE_MAP_END    0xa000

#define OAM_SCAN_LENGTH 80

#define SCANLINE_COUNT 153
#define SCANLINE_WIDTH 456

#define DISPLAY_WIDTH  160
#define DISPLAY_HEIGHT 144

class GameBoy;

class PPU {
public:
    inline PPU(GameBoy& gb) : gb(gb) {}

    u8 read(u16 addr);

    void write(u16 addr, u8 value);

    u8* access(u16 addr, bool write);

    void tick();

    inline void reset() {
        lx = ly = scx = scy = lyc = stat = lcdc = 0;
        statInterruptSignal = false;
        preparedSpriteCount = 0;
        memset(tiles, 0, sizeof(tiles));
        memset(tileMap, 0, sizeof(tileMap));
        memset(oam, 0, sizeof(oam));
    }

private:
    u8 fetchTilePixel(u8 num, bool bgWin, u8 x, u8 y);

    inline bool canAccessVRAM() {
        return ly < DISPLAY_HEIGHT && lx >= OAM_SCAN_LENGTH && lx < (OAM_SCAN_LENGTH + mode3Length);
    }

    inline bool canAccessOAM() {
        return ly < DISPLAY_HEIGHT && lx < (OAM_SCAN_LENGTH + mode3Length);
    }

    inline u8 getMode() const {
        if (ly >= DISPLAY_HEIGHT)
            return 1;
        if (lx < OAM_SCAN_LENGTH)
            return 2;
        if (lx < OAM_SCAN_LENGTH + mode3Length)
            return 3;
        return 0;
    }

    void renderPixel(u16 x, u16 y);

    void performOAMScan();

    inline u8 getSpriteHeight() const {
        return (lcdc & LCDC_OBJ_SIZE) ? 16 : 8;
    }

private:
    GameBoy& gb;

    u16 lx = 0;
    u16 ly = 0;
    u16 mode3Length = 172;

    u8 scx = 0;
    u8 scy = 0;

    u8 wx = 0;
    u8 wy = 0;

    bool windowYCond = false;
    bool shouldDrawWindow = false;

    u8 lyc = 0;
    u8 stat = 0;

    bool statInterruptSignal = false;

    u8 lcdc = 0;

    u8 tiles[TILES_PER_BLOCK * 3 * TILE_SIZE];
    u8 tileMap[32 * 32 * 2];

    struct Sprite {
        u8 y;
        u8 x;
        u8 tile;
        u8 flags;
    };

    Sprite oam[40];

    u32 preparedSpriteCount = 0;
    Sprite preparedSprites[10];
};