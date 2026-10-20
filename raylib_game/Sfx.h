#pragma once
// =============================================================================
//  Sfx.h  (GROUP FILE)
//  Small sound effects for important events. The sounds are generated with
//  math (sine/square waves and noise) when the program starts, so no sound
//  files are needed. Press M to mute.
// =============================================================================

enum SoundId {
    SFX_EAT = 0,
    SFX_ZAP,         // tractor beam fires
    SFX_PING,        // radar locks a target
    SFX_STEAL,
    SFX_ROUND_END,
    SFX_RANK,
    SFX_ELIMINATE,
    SFX_EVOLVE,
    SFX_HYBRID,
    SFX_SPAWN,
    SFX_COUNT
};

namespace Sfx {
    void init();                 // call after InitAudioDevice()
    void shutdown();
    void play(SoundId id);
    void setMuted(bool muted);
}
