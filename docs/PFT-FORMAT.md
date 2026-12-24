# Making .pft fonts for Tribes 1.40 (xFont)

How a TrueType font becomes a font Tribes can draw, and how a new font file is made visible to the game while it runs. Everything here was worked out on 2026-12-23. The format comes from FlappyBird's four fonts (`config/Modules/FlappyBird/Fonts`), and the engine calls come from disassembling `plugins/xFont.dll` (v0.24) and Tribes.exe 1.40. All of it was checked in game, except where a section says it is a guess.

Two programs write this format:

- `src/font.cpp`, through `Font::load(file, size)` in the plugin. It uses stb_truetype.
- `tools/ttf2pft.py font.ttf size outdir name`, a Python version that needs Pillow. Its files work only if they are in the game's config folder before the game starts.

For the same font and size, both write the same header and structure. Only where each letter sits on the page differs, because the two libraries round slightly differently.

## 1. What draws the font

- **The tag.** xFont adds a font tag to formatted text: `<f:name.pft:RRGGBB:SHADOW>text` (FlappyBird also uses a 4th part, `:1,1`, likely the shadow offset). Only the first `<f:` tag on a line takes effect; a second one later on the same line was ignored. (That is xFont's limit. FontLoader now draws the tag itself, in `src/text.cpp`, and has no such limit.)
- **Where fonts are found.** The game finds `name.pft` by file name anywhere it knows about (xFont scans the whole `config` folder at startup). An unknown name prints `Loading font [name.pft] failed.` to the console.
- **The pages are what is drawn.** A font is the `.pft`, which holds the measurements, plus one or more pages named `name.pft.000.png`, `name.pft.001.png`, and so on. The 8-bit bitmaps inside the `.pft` are all zeros in every known file.
- **What a page looks like.** Each page is a 256 x 256 RGBA PNG. Its color is white (255, 255, 255) everywhere, and the letter shapes are in the alpha channel. The tag's color tints the white, so smooth edges and any color work.

## 2. The .pft layout

All numbers are little-endian. Offsets are from the start of the file.

| Offset | Size | Contents |
|---|---|---|
| 0x000 | 4 | `PFON` |
| 0x004 | 4 | u32: file size - 12 |
| 0x008 | 52 | header: 13 x u32 (below) |
| 0x03c | 512 | character map: 256 x u16 |
| 0x23c | 2048 | glyph records: 256 x 8 bytes (below) |
| 0xa3c | 24 | `PBMA`, u32 pages x 65596, `head`, u32 8, u32 5, u32 pages |
| 0xa54 | pages x 65596 | one page block per page (below) |
| end | 4 | u32 0 |

So the file size is `0xa54 + pages * 65596 + 4`, which holds for all four FlappyBird fonts.

### Header (13 x u32 at 0x008)

| # | Value used | Meaning |
|---|---|---|
| 0 | 2 | version |
| 1 | 69 (0x45) | flags; the same in every known file |
| 2 | 0 | always 0 so far (maybe letter spacing) |
| 3 | 256 | number of characters |
| 4 | ascent + descent | font height in pixels (*guess*; FlappyBird: 24, 28, 32, 36) |
| 5 | ascent + descent | second size field (*guess*; FlappyBird has other values here: 40, 24, 30, 60); writing the height worked |
| 6 | 0 | always 0 |
| 7 | 0 | always 0 |
| 8 | ascent | pixels above the baseline (*guess*; FlappyBird: 14, 16, 24, 22) |
| 9 | 65536 | 1.0 in 16.16 fixed point (x scale?) |
| 10 | 65536 | 1.0 in 16.16 fixed point (y scale?) |
| 11 | 1 | always 1 |
| 12 | 256 | size of the character map |

The *guess* rows are the fields whose meaning is unconfirmed. The values in the second column draw correctly, with lines lining up and descenders right, for Arial, Consolas, Georgia and Segoe UI at 16 to 30.

### Character map (256 x u16 at 0x03c)

The map is the identity: entry i = i. Character byte i uses glyph record i. Text is Windows-1252, so bytes 0x80 to 0x9F are curly quotes, the euro sign and so on. Map them to Unicode when drawing.

### Glyph records (256 x 8 bytes at 0x23c)

| Byte | Meaning |
|---|---|
| 0 | page number (0 = `.000.png`) |
| 1 | x of the box on the page |
| 2 | y of the box on the page |
| 3 | box width; also how far the pen moves right |
| 4 | box height |
| 5 | rows of the box below the baseline (descenders: 3 to 6 for g, j, y) |
| 6, 7 | 0 |

The rules that make it draw right (checked in game):

- **Spacing.** The pen moves right by the box width, so a box must start at the pen position and be at least the character's advance wide: `left = min(0, leftBearing)`, `width = max(advance, rightEdge) - left`.
- **Baseline.** The game puts the bottom of the box at the baseline plus byte 5. So `height = max(bottom, 0) - top`, measured from the baseline (top is negative above it). A mark that sits wholly above the baseline (`" ' ^ ~` and the backtick) must get blank rows down to the baseline, or it drops onto the line.
- **Space and blank characters.** Use `x = y = 0`, width = advance, height = 0.
- **Missing characters.** A character the font lacks gets a record of all zeros.
- **Byte limits.** All bytes are 8-bit, so a box must fit in 255. Keep sizes to 96 pixels or less.

Leave 2 pixels between boxes on a page so smoothed edges do not bleed into the next letter.

### Page block (65596 bytes, the same for every page)

| Bytes | Contents |
|---|---|
| 8 | `PBMP`, u32 0 |
| 28 | `head`, u32 20, then 5 x u32: 2, 256, 256, 8, 9 |
| 8 | `data`, u32 0x10100 (the size field is larger than what follows; copy it as is) |
| 65536 | zeros (an unused 256 x 256 8-bit bitmap) |
| 8 | `DETL`, u32 4 |
| 8 | `PiDX`, u32 0x470 |

The PBMA count and the number of blocks must match the number of `.png` pages.

## 3. Making a new file visible while the game runs

At startup the game makes one list of the files it knows and never looks at the disk again. A `.pft` written later fails to load, and none of these helped (all tested):

- `Bootstrap::evalSearchPath()`
- `purgeResources()`
- a zip created after startup (`newObject(Name, SimVolume, "x.zip")` failed)

`xFont::LoadFonts` refuses to run twice ("Fonts already loaded").

What works is adding each file to the game's resource dictionary yourself. xFont does exactly this for every `.pft` and `.pft.*.png` it finds at startup (in its function at 0x10002dc0). All addresses below are in Tribes.exe 1.40, and all the functions are thiscall:

| What | Address | Arguments | Returns |
|---|---|---|---|
| string table | object at `0x6ffc9c` | | |
| insert a string | `0x416da0` | `(text, caseSensitive = 0)` | the string's single copy; ret 8 |
| resource manager | pointer at `*(0x6ff854)` | | |
| its dictionary | manager + `0x4b0` | | |
| find in the dictionary | `0x414330` | `(0, name)` | the entry or 0; ret 8 |
| create an entry | `0x414df0` on the manager | `(0, name, folder, name)` | the entry; ret 0x10 |
| add it to the dictionary | `0x414520` on the dictionary | `(entry, 2)` | ret 8 |

Then set these fields on the entry:

| Field | Value |
|---|---|
| +0x1c | 2 (a loose file on disk) |
| +0x20 | 0 |
| +0x34 | 0 |
| +0x38 | the file size in bytes |

- **Folder and name.** The folder is the path up to the last backslash, from the Tribes folder (`config\fonts`). The name is the file name (`arial-18.pft`). Both go through the string table first.
- **Order.** Add the `.png` pages, then the `.pft`.
- **Duplicates.** Skip any name the dictionary already finds.
- **Loading.** xFont's tag handler loads a font with the manager's load function at `0x415fd0`, `(name, 1)`, and uses `entry + 0x14` as the font.

## 4. Other notes

- **Your own font folder.** The engine's search path (`SearchPath : config;recordings;temp;base;...`) includes all of `config`, so a font in `config\fonts` loaded at startup without any setup.
- **Font names.** A name like `<base>-<size>.pft` with a short base (FontLoader uses at most 24 letters and digits) avoids xFont's "Font name ... is too long" check.
- **The game's own fonts** are in `base\fonts.zip`; they were not needed for any of this.
- **xFont's other functions:** `xFont::LoadFonts`, `xFont::FixTextAlignment` and the `xFont::...Timer` functions (`NewTimer`, `ChangeTimer`, `StartTimer`, `StopTimer`, `TimerID`). It also has settings named `xFont::FearGuiFormattedText::F0` to `F2` and `xFont::CenterPrint::F0` to `F2`. Their default values are fonts such as `sf_orange214_10.pft` and `sf_white_10.pft`.
