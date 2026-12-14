#include "GameBoy.hpp"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <Windows.h>

#define SCALING 4

u64 getMs() {
    return SDL_GetTicks();
}

SDL_Surface* videoBitmap;
SDL_Surface* surface;
SDL_Window*  window;
GameBoy* machine;

u32* scaledMap;

bool running = true;

u32 keymap[] = {
    SDL_SCANCODE_D,
    SDL_SCANCODE_A,
    SDL_SCANCODE_W,
    SDL_SCANCODE_S,
    SDL_SCANCODE_SPACE,
    SDL_SCANCODE_LSHIFT,
    SDL_SCANCODE_H,
    SDL_SCANCODE_TAB
};

const u32 fileBrowserKey = SDL_SCANCODE_F;

std::optional<std::string> openFileDialog() {
    char filePath[MAX_PATH];

    OPENFILENAMEA ofn = {0};
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFilter = "Game Boy Roms (*.gb)\0*.gb\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = filePath;
    ofn.lpstrTitle = "Select Rom File";
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (GetOpenFileNameA(&ofn))
        return filePath;
    return std::nullopt;
}

static std::optional<std::string> nextRom = std::nullopt;

void renderCallback(const u32* bitmap) {
    for (u32 y = 0; y < (SCALING * DISPLAY_HEIGHT); y++) {
        for (u32 x = 0; x < (SCALING * DISPLAY_WIDTH); x++)
            scaledMap[y * (SCALING * DISPLAY_WIDTH) + x] = bitmap[(y / SCALING) * DISPLAY_WIDTH + (x / SCALING)];
    }

    SDL_BlitSurface(videoBitmap, NULL, surface, NULL);
    SDL_UpdateWindowSurface(window);
    
    SDL_Event e;
    while (SDL_PollEvent(&e) != 0) {
        if (e.type == SDL_EVENT_QUIT)
            running = false;
    }

    const bool* keys = SDL_GetKeyboardState(NULL);

    u8 keybits = 0;
    for (u32 i = 0; i < 8; i++)
        keybits = (keybits << 1) | (keys[keymap[7 - i]] & 1);
    
    machine->setInputs(keybits);

    if (keys[fileBrowserKey]) {
        nextRom = openFileDialog();
    }
}

#include <Windows.h>

int main(int argc, const char** argv) {
    if(!SDL_Init(SDL_INIT_VIDEO)) {
        std::print("Could not init SDL!");
        return 0;
    }

    if (!MIX_Init()) {
        std::print("Could not init SDL_mixer!");
        return 0;
    }
    
    window = SDL_CreateWindow(
        "GameBoy emulator",
        DISPLAY_WIDTH * SCALING,
        DISPLAY_HEIGHT * SCALING,
        0
    );

    if (window == NULL) {
        std::print("Could not create window!");
        return 0;
    }
    
    // auto path = openFileDialog();
    // if (!path)
    //     return 0;

    // machine = std::make_unique<GameBoy>(getMs, renderCallback);
    // machine->load("super_mario_land.gb");//path.value());

    GameBoy gb(getMs, renderCallback);
    gb.load("tetris.gb");

    machine = &gb;

    /*
    Cartridge* cart = Cartridge::load_from_file("smb.nes");
    if (cart == nullptr)
        return -1;

    gameboy.load_cartridge(cart);
    */

    scaledMap = new u32[DISPLAY_WIDTH * SCALING * DISPLAY_HEIGHT * SCALING];
    
    videoBitmap = SDL_CreateSurfaceFrom(
        DISPLAY_WIDTH * SCALING,
        DISPLAY_HEIGHT * SCALING,
        SDL_PIXELFORMAT_RGBA8888,
        (void*)scaledMap,
        DISPLAY_WIDTH * 4 * SCALING
    );

    surface = SDL_GetWindowSurface( window );

    while (running) {
        if (nextRom) {
            gb.load(nextRom.value());
            nextRom = std::nullopt;
        }
        machine->run();
    }

    machine->save();
    return 0;
}