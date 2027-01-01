// War Chaos internationalisation: a translation layer that intercepts every
// DrawText/MeasureText call in the game (via macros at the end of gamedata.h)
// and substitutes the registered translation for exact English strings.
//
// Why interception rather than editing 500 call sites: the UI was written
// with inline literals, and a retrofit that touches every site is unreviewable.
// Here the dictionary is the single point of growth — add an entry and the
// string translates everywhere it appears. Dynamic TextFormat output passes
// through untranslated; high-value dynamic strings get explicit keys over time.
#pragma once

#include "raylib.h"

enum WcLanguage
{
    WC_LANG_ENGLISH = 0,
    WC_LANG_RUSSIAN = 1,
    WC_LANG_SPANISH = 2,
    WC_LANG_COUNT = 3
};

void WcSetLanguage(int language);

// Set the language and persist it to the shared ~/.war-chaos-language file
// the launcher reads — one picker choice covers both programs.
void WcSetLanguageAndShare(int language);

// Apply the launcher's picker choice when the shared file exists.
// Returns true when applied (callers treat it as newer than the save value).
bool WcApplySharedLanguage();
int WcGetLanguage();
const char* WcLanguageName(int language);   // native endonym for the picker

// Exact-match translation of an English UI string. Returns the input when the
// language is English or no entry exists — untranslated coverage degrades
// gracefully instead of breaking.
const char* WcTranslate(const char* english);

// The shared UI font with Cyrillic coverage, loaded lazily. Falls back to
// raylib's default when the TTF is missing — the game never hard-depends on
// the asset being present.
Font WcUiFont();
void WcUnloadUiFont();

// Interception entry points — the macros in gamedata.h route everything here.
void WcDrawTextImpl(const char* text, int posX, int posY, int fontSize, Color color);
int WcMeasureTextImpl(const char* text, int fontSize);
