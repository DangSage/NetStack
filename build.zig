const std = @import("std");

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});

    const server_web_support = b.option(bool, "server-web-support", "Enable WebSocket support for server") orelse false;
    const platform_web = b.option(bool, "platform-web", "Build for web (client only, requires Emscripten)") orelse false;

    // Raylib auto-detection: System first, then local, then /usr/local
    // Can be overridden with -Draylib-path=/custom/path
    const raylib_user_path = b.option([]const u8, "raylib-path", "Path to Raylib installation (overrides auto-detection)");

    const PathPair = struct {
        include: []const u8,
        lib: []const u8,
    };

    const raylib_paths: PathPair = blk: {
        if (raylib_user_path) |user_path| {
            // User specified path, use it directly
            const include_path = b.fmt("{s}/include", .{user_path});
            const lib_path = b.fmt("{s}/lib", .{user_path});
            std.debug.print("Using user-specified raylib: {s}\n", .{user_path});
            break :blk PathPair{ .include = include_path, .lib = lib_path };
        }

        // Check system raylib first (preferred)
        if (std.fs.cwd().access("/usr/include/raylib.h", .{})) |_| {
            std.debug.print("Using system raylib: /usr\n", .{});
            break :blk PathPair{ .include = "/usr/include", .lib = "/usr/lib" };
        } else |_| {
            // Check local libs/raylib
            const local_raylib = "libs/raylib";
            const local_header = b.fmt("{s}/include/raylib.h", .{local_raylib});
            if (std.fs.cwd().access(local_header, .{})) |_| {
                const include_path = b.fmt("{s}/include", .{local_raylib});
                const lib_path = b.fmt("{s}/lib", .{local_raylib});
                std.debug.print("Using local raylib: {s}\n", .{local_raylib});
                break :blk PathPair{ .include = include_path, .lib = lib_path };
            } else |_| {
                // Fallback to /usr/local (BSD, macOS, or custom installs)
                std.debug.print("Using fallback raylib: /usr/local\n", .{});
                break :blk PathPair{ .include = "/usr/local/include", .lib = "/usr/local/lib" };
            }
        }
    };

    const raylib_include = raylib_paths.include;
    const raylib_lib = raylib_paths.lib;

    // Other dependency paths
    const openssl_include = b.option([]const u8, "openssl-include", "Path to OpenSSL include directory") orelse "/usr/include";
    const openssl_lib = b.option([]const u8, "openssl-lib", "Path to OpenSSL lib directory") orelse "/usr/lib";

    // Common compiler flags
    const c_flags = [_][]const u8{
        "-Wall",
        "-std=gnu99",
        "-D_DEFAULT_SOURCE",
        "-Wno-missing-braces",
        "-Wno-unused-but-set-variable",
    };

    // Common source files (shared between client and server)
    const common_sources = [_][]const u8{
        "src/common/block_def.c",
        "src/common/logger.c",
    };

    // ============================================================
    // CLIENT EXECUTABLE
    // ============================================================
    const client = b.addExecutable(.{
        .name = "client",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });

    // Client source files
    const client_sources = [_][]const u8{
        "src/client/main.c",
        "src/client/resource.c",
        "src/client/player.c",
        "src/client/world.c",
        "src/client/raycast.c",
        "src/client/worldgenerator.c",
        "src/client/gamestate.c",
        "src/client/chunk/chunk.c",
        "src/client/chunk/chunkmesh.c",
        "src/client/chunk/chunkmeshgeneration.c",
        "src/client/chunk/chunklightning.c",
        "src/client/block/blockmeshgeneration.c",
        "src/client/entity/entity.c",
        "src/client/entity/entitymodel.c",
        "src/client/entity/entitymodelpart.c",
        "src/client/gui/chat.c",
        "src/client/gui/screens.c",
        "src/client/networking/client.c",
        "src/client/networking/clientws.c",
        "src/client/networking/networkhandler.c",
        "src/client/networking/packet.c",
    };

    // Add client sources
    client.addCSourceFiles(.{
        .files = &client_sources,
        .flags = &c_flags,
    });

    // Add common sources to client
    client.addCSourceFiles(.{
        .files = &common_sources,
        .flags = &c_flags,
    });

    // Client include paths
    const client_includes = [_][]const u8{
        "src/client",
        "src/client/chunk",
        "src/client/block",
        "src/client/entity",
        "src/client/gui",
        "src/client/networking",
        "src/common",
        "libs",
    };

    for (client_includes) |include| {
        client.addIncludePath(b.path(include));
    }

    // Raylib include path
    client.addSystemIncludePath(.{ .cwd_relative = raylib_include });

    // Platform-specific client configuration
    if (platform_web) {
        client.root_module.addCMacro("PLATFORM_WEB", "");
    } else {
        client.root_module.addCMacro("PLATFORM_DESKTOP", "");
        if (target.result.os.tag == .linux) {
            client.root_module.addCMacro("OS_LINUX", "");
            client.addLibraryPath(.{ .cwd_relative = raylib_lib });
            client.linkSystemLibrary("raylib");
            client.linkSystemLibrary("GL");
            client.linkSystemLibrary("m");
            client.linkSystemLibrary("pthread");
            client.linkSystemLibrary("dl");
            client.linkSystemLibrary("rt");
            client.linkSystemLibrary("X11");
        } else if (target.result.os.tag == .windows) {
            client.root_module.addCMacro("OS_WINDOWS", "");
            client.addLibraryPath(.{ .cwd_relative = raylib_lib });
            client.linkSystemLibrary("raylib");
            client.linkSystemLibrary("opengl32");
            client.linkSystemLibrary("gdi32");
            client.linkSystemLibrary("winmm");
            client.linkSystemLibrary("pthread");
            client.linkSystemLibrary("ws2_32");
        }
    }

    client.linkLibC();
    b.installArtifact(client);

    // ============================================================
    // SERVER EXECUTABLE
    // ============================================================
    const server = b.addExecutable(.{
        .name = "server",
        .root_module = b.createModule(.{
            .target = target,
            .optimize = optimize,
        }),
    });

    // Server source files
    const server_sources = [_][]const u8{
        "src/server/main.c",
        "src/server/server.c",
        "src/server/networkhandler.c",
        "src/server/packet.c",
        "src/server/player.c",
        "src/server/entity.c",
        "src/server/world.c",
        "src/server/worldgenerator.c",
        "src/server/config.c",
        "src/server/expansion.c",
        "src/server/commands.c",
        "src/server/utils.c",
        "src/server/serverwss.c",
        "src/server/chunk/chunk.c",
        "src/server/scripting/luaengine.c",
        "src/server/scripting/luadefinition.c",
    };

    server.addCSourceFiles(.{
        .files = &server_sources,
        .flags = &c_flags,
    });

    server.addCSourceFiles(.{
        .files = &common_sources,
        .flags = &c_flags,
    });

    // Server include paths
    const server_includes = [_][]const u8{
        "src/server",
        "src/server/chunk",
        "src/server/scripting",
        "src/common",
        "libs",
    };

    for (server_includes) |include| {
        server.addIncludePath(b.path(include));
    }

    // Add Raylib include paths for server
    server.addSystemIncludePath(.{ .cwd_relative = raylib_include });

    // Platform-specific server configuration
    server.root_module.addCMacro("PLATFORM_DESKTOP", "");
    if (target.result.os.tag == .linux) {
        server.root_module.addCMacro("OS_LINUX", "");
        server.addLibraryPath(.{ .cwd_relative = raylib_lib });
        server.linkSystemLibrary("raylib");
        server.linkSystemLibrary("GL");
        server.linkSystemLibrary("m");
        server.linkSystemLibrary("pthread");
        server.linkSystemLibrary("dl");
        server.linkSystemLibrary("rt");
        server.linkSystemLibrary("X11");
    } else if (target.result.os.tag == .windows) {
        server.root_module.addCMacro("OS_WINDOWS", "");
        server.addLibraryPath(.{ .cwd_relative = raylib_lib });
        server.linkSystemLibrary("raylib");
        server.linkSystemLibrary("opengl32");
        server.linkSystemLibrary("gdi32");
        server.linkSystemLibrary("winmm");
        server.linkSystemLibrary("pthread");
        server.linkSystemLibrary("ws2_32");
    }

    // WebSocket support, currently a carry over from Midless
    if (server_web_support) {
        server.root_module.addCMacro("SERVER_WEB_SUPPORT", "");
        server.root_module.addCMacro("MG_ENABLE_OPENSSL", "1");
        server.addSystemIncludePath(.{ .cwd_relative = openssl_include });
        server.addLibraryPath(.{ .cwd_relative = openssl_lib });
        server.linkSystemLibrary("ssl");
        server.linkSystemLibrary("crypto");

        if (target.result.os.tag == .windows) {
            server.linkSystemLibrary("bcrypt");
        }
    }

    server.linkLibC();
    b.installArtifact(server);

    // ============================================================
    // RESOURCE INSTALLATION
    // ============================================================
    const install_fonts = b.addInstallDirectory(.{
        .source_dir = b.path("resources/fonts"),
        .install_dir = .bin,
        .install_subdir = "fonts",
    });

    const install_textures = b.addInstallDirectory(.{
        .source_dir = b.path("resources/textures"),
        .install_dir = .bin,
        .install_subdir = "textures",
    });

    // Make client and server depend on resource installation
    client.step.dependOn(&install_fonts.step);
    client.step.dependOn(&install_textures.step);
    server.step.dependOn(&install_fonts.step);

    // ============================================================
    // RUN STEPS
    // ============================================================
    const run_client = b.addRunArtifact(client);
    run_client.step.dependOn(b.getInstallStep());
    if (b.args) |args| {
        run_client.addArgs(args);
    }

    const run_server = b.addRunArtifact(server);
    run_server.step.dependOn(b.getInstallStep());
    if (b.args) |args| {
        run_server.addArgs(args);
    }

    // Create run steps
    const run_server_step = b.step("run-server", "Run the game server");
    run_server_step.dependOn(&run_server.step);

    const run_step = b.step("run", "Run the game client");
    run_step.dependOn(&run_client.step);

    // ============================================================
    // TEST STEPS (Fresh world each time)
    // ============================================================
    const test_step = b.step("test", "Run server + client with fresh world (new instance)");
    const test_cmd = b.addSystemCommand(&[_][]const u8{
        "bash",
        "-c",
        "cd \"$0\" && rm -rf world && (./server &) && sleep 3 && ./client; pkill -9 server 2>/dev/null || true",
        b.pathFromRoot("zig-out/bin"),
    });
    test_cmd.step.dependOn(b.getInstallStep());
    test_step.dependOn(&test_cmd.step);

    const test_server_step = b.step("test-server", "Run server with fresh world (new instance)");
    const test_server_cmd = b.addSystemCommand(&[_][]const u8{
        "bash",
        "-c",
        "cd \"$0\" && rm -rf world && ./server",
        b.pathFromRoot("zig-out/bin"),
    });
    test_server_cmd.step.dependOn(b.getInstallStep());
    test_server_step.dependOn(&test_server_cmd.step);

    const test_multi_step = b.step("test-multi", "Run server with 2 clients");
    const test_multi_cmd = b.addSystemCommand(&[_][]const u8{
        "bash",
        "-c",
        "cd zig-out/bin && ./server & sleep 2 && ./client -a -n Player1 & ./client -a -n Player2; killall server client 2>/dev/null || true",
    });
    test_multi_cmd.step.dependOn(b.getInstallStep());
    test_multi_step.dependOn(&test_multi_cmd.step);

    // ============================================================
    // INDIVIDUAL TARGET STEPS
    // ============================================================
    const client_step = b.step("client", "Build the game client");
    client_step.dependOn(&b.addInstallArtifact(client, .{}).step);

    const server_step = b.step("server", "Build the game server");
    server_step.dependOn(&b.addInstallArtifact(server, .{}).step);

    // ============================================================
    // CLEAN STEP
    // ============================================================
    const clean_step = b.step("clean", "Remove build artifacts and logs");
    const clean_cmd = b.addSystemCommand(&[_][]const u8{
        "bash",
        "-c",
        "rm -rf zig-out/ zig-cache/ .zig-cache/ *.log",
    });
    clean_step.dependOn(&clean_cmd.step);
}
