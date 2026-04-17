# NetStack

A deliberately vulnerable multiplayer voxel sandbox forked from [Midless](https://github.com/Sirvoid/Midless). Designed as a network security playground for learning offensive and defensive techniques in real-time networked systems.

> **Warning**: This project is intentionally insecure. Use only in isolated environments (VMs, containers, local networks).

## Purpose

NetStack provides a live multiplayer environment to practice:
- Packet manipulation and injection
- Client-server exploit development
- Input validation bypass techniques
- Protocol reverse engineering
- Anti-cheat and defense implementation
- Network security monitoring

Unlike static vulnerable applications, exploits have visible real-time impact

## Quick Start

```bash
# Build with Zig
zig build

# Run server
./zig-out/bin/server

# Run client (in another terminal)
./zig-out/bin/client
```

See [ZIG_BUILD.md](ZIG_BUILD.md) for detailed build instructions and Makefile alternatives.

## Controls

| Input | Action |
|-------|--------|
| W A S D | Move |
| Space | Jump |
| Left Click | Break block |
| Right Click | Place block |
| Mouse Wheel | Select block |
| T | Chat |
| ESC | Menu |

## Known Vulnerabilities

**Network Layer**
- Unencrypted communication (plaintext ENet)
- No authentication or authorization
- Client-authoritative position updates
- Missing input validation
- No rate limiting or flood protection

**Game Logic**
- Client-side block placement authority
- No anti-cheat mechanisms
- Exploitable physics edge cases
- Lua command injection vectors
- Privilege escalation paths

**Protocol Design**
- Predictable packet structure
- No replay protection
- Missing integrity checks
- Information disclosure in errors

## Example Challenges

**Beginner**: Packet capture and analysis, speed hacking, noclip
**Intermediate**: Block manipulation, item duplication, privilege escalation
**Advanced**: Custom exploit clients, server takeover via Lua, automated attacks

## Server Configuration

Edit `server_config.lua`:

```lua
config = {
    physics = {
        gravityEnabled = true,
        gravityStrength = -0.012
    },
    world = {
        startTemplate = "generated",  -- "empty", "platform", "generated"
        worldSizeLimit = 100
    },
    server = {
        maxPlayers = 32,
        tickRate = 60
    }
}
```

Admin commands: See [ADMIN_COMMANDS.md](ADMIN_COMMANDS.md)

## Architecture

NetStack follows a traditional client-server model with a custom protocol over ENet (UDP). The codebase is organized into three main directories with clear separation of responsibilities.

### Client (`src/client/`)
The game client handles rendering, input processing, and network communication. It receives world state from the server and renders it to the player.

- **Rendering**: Voxel chunk meshing, entity models, and UI using Raylib
- **Input**: Keyboard/mouse input processing and player movement
- **Networking**: ENet client connecting to server, packet serialization/deserialization
- **Physics**: Client-side prediction and collision detection
- **UI**: Chat interface, block selection, and menu screens

**Subdirectories**:
- `block/` – Client-only block rendering and mesh generation
- `chunk/` – Chunk rendering, meshing, and lighting calculations  
- `entity/` – Entity rendering and model management
- `gui/` – UI screens and chat interface
- `networking/` – Client network handling and packet processing

### Server (`src/server/`)
The authoritative game server manages world state, physics simulation, and Lua scripting. It validates client actions and broadcasts updates.

- **World Management**: Chunk loading/generation, block updates, entity spawning
- **Physics**: Server-side physics simulation and collision resolution
- **Scripting**: Lua engine integration for server configuration and modding
- **Networking**: ENet server hosting, client management, packet routing
- **Validation**: Input validation and anti-cheat measures (intentionally minimal)

**Subdirectories**:
- `chunk/` – Server-side chunk data storage and management
- `scripting/` – Lua engine integration and script execution

### Common (`src/common/`)
Shared code between client and server ensures protocol compatibility and consistent game logic.

- **Block Definitions**: Block types, properties, and IDs (`block_def.h/c`)
- **Network Transport**: ENet and TCP transport layer abstraction (`transport*`)
- **Packet Formats**: Packet structures, serialization, and opcode definitions
- **Network Simulation**: Latency and packet loss simulation for testing

### Network Protocol
Communication uses ENet (UDP-based reliable protocol) on port 7777 (default). Packets are plaintext with a 1-byte opcode followed by payload data.

**Key Packet Types**:
- `0x00 MapInit` – Server sends initial world data
- `0x01 LoadChunk` – Server sends chunk block data  
- `0x02 SetBlock` – Client requests block placement/removal
- `0x03 SpawnEntity` – Server spawns entity (player, mob)
- `0x04 TeleportEntity` – Server moves entity
- `0x05 Message` – Bidirectional chat messages
- `0x06 DespawnEntity` – Server removes entity
- `0x07 UnloadChunk` – Server unloads chunk

See packet structure documentation for detailed packet formats and analysis techniques.

### Additional Directories
- `src/viewers/` – Runtime development tools (entity model viewer)
- `tools/` – Build-time utilities (OBJ model converters)
- `libs/` – Single-header dependencies (Raylib, ENet, MiniLua)
- `resources/` – Textures, models, fonts
- `world/` – Saved world data

## Dependencies

| Library | Version | Repository |
|---------|---------|------------|
| [Raylib](https://github.com/raysan5/raylib) | 4.5 | https://github.com/raysan5/raylib |
| [ENet](http://enet.bespin.org/) | 2.3.6 | https://github.com/zpl-c/enet |
| [MiniLua](https://github.com/edubart/minilua) | 5.4 | https://github.com/edubart/minilua |
| [stb_ds](https://github.com/nothings/stb) | - | https://github.com/nothings/stb/blob/master/stb_ds.h |
| [FastNoiseLite](https://github.com/Auburn/FastNoiseLite) | - | https://github.com/Auburn/FastNoiseLite |
| [raygui](https://github.com/raysan5/raygui) | 4.0 | https://github.com/raysan5/raygui |

All dependencies are single-header libraries included in `libs/`.

## Contributing

Contributions welcome. Please tag commits:
- `[VULN]` - New vulnerabilities with documentation
- `[EXPLOIT]` - Proof-of-concept exploits
- `[DEFENSE]` - Security improvements
- `[CHALLENGE]` - CTF scenarios

## License

MIT License - See [LICENSE](LICENSE)

**Educational use only. Users agree to use this software responsibly and ethically.**

## Credits

Forked from [Midless](https://github.com/Sirvoid/Midless) by Sirvoid
Built with Raylib, ENet, and Lua

---

**NetStack** - Break, Fix, Learn!
