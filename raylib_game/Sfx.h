#pragma once
// =============================================================================
//  Sfx.h  -  a few restrained sound cues, synthesized at startup (no files).
//  If there is no audio device the game simply runs silently. M mutes.
// =============================================================================

enum SoundId {
    SFX_PICKUP = 0,
    SFX_DELIVERY,
    SFX_COLLISION,
    SFX_START,
    SFX_FINISH,
    SFX_CLICK,
    SFX_EVOLVE,
    SFX_MISSILE,     // missile launch: rising whoosh
    SFX_EXPLOSION,   // missile blast: deep boom
    SFX_STUN,        // a boat is stunned: electric zap
    SFX_COUNT
};

namespace Sfx {
    void init();                 // call after InitAudioDevice()
    void shutdown();
    void play(SoundId id);
    void setMuted(bool muted);
    bool isMuted();
}
