#include "PPU.hpp"
#include "GameBoy.hpp"

u8 PPU::read(u16 addr) {
    if (addr == IO_LCD_STAT)
        return stat | (lyc == ly ? 4 : 0) | getMode();

    u8* v = access(addr, false);
    if (v) return *v;
    return 0xff;
}

void PPU::write(u16 addr, u8 value) {
    if (addr == IO_LCD_STAT) {
        stat = value & 0x78;
        return;
    }

    u8* v = access(addr, true);
    if (v) *v = value;
}

u8* PPU::access(u16 addr, bool write) {
    if (addr == IO_LYC)
        return &lyc;

    if (addr == IO_LCDC)
        return &lcdc;

    if (addr >= TILE_DATA_START && addr < TILE_DATA_END)
        return &tiles[addr - TILE_DATA_START];

    if (addr >= TILE_MAP_START && addr < TILE_MAP_END)
        return &tileMap[addr - TILE_MAP_START];

    if (addr >= OAM_START && addr < OAM_END)
        return &((u8*)oam)[addr - OAM_START];

    if (addr == 0xff42) return &scy;
    if (addr == 0xff43) return &scx;
    if (addr == 0xff4a) return &wy;
    if (addr == 0xff4b) return &wx;
    if (addr == 0xff44 && !write)
        return (u8*)&ly;

    return nullptr;
}

void PPU::tick() {
    if (ly >= SCANLINE_COUNT) {
        lx = 0;
        ly = 0;
        return;
    }

    if (ly < DISPLAY_HEIGHT) {
        if (lx == 0)
            performOAMScan();

        if (lx == OAM_SCAN_LENGTH && ly == wy)
            windowYCond = true;

        if (lx >= OAM_SCAN_LENGTH && lx < OAM_SCAN_LENGTH + DISPLAY_WIDTH)
            renderPixel(lx - OAM_SCAN_LENGTH, ly);
    }

    lx++;
    if (lx >= SCANLINE_WIDTH) {
        lx = 0;
        ly++;

        if (ly == DISPLAY_HEIGHT) {
            gb.cpu.interrupt(INT_VBLANK);
            windowYCond = false;
        }
    }

    bool statSignal = false;
    if (stat & LCD_STAT_MODE0) statSignal = statSignal || getMode() == 0;
    if (stat & LCD_STAT_MODE1) statSignal = statSignal || getMode() == 1;
    if (stat & LCD_STAT_MODE2) statSignal = statSignal || getMode() == 2;
    if (stat & LCD_STAT_LYC_SEL) statSignal = statSignal || lyc == ly;

    if (!statInterruptSignal && statSignal)
        gb.cpu.interrupt(INT_LCD);
    statInterruptSignal = statSignal;
}

u8 PPU::fetchTilePixel(u8 num, bool bgWin, u8 x, u8 y) {
    u16 index = num;

    if (bgWin && !(lcdc & LCDC_BG_WIN_TILE_AREA) && index < 128)
        index += 256;
    
    u8 lo = tiles[index * TILE_SIZE + y * 2];
    u8 hi = tiles[index * TILE_SIZE + y * 2 + 1];

    x = 7 - x;
    return ((hi >> x) & 1) << 1 | ((lo >> x) & 1);
}

inline static u8 composite(u8 backColor, u8 frontColor) {
    if (frontColor == 0)
        return backColor;
    return frontColor;
}

void PPU::renderPixel(u16 x, u16 y) {
    u16 tileOffset = lcdc & LCDC_BG_TILE_AREA ? 0x400 : 0;

    u16 bgPosX = x + scx;
    u16 bgPosY = y + scy;

    if (lcdc & LCDC_WIN_ENABLE && windowYCond && x + 7 >= wx) {
        tileOffset = lcdc & LCDC_WIN_TILE_AREA ? 0x400 : 0;
        bgPosX = x + 7 - wx;
        bgPosY = y - wy;
    }

    u16 bgTileX = (bgPosX >> 3) & 0x1f;
    u16 bgTileY = bgPosY >> 3;

    u8 bgTileIndex = tileMap[(bgTileY & 0x1f) << 5 | (bgTileX & 0x1f) | tileOffset];
    u8 bgColor = fetchTilePixel(bgTileIndex, true, bgPosX & 7, bgPosY & 7);

    u8 backSpriteColor  = 0;
    u8 frontSpriteColor = 0;

    for (int i = 0; i < preparedSpriteCount; i++) {
        auto& sprite = preparedSprites[i];

        u8 relX = x - (sprite.x - 8);
        if (relX >= 8)
            continue;

        u8 relY = y - (sprite.y - 16);

        if (sprite.flags & OAM_FLAG_X_FLIP) relX = 7 - relX;
        if (sprite.flags & OAM_FLAG_Y_FLIP) relX = getSpriteHeight() - 1 - relX;

        u8 tile = sprite.tile + (relY > 8 ? 1 : 0);

        u8 pixel = fetchTilePixel(tile, false, relX, relY & 0x7);

        if (sprite.flags & OAM_FLAG_PRIORITY)
            backSpriteColor = composite(pixel, backSpriteColor);
        else
            frontSpriteColor = composite(pixel, frontSpriteColor);
    }

    u8 color = composite(composite(backSpriteColor, bgColor), frontSpriteColor);

    gb.setPixel(x, y, color);
}

void PPU::performOAMScan() {
    preparedSpriteCount = 0;

    if (!(lcdc & LCDC_OBJ_ENABLE))
        return;

    for (int i = 0; i < 40; i++) {
        auto& sprite = oam[i];
        u8 top = sprite.y - 16;
        u8 bottom = top + getSpriteHeight();

        if (ly >= top && ly < bottom) {
            preparedSprites[preparedSpriteCount++] = sprite;
            if (preparedSpriteCount >= 10)
                break;
        }
    }
}