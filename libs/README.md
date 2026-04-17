# Dependencies

Place single-header library files here. All `.h` and `.c` files in this directory are ignored by git.

## Required Files

Download these single-header libraries:

| File | Source |
|------|--------|
| `raylib.h` | https://github.com/raysan5/raylib/releases (extract from release) |
| `raygui.h` | https://github.com/raysan5/raygui/blob/master/src/raygui.h |
| `enet.h` | https://github.com/zpl-c/enet/blob/master/enet.h |
| `minilua.h` | https://github.com/edubart/minilua/blob/main/minilua.h |
| `stb_ds.h` | https://github.com/nothings/stb/blob/master/stb_ds.h |
| `FastNoiseLite.h` | https://github.com/Auburn/FastNoiseLite/blob/master/C/FastNoiseLite.h |

## Quick Download

```bash
cd libs/

# Raylib (download release and extract raylib.h)
wget https://github.com/raysan5/raylib/releases/download/4.5.0/raylib-4.5.0_linux_amd64.tar.gz
tar -xzf raylib-4.5.0_linux_amd64.tar.gz --strip-components=2 raylib-4.5.0_linux_amd64/include/raylib.h
rm raylib-4.5.0_linux_amd64.tar.gz

# raygui
wget https://raw.githubusercontent.com/raysan5/raygui/master/src/raygui.h

# ENet
wget https://raw.githubusercontent.com/zpl-c/enet/master/enet.h

# MiniLua
wget https://raw.githubusercontent.com/edubart/minilua/main/minilua.h

# stb_ds
wget https://raw.githubusercontent.com/nothings/stb/master/stb_ds.h

# FastNoiseLite
wget https://raw.githubusercontent.com/Auburn/FastNoiseLite/master/C/FastNoiseLite.h
```

All dependencies are already included in this repository for convenience.
