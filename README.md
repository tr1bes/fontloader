# FontLoader

A Tribes 1.40 plugin that loads TrueType fonts while the game runs. Point it at any `.ttf`, `.otf` or `.ttc` file and a size. It builds a font the game can draw, and you can use it in HUD text right away, without restarting.

```
%f = Font::load("arial.ttf", 18);
Control::setValue(MyText, "<f:" @ %f @ ":FFFFFF:000000>Hello");
```

The plugin is built as `FontLoader.dll`. A ready-built copy is in [plugins/](plugins/).

## Requirements

- Tribes 1.40.
- `xFont.dll` v0.24 in the `plugins` folder. xFont draws the `<f:...>` font tag; this plugin makes the fonts it draws.

## Install

1. Take `plugins/FontLoader.dll` from this repo, or build it yourself (see [Build](#build)).
2. Copy it into the Tribes `plugins` folder, next to `xFont.dll`.
3. Start the game. The `Font::` functions are now available from the console and from scripts.

## Functions

### Font::load

```
Font::load(file, size)
```

Builds the font and registers it with the game. It returns the font's file name, such as `arial-18.pft`, for use in a font tag. If it fails, it returns `""` and prints the reason in the console.

- **file:** the font file. The plugin looks for it in three places, in this order:
  1. `config\fonts\`
  2. the path as given, from the Tribes folder
  3. the Windows `Fonts` folder

  So `Font::load("arial.ttf", 18)` works without copying anything. To use your own font, put it in `config\fonts\`.
- **size:** the font size in pixels (its em size), from 6 to 96.

For a `.ttc` collection, only the first font in the file is used.

Characters 32 to 255 are built (Windows-1252, the text encoding Tribes uses).

### Font::exists

```
Font::exists(name)
```

Returns 1 if the game knows a font file by that name, else 0.

```
if ( !Font::exists("consolas-16.pft") )
	Font::load("consola.ttf", 16);
```

## Using a font in text

The tag goes at the start of formatted text:

```
<f:name.pft:RRGGBB:SHADOW>text
```

- `RRGGBB` is the text color in hex.
- `SHADOW` is the shadow color.

For example, `<f:arial-18.pft:FFCC00:000000>Score` draws gold text with a black shadow.

Only the first `<f:` tag on a line takes effect. To mix fonts, put each one on its own line or in its own control.

## Font names and files

- **Name:** the file name in lowercase, keeping only letters and digits (at most 24), then `-<size>`. For example, `Open Sans.ttf` at 30 becomes `opensans-30.pft`.
- **Files written:** each font is written to `config\fonts\` as a `.pft` file plus one or more `.pft.000.png` pages.
- **Loading the same font again:** if the game already knows the font, `Font::load` does not build it again; it just returns the name.
- **After a restart:** xFont finds the fonts in `config\fonts` when the game starts, so a font built once is ready on every later start.
- **Rebuilding a font:** the game remembers a font until it closes. Close the game, delete the font's `.pft` and `.png` files, then load it again.

## Repo layout

| Folder | What is in it |
|---|---|
| `plugins/` | the built plugin, `FontLoader.dll` |
| `src/` | the plugin source; `font.cpp` is the font code, the rest is the plugin framework |
| `src/third_party/` | the stb headers it uses |
| `docs/` | `PFT-FORMAT.md`, the font file format |
| `tools/` | `ttf2pft.py`, the same font build in Python |

## Build

You need Visual Studio 2022 with the C++ desktop tools. Build Release for x86, because Tribes is a 32-bit game:

```
MSBuild FontLoader.sln -p:Configuration=Release -p:Platform=x86
```

The plugin comes out as `bin\Release\FontLoader.dll`.

## How it works

- **The .pft format:** a `.pft` font holds the letter measurements, and its `.png` pages hold the letter shapes (white, with the shape in the alpha channel, so the tag can color it).
- **Loading without a restart:** the game builds its list of files once, at startup, and never looks again, so a newly written font file would normally fail to load. The plugin adds each new file to the game's resource list itself, the same way xFont does at startup.

[docs/PFT-FORMAT.md](docs/PFT-FORMAT.md) has the full file layout, the rules for laying out letters, and the engine addresses for registering a new file.

`tools/ttf2pft.py` builds the same files in Python (it needs Pillow). Files made this way load only if they are in the config folder before the game starts:

```
python tools/ttf2pft.py font.ttf 18 outdir myfont
```

## Credits

- [stb_truetype.h and stb_image_write.h](https://github.com/nothings/stb) by Sean Barrett (public domain) read the font and write the PNG pages.
- xFont, which draws the font tag, is a separate plugin and is not part of this repo.
