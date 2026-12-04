// include/ui/Terminal.h
#pragma once

namespace Terminal {

// Enable ANSI color support on Windows and detect if running in a real terminal.
void start();

// Restore terminal colors and console mode before exiting.
void finish();

bool hasColor();
void clear();

}