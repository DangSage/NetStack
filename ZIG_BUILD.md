# Zig Build System

This project uses the Zig build system as an alternative to the Makefile. The Zig build system provides a modern, cross-platform build solution.

## Prerequisites

- Zig 0.15.2 or newer
- Raylib 4.5 (installed at `/usr/local` or specify custom path)
- OpenSSL (for server WebSocket support, optional)

## Basic Usage

### Build Everything

```bash
zig build
```

This builds both client and server to `zig-out/bin/`.

### Build Client Only

```bash
zig build client
```

### Build Server Only

```bash
zig build server
```

### Run Client

```bash
zig build run-client
```

or simply:

```bash
zig build run
```

### Run Server

```bash
zig build run-server
```

### Pass Arguments to Executables

```bash
zig build run-client -- -a -n Player1
zig build run-server -- --port 8080
```

## Build Options

### Optimization Modes

```bash
# Debug build (default)
zig build -Doptimize=Debug

# Release builds
zig build -Doptimize=ReleaseFast    # Maximum performance
zig build -Doptimize=ReleaseSafe    # Performance with safety checks
zig build -Doptimize=ReleaseSmall   # Minimize binary size
```

### Server WebSocket Support

```bash
zig build server -Dserver-web-support=true
```

### Custom Raylib Path

```bash
zig build -Draylib-path=/custom/path/to/raylib
```

### Custom OpenSSL Paths

```bash
zig build server -Dserver-web-support=true \
  -Dopenssl-include=/custom/openssl/include \
  -Dopenssl-lib=/custom/openssl/lib
```

### Cross-Compilation

Build for different platforms:

```bash
# Build for Windows from Linux
zig build -Dtarget=x86_64-windows-gnu

# Build for macOS from Linux
zig build -Dtarget=aarch64-macos

# Build for Raspberry Pi
zig build -Dtarget=aarch64-linux
```

## Build Targets

- `install` (default) - Build and install both client and server
- `client` - Build and install the game client only
- `server` - Build and install the game server only
- `run` - Run the game client
- `run-client` - Run the game client
- `run-server` - Run the game server

## Output

Built binaries are placed in:
- `zig-out/bin/game` - Game client executable
- `zig-out/bin/server` - Game server executable

## Clean Build

To clean and rebuild from scratch:

```bash
rm -rf zig-out zig-cache
zig build
```

## Examples

### Development Build (Debug)

```bash
zig build -Doptimize=Debug
```

### Production Build (Optimized)

```bash
zig build -Doptimize=ReleaseFast
```

### Server with WebSocket Support

```bash
zig build server -Doptimize=ReleaseFast -Dserver-web-support=true
```

### Quick Test

Build and run both client and server:

```bash
# Terminal 1
zig build run-server

# Terminal 2
zig build run-client -- -a -n TestPlayer
```

## Comparison with Makefile

| Makefile Command | Zig Build Equivalent |
|-----------------|---------------------|
| `make client` | `zig build client` |
| `make server` | `zig build server` |
| `make client-debug` | `zig build client -Doptimize=Debug` |
| `make server-debug` | `zig build server -Doptimize=Debug` |
| `make clean` | `rm -rf zig-out zig-cache` |
| `make run-client` | `zig build run-client` |
| `make run-server` | `zig build run-server` |
| `make BUILD_SERVER=TRUE SERVER_WEB_SUPPORT=TRUE` | `zig build server -Dserver-web-support=true` |

## Advanced Features

### Verbose Output

See what commands are being executed:

```bash
zig build --verbose
```

### List All Build Steps

```bash
zig build --help
```

### Parallel Builds

Zig automatically parallelizes builds. No configuration needed.

### Caching

Zig's build system includes intelligent caching. Rebuilds are incremental and fast.

## Troubleshooting

### Raylib Not Found

If Raylib is installed in a custom location:

```bash
zig build -Draylib-path=/path/to/raylib
```

### Missing OpenSSL

For server WebSocket support, ensure OpenSSL is installed:

```bash
# Ubuntu/Debian
sudo apt install libssl-dev

# Arch Linux
sudo pacman -S openssl
```

Then specify paths if needed:

```bash
zig build server -Dserver-web-support=true \
  -Dopenssl-include=/usr/include/openssl \
  -Dopenssl-lib=/usr/lib
```

### Cross-Compilation Issues

Ensure you have the appropriate libc for the target platform:

```bash
zig targets  # List available targets
```

## Notes

- The Zig build system is designed to work alongside the existing Makefile
- Both build systems produce compatible binaries
- Web builds (Emscripten) are noted in build.zig but may require additional configuration
- The build system automatically detects your platform (Linux/Windows) and links appropriate libraries
