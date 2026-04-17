-- NetStack Vulnerable Sandbox Server Configuration
-- This file controls all physics, world generation, and server settings

config = {
    physics = {
        -- Gravity simulation
        gravityEnabled = true,
        gravityStrength = -0.012,     -- Acceleration per tick
        fallSpeedMax = 1.0,           -- Terminal velocity for falling blocks

        -- Fluid simulation (water, lava)
        fluidSimulation = true,
        fluidTickRate = 10,           -- Update fluids every N ticks (10 = 6 times/sec at 60 TPS)

        -- Explosions
        explosionsEnabled = true,
        explosionRadius = 5.0         -- Default blast radius in blocks
    },

    world = {
        -- Starting world state
        startChunkPosition = {x = 0, y = 4, z = 0},
        startTemplate = "generated",  -- Options: "empty", "platform", "generated", "custom"

        -- Chunk expansion
        expansionMode = "auto",       -- Options: "auto" (build-to-expand), "explicit" (tool required)
        worldSizeLimit = 100,         -- Max chunks from origin (-1 = unlimited)
        seed = 0,                     -- World seed (0 = random)

        -- Persistence
        saveChunksOnUnload = true
    },

    server = {
        maxPlayers = 32,
        tickRate = 60                 -- Server ticks per second
    }
}
