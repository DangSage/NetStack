/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#if defined(PLATFORM_WEB)
    #include <emscripten/emscripten.h>
#endif

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <execinfo.h>
#include <unistd.h>
#include "raylib.h"
#include "raygui.h"
#include "raymath.h"
#include "rlgl.h"
#include "player.h"
#include "world.h"
#include "resource.h"
#include "screens.h"
#include "block.h"
#include "networkhandler.h"
#include "networking/client.h"
#include "chat.h"
#include "gamestate.h"
#include "../common/logger.h"

static volatile sig_atomic_t clientRunning = 1;

static void clientSignalHandler(int sig) {
    (void)sig;
    clientRunning = 0;
}

static void segfault_handler(int sig) {
    (void)sig;
    fprintf(stderr, "\n=== SEGMENTATION FAULT ===\n");
    fprintf(stderr, "Client crashed with SIGSEGV\n");
    
    // Try to print backtrace
    void *array[20];
    size_t size = backtrace(array, 20);
    fprintf(stderr, "Backtrace (%zu frames):\n", size);
    backtrace_symbols_fd(array, size, STDERR_FILENO);
    
    // Exit immediately
    _exit(1);
}


void GameLoop(void);

int main(int argc, char** argv) {

    // Default logging configuration
    const char* log_file = "client.log";
    LogLevel console_level = LOG_LEVEL_INFO;
    int verbosity = 0;
    
    // Check for command-line flags
    bool launchTestMode = false;
    bool autoConnect = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-chunktest") == 0) {
            launchTestMode = true;
            printf("[MAIN] Launch mode: Test mode (chunk testing)\n");
        } else if (strcmp(argv[i], "-a") == 0) {
            autoConnect = true;
            printf("[MAIN] Auto-connect enabled\n");
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            Network_name = argv[++i];
            printf("[MAIN] Set player name: %s\n", Network_name);
        } else if (strcmp(argv[i], "--ip") == 0 && i + 1 < argc) {
            Network_ip = argv[++i];
            printf("[MAIN] Set server IP: %s\n", Network_ip);
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            Network_port = atoi(argv[++i]);
            printf("[MAIN] Set server port: %d\n", Network_port);
        } else if (strcmp(argv[i], "-d") == 0) {
            verbosity = 1;
        } else if (strcmp(argv[i], "-dd") == 0) {
            verbosity = 2;
        } else if (strcmp(argv[i], "--log-file") == 0 && i + 1 < argc) {
            log_file = argv[++i];
        } else if (strcmp(argv[i], "--log-level") == 0 && i + 1 < argc) {
            const char* level_str = argv[++i];
            if (strcmp(level_str, "fatal") == 0) console_level = LOG_LEVEL_FATAL;
            else if (strcmp(level_str, "error") == 0) console_level = LOG_LEVEL_ERROR;
            else if (strcmp(level_str, "warn") == 0) console_level = LOG_LEVEL_WARN;
            else if (strcmp(level_str, "info") == 0) console_level = LOG_LEVEL_INFO;
            else if (strcmp(level_str, "debug") == 0) console_level = LOG_LEVEL_DEBUG;
            else if (strcmp(level_str, "trace") == 0) console_level = LOG_LEVEL_TRACE;
            else printf("[MAIN] Unknown log level: %s\n", level_str);
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("NetStack Client\n");
            printf("Usage: %s [options]\n", argv[0]);
            printf("\n");
            printf("Options:\n");
            printf("  -a                    Auto-connect to server\n");
            printf("  -n NAME               Set player name\n");
            printf("  --ip IP               Server IP address (default: 127.0.0.1)\n");
            printf("  --port PORT           Server port (default: 25565)\n");
            printf("  -chunktest            Launch in chunk test mode\n");
            printf("  -d                    Enable debug logging\n");
            printf("  -dd                   Enable trace logging (most verbose)\n");
            printf("  --log-file FILE       Log to specified file (default: client.log)\n");
            printf("  --log-level LEVEL     Set log level (fatal|error|warn|info|debug|trace)\n");
            printf("  --help, -h            Show this help\n");
            printf("\n");
            return 0;
        }
    }
    
    // Apply verbosity
    if (verbosity == 1) console_level = LOG_LEVEL_DEBUG;
    else if (verbosity == 2) console_level = LOG_LEVEL_TRACE;
    
    // client logger
    logger_init_with_file(log_file);
    logger_set_console_level(console_level);

    // Compute full address from IP and port
    static char fullAddress[128];
    snprintf(fullAddress, sizeof(fullAddress), "%s:%d", Network_ip, Network_port);
    Network_fullAddress = fullAddress;

    int screenWidth = 1280;
    int screenHeight = 720;

    // Initialization
    InitWindow(screenWidth, screenHeight, "NetStack");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetWindowState(FLAG_WINDOW_ALWAYS_RUN);
    SetExitKey(0);
    SetTraceLogLevel(LOG_WARNING);
    SetTargetFPS(60); 

    #if defined(PLATFORM_WEB)
        char *chunkShaderVs = 
            #include "chunk/shaders/chunk_shader_gl100.vs"
        ;
        char *chunkShaderFs = 
            #include "chunk/shaders/chunk_shader_gl100.fs"
        ;
    #else
        char *chunkShaderVs = 
            #include "chunk/shaders/chunk_shader.vs"
        ;
        char *chunkShaderFs = 
            #include "chunk/shaders/chunk_shader.fs"
        ;
    #endif

    Image Logo = Resource_LoadImage("midless.png"); 


    SetWindowIcon(Logo);

    // Load fonts
    Resource_LoadFonts();

    // Set global GUI font to match our resource system
    GuiSetFont(Resource_GetFont(FONT_SIZE_12));

    GameState_Init();

    Block_BuildDefinition();

    EntityModel_DefineAll();

    World_Init();


    Shader shader = LoadShaderFromMemory(chunkShaderVs, chunkShaderFs);
    Texture2D texture = Resource_LoadTexture("terrain.png");

    World_ApplyTexture(texture);
    World_ApplyShader(shader);

    Player_Init();

    bool exitProgram = false;
    pthread_t clientThread = 0;
    Screens_init(texture, &exitProgram);

    signal(SIGINT, clientSignalHandler);
    signal(SIGTERM, clientSignalHandler);
    signal(SIGSEGV, segfault_handler);

    if (autoConnect) {
        printf("[MAIN] Auto-connecting to %s:%d as '%s'\n", Network_ip, Network_port, Network_name);
        GameState_Set(GAME_STATE_CONNECTING);
        Screen_Switch(SCREEN_LOADING);
        
        // Ensure any previous network thread is fully terminated
        Network_WaitForThread();
        
        Network_threadState = 0;
#if !defined(PLATFORM_WEB)
        int result = pthread_create(&Network_clientThread, NULL, Client_Init, (void*)&Network_threadState);
        if (result != 0) {
            LOG_ERROR(NETWORK, "Failed to create network thread: error %d", result);
        } else {
            LOG_DEBUG(NETWORK, "Network thread started successfully");
        }
#else
        int result = pthread_create(&Network_clientThread, NULL, ClientWS_Init, (void*)&Network_threadState);
        if (result != 0) {
            LOG_ERROR(NETWORK, "Failed to create network thread: error %d", result);
        } else {
            LOG_DEBUG(NETWORK, "Network thread started successfully");
        }
#endif
    } else if (launchTestMode) {
        g_testMode = true;
        GameState_Set(GAME_STATE_CONNECTING);
        Screen_Switch(SCREEN_TEST_LOADING);
    }

    #if defined(PLATFORM_WEB)
        emscripten_set_main_loop(GameLoop, 0, 1);
    #else
        while (!WindowShouldClose() && !exitProgram && clientRunning) {
            GameLoop();
        }
        
        // Signal network thread to stop
        Network_threadState = -1;

        Network_WaitForThread();

        UnloadShader(shader);
        UnloadTexture(texture);
        World_Unload();
        Resource_UnloadFonts();

        CloseWindow();
    #endif

    logger_close();
    return 0;
}

void GameLoop(void) {
    Network_ReadQueue();
    Player_Update();
    World_Update();
    
    BeginDrawing();
        ClearBackground((Color) { 140, 210, 240, 255 });

        BeginMode3D(player.camera);
            World_Draw(player.camera.position);
            if (player.rayResult.hitBlockID != -1) {
                Block block = Block_GetDefinition(player.rayResult.hitBlockID);
                Vector3 blockSize = Vector3Subtract(block.maxBB, block.minBB);
                blockSize = Vector3Scale(blockSize, 1.0f / 16);
                Vector3 blockPos = (Vector3){
                    floor(player.rayResult.hitPos.x),
                    floor(player.rayResult.hitPos.y),
                    floor(player.rayResult.hitPos.z)
                };
                Vector3 selectionBoxPos = (Vector3){
                    blockPos.x + blockSize.x / 2,
                    blockPos.y + blockSize.y / 2,
                    blockPos.z + blockSize.z / 2
                };
                DrawCubeV(selectionBoxPos, (Vector3){blockSize.x + 0.02f, blockSize.y + 0.02f, blockSize.z + 0.02f}, (Color){255, 255, 255, 40});
            }
        EndMode3D();
        
        Screen_Make();

    EndDrawing();
}
