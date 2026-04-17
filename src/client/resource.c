#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "raylib.h"
#include "resource.h"

#if !defined(PLATFORM_WEB)
    #include <unistd.h>
    #include <limits.h>
    #include <libgen.h>
#endif

// Binary directory path storage
static char binaryDir[PATH_MAX] = {0};
static bool binaryDirInitialized = false;

// Font storage array
static Font fonts[FONT_SIZE_COUNT];

// Pixel sizes corresponding to each FontSize enum value
static const int fontPixelSizes[FONT_SIZE_COUNT] = {
    10, 12, 14, 16, 20, 24, 32, 48, 64, 80, 100
};

Font Resource_GetFont(FontSize size) {
    if (size >= 0 && size < FONT_SIZE_COUNT) {
        return fonts[size];
    }
    return fonts[FONT_SIZE_14]; // Default fallback
}

int Resource_GetFontPixelSize(FontSize size) {
    if (size >= 0 && size < FONT_SIZE_COUNT) {
        return fontPixelSizes[size];
    }
    return 14; // Default fallback
}

// Initialize binary directory path for resource loading
static void Resource_InitBinaryDir(void) {
    if (binaryDirInitialized) {
        return;
    }

    #if defined(PLATFORM_WEB)
        // Web platform doesn't need this
        binaryDirInitialized = true;
    #else
        char exePath[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
        if (len != -1) {
            exePath[len] = '\0';
            // Get directory part of the path
            char* dir = dirname(exePath);
            strncpy(binaryDir, dir, PATH_MAX - 1);
            binaryDir[PATH_MAX - 1] = '\0';
            binaryDirInitialized = true;
        }
    #endif
}

Image Resource_LoadImage(const char* fileName) {
    #if defined(PLATFORM_WEB)
        Image image = LoadImage(TextFormat("client/bin/textures/%s", fileName));
    #else
        Resource_InitBinaryDir();
        Image image = LoadImage(TextFormat("%s/textures/%s", binaryDir, fileName));
    #endif

    return image;
}

Texture2D Resource_LoadTexture(const char* fileName) {
    Image image = Resource_LoadImage(fileName);
    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);

    return texture;
}

void Resource_LoadFonts(void) {
    #if defined(PLATFORM_WEB)
        const char* fontPath = "client/bin/fonts/HackNerdFont-Regular.ttf";
    #else
        Resource_InitBinaryDir();
        char fontPath[PATH_MAX];
        snprintf(fontPath, PATH_MAX, "%s/fonts/HackNerdFont-Regular.ttf", binaryDir);
    #endif

    // Load all font sizes with bilinear filtering for smooth text rendering
    for (int i = 0; i < FONT_SIZE_COUNT; i++) {
        fonts[i] = LoadFontEx(fontPath, fontPixelSizes[i], NULL, 0);
        SetTextureFilter(fonts[i].texture, TEXTURE_FILTER_BILINEAR);
        GenTextureMipmaps(&fonts[i].texture);
    }
}

void Resource_UnloadFonts(void) {
    for (int i = 0; i < FONT_SIZE_COUNT; i++) {
        UnloadFont(fonts[i]);
    }
}
