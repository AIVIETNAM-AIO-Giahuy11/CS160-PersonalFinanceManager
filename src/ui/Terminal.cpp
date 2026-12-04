// src/ui/Terminal.cpp
#include "ui/Terminal.h"
#include <iostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

static bool gHasColor = false;
static bool gInteractive = false;

#ifdef _WIN32
static DWORD gOriginalMode = 0;
#endif

namespace Terminal {

void start() {
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    DWORD inMode = 0;
    bool outIsConsole = (GetConsoleMode(out, &gOriginalMode) != 0);
    bool inIsConsole = (GetConsoleMode(in, &inMode) != 0);
    gInteractive = outIsConsole && inIsConsole;
    // Flag 0x0004 = ENABLE_VIRTUAL_TERMINAL_PROCESSING (allows ANSI escape codes).
    gHasColor = outIsConsole && (SetConsoleMode(out, gOriginalMode | 0x0004) != 0);
#else
    gInteractive = (isatty(STDOUT_FILENO) != 0) && (isatty(STDIN_FILENO) != 0);
    gHasColor = (isatty(STDOUT_FILENO) != 0);
#endif
}

void finish() {
    if (gHasColor) {
        std::cout << "\x1b[0m" << std::flush; // Reset terminal colors
    }
#ifdef _WIN32
    if (gHasColor) {
        SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), gOriginalMode);
    }
#endif
}

bool hasColor() { return gHasColor; }

void clear() {
    // Only clear when running interactively; avoids messy output when redirected to a file.
    if (gInteractive && gHasColor) {
        std::cout << "\x1b[2J\x1b[H"; // ANSI: clear screen and move cursor to top-left
    }
}

} // namespace Terminal