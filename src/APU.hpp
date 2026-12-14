#pragma once

#include "common.hpp"
#include <SDL3_mixer/SDL_mixer.h>
#include <mutex>

#define APU_CH1_START 0xff10
#define APU_CH2_START 0xff15
#define APU_CH3_START 0xff1a
#define APU_CH4_START 0xff1f

#define APU_START 0xff10
#define APU_END   0xff27

#define AUDVOL  0xff24
#define AUDTERM 0xff25
#define AUDENA  0xff26

class APUSquareWaveChannel {
public:
    u8 read(u8 offset);
    void write(u8 offset, u8 value);
    void trigger();
    void tick();
    void divApu(u32 counter);
    float sample();
    inline bool isOff() {
        return (length >= 64 && lengthEnable) || ((env >> 3) == 0);
    }

    inline void reset() {
        sweep = duty = env = length = lengthValue = volume = volumeValue = 0;
        lengthValue = false;
        pulseCounter = sampleCounter = 0;
    }

private:
    u8 sweep = 0;
    u8 duty = 0;
    u8 env = 0;
    bool lengthEnable = true;
    u8 length = 0, lengthValue = 0;
    u8 volume = 0, volumeValue = 0;
    union {
        u16 period = 0;
        struct { u8 periodLow, periodHigh; };
    };
    u16 pulseCounter = 0;
    u8 sampleCounter = 0;
};

class GameBoy;

class APU {
public:
    inline APU(GameBoy& gb) : gb(gb) {
        audioBuffer.reserve(44100);
    }

    ~APU();

    bool init();

    void tick();

    void apuDivTick();

    u8 read(u16 address);

    void write(u16 address, u8 value);

    inline void reset() {
        ch1.reset();
        ch2.reset();
        lastApuDivBit = false;
        apuDivCounter = vol = term = 0;
        enabled = false;
        tickCounter = sampleCounter = 0.0;
        audioBuffer.clear();
    }

    void outputAudio(u32 bytes);

private:
    void outputSample();

private:
    GameBoy& gb;

    APUSquareWaveChannel ch1;
    APUSquareWaveChannel ch2;

    MIX_Mixer* mixer = nullptr;
    MIX_Track* track = nullptr;
    SDL_AudioStream* stream = nullptr;

    bool lastApuDivBit = false;
    u32 apuDivCounter = 0;

    u8 vol  = 0;
    u8 term = 0;

    bool enabled = false;

    double volume = 0.015;

    double tickCounter = 0.0;

    std::mutex mutex;
    std::vector<float> audioBuffer;

    double sampleCounter = 0.0;
};