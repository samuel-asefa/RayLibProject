#include "Sfx.h"
#include "Config.h"
#include <cstdlib>

namespace {
    const int SAMPLE_RATE = 44100;
    Sound sounds[SFX_COUNT];
    float volumes[SFX_COUNT];
    float minGap[SFX_COUNT];      // seconds before the same sound may play again
    double lastPlayed[SFX_COUNT];
    bool ready = false;
    bool muted = false;

    // One synthesized note: frequency slides from f0 to f1, mixing a sine
    // wave, a square wave and noise, with a quick attack and smooth decay.
    void writeTone(short* out, int count, float f0, float f1, float square, float noise, float vibrato) {
        float phase = 0.0f;
        for (int i = 0; i < count; i++) {
            float t = (float)i / (float)count;
            float freq = f0 + (f1 - f0) * t;
            freq *= 1.0f + vibrato * sinf(t * 2.0f * PI * 9.0f);
            phase += 2.0f * PI * freq / SAMPLE_RATE;
            float s = sinf(phase);
            float sq = s >= 0.0f ? 1.0f : -1.0f;
            float v = s * (1.0f - square) + sq * square;
            v = v * (1.0f - noise) + RandFloat(-1.0f, 1.0f) * noise;
            float attack = t < 0.04f ? t / 0.04f : 1.0f;
            float decay = (1.0f - t) * (1.0f - t);
            out[i] = (short)(v * attack * decay * 26000.0f);
        }
    }

    Sound makeSound(const float* f0s, const float* f1s, int notes, float noteLength,
                    float square, float noise, float vibrato) {
        int perNote = (int)(noteLength * SAMPLE_RATE);
        int total = perNote * notes;
        short* data = (short*)malloc(total * sizeof(short));
        for (int n = 0; n < notes; n++) writeTone(data + n * perNote, perNote, f0s[n], f1s[n], square, noise, vibrato);

        Wave wave;
        wave.frameCount = (unsigned int)total;
        wave.sampleRate = SAMPLE_RATE;
        wave.sampleSize = 16;
        wave.channels = 1;
        wave.data = data;
        Sound sound = LoadSoundFromWave(wave);   // raylib copies the samples
        free(data);
        return sound;
    }

    Sound makeTone(float length, float f0, float f1, float square, float noise, float vibrato = 0.0f) {
        return makeSound(&f0, &f1, 1, length, square, noise, vibrato);
    }
}

namespace Sfx {

void init() {
    ready = IsAudioDeviceReady();
    if (!ready) return;

    const float evolveNotes[4] = { 523.0f, 659.0f, 784.0f, 1047.0f };   // C E G C arpeggio
    const float roundNotes[2]  = { 784.0f, 523.0f };
    const float rankNotes[3]   = { 660.0f, 880.0f, 990.0f };

    sounds[SFX_EAT]       = makeTone(0.08f, 700.0f, 1400.0f, 0.0f, 0.0f);
    sounds[SFX_ZAP]       = makeTone(0.16f, 1500.0f, 360.0f, 0.45f, 0.05f);
    sounds[SFX_PING]      = makeTone(0.22f, 1900.0f, 1780.0f, 0.0f, 0.0f);
    sounds[SFX_STEAL]     = makeTone(0.24f, 320.0f, 980.0f, 0.6f, 0.08f);
    sounds[SFX_ROUND_END] = makeSound(roundNotes, roundNotes, 2, 0.20f, 0.15f, 0.0f, 0.0f);
    sounds[SFX_RANK]      = makeSound(rankNotes, rankNotes, 3, 0.08f, 0.2f, 0.0f, 0.0f);
    sounds[SFX_ELIMINATE] = makeTone(0.60f, 340.0f, 55.0f, 0.3f, 0.35f);
    sounds[SFX_EVOLVE]    = makeSound(evolveNotes, evolveNotes, 4, 0.09f, 0.1f, 0.0f, 0.0f);
    sounds[SFX_HYBRID]    = makeTone(0.70f, 260.0f, 1150.0f, 0.2f, 0.0f, 0.06f);
    sounds[SFX_SPAWN]     = makeTone(0.35f, 220.0f, 880.0f, 0.0f, 0.15f);

    for (int i = 0; i < SFX_COUNT; i++) { volumes[i] = 0.5f; minGap[i] = 0.05f; lastPlayed[i] = -10.0; }
    volumes[SFX_EAT] = 0.22f;   minGap[SFX_EAT] = 0.06f;
    volumes[SFX_ZAP] = 0.16f;   minGap[SFX_ZAP] = 0.08f;
    volumes[SFX_PING] = 0.12f;  minGap[SFX_PING] = 0.2f;
    volumes[SFX_STEAL] = 0.3f;  minGap[SFX_STEAL] = 0.25f;
    for (int i = 0; i < SFX_COUNT; i++) SetSoundVolume(sounds[i], volumes[i]);
}

void shutdown() {
    if (!ready) return;
    for (int i = 0; i < SFX_COUNT; i++) UnloadSound(sounds[i]);
    ready = false;
}

void play(SoundId id) {
    if (!ready || muted) return;
    double now = GetTime();
    if (now - lastPlayed[id] < minGap[id]) return;
    lastPlayed[id] = now;
    PlaySound(sounds[id]);
}

void setMuted(bool value) { muted = value; }

}
