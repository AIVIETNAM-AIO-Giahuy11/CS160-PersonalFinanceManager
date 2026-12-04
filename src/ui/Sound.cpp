#define MINIAUDIO_IMPLEMENTATION
#include "ui/miniaudio.h"
#include "ui/Sound.h"

class UISound {
    ma_engine engine{};
    ma_sound softClick{};
    ma_sound errorClick{};
    bool ready = false;
    bool hasSoft = false;
    bool hasError = false;

public:
    UISound() = default;
    UISound(const UISound&) = delete;
    UISound& operator=(const UISound&) = delete;

    bool init(const char* softPath, const char* errorPath) {
        if (ready) return hasSoft && hasError;
        if (ma_engine_init(nullptr, &engine) != MA_SUCCESS) return false;
        ready = true;

        ma_uint32 flags = MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION;
        hasSoft  = (ma_sound_init_from_file(&engine, softPath,  flags, nullptr, nullptr, &softClick)  == MA_SUCCESS);
        hasError = (ma_sound_init_from_file(&engine, errorPath, flags, nullptr, nullptr, &errorClick) == MA_SUCCESS);
        return hasSoft && hasError;
    }

    void playSoftClick() {
        if (!hasSoft) return;
        ma_sound_seek_to_pcm_frame(&softClick, 0);
        ma_sound_start(&softClick);
    }

    void playErrorClick() {
        if (!hasError) return;
        ma_sound_seek_to_pcm_frame(&errorClick, 0);
        ma_sound_start(&errorClick);
    }

    void shutdown() {
        if (hasSoft)  { ma_sound_uninit(&softClick);  hasSoft = false; }
        if (hasError) { ma_sound_uninit(&errorClick); hasError = false; }
        if (ready)    { ma_engine_uninit(&engine);    ready = false; }
    }

    ~UISound() { shutdown(); }
};

static UISound gSound;

namespace Sound {

void start(const char* clickPath, const char* errorPath) {
    gSound.init(clickPath, errorPath);
}

void finish() { gSound.shutdown(); }
void playClick() { gSound.playSoftClick(); }
void playError() { gSound.playErrorClick(); }

} // namespace Sound