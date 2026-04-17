/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#define RAYGUI_IMPLEMENTATION
#define RAYGUI_SUPPORT_ICONS
#include <pthread.h>
#include <math.h>
#include <string.h>
#include <unistd.h>
#include "raylib.h"
#include "raygui.h"
#include "screens.h"
#include "chat.h"
#include "player.h"
#include "world.h"
#include "block.h"
#include "networkhandler.h"
#include "packet.h"
#include "client.h"
#include "clientws.h"
#include "worldgenerator.h"
#include "resource.h"
#include "gamestate.h"

Screen Screen_Current = SCREEN_LOGIN;
bool Screen_cursorEnabled = false;
bool Screen_showDebug = true;
int screenHeight;
int screenWidth;
bool *exitGame;
Color uiColBg;
int maxFPSChoice = 0;
const char* maxFPS = "60";

Texture2D mapTerrain;

// Helper function for consistent text rendering with custom font
static void DrawTextWithFont(Font font, const char *text, int posX, int posY, int fontSize, Color color) {
    DrawTextEx(font, text, (Vector2){ (float)posX, (float)posY }, (float)fontSize, 1, color);
}

// Helper for shadowed text (common pattern in your code)
static void DrawTextWithShadow(Font font, const char *text, int posX, int posY, int fontSize, Color textColor, Color shadowColor) {
    DrawTextWithFont(font, text, posX + 1, posY + 1, fontSize, shadowColor);
    DrawTextWithFont(font, text, posX, posY, fontSize, textColor);
}

void Screens_init(Texture2D terrain, bool *exit) {
    mapTerrain = terrain;
    exitGame = exit;

    //Set global text size for all GUI elements
    GuiSetStyle(DEFAULT, TEXT_SIZE, 12);

    //Set textbox padding for better text fit
    GuiSetStyle(TEXTBOX, TEXT_PADDING, 12);

    //Set UI colors
    GuiSetStyle(BUTTON, BORDER_COLOR_NORMAL,    0x445588ff); 
    GuiSetStyle(BUTTON, BASE_COLOR_NORMAL,      0xffffff00); 
    GuiSetStyle(BUTTON, TEXT_COLOR_NORMAL,      0xffffffff); 
    GuiSetStyle(BUTTON, BORDER_COLOR_FOCUSED,   0x88aaffff); 
    GuiSetStyle(BUTTON, BASE_COLOR_FOCUSED,     0x4477ccff); 
    GuiSetStyle(BUTTON, TEXT_COLOR_FOCUSED,     0xffffffff); 
    GuiSetStyle(BUTTON, BORDER_COLOR_PRESSED,   0x6666ffff); 
    GuiSetStyle(BUTTON, BASE_COLOR_PRESSED,     0x3355aaff); 
    GuiSetStyle(BUTTON, TEXT_COLOR_PRESSED,     0xffffffff); 

    GuiSetStyle(SLIDER, BORDER_COLOR_NORMAL,    0xffffffff); 
    GuiSetStyle(SLIDER, BASE_COLOR_NORMAL,      0x00000000); 
    GuiSetStyle(SLIDER, TEXT_COLOR_NORMAL,      0xffffffff); 
    GuiSetStyle(SLIDER, BORDER_COLOR_FOCUSED,   0xf1f1f1ff); 
    GuiSetStyle(SLIDER, TEXT_COLOR_FOCUSED,     0xf1f1f1ff); 
    GuiSetStyle(SLIDER, BASE_COLOR_PRESSED,     0xfcffffff); 
    GuiSetStyle(SLIDER, BORDER_COLOR_PRESSED,   0xfcffffff); 
    GuiSetStyle(SLIDER, TEXT_COLOR_PRESSED,     0xffffffff); 
    GuiSetStyle(SLIDER, BORDER_WIDTH,           2); 
    
    GuiSetStyle(PROGRESSBAR, BORDER_COLOR_NORMAL,   0xffffffff); 
    GuiSetStyle(PROGRESSBAR, BORDER_COLOR_PRESSED,  0xfbf8f8ff); 
    GuiSetStyle(PROGRESSBAR, BASE_COLOR_PRESSED,    0xf8fbfbff); 
    
    GuiSetStyle(TEXTBOX, BORDER_COLOR_NORMAL,   0xffffffff); 
    GuiSetStyle(TEXTBOX, BASE_COLOR_NORMAL,     0xffffffff); 
    GuiSetStyle(TEXTBOX, TEXT_COLOR_NORMAL,     0xfdf9f9ff); 
    GuiSetStyle(TEXTBOX, BASE_COLOR_FOCUSED,    0xc7effeff); 
    GuiSetStyle(TEXTBOX, BORDER_COLOR_PRESSED,  0x0392c7ff); 
    GuiSetStyle(TEXTBOX, TEXT_COLOR_PRESSED,    0x338bafff); 
}

void Screen_MakeGame(void) {
    //Draw debug infos
    if (Screen_showDebug || g_testMode) {
        Font font = Resource_GetFont(FONT_SIZE_20);
        int yOffset = 8;

        if (g_testMode) {
            // Test mode statistics overlay
            const char* titleText = "=== CHUNK TEST MODE ===";
            DrawTextWithShadow(font, titleText, 8, yOffset, 20, WHITE, BLACK);
            yOffset += 25;

            const char* statsText = TextFormat(
                "FPS: %d | Chunks: %d/%d visible | Faces: %d | Vertices: %d",
                GetFPS(),
                g_testStats.visibleChunks,
                g_testStats.totalChunks,
                g_testStats.totalFaces,
                g_testStats.totalVertices
            );
            DrawTextWithShadow(font, statsText, 8, yOffset, 20, WHITE, BLACK);
            yOffset += 25;

            const char* posText = TextFormat(
                "Position: X:%.1f Y:%.1f Z:%.1f",
                player.position.x, player.position.y, player.position.z
            );
            DrawTextWithShadow(font, posText, 8, yOffset, 20, WHITE, BLACK);
            yOffset += 25;

            const char* controlsText = "R: Regenerate | F3: Toggle stats | Shift: Fly fast";
            DrawTextWithShadow(font, controlsText, 8, yOffset, 20, WHITE, BLACK);
        } else if (Screen_showDebug) {
            // Normal debug display
            const char* versionText = "NetStack Sandbox v0.1 alpha";
            DrawTextWithShadow(font, versionText, 8, 8, 20, WHITE, BLACK);

            const char* coordText = TextFormat("X: %i Y: %i Z: %i", 
                (int)player.position.x, (int)player.position.y, (int)player.position.z);
            
            const char* debugText;
            if (Network_connectedToServer) {
                debugText = TextFormat("%2i FPS %2i PING", GetFPS(), Network_ping);
            } else {
                debugText = TextFormat("%2i FPS", GetFPS());
            }

            DrawTextWithShadow(font, debugText, 8, 28, 20, WHITE, BLACK);
            DrawTextWithShadow(font, coordText, 8, 48, 20, WHITE, BLACK);
        }
    }

    //Draw crosshair
    DrawRectangle(screenWidth / 2 - 4, screenHeight / 2 - 1, 8, 2, uiColBg);
    DrawRectangle(screenWidth / 2 - 1, screenHeight / 2 + 1,  2, 3, uiColBg);
    DrawRectangle(screenWidth / 2 - 1, screenHeight / 2 - 4,  2, 3, uiColBg);

    //Draw Block Selected
    Block blockDef = Block_GetDefinition(player.blockSelected);
    int texI = blockDef.textures[4];
    int texX = texI % 16 * 16;
    int texY = texI / 16 * 16;

    Rectangle texRec = (Rectangle) {
        texX + 16 - blockDef.maxBB.x, 
        texY + 16 - blockDef.maxBB.y, 
        (blockDef.maxBB.x - blockDef.minBB.x), 
        (blockDef.maxBB.y - blockDef.minBB.y)
    };

    Rectangle destRec = (Rectangle) { 
        screenWidth - 80 + (blockDef.minBB.x * 4), 
        16 + ((16 - blockDef.maxBB.y) * 4), 
        (blockDef.maxBB.x - blockDef.minBB.x) * 4, 
        (blockDef.maxBB.y - blockDef.minBB.y) * 4
    };

    DrawTexturePro(mapTerrain, texRec, destRec, (Vector2) {0, 0}, 0, WHITE);

    // Water overlay when player is in water
    if (Player_IsInWater()) {
        // Water texture overlay (texture ID 14 from terrain atlas, 16x16 tile)
        // Water block uses texture ID 14 (all sides) - at column 14, row 0 in 16x16 grid
        Rectangle waterTexRec = (Rectangle) {224, 0, 16, 16}; // (14*16=224, 0*16=0)
        Rectangle waterDestRec = (Rectangle) {0, 0, screenWidth, screenHeight};
        // Draw with transparency (white tint with alpha for see-through effect)
        DrawTexturePro(mapTerrain, waterTexRec, waterDestRec, (Vector2){0, 0}, 0, (Color){255, 255, 255, 120});
    }

    //Draw Chat
    Chat_Draw((Vector2){16, screenHeight - 52}, uiColBg);
}

void Screen_MakePause(void) {
    DrawRectangle(0, 0, screenWidth, screenHeight, uiColBg);

    int offsetY = screenHeight / 2 - 75;
    int offsetX = screenWidth / 2 - 100;

    int index = 0;

    //Continue Button
    if (GuiButton((Rectangle) {offsetX , offsetY + (index++ * 35), 200, 30 }, "Continue")) {
        printf("[DEBUG] Continue button clicked - switching to SCREEN_GAME\n");
        Screen_Switch(SCREEN_GAME);
        DisableCursor();
        Screen_cursorEnabled = false;
        return; // Prevent other buttons from being processed
    }

    //Options Button
    if (GuiButton((Rectangle) {offsetX, offsetY + (index++ * 35), 200, 30 }, "Options")) {
        printf("[DEBUG] Options button clicked\n");
        Screen_Switch(SCREEN_OPTIONS);
        return; // Prevent other buttons from being processed
    }

    //Main Menu Button
    if (GuiButton((Rectangle) {offsetX, offsetY + (index++ * 35), 200, 30 }, "Main Menu")) {
        printf("[DEBUG] Main Menu button clicked - Network_connectedToServer=%d\n", Network_connectedToServer);
        if (Network_connectedToServer) {
            Network_Disconnect(NULL);
            // Wait for network thread to finish before unloading world
            Network_WaitForThread();
            World_Unload();
        } else {
            Screen_Switch(SCREEN_LOGIN);
            Screen_cursorEnabled = false;
            World_Unload();
        }
        return; // Prevent other buttons from being processed
    }

    //Quit Button
    if (GuiButton((Rectangle) {offsetX, offsetY + (index++ * 35), 200, 30 }, "Quit")) {
        *exitGame = true;
        return; // Prevent other buttons from being processed
    }
}

void Screen_MakeOptions(void) {
    DrawRectangle(0, 0, screenWidth, screenHeight, uiColBg);

    int offsetY = screenHeight / 2 - 75;
    int offsetX = screenWidth / 2 - 100;

    Font defaultFont = Resource_GetFont(FONT_SIZE_12);

    const char* drawDistanceTxt = TextFormat("Draw Distance: %i", world.drawDistance);

    //Draw distance Slider
    float drawDistanceFloat = (float)world.drawDistance;
    GuiSlider((Rectangle) {offsetX, offsetY, 200, 30 }, "", "", &drawDistanceFloat, 2, 16);
    int newDrawDistance = (int)drawDistanceFloat;
    
    // Draw slider label with proper Vector2
    Vector2 sizeText = MeasureTextEx(defaultFont, drawDistanceTxt, 10, 1);
    DrawTextEx(defaultFont, drawDistanceTxt, 
               (Vector2){offsetX + 100 - sizeText.x / 2, offsetY + 15 - sizeText.y / 2}, 
               10, 1, WHITE);

    if (newDrawDistance != world.drawDistance) {
        if (newDrawDistance > world.drawDistance) {
            world.drawDistance = newDrawDistance;
            World_LoadChunks();
        } else {
            world.drawDistance = newDrawDistance;
            World_Reload();
        }

        if (Network_connectedToServer) {
            Network_Send(Packet_SetDrawDistance(world.drawDistance));
        }
    }

    offsetY += 35;

    //Draw Debug Button
    const char* debugStateTxt = Screen_showDebug ? "ON" : "OFF";
    const char* showDebugTxt = TextFormat("Show Debug: %s", debugStateTxt);
    if (GuiButton((Rectangle) {offsetX, offsetY, 200, 30 }, showDebugTxt)) {
        Screen_showDebug = !Screen_showDebug;
    }

    offsetY += 35;

    //Draw Max FPS
    const char* maxFPSTxt = TextFormat("Max FPS: %s", maxFPS);
    if (GuiButton((Rectangle) {offsetX, offsetY, 200, 30 }, maxFPSTxt)) {
        maxFPSChoice = (maxFPSChoice + 1) % 3; // Simplified cycling
        if (maxFPSChoice == 0) {
            maxFPS = "60";
            SetTargetFPS(60);
        } else if (maxFPSChoice == 1) {
            maxFPS = "120";
            SetTargetFPS(120);
        } else if (maxFPSChoice == 2) {
            maxFPS = "Unlimited";
            SetTargetFPS(0);
        }
    }

    offsetY += 35;

    //Back Button
    if (GuiButton((Rectangle) {offsetX, offsetY, 200, 30 }, "Back")) {
        Screen_Switch(SCREEN_PAUSE);
    }
}

void Screen_MakeJoining(void) {
    DrawRectangle(0, 0, screenWidth, screenHeight, BLACK);
    Font font = Resource_GetFont(FONT_SIZE_20);
    int fontSize = Resource_GetFontPixelSize(FONT_SIZE_20);
    DrawTextEx(font, "Joining Server...",
               (Vector2){ screenWidth / 2 - 80, screenHeight / 2 - 30 },
               fontSize, 1, WHITE);
}

char name_input[16] = "Player";
char ip_input[128] = "localhost";
char port_input[5] = "25565";

bool login_editMode = false;
bool ip_editMode = false;
bool port_editMode = false;

void Screen_MakeLogin(void) {
    if(IsCursorHidden()) EnableCursor();
    DrawRectangle(0, 0, screenWidth, screenHeight, BLACK);

    const char *title = "NETSTACK SANDBOX";
    const char *subtitle = "Insecure Multiplayer Node Platform";
    int centerX = screenWidth / 2;
    int centerY = screenHeight / 2;

    // Font definitions
    Font fontTitle = Resource_GetFont(FONT_SIZE_80);
    int fontSizeTitle = Resource_GetFontPixelSize(FONT_SIZE_80);
    Font fontSubtitle = Resource_GetFont(FONT_SIZE_20);
    int fontSizeSubtitle = Resource_GetFontPixelSize(FONT_SIZE_20);
    Font fontLabel = Resource_GetFont(FONT_SIZE_20);
    int fontSizeLabel = Resource_GetFontPixelSize(FONT_SIZE_20);
    Font fontButton = Resource_GetFont(FONT_SIZE_24);
    int fontSizeButton = Resource_GetFontPixelSize(FONT_SIZE_24);

    // Title and subtitle positioning
    int titleWidth = (int)MeasureTextEx(fontTitle, title, fontSizeTitle, 1).x;
    int titleY = centerY - 200;
    DrawTextEx(fontTitle, title,
               (Vector2){ (float)(centerX - titleWidth / 2), (float)titleY },
               fontSizeTitle, 1, WHITE);

    int subtitleWidth = (int)MeasureTextEx(fontSubtitle, subtitle, fontSizeSubtitle, 1).x;
    int subtitleY = titleY + fontSizeTitle + 10;
    DrawTextEx(fontSubtitle, subtitle,
               (Vector2){ (float)(centerX - subtitleWidth / 2), (float)subtitleY },
               fontSizeSubtitle, 1, GRAY);

    // Form layout
    int formStartY = subtitleY + 60;
    int elementWidth = 300;
    int elementHeight = 40;
    int labelSpacing = 8;      // Space between label and input field
    int fieldSpacing = 50;     // Space between different input fields
    int fieldX = centerX - elementWidth / 2;

    // Player Name field
    int nameLabelY = formStartY;
    DrawTextEx(fontLabel, "Player Name:",
               (Vector2){ (float)fieldX, (float)nameLabelY },
               fontSizeLabel, 1, WHITE);
    int nameFieldY = nameLabelY + fontSizeLabel + labelSpacing;
    if (GuiTextBox((Rectangle) { fieldX, nameFieldY, elementWidth, elementHeight },
                   name_input, 20, login_editMode)) {
        login_editMode = !login_editMode;
    }

    // Server Address field
    int ipLabelY = nameFieldY + fieldSpacing;
    DrawTextEx(fontLabel, "Server Address:",
               (Vector2){ (float)fieldX, (float)ipLabelY },
               fontSizeLabel, 1, WHITE);
    int ipFieldY = ipLabelY + fontSizeLabel + labelSpacing;
    
    // Port field (on same line as IP for compactness)
    int portWidth = 80;
    int gap = 15;
    int ipWidth = elementWidth - portWidth - gap;
    int portX = fieldX + ipWidth + gap;
    
    if (GuiTextBox((Rectangle) { fieldX, ipFieldY, ipWidth, elementHeight },
                   ip_input, 128, ip_editMode)) {
        ip_editMode = !ip_editMode;
    }

    // Port field label and input
    int portLabelY = ipLabelY;
    DrawTextEx(fontLabel, "Port:",
               (Vector2){ (float)portX, (float)portLabelY },
               fontSizeLabel, 1, WHITE);
    int portFieldY = ipFieldY;
    if (GuiTextBox((Rectangle) { portX, portFieldY, portWidth, elementHeight },
                   port_input, 5, port_editMode)) {
        port_editMode = !port_editMode;
    }

    // Join Sandbox button
    GuiSetFont(fontButton);
    int buttonY = ipFieldY + elementHeight + 10;
    if (GuiButton((Rectangle) { fieldX, buttonY, elementWidth, elementHeight }, "Join Sandbox")) {
        DisableCursor();
        GameState_Set(GAME_STATE_CONNECTING);
        Screen_Switch(SCREEN_LOADING);
        
        // Ensure any previous network thread is fully terminated
        Network_WaitForThread();
        
        Network_threadState = 0;
        Network_name = name_input;
        Network_ip = ip_input;
        Network_port = TextToInteger(port_input);

        static char fullAddress[128];
        snprintf(fullAddress, sizeof(fullAddress), "%s:%s", ip_input, port_input);

        Network_fullAddress = fullAddress;

        // Start Client on a new thread
#if !defined(PLATFORM_WEB)
            pthread_create(&Network_clientThread, NULL, Client_Init, (void*)&Network_threadState);
#else
            pthread_create(&Network_clientThread, NULL, ClientWS_Init, (void*)&Network_threadState);
#endif
    }

    // Quit button
    int quitButtonY = buttonY + elementHeight + 10;
    if (GuiButton((Rectangle) { fieldX, quitButtonY, elementWidth, elementHeight }, "Quit")) {
        *exitGame = true;
    }

    // Restore default GUI font
    GuiSetFont(Resource_GetFont(FONT_SIZE_14));
}

bool loadingNextFrame = false;
void Screen_MakeLoading(void) {
    DrawRectangle(0, 0, screenWidth, screenHeight, BLACK);

    Font font = Resource_GetFont(FONT_SIZE_20);
    int fontSize = Resource_GetFontPixelSize(FONT_SIZE_20);

    const char* text;

    // Show different messages based on game state
    if (GameState_Get() == GAME_STATE_CONNECTING) {
        if (!Network_connectedToServer) {
            text = "Connecting to server...";
        } else {
            text = "Connected! Loading world...";
        }
    } else {
        text = "Loading World";
    }

    Vector2 textSize = MeasureTextEx(font, text, fontSize, 1);
    Vector2 textPos = {screenWidth / 2 - textSize.x / 2, screenHeight / 2 - textSize.y / 2};
    DrawTextEx(font, text, textPos, fontSize, 1, WHITE);

    if(loadingNextFrame && GameState_Get() != GAME_STATE_CONNECTING) {
        World_LoadSingleplayer();
        loadingNextFrame = false;
    }
    loadingNextFrame = true;
}

static int testLoadingChunksBuilt = 0;
static int testLoadingTotalChunks = 0;

void TestLoadingCallback(void) {
    testLoadingChunksBuilt++;
}

bool testLoadingNextFrame = false;
void Screen_MakeTestLoading(void) {
    DrawRectangle(0, 0, screenWidth, screenHeight, BLACK);

    Font font = Resource_GetFont(FONT_SIZE_20);
    int fontSize = Resource_GetFontPixelSize(FONT_SIZE_20);
    const char* text = TextFormat("Loading Test Chunks: %d/%d", testLoadingChunksBuilt, testLoadingTotalChunks);
    Vector2 textSize = MeasureTextEx(font, text, fontSize, 1);
    Vector2 textPos = {screenWidth / 2 - textSize.x / 2, screenHeight / 2 - textSize.y / 2};
    DrawTextEx(font, text, textPos, fontSize, 1, WHITE);

    if(testLoadingNextFrame) {
        testLoadingChunksBuilt = 0;
        testLoadingTotalChunks = 1; // Single isolated chunk for testing
        World_loadingCallback = TestLoadingCallback;
        World_LoadTestMode();
        World_loadingCallback = NULL;
        testLoadingNextFrame = false;
    }
    testLoadingNextFrame = true;
}

void Screen_MakeConnectionError(void) {
    // Safety check: if no error message, go to login
    if (Network_lastErrorMsg[0] == '\0') {
        Screen_Switch(SCREEN_LOGIN);
        return;
    }
    
    if(IsCursorHidden()) EnableCursor();
    DrawRectangle(0, 0, screenWidth, screenHeight, BLACK);
    
    Font font = Resource_GetFont(FONT_SIZE_20);
    int fontSize = Resource_GetFontPixelSize(FONT_SIZE_20);
    
    // Error message
    const char* text = Network_lastErrorMsg;
    Vector2 textSize = MeasureTextEx(font, text, fontSize, 1);
    Vector2 textPos = {screenWidth / 2 - textSize.x / 2, screenHeight / 2 - textSize.y / 2};
    DrawTextEx(font, text, textPos, fontSize, 1, WHITE);
 
    // Back to Login button
    Font fontButton = Resource_GetFont(FONT_SIZE_24);
    GuiSetFont(fontButton);
    int buttonWidth = 200;
    int buttonHeight = 50;
    int buttonY = screenHeight / 2 + textSize.y + 20;
    
    if (GuiButton((Rectangle) { screenWidth / 2 - buttonWidth / 2, buttonY, buttonWidth, buttonHeight }, "Back to Login")) {
        Network_lastErrorMsg[0] = '\0'; // Clear error message
        Screen_Switch(SCREEN_LOGIN);
    }
}

void Screen_Make(void) {
    screenHeight = GetScreenHeight();
    screenWidth = GetScreenWidth();

    uiColBg = (Color){ 0, 0, 0, 80 };

    if (Screen_Current == SCREEN_GAME)
        Screen_MakeGame();
    else if (Screen_Current == SCREEN_PAUSE)
        Screen_MakePause();
    else if(Screen_Current == SCREEN_LOADING)
        Screen_MakeLoading();
    else if(Screen_Current == SCREEN_TEST_LOADING)
        Screen_MakeTestLoading();
    else if (Screen_Current == SCREEN_JOINING)
        Screen_MakeJoining();
    else if (Screen_Current == SCREEN_LOGIN)
        Screen_MakeLogin();
    else if (Screen_Current == SCREEN_OPTIONS)
        Screen_MakeOptions();
    else if (Screen_Current == SCREEN_CONNECTION_ERROR)
        Screen_MakeConnectionError();
}

void Screen_Switch(Screen screen) {
    Screen_Current = screen;
}
