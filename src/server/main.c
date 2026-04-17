/**
 * Copyright (c) 2021-2022 Sirvoid
 *
 * NetStack Server Main Entry Point
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/prctl.h>
#include "raylib.h"
#include "server.h"
#include "serverwss.h"
#include "world.h"
#include "entity.h"
#include "stb_ds.h"
#include "networkhandler.h"
#include "scripting/luaengine.h"
#include "scripting/luadefinition.h"
#include "utils.h"
#include "config.h"
#include "commands.h"

#include "../common/logger.h"
#include "../common/block_def.h"


volatile int serverRunning = 1;
volatile int serverReady = 0;

// Signal handler for graceful shutdown
void signalHandler(int sig) {
    (void)sig;
    LOG_INFO(SYSTEM, "\nReceived shutdown signal...\n");
    serverRunning = 0;
}

// Count connected players
int getPlayerCount(void) {
    int count = 0;
    for (int i = 0; i < WORLD_MAX_PLAYERS; i++) {
        if (world.players[i] != NULL) {
            count++;
        }
    }
    return count;
}

// Print help message (categorized)
void printHelp(const char* category) {
    if (category == NULL || strcmp(category, "all") == 0 || strcmp(category, "general") == 0) {
        LOG_INFO(SYSTEM, "\n=== General Commands ===\n");
        LOG_INFO(SYSTEM, "  status        - Show server status overview");
        LOG_INFO(SYSTEM, "  players       - List connected players");
        LOG_INFO(SYSTEM, "  chunks        - Show loaded chunk count");
        LOG_INFO(SYSTEM, "  help [cat]    - Show help (general, log, world, network)");
        LOG_INFO(SYSTEM, "  clear         - Clear the console screen");
        LOG_INFO(SYSTEM, "  quit          - Stop the server");
        LOG_INFO(SYSTEM, "");
    }
    
    if (category == NULL || strcmp(category, "all") == 0 || strcmp(category, "log") == 0) {
        LOG_INFO(SYSTEM, "=== Logging Commands ===\n");
        LOG_INFO(SYSTEM, "  log level <level>     - Set log level (fatal, error, warn, info, debug, trace)");
        LOG_INFO(SYSTEM, "  log categories        - List all log categories");
        LOG_INFO(SYSTEM, "  log filter <cat> on|off - Enable/disable specific category");
        LOG_INFO(SYSTEM, "  log status            - Show current logging configuration");
        LOG_INFO(SYSTEM, "");
    }
    
    if (category == NULL || strcmp(category, "all") == 0 || strcmp(category, "world") == 0) {
        LOG_INFO(SYSTEM, "=== World Commands ===\n");
        LOG_INFO(SYSTEM, "  say <msg>     - Broadcast message to all players");
        LOG_INFO(SYSTEM, "  save world    - Force save world data");
        LOG_INFO(SYSTEM, "  reload config - Reload server_config.lua");
        LOG_INFO(SYSTEM, "");
    }
    
    if (category == NULL || strcmp(category, "all") == 0 || strcmp(category, "player") == 0) {
        LOG_INFO(SYSTEM, "=== Player Commands ===\n");
        LOG_INFO(SYSTEM, "  admin <player>  - Grant admin permissions to player");
        LOG_INFO(SYSTEM, "  revoke <player> - Revoke admin permissions");
        LOG_INFO(SYSTEM, "  admins          - List all admins");
        LOG_INFO(SYSTEM, "  kick <player>   - Disconnect player");
        LOG_INFO(SYSTEM, "");
    }
    
    if (category == NULL || strcmp(category, "all") == 0) {
        LOG_INFO(SYSTEM, "========================\n");
    }
}

// Print server status
void printStatus(void) {
    LOG_INFO(SYSTEM, "\n=== Server Status ===");
    LOG_INFO(SYSTEM, "  Players: %d / %d", getPlayerCount(), WORLD_MAX_PLAYERS);
    LOG_INFO(SYSTEM, "  Chunks:  %d loaded", (int)hmlen(world.chunks));
    LOG_INFO(SYSTEM, "  Uptime:  TODO"); // TODO: Add uptime tracking
    LOG_INFO(SYSTEM, "  Ready:   %s", serverReady ? "Yes" : "No");
    LOG_INFO(SYSTEM, "=====================");
}

// Extended status with more details
void printStatusExtended(void) {
    LOG_INFO(SYSTEM, "\n=== Extended Server Status ===");
    LOG_INFO(SYSTEM, "  Players: %d / %d", getPlayerCount(), WORLD_MAX_PLAYERS);
    LOG_INFO(SYSTEM, "  Chunks:  %d loaded", (int)hmlen(world.chunks));
    
    // Count entities by type
    int entity_counts[256] = {0};
    int total_entities = 0;
    for (int i = 0; i < WORLD_MAX_ENTITIES; i++) {
        if (world.entities[i].type != 0) {
            entity_counts[world.entities[i].type]++;
            total_entities++;
        }
    }
    LOG_INFO(SYSTEM, "  Entities: %d total", total_entities);
    
    LOG_INFO(SYSTEM, "=====================");
}

// List all connected players
void printPlayers(void) {
    int count = getPlayerCount();
    LOG_INFO(SYSTEM, "\n=== Connected Players (%d) ===", count);
    if (count == 0) {
        LOG_INFO(SYSTEM, "  (no players connected)");
    } else {
        for (int i = 0; i < WORLD_MAX_PLAYERS; i++) {
            if (world.players[i] != NULL) {
                LOG_INFO(SYSTEM, "  [%d] %s%s", 
                    world.players[i]->id,
                    world.players[i]->name,
                    world.players[i]->isWeb ? " (web)" : "");
            }
        }
    }
    LOG_INFO(SYSTEM, "==============================");
}

// Print chunk count
void printChunks(void) {
    LOG_INFO(SYSTEM, "\n=== Chunks ===");
    LOG_INFO(SYSTEM, "  Loaded: %d", (int)hmlen(world.chunks));
    LOG_INFO(SYSTEM, "==============");
}

// Handle log-related commands (simplified - no categories)
void processLogCommand(char *args) {
    char command[64];
    char param1[64];
    char param2[64];
    
    if (sscanf(args, "%63s %63s %63s", command, param1, param2) < 1) {
        LOG_WARN(SYSTEM, "Usage: log <level|console|status> [args]");
        return;
    }
    
    if (strcmp(command, "level") == 0) {
        if (strlen(param1) == 0) {
            LOG_INFO(SYSTEM, "Current log level: %d", logger_get_console_level());
            return;
        }
        
        LogLevel level;
        if (strcmp(param1, "fatal") == 0) level = LOG_LEVEL_FATAL;
        else if (strcmp(param1, "error") == 0) level = LOG_LEVEL_ERROR;
        else if (strcmp(param1, "warn") == 0) level = LOG_LEVEL_WARN;
        else if (strcmp(param1, "info") == 0) level = LOG_LEVEL_INFO;
        else if (strcmp(param1, "debug") == 0) level = LOG_LEVEL_DEBUG;
        else if (strcmp(param1, "trace") == 0) level = LOG_LEVEL_TRACE;
        else {
            LOG_WARN(SYSTEM, "Invalid log level. Use: fatal, error, warn, info, debug, trace");
            return;
        }
        
        logger_set_console_level(level);
        LOG_INFO(SYSTEM, "Log level set to: %s", param1);
        
    } else if (strcmp(command, "console") == 0) {
        if (strlen(param1) == 0) {
            LOG_INFO(SYSTEM, "Console output: %s", logger_config.log_to_console ? "ON" : "OFF");
            return;
        }
        
        int enable = 0;
        if (strcmp(param1, "on") == 0 || strcmp(param1, "1") == 0 || strcmp(param1, "yes") == 0) {
            enable = 1;
        } else if (strcmp(param1, "off") == 0 || strcmp(param1, "0") == 0 || strcmp(param1, "no") == 0) {
            enable = 0;
        } else {
            LOG_WARN(SYSTEM, "Invalid value. Use 'on' or 'off'");
            return;
        }
        
        logger_set_console_output(enable);
        LOG_INFO(SYSTEM, "Console output %s", enable ? "enabled" : "disabled");
        
    } else if (strcmp(command, "status") == 0) {
        LOG_INFO(SYSTEM, "\n=== Logging Status ===");
        LOG_INFO(SYSTEM, "  Console level: %s", log_level_names[logger_get_console_level()]);
        LOG_INFO(SYSTEM, "  File level:    %s", log_level_names[logger_get_file_level()]);
        LOG_INFO(SYSTEM, "  File:          %s", logger_config.log_file_path[0] ? logger_config.log_file_path : "(none)");
        LOG_INFO(SYSTEM, "=====================");
        
    } else {
        LOG_WARN(SYSTEM, "Unknown log command: %s", command);
        LOG_WARN(SYSTEM, "Use: log <level|console|status>");
    }
}

// Process a command line
void processCommand(char *line) {
    // Remove trailing newline if present
    size_t len = strlen(line);
    if (len > 0 && line[len - 1] == '\n') {
        line[len - 1] = '\0';
        len--;
    }
    
    // Skip empty lines
    if (len == 0) return;
    
    // Parse command
    if (strcmp(line, "help") == 0 || strcmp(line, "?") == 0) {
        printHelp("all");
    } else if (strncmp(line, "help ", 5) == 0) {
        printHelp(line + 5);
    } else if (strcmp(line, "status") == 0) {
        printStatus();
    } else if (strcmp(line, "status extended") == 0) {
        printStatusExtended();
    } else if (strcmp(line, "players") == 0) {
        printPlayers();
    } else if (strcmp(line, "chunks") == 0) {
        printChunks();
    } else if (strncmp(line, "say ", 4) == 0) {
        const char *message = line + 4;
        if (strlen(message) > 0) {
            char formattedMsg[256];
            snprintf(formattedMsg, sizeof(formattedMsg), "[Server] %s", message);
            World_SendMessage(formattedMsg);
            LOG_INFO(CHAT, "Broadcasted: %s", formattedMsg);
        }
    } else if (strncmp(line, "admin ", 6) == 0) {
        const char *playerName = line + 6;
        Commands_GrantAdmin(playerName);
    } else if (strncmp(line, "revoke ", 7) == 0) {
        const char *playerName = line + 7;
        Commands_RevokeAdmin(playerName);
    } else if (strcmp(line, "admins") == 0) {
        LOG_INFO(SYSTEM, "Admin management - use 'admin <player>' to grant permissions");
    } else if (strncmp(line, "kick ", 5) == 0) {
        const char *playerName = line + 5;
        LOG_WARN(SYSTEM, "Kick command not yet implemented for: %s", playerName);
    } else if (strncmp(line, "save world", 10) == 0) {
        LOG_INFO(WORLD, "World save command not yet implemented");
    } else if (strncmp(line, "reload config", 13) == 0) {
        LOG_INFO(SYSTEM, "Reloading config...");
        Config_LoadFromFile("server_config.lua");
        LOG_INFO(SYSTEM, "Config reloaded");
    } else if (strcmp(line, "clear") == 0) {
        // Clear screen using ANSI escape codes
        printf("\033[H\033[2J");
        fflush(stdout);
    } else if (strncmp(line, "log ", 4) == 0) {
        processLogCommand(line + 4);
    } else if (strcmp(line, "quit") == 0 || strcmp(line, "exit") == 0 || strcmp(line, "stop") == 0) {
        LOG_INFO(SYSTEM, "Shutting down server...");
        serverRunning = 0;
    } else {
        LOG_WARN(SYSTEM, "Unknown command: %s (type 'help' for commands)", line);
    }
}



// Parse command line arguments
void parseArguments(int argc, char** argv, char** config_file, int* port, char** log_file, LogLevel* log_level) {
    // Default values
    *config_file = "server_config.lua";
    *port = 25565;
    *log_file = "server.log";
    *log_level = LOG_LEVEL_INFO;
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("NetStack Server\n");
            printf("Usage: %s [options]\n", argv[0]);
            printf("\nOptions:\n");
            printf("  --port <port>       Server port (default: 25565)\n");
            printf("  --config <file>     Config file (default: server_config.lua)\n");
            printf("  --log-file <file>   Log file (default: server.log)\n");
            printf("  --log-level <level> Log level: fatal, error, warn, info, debug, trace\n");
            printf("  -d                  Shortcut for --log-level debug\n");
            printf("  -dd                 Shortcut for --log-level trace\n");
            printf("  --help, -h          Show this help\n");
            exit(0);
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            *port = atoi(argv[++i]);
            if (*port <= 0 || *port > 65535) {
                fprintf(stderr, "Error: Invalid port number: %s\n", argv[i]);
                exit(1);
            }
        } else if (strcmp(argv[i], "--config") == 0 && i + 1 < argc) {
            *config_file = argv[++i];
        } else if (strcmp(argv[i], "--log-file") == 0 && i + 1 < argc) {
            *log_file = argv[++i];
        } else if (strcmp(argv[i], "--log-level") == 0 && i + 1 < argc) {
            const char* level_str = argv[++i];
            if (strcmp(level_str, "fatal") == 0) *log_level = LOG_LEVEL_FATAL;
            else if (strcmp(level_str, "error") == 0) *log_level = LOG_LEVEL_ERROR;
            else if (strcmp(level_str, "warn") == 0) *log_level = LOG_LEVEL_WARN;
            else if (strcmp(level_str, "info") == 0) *log_level = LOG_LEVEL_INFO;
            else if (strcmp(level_str, "debug") == 0) *log_level = LOG_LEVEL_DEBUG;
            else if (strcmp(level_str, "trace") == 0) *log_level = LOG_LEVEL_TRACE;
            else {
                fprintf(stderr, "Error: Invalid log level: %s\n", level_str);
                exit(1);
            }
        } else if (strcmp(argv[i], "-d") == 0) {
            *log_level = LOG_LEVEL_DEBUG;
        } else if (strcmp(argv[i], "-dd") == 0) {
            *log_level = LOG_LEVEL_TRACE;
        } else {
            fprintf(stderr, "Error: Unknown argument: %s\n", argv[i]);
            fprintf(stderr, "Use --help for usage information\n");
            exit(1);
        }
    }
}

int main(int argc, char** argv) {
    // Parse command line arguments
    char* config_file;
    int port;
    char* log_file;
    LogLevel log_level;
    
    parseArguments(argc, argv, &config_file, &port, &log_file, &log_level);
    
    // Set process name for easy identification
    prctl(PR_SET_NAME, "netstack_server", 0, 0, 0);
    
    // Setup signal handlers
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
    // Initialize raylib logging (errors only)
    SetTraceLogLevel(LOG_WARNING);
    
    // Initialize unified logger
    _logger_auto_init();
    logger_init_with_file(log_file);
    logger_set_console_level(log_level);
    logger_set_file_level(log_level);
    
    LOG_INFO(SYSTEM, "=================================");
    LOG_INFO(SYSTEM, "   NetStack Server Starting...");
    LOG_INFO(SYSTEM, "=================================");
    LOG_INFO(SYSTEM, "Port: %d, Config: %s, Log: %s", port, config_file, log_file);
    LOG_INFO(SYSTEM, "Log level: %s", log_level_names[log_level]);
    
    // Initialize Lua engine
    Lua_Init();
    LuaDefinition_Init();
    Lua_Run();
    
    // Load server configuration
    Config_InitDefaults();
    Config_LoadFromFile(config_file);
    printf("[MAIN] Start chunk position after config: (%.0f,%.0f,%.0f)\n",
           serverConfig.world.startChunkPosition.x,
           serverConfig.world.startChunkPosition.y,
           serverConfig.world.startChunkPosition.z);
    
    // Initialize core systems
    Block_BuildDefinition();
    World_Init();
    Network_Init();
    // Spawn a dummy player for testing
    World_AddEntity(256, ENTITY_DUMMY_PLAYER, (Vector3){10.0f, 80.0f, 10.0f});
    Commands_Init();
    
    // Start server thread
    int serverThread_state = 0;
    pthread_t serverThread_id;
    // Set server port from command line
    Server_SetPort(port);
    pthread_create(&serverThread_id, NULL, Server_Init, (void*)&serverThread_state);
    
    #if defined(SERVER_WEB_SUPPORT)
    ServerWSS_Init();
    LOG_INFO(SYSTEM, "WebSocket support enabled.");
    #endif
    
    // Mark server as ready
    serverReady = 1;
    LOG_INFO(SYSTEM, "Server initialized and ready.");
    

    
    // Main server loop
    while (serverRunning) {
        usleep(16 * 1000); // ~60 updates per second
        
        #if defined(SERVER_WEB_SUPPORT)
        ServerWSS_Poll();
        #endif
        
        Network_ReadIncomingPackets();
        World_Update();
    }
    
    LOG_INFO(SYSTEM, "\nShutting down...");
    
    // Signal server thread to stop
    serverThread_state = -1;
    
    // Wait for threads
    pthread_join(serverThread_id, NULL);

    
    // Cleanup
    World_Unload();
    Lua_Stop();
    logger_close();
    
    LOG_INFO(SYSTEM, "Server stopped.");
    
    return 0;
}