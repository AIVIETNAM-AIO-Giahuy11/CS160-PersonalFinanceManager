#define MINIAUDIO_IMPLEMENTATION
#include "ui/miniaudio.h"
#include "ui/Sound.h"

struct SoundState {
    ma_engine engine;
    ma_sound softClick;
    ma_sound errorClick;
    bool ready = false;
    bool hasSoft = false;
    bool hasError = false;
};

static SoundState gSound = {};

namespace Sound {

void start(const char* clickPath, const char* errorPath) {
    if (gSound.ready) return;
    if (ma_engine_init(nullptr, &gSound.engine) != MA_SUCCESS) return;
    gSound.ready = true;

    ma_uint32 flags = MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION;
    gSound.hasSoft = (ma_sound_init_from_file(
        &gSound.engine, clickPath, flags, nullptr, nullptr, &gSound.softClick) == MA_SUCCESS);
    gSound.hasError = (ma_sound_init_from_file(
        &gSound.engine, errorPath, flags, nullptr, nullptr, &gSound.errorClick) == MA_SUCCESS);
}

void finish() {
    if (gSound.hasSoft) {
        ma_sound_uninit(&gSound.softClick);
        gSound.hasSoft = false;
    }
    if (gSound.hasError) {
        ma_sound_uninit(&gSound.errorClick);
        gSound.hasError = false;
    }
    if (gSound.ready) {
        ma_engine_uninit(&gSound.engine);
        gSound.ready = false;
    }
}

void playClick() {
    if (!gSound.hasSoft) return;
    ma_sound_seek_to_pcm_frame(&gSound.softClick, 0);
    ma_sound_start(&gSound.softClick);
}

void playError() {
    if (!gSound.hasError) return;
    ma_sound_seek_to_pcm_frame(&gSound.errorClick, 0);
    ma_sound_start(&gSound.errorClick);
}

} // namespace Sound