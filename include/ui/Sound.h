#pragma once

namespace Sound {

// Load click and error sound effects; fails silently if audio device or files are missing.
void start(const char* clickPath = "assets/click.mp3",
           const char* errorPath = "assets/error.mp3");

// Release audio resources before exiting.
void finish();

void playClick();
void playError();

} // namespace Sound