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

    Sound fromSamples(short* data, int total) {
        Wave wave;
        wave.frameCount = (unsigned int)total;
        wave.sampleRate = SAMPLE_RATE;
        wave.sampleSize = 16;
        wave.channels = 1;
        wave.data = data;
        Sound sound = LoadSoundFromWave(wave);
        free(data);
        return sound;
    }

    // Missile launch: noise that gets brighter (a low-pass filter opening up)
    // over a tone sliding upward - a short rising "whoosh"
    Sound makeWhoosh() {
        int total = (int)(0.42f * SAMPLE_RATE);
        short* data = (short*)malloc(total * sizeof(short));
        float phase = 0.0f, filtered = 0.0f;
        for (int i = 0; i < total; i++) {
            float t = (float)i / total;
            float cutoff = 0.04f + 0.30f * t;                  // filter opens: whoosh rises
            filtered += (noise() - filtered) * cutoff;
            phase += 2.0f * PI * (240.0f + 900.0f * t * t) / SAMPLE_RATE;
            float v = filtered * 1.6f + sinf(phase) * 0.35f;
            float attack = t < 0.08f ? t / 0.08f : 1.0f;
            float decay = 1.0f - t;
            data[i] = (short)(Clamp(v * attack * decay, -1.0f, 1.0f) * 24000.0f);
        }
        return fromSamples(data, total);
    }

    // Explosion: an instant crack, then a long low rumble (noise through a
    // closing low-pass filter) on top of a sub tone falling from 90 to 35 Hz
    Sound makeBoom() {
        int total = (int)(0.9f * SAMPLE_RATE);
        short* data = (short*)malloc(total * sizeof(short));
        float phase = 0.0f, filtered = 0.0f;
        for (int i = 0; i < total; i++) {
            float t = (float)i / total;
            float cutoff = 0.25f * (1.0f - t) * (1.0f - t) + 0.01f;
            filtered += (noise() - filtered) * cutoff;
            phase += 2.0f * PI * (90.0f - 55.0f * t) / SAMPLE_RATE;
            float crack = t < 0.03f ? noise() * (1.0f - t / 0.03f) : 0.0f;
            float v = filtered * 2.2f + sinf(phase) * 0.7f + crack * 0.8f;
            float envelope = expf(-4.0f * t);
            data[i] = (short)(Clamp(v * envelope, -1.0f, 1.0f) * 30000.0f);
        }
        return fromSamples(data, total);
    }

    // Stun: an electric zap - a buzzy square-ish tone with fast vibrato,
    // dropping from 1400 to 300 Hz, chopped by a 25 Hz flutter
    Sound makeZap() {
        int total = (int)(0.45f * SAMPLE_RATE);
        short* data = (short*)malloc(total * sizeof(short));
        float phase = 0.0f;
        for (int i = 0; i < total; i++) {
            float t = (float)i / total;
            float seconds = (float)i / SAMPLE_RATE;
            float freq = (1400.0f - 1100.0f * t) * (1.0f + 0.12f * sinf(2.0f * PI * 38.0f * seconds));
            phase += 2.0f * PI * freq / SAMPLE_RATE;
            float square = sinf(phase) > 0.0f ? 1.0f : -1.0f;
            float v = square * 0.45f + sinf(phase) * 0.35f + noise() * 0.12f;
            float flutter = 0.6f + 0.4f * (sinf(2.0f * PI * 25.0f * seconds) > 0.0f ? 1.0f : 0.0f);
            float attack = t < 0.02f ? t / 0.02f : 1.0f;
            float decay = (1.0f - t) * (1.0f - t);
            data[i] = (short)(Clamp(v * flutter * attack * decay, -1.0f, 1.0f) * 17000.0f);
        }
        return fromSamples(data, total);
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
    sounds[SFX_MISSILE]   = makeWhoosh();
    sounds[SFX_EXPLOSION] = makeBoom();
    sounds[SFX_STUN]      = makeZap();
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
