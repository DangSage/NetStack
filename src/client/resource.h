/**
 * Copyright (c) 2021-2022 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef G_RESOURCE_H
#define G_RESOURCE_H

#include "raylib.h"

// Font size definitions for pixel-perfect rendering
typedef enum {
    FONT_SIZE_10 = 0,   // Chat, small labels
    FONT_SIZE_12,       // Small UI text
    FONT_SIZE_14,       // Default UI text
    FONT_SIZE_16,       // Medium UI text
    FONT_SIZE_20,       // Debug overlay, headings
    FONT_SIZE_24,       // Subheadings
    FONT_SIZE_32,       // Large headings
    FONT_SIZE_48,       // Display text
    FONT_SIZE_64,       // Large display
    FONT_SIZE_80,       // Title
    FONT_SIZE_COUNT
} FontSize;

// Get font for a specific size
Font Resource_GetFont(FontSize size);

// Get the actual pixel size for a FontSize enum
int Resource_GetFontPixelSize(FontSize size);

Image Resource_LoadImage(const char* fileName);
Texture2D Resource_LoadTexture(const char* fileName);
void Resource_LoadFonts(void);
void Resource_UnloadFonts(void);

#endif