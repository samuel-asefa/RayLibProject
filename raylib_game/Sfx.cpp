#include "Sfx.h"
#include "Config.h"
#include <cstdlib>

namespace {
    const int SAMPLE_RATE = 44100;
    Sound sounds[SFX_COUNT];
    double lastPlayed[SFX_COUNT];
    bool ready = false;
    bool muted = false;
    unsigned int noiseState = 12345u;

    float noise() {                       // tiny deterministic noise source
        noiseState = noiseState * 1103515245u + 12345u;
        return ((noiseState >> 9) & 0xFFFF) / 32768.0f - 1.0f;
    }

    // One note: the pitch slides from f0 to f1; a soft attack and a smooth decay
    void writeTone(short* out, int count, float f0, float f1, float noiseMix, float volume) {
        float phase = 0.0f;
        for (int i = 0; i < count; i++) {
            float t = (float)i / (float)count;
            phase += 2.0f * PI * (f0 + (f1 - f0) * t) / SAMPLE_RATE;
            float v = sinf(phase) * (1.0f - noiseMix) + noise() * noiseMix;
            float attack = t < 0.03f ? t / 0.03f : 1.0f;
            float decay = (1.0f - t) * (1.0f - t);
            out[i] = (short)(v * attack * decay * volume * 26000.0f);
        }
    }

    Sound makeSound(const float* f0, const float* f1, int notes, float noteLength, float noiseMix, float volume) {
        int perNote = (int)(noteLength * SAMPLE_RATE);
        int total = perNote * notes;
        short* data = (short*)malloc(total * sizeof(short));
        for (int n = 0; n < notes; n++) writeTone(data + n * perNote, perNote, f0[n], f1[n], noiseMix, volume);
        Wave wave;
        wave.frameCount = (unsigned int)total;
        wave.sampleRate = SAMPLE_RATE;
        wave.sampleSize = 16;
        wave.channels = 1;
        wave.data = data;
        Sound sound = LoadSoundFromWave(wave);    // raylib copies the samples
        free(data);
        return sound;
    }

    Sound makeTone(float length, float f0, float f1, float noiseMix, float volume) {
        return makeSound(&f0, &f1, 1, length, noiseMix, volume);
    }
}

namespace Sfx {

void init() {
    ready = IsAudioDeviceReady();
    if (!ready) return;
    const float bell[3]   = { 660.0f, 880.0f, 1320.0f };   // delivery: three rising notes
    const float horn[2]   = { 196.0f, 247.0f };            // start horn
    const float finish[3] = { 523.0f, 392.0f, 262.0f };
    const float evolve[4] = { 523.0f, 659.0f, 784.0f, 1047.0f };
    sounds[SFX_PICKUP]    = makeTone(0.16f, 520.0f, 780.0f, 0.0f, 0.5f);
    sounds[SFX_DELIVERY]  = makeSound(bell, bell, 3, 0.11f, 0.0f, 0.5f);
    sounds[SFX_COLLISION] = makeTone(0.22f, 140.0f, 70.0f, 0.45f, 0.6f);
    sounds[SFX_START]     = makeSound(horn, horn, 2, 0.28f, 0.03f, 0.55f);
    sounds[SFX_FINISH]    = makeSound(finish, finish, 3, 0.16f, 0.0f, 0.5f);
    sounds[SFX_CLICK]     = makeTone(0.04f, 900.0f, 700.0f, 0.0f, 0.3f);
    sounds[SFX_EVOLVE]    = makeSound(evolve, evolve, 4, 0.08f, 0.0f, 0.45f);
    for (int i = 0; i < SFX_COUNT; i++) { lastPlayed[i] = -10.0; SetSoundVolume(sounds[i], 0.55f); }
}

void shutdown() {
    if (!ready) return;
    for (int i = 0; i < SFX_COUNT; i++) UnloadSound(sounds[i]);
    ready = false;
}

void play(SoundId id) {
    if (!ready || muted) return;
    double now = GetTime();
    if (now - lastPlayed[id] < 0.08) return;    // no machine-gun repeats at high speed
    lastPlayed[id] = now;
    PlaySound(sounds[id]);
}

void setMuted(bool value) { muted = value; }
bool isMuted() { return muted; }

}
