# FontLoader

> This plugin pays homage to Smokey and xFont. xFont brought custom fonts, colors and shadows to Tribes text first; FontLoader keeps its tag syntax so scripts written for xFont keep working.

A Tribes 1.40 and 1.41 plugin that loads TrueType fonts while the game runs. Point it at any `.ttf`, `.otf` or `.ttc` file and a size. It builds a font the game can draw, and you can use it in HUD text right away, without restarting. It also adds the font tag that draws them, with colors, shadows and see-through text, and color tints for images.

```
%f = Font::load("arial.ttf", 18);
Control::setValue(MyText, "<f:" @ %f @ ":FFFFFF:000000>Hello");
```

The plugin is built as `FontLoader.dll`. A ready-built copy is in [plugins/](plugins/).

## Requirements

- Tribes 1.40 or 1.41. Nothing else: FontLoader draws its own font tag.

If `xFont.dll` is also in the `plugins` folder, FontLoader leaves the font tag to xFont, because both change the same parts of the game. It says so in the console. Remove xFont to use FontLoader's tag.

## Install

1. Take `plugins/FontLoader.dll` from this repo, or build it yourself (see [Build](#build)).
2. Copy it into the Tribes `plugins` folder.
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

Put the tag in formatted text, before the words it applies to:

```
<f:name.pft:COLOR:SHADOW:dx,dy>text
```

Only the font name is needed; leave off the parts you don't want, from the end.

| Tag | Draws |
|---|---|
| `<f:arial-18.pft>` | the font in white |
| `<f:arial-18.pft:FFCC00>` | in gold |
| `<f:arial-18.pft:FFCC00:000000>` | in gold with a black shadow, 1 pixel down and right |
| `<f:arial-18.pft:FFCC00:000000:3,3>` | the shadow 3 pixels down and right |
| `<f:arial-18.pft:FFFFFF80>` | half see-through white |

- **Colors** are hex: `RRGGBB`, or `RRGGBBAA` where `AA` is how solid it is (`FF` solid, `00` invisible). The shadow color takes `AA` too.
- **Several fonts on one line** work: `<f:arial-18.pft:FFCC00>Score <f:arial-18.pft:FFFFFF>12`.
- **The game's own tags** (`<f0>` to `<f9>`, `<jc>`, `<jr>` and the rest) work as before, and mix with this one.
- **A font that won't load** prints `FontLoader: loading font [name] failed.` in the console, and the text falls back to the control's first font.

## Coloring images

The game's image tag takes a color after the file name, which tints the image:

```
<B0,0:Modules/MyHud/bar.png:FF2020>
<B0,0:Modules/MyHud/bar.png:2060FF80>
```

The second one is half see-through. The image's own colors are multiplied by the tint, so a white or gray image takes the tint best.

## Font names and files

- **Name:** the file name in lowercase, keeping only letters and digits (at most 24), then `-<size>`. For example, `Open Sans.ttf` at 30 becomes `opensans-30.pft`.
- **Files written:** each font is written to `config\fonts\` as a `.pft` file plus one or more `.pft.000.png` pages.
- **Loading the same font again:** if the game already knows the font, `Font::load` does not build it again; it just returns the name.
- **After a restart:** the game finds the fonts in `config\fonts` when it starts, so a font built once is ready on every later start.
- **Rebuilding a font:** the game remembers a font until it closes. Close the game, delete the font's `.pft` and `.png` files, then load it again.

## Repo layout

| Folder | What is in it |
|---|---|
| `plugins/` | the built plugin, `FontLoader.dll` |
| `src/` | the plugin source: `font.cpp` builds fonts, `text.cpp` draws the tags, the rest is the plugin framework |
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
- **Loading without a restart:** the game builds its list of files once, at startup, and never looks again, so a newly written font file would normally fail to load. The plugin adds each new file to the game's resource list itself.
- **The tag:** the game's formatted text only knows `<f0>` to `<f9>`. FontLoader hooks the text code in a few places: where it reads the `<f` tag, where it turns a font number back into a font (for drawing and for lining up), and where it draws text and images, to pass the color and draw the shadow. Each font, color and shadow mix gets its own font number from 10 up, so the game keeps track of it like one of its own. The addresses are listed at the top of `src/text.cpp`.

[docs/PFT-FORMAT.md](docs/PFT-FORMAT.md) has the full file layout, the rules for laying out letters, and the engine addresses for registering a new file.

`tools/ttf2pft.py` builds the same files in Python (it needs Pillow). Files made this way load only if they are in the config folder before the game starts:

```
python tools/ttf2pft.py font.ttf 18 outdir myfont
```

## Credits

- [stb_truetype.h and stb_image_write.h](https://github.com/nothings/stb) by Sean Barrett (public domain) read the font and write the PNG pages.
- The `<f:file:color:shadow>` tag and the image color follow the syntax of xFont, an earlier plugin, so scripts written for it keep working. FontLoader's code is its own.

## License

FontLoader is under the [MIT License](LICENSE), except for code by others:

- `src/delayed.cpp`, `src/delayed.h` and `src/list.h` are based on Andrew's mem.dll code and are not covered by it.
- The stb headers in `src/third_party/` are public domain or MIT, as stated in each file.
