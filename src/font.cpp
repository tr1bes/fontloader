// font.cpp - load a TrueType font (.ttf / .otf / .ttc) into Tribes 1.40 while the game runs.
//
//   Font::load(file, size)     builds <name>-<size>.pft and its .png pages in config\fonts and
//                              registers them with the game; returns the name to use, e.g.
//                              "arial-18.pft", or "" when it fails (the reason is echoed).
//                              Use it in formatted text:  <f:arial-18.pft:FFFFFF:000000>Hello
//   Font::exists(name)         1 when the game knows a font file by that name, else 0
//
// file is looked for in config\fonts\, then as given (from the Tribes folder), then in the
// Windows Fonts folder, so Font::load("arial.ttf", 18) works without copying anything.
// size is the em size in pixels (6 to 96). Characters 32 to 255 (Windows-1252) are built.
// Needs xFont (plugins\xFont.dll): it draws the <f:...> tag. A font that is already known (built
// before, or found by xFont at startup) is not built again.
//
// The .pft layout (found from the files xFont reads, all versions identical):
//   "PFON" u32(file size - 12)
//   13 x u32: 2, 69, 0, 256, height, height, 0, 0, ascent, 65536, 65536, 1, 256
//   256 x u16 character map (identity)
//   256 x 8-byte glyph records: page, x, y, width, height, rows below the baseline, 0, 0
//   "PBMA" u32(pages * 65596) "head" u32 8, u32 5, u32 pages
//   pages x 65596-byte page blocks (a 44-byte header, 65536 zero bytes, DETL and PiDX)
//   u32 0
// The glyphs themselves come from <name>.pft.000.png, .001.png, ...: 256 x 256 RGBA, white
// with the glyph in the alpha channel (the tag colors it).
//
// Registering a new file (what xFont does at startup, Tribes.exe 1.40):
//   string table 0x6ffc9c, insert 0x416da0 (str, caseSensitive)          thiscall, ret 8
//   resource manager *(0x6ff854); its dictionary is at +0x4b0
//   dictionary find 0x414330 (0, name)                                    thiscall, ret 8
//   manager createResource 0x414df0 (0, name, folder, name)               thiscall, ret 0x10
//   dictionary pushBehind 0x414520 (object, 2)                            thiscall, ret 8
//   then object +0x1c = 2 (a loose file), +0x20 = 0, +0x34 = 0, +0x38 = file size

#include "pch.h"
#include <vector>
#include <string>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "stb_image_write.h"

static const int PAGE = 256;
static const char* FONT_DIR = "config\\fonts";

// ---- the game's resource list ----

typedef const char* (__thiscall* StInsertFn)(void* table, const char* s, int caseSensitive);
typedef void* (__thiscall* DictFindFn)(void* dict, const char* path, const char* name);
typedef void* (__thiscall* CreateResFn)(void* mgr, const char* path, const char* name, const char* filePath, const char* fileName);
typedef void (__thiscall* PushBehindFn)(void* dict, void* obj, int priority);

static void* const STRING_TABLE = (void*)0x6ffc9c;
static StInsertFn const StInsert = (StInsertFn)0x416da0;
static DictFindFn const DictFind = (DictFindFn)0x414330;
static CreateResFn const CreateRes = (CreateResFn)0x414df0;
static PushBehindFn const PushBehind = (PushBehindFn)0x414520;

static unsigned char* ResManager() { return *(unsigned char**)0x6ff854; }

static bool IsKnown(const char* name) {
	bool known = false;
	__try {
		const char* n = StInsert(STRING_TABLE, name, 0);
		known = DictFind(ResManager() + 0x4b0, nullptr, n) != nullptr;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		known = false;
	}
	return known;
}

// add folder\name (a file that exists on disk) to the game's resource list
static bool Register(const char* folder, const char* name, unsigned size) {
	bool ok = false;
	__try {
		const char* p = StInsert(STRING_TABLE, folder, 0);
		const char* n = StInsert(STRING_TABLE, name, 0);
		unsigned char* mgr = ResManager();
		if (DictFind(mgr + 0x4b0, nullptr, n) == nullptr) {
			unsigned char* obj = (unsigned char*)CreateRes(mgr, nullptr, n, p, n);
			if (obj) {
				PushBehind(mgr + 0x4b0, obj, 2);
				*(UINT*)(obj + 0x1c) = 2;
				*(UINT*)(obj + 0x20) = 0;
				*(UINT*)(obj + 0x34) = 0;
				*(UINT*)(obj + 0x38) = size;
				ok = true;
			}
		} else {
			ok = true;
		}
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		ok = false;
	}
	return ok;
}

// ---- files ----

static bool ReadFile(const std::string& path, std::vector<unsigned char>& out) {
	FILE* f = fopen(path.c_str(), "rb");
	if (!f) return false;
	fseek(f, 0, SEEK_END);
	long n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n <= 0) { fclose(f); return false; }
	out.resize(n);
	bool ok = fread(out.data(), 1, n, f) == (size_t)n;
	fclose(f);
	return ok;
}

static bool WriteFile(const std::string& path, const std::vector<unsigned char>& data) {
	FILE* f = fopen(path.c_str(), "wb");
	if (!f) return false;
	bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
	fclose(f);
	return ok;
}

static unsigned FileSize(const std::string& path) {
	WIN32_FILE_ATTRIBUTE_DATA a;
	if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a)) return 0;
	return a.nFileSizeLow;
}

static bool Exists(const std::string& path) {
	DWORD a = GetFileAttributesA(path.c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::string FindFont(const char* file) {
	std::string f = file;
	for (char& c : f) if (c == '/') c = '\\';
	std::string tries[3];
	tries[0] = std::string(FONT_DIR) + "\\" + f;
	tries[1] = f;
	char win[MAX_PATH] = "";
	GetWindowsDirectoryA(win, MAX_PATH);
	tries[2] = std::string(win) + "\\Fonts\\" + f;
	for (auto& t : tries) if (Exists(t)) return t;
	return "";
}

// "C:\x\Open Sans.ttf" -> "opensans"
static std::string BaseName(const char* file) {
	std::string f = file;
	size_t s = f.find_last_of("\\/");
	if (s != std::string::npos) f = f.substr(s + 1);
	size_t d = f.find_last_of('.');
	if (d != std::string::npos) f = f.substr(0, d);
	std::string out;
	for (char c : f) {
		if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') out += c;
		else if (c >= 'A' && c <= 'Z') out += (char)(c - 'A' + 'a');
	}
	if (out.size() > 24) out.resize(24);
	return out;
}

// Windows-1252 byte -> Unicode codepoint (0 = no character)
static int Cp1252(int b) {
	static const int hi[32] = {
		0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
		0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178 };
	if (b >= 0x80 && b < 0xA0) return hi[b - 0x80];
	return b;
}

static void Put32(std::vector<unsigned char>& v, UINT x) { for (int i = 0; i < 4; i++) v.push_back((unsigned char)(x >> (8 * i))); }
static void PutTag(std::vector<unsigned char>& v, const char* t) { for (int i = 0; i < 4; i++) v.push_back((unsigned char)t[i]); }

// ---- the build ----

struct Glyph { unsigned char page, x, y, w, h, below; };

static bool Build(const std::string& ttfPath, int size, const std::string& name, std::string& err) {
	std::vector<unsigned char> ttf;
	if (!ReadFile(ttfPath, ttf)) { err = "cannot read " + ttfPath; return false; }
	stbtt_fontinfo info;
	int off = stbtt_GetFontOffsetForIndex(ttf.data(), 0);
	if (off < 0 || !stbtt_InitFont(&info, ttf.data(), off)) { err = ttfPath + " is not a TrueType or OpenType font"; return false; }
	float scale = stbtt_ScaleForMappingEmToPixels(&info, (float)size);
	int ascI, descI, gapI;
	stbtt_GetFontVMetrics(&info, &ascI, &descI, &gapI);
	int asc = (int)ceilf(ascI * scale);
	int desc = (int)ceilf(-descI * scale);

	std::vector<std::vector<unsigned char>> pages;      // alpha only, PAGE x PAGE
	pages.emplace_back(PAGE * PAGE, 0);
	Glyph recs[256] = {};
	int x = 0, y = 0, rowh = 0;
	const int pad = 2;
	for (int c = 32; c < 256; c++) {
		int cp = Cp1252(c);
		if (!cp) continue;
		int gi = stbtt_FindGlyphIndex(&info, cp);
		if (gi == 0 && cp != 32) continue;               // the font has no such character
		int advI, lsbI;
		stbtt_GetGlyphHMetrics(&info, gi, &advI, &lsbI);
		int adv = (int)floorf(advI * scale + 0.5f);
		int x0, y0, x1, y1;
		stbtt_GetGlyphBitmapBox(&info, gi, scale, scale, &x0, &y0, &x1, &y1);
		if (x1 <= x0 || y1 <= y0) {                       // blank (space): advance only
			recs[c] = { 0, 0, 0, (unsigned char)min(adv, 255), 0, 0 };
			continue;
		}
		int gl = min(0, x0), gr = max(adv, x1);           // the box starts at the pen, so width = advance
		// the game puts the bottom of the box on the baseline (less the rows below it), so a mark
		// that sits wholly above the baseline (" ' ^ ~) gets blank rows down to the baseline
		int w = gr - gl, h = max(y1, 0) - y0;
		if (w > PAGE - pad || h > PAGE - pad) { err = "size too big"; return false; }
		if (x + w + pad > PAGE) { x = 0; y += rowh + pad; rowh = 0; }
		if (y + h + pad > PAGE) {
			if (pages.size() >= 255) { err = "too many pages"; return false; }
			pages.emplace_back(PAGE * PAGE, 0);
			x = y = 0; rowh = 0;
		}
		unsigned char* pg = pages.back().data();
		stbtt_MakeGlyphBitmap(&info, pg + y * PAGE + x + (x0 - gl), x1 - x0, y1 - y0, PAGE, scale, scale, gi);
		recs[c] = { (unsigned char)(pages.size() - 1), (unsigned char)x, (unsigned char)y,
			(unsigned char)w, (unsigned char)h, (unsigned char)max(0, y1) };
		x += w + pad;
		rowh = max(rowh, h);
	}

	// the .pft
	UINT n = (UINT)pages.size();
	int height = asc + desc;
	std::vector<unsigned char> pft;
	PutTag(pft, "PFON");
	Put32(pft, 0);                                        // filled in at the end
	UINT hdr[13] = { 2, 69, 0, 256, (UINT)height, (UINT)height, 0, 0, (UINT)asc, 65536, 65536, 1, 256 };
	for (UINT v : hdr) Put32(pft, v);
	for (int i = 0; i < 256; i++) { pft.push_back((unsigned char)i); pft.push_back(0); }
	for (int i = 0; i < 256; i++) {
		const Glyph& g = recs[i];
		unsigned char r[8] = { g.page, g.x, g.y, g.w, g.h, g.below, 0, 0 };
		pft.insert(pft.end(), r, r + 8);
	}
	PutTag(pft, "PBMA"); Put32(pft, n * 65596);
	PutTag(pft, "head"); Put32(pft, 8); Put32(pft, 5); Put32(pft, n);
	for (UINT p = 0; p < n; p++) {
		PutTag(pft, "PBMP"); Put32(pft, 0);
		PutTag(pft, "head"); Put32(pft, 20); Put32(pft, 2); Put32(pft, 256); Put32(pft, 256); Put32(pft, 8); Put32(pft, 9);
		PutTag(pft, "data"); Put32(pft, 0x10100);
		pft.insert(pft.end(), 65536, 0);
		PutTag(pft, "DETL"); Put32(pft, 4);
		PutTag(pft, "PiDX"); Put32(pft, 0x470);
	}
	Put32(pft, 0);
	UINT total = (UINT)pft.size() - 12;
	memcpy(pft.data() + 4, &total, 4);
	if (pft.size() != 0xa54 + n * 65596 + 4) { err = "internal size error"; return false; }

	CreateDirectoryA(FONT_DIR, NULL);
	std::string dir = FONT_DIR;
	if (!WriteFile(dir + "\\" + name + ".pft", pft)) { err = "cannot write " + dir + "\\" + name + ".pft"; return false; }
	std::vector<unsigned char> rgba(PAGE * PAGE * 4);
	for (UINT p = 0; p < n; p++) {
		const unsigned char* a = pages[p].data();
		for (int i = 0; i < PAGE * PAGE; i++) { rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255; rgba[i * 4 + 3] = a[i]; }
		char png[64];
		sprintf_s(png, "%s.pft.%03u.png", name.c_str(), p);
		if (!stbi_write_png((dir + "\\" + png).c_str(), PAGE, PAGE, 4, rgba.data(), PAGE * 4)) { err = std::string("cannot write ") + png; return false; }
	}

	// tell the game: the pages first, then the font
	for (UINT p = 0; p < n; p++) {
		char png[64];
		sprintf_s(png, "%s.pft.%03u.png", name.c_str(), p);
		if (!Register(FONT_DIR, png, FileSize(dir + "\\" + png))) { err = std::string("cannot register ") + png; return false; }
	}
	std::string file = name + ".pft";
	if (!Register(FONT_DIR, file.c_str(), FileSize(dir + "\\" + file))) { err = "cannot register " + file; return false; }
	return true;
}

static char sResult[128];

BuiltInFunction("Font::load", t_fontLoad) {
	BuiltInFunctionGetArgs();
	if (argc < 2) { Tribes::Echo("Font::load(file, size);   e.g. Font::load(\"arial.ttf\", 18); then <f:arial-18.pft:FFFFFF:000000>"); return Tribes::Blank; }
	int size = atoi(argv[1]);
	if (size < 6 || size > 96) { Tribes::Echo("Font::load: size must be 6 to 96, not %s", argv[1]); return Tribes::Blank; }
	std::string base = BaseName(argv[0]);
	if (base.empty()) { Tribes::Echo("Font::load: '%s' has no usable name", argv[0]); return Tribes::Blank; }
	char nm[64];
	sprintf_s(nm, "%s-%d", base.c_str(), size);
	std::string name = nm;
	sprintf_s(sResult, "%s.pft", nm);
	if (IsKnown(sResult)) return sResult;                // built before or found at startup
	std::string path = FindFont(argv[0]);
	if (path.empty()) { Tribes::Echo("Font::load: '%s' not found in config\\fonts, the Tribes folder or Windows\\Fonts", argv[0]); return Tribes::Blank; }
	std::string err;
	if (!Build(path, size, name, err)) { Tribes::Echo("Font::load: %s", err.c_str()); return Tribes::Blank; }
	return sResult;
}

BuiltInFunction("Font::exists", t_fontExists) {
	BuiltInFunctionGetArgs();
	if (argc < 1) { Tribes::Echo("Font::exists(name);   e.g. Font::exists(\"arial-18.pft\");"); return Tribes::Zero; }
	return IsKnown(argv[0]) ? Tribes::One : Tribes::Zero;
}
