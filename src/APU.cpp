#include "APU.hpp"
#include "GameBoy.hpp"

#define SAMPLE_RATE 44100
#define TICKS_PER_SAMPLE (SYSTEM_CLOCK_SPEED / (double)SAMPLE_RATE)

u8 dutyCycles[] = {
    0b11111110,
    0b01111110,
    0b01111000,
    0b10000001
};

u8 APUSquareWaveChannel::read(u8 offset) {
    switch (offset) {
    case 0: return sweep;
    case 1: return duty << 6;
    case 2: return env;
    }
    if (offset == 4)
        return !lengthEnable << 6;
    return 0xff;
}

void APUSquareWaveChannel::write(u8 offset, u8 value) {
    switch (offset) {
    case 0: sweep = value; return;
    case 1:
        duty = value >> 6;
        lengthValue = value & 0x3f;
        length = lengthValue;
        return;
    case 2:
        env = value;
        volumeValue = value >> 4;
        volume = volumeValue;
        return;
    }
    if (offset == 3) {
        periodLow = value;
    } else { // 4
        periodHigh = value & 7;
        lengthEnable = (value >> 6) & 1;
        if (value & 0x80) trigger();
    }
}

void APUSquareWaveChannel::trigger() {
    if (length >= 64)
        length = lengthValue;
    volume = volumeValue;
}

void APUSquareWaveChannel::tick() {
    pulseCounter++;
    if (pulseCounter >= 2048) {
        pulseCounter = period;
        sampleCounter = (sampleCounter + 1) % 8;
    }
}

void APUSquareWaveChannel::divApu(u32 counter) {
    if (counter % 2 == 0 && lengthEnable && length < 64)
        length++;

    if ((env & 7) && counter % (8 * (env & 7)) == 0) {
        if (env & 8) {
            if (volume < 15) volume++;
        } else {
            if (volume > 0) volume--;
        }
    }
}

static int counter = 0;

float APUSquareWaveChannel::sample() {
    if (isOff()) return 0.0;
    return (((dutyCycles[duty] >> (7 - sampleCounter)) & 1) ? 1.0 : -1.0) * ((double)volume / 15.0);
}

APU::~APU() {
    SDL_DestroyAudioStream(stream);
    MIX_DestroyTrack(track);
    MIX_DestroyMixer(mixer);
}

static void audioStreamCallback(void* userdata, SDL_AudioStream *stream, int additionalAmount, int totalAmount) {
    ((APU*)userdata)->outputAudio(additionalAmount);
}

bool APU::init() {
    mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
    if (!mixer)
        return false;

    track = MIX_CreateTrack(mixer);

    SDL_AudioSpec spec {
        .format = SDL_AUDIO_F32,
        .channels = 1,
        .freq = SAMPLE_RATE
    };

    stream = SDL_CreateAudioStream(&spec, &spec);
    SDL_SetAudioStreamGetCallback(stream, audioStreamCallback, this);
    MIX_SetTrackAudioStream(track, stream);

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetBooleanProperty(props, MIX_PROP_PLAY_HALT_WHEN_EXHAUSTED_BOOLEAN, false);
    MIX_PlayTrack(track, props);
    SDL_DestroyProperties(props);
    
    return true;
}

void APU::tick() {
    bool apuDivBit = gb.div & 0x10;
    if (lastApuDivBit && !apuDivBit)
        apuDivTick();
    lastApuDivBit = apuDivBit;

    ch1.tick();
    ch2.tick();

    tickCounter++;
    if (tickCounter >= TICKS_PER_SAMPLE) {
        tickCounter -= TICKS_PER_SAMPLE;
        outputSample();
    }
}

void APU::apuDivTick() {
    apuDivCounter++;
    ch1.divApu(apuDivCounter);
    ch2.divApu(apuDivCounter);
}

u8 APU::read(u16 address) {
    if (address == AUDVOL) return vol;
    if (address == AUDTERM) return term;
    if (address == AUDENA) {
        return enabled << 7 |
                (!ch1.isOff()) |
                (!ch2.isOff() << 1);
    }

    u16 channel = (address - APU_START) / 5;
    u16 offset  = (address - APU_START) - channel * 5;
    switch (channel) {
    case 0: return ch1.read(offset); break;
    case 1: return ch2.read(offset); break;
    }
    return 0xff;
}

void APU::write(u16 address, u8 value) {
    if (address == AUDVOL) { vol = value; return; }
    if (address == AUDTERM) { term = value; return; }
    if (address == AUDENA) {
        enabled = value >> 7;
        return;
    }

    u16 channel = (address - APU_START) / 5;
    u16 offset  = (address - APU_START) - channel * 5;

    switch (channel) {
    case 0: ch1.write(offset, value); break;
    case 1: ch2.write(offset, value); break;
    }
}

void APU::outputAudio(u32 bytes) {
    std::scoped_lock lock(mutex);

    u32 samples = bytes / sizeof(float);
    if (audioBuffer.size() <= samples) {
        std::vector<float> empty;
        empty.resize(samples - audioBuffer.size(), 0.0);
        SDL_PutAudioStreamData(stream, empty.data(), empty.size());
        SDL_PutAudioStreamData(stream, audioBuffer.data(), audioBuffer.size() * sizeof(float));
        audioBuffer.clear();
    } else {
        SDL_PutAudioStreamData(stream, audioBuffer.data(), samples * sizeof(float));
        std::memmove(audioBuffer.data(), audioBuffer.data() + samples, (audioBuffer.size() - samples) * sizeof(float));
        audioBuffer.resize(audioBuffer.size() - samples);

        if (audioBuffer.size() > 1000) {
            std::print("Skipping {} samples\n", audioBuffer.size());
            audioBuffer.clear();
        }
    }
}

void APU::outputSample() {
    sampleCounter++;

    float sample = 0.0;

    if (enabled) {
        sample += ch1.sample();
        sample += ch2.sample();
    }

    std::scoped_lock lock(mutex);
    audioBuffer.push_back(sample * volume);
}