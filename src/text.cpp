// text.cpp - the <f:...> font tag in formatted text (FearGuiFormattedText), with color, shadow
// and see-through text, so FontLoader works without any other plugin.
//
//   <f:name.pft>                          the font, in white
//   <f:name.pft:RRGGBB>                   in a color (RRGGBBAA: AA is how solid, FF = solid)
//   <f:name.pft:RRGGBB:SHADOW>            with a shadow in that color, 1 pixel down and right
//   <f:name.pft:RRGGBB:SHADOW:dx,dy>      the shadow moved dx, dy pixels instead
//   <B0,0:image.png:RRGGBB>               an image tinted with a color (RRGGBBAA as well)
//
// The game's own tags (<f0> to <f9>) work as before. Each font, color and shadow mix gets a slot
// number from 10 up; the text keeps that number for each piece of text, and two places in the
// game that turn the number back into a font are taught about the slots.
//
// Where it hooks (Tribes.exe 1.40):
//   0x552db4  the <f tag in the text parser: [esp+0x5d] is the letter after "f", [esp+0x20] the
//             font number kept for the text, control+0x26c the font the parser measures with;
//             it carries on at 0x552c60
//   0x5525c3  drawing: font number -> font (control in ebx), carries on at 0x5525d7 with ecx
//   0x553873  lining up (<jc>, <jr>): the same lookup (control in esi), carries on at 0x553883
//   0x552617  the draw call surface->vtbl[0x10c](font, &pos, text, color): the color is
//             swapped, and the shadow drawn first; carries on at 0x552623
//   0x553178  the <B tag, just before it loads the image by the name at [esp+0x18]: a ":color"
//             is cut off the name, and the color's slot kept in the image's record (20 bytes at
//             control+0x2b4, one per image; byte +0xd is padding the game never uses)
//   0x5526a3  drawing an image: surface->vtbl[0x108](bitmap, &pos, color, 0), the record in esi;
//             the color is swapped, and the bitmap's flag bit 0 at +0x2c (draw without color)
//             cleared
//   0x423d01  the OpenGL draw sets glColor4f(r, g, b, surface alpha at +0x20c); a color marked
//             with ALPHA_MARK at +0xc multiplies that by its own alpha at +0x10
// The default color the game passes is a float r, g, b at 0x6da594 (white).

#include "pch.h"
#include "tribes_140.h"
#include <string>

// ---- the slots ----

static const UINT ALPHA_MARK = 0x41464c46;     // "FLFA": this color carries its own alpha

struct Color { float r, g, b; UINT mark; float a; };

struct Style {
	std::string name;          // the font file, lowercase
	Color color, shadow;
	bool hasShadow;
	int dx, dy;
	void* font;                // the game's font, once loaded
	bool failed;
};

static const int FIRST = 10, LAST = 255;
static Style sStyles[LAST + 1];
static int sCount = FIRST;

// "FFCC00" or "FFCC0080" -> a color; false when it is not hex
static bool ParseColor(const std::string& s, Color& c) {
	if (s.size() != 6 && s.size() != 8) return false;
	for (char ch : s) if (!isxdigit((unsigned char)ch)) return false;
	UINT v = strtoul(s.c_str(), nullptr, 16);
	if (s.size() == 6) v = (v << 8) | 0xff;
	c.r = ((v >> 24) & 0xff) / 255.0f;
	c.g = ((v >> 16) & 0xff) / 255.0f;
	c.b = ((v >> 8) & 0xff) / 255.0f;
	c.a = (v & 0xff) / 255.0f;
	c.mark = ALPHA_MARK;
	return true;
}

static void Split(const char* s, std::string* parts, int max, int& n) {
	n = 0;
	std::string cur;
	for (; *s; s++) {
		if (*s == ':' && n < max - 1) { parts[n++] = cur; cur.clear(); }
		else cur += *s;
	}
	parts[n++] = cur;
}

typedef void* (__thiscall* LoadResFn)(void* mgr, const char* name, int block);
static LoadResFn const LoadRes = (LoadResFn)0x415fd0;

static void* LoadFont(Style& st) {
	if (st.font || st.failed) return st.font;
	__try {
		unsigned char* res = (unsigned char*)LoadRes(*(void**)0x6ff854, st.name.c_str(), 1);
		if (res) st.font = *(void**)(res + 0x14);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		st.font = nullptr;
	}
	if (!st.font) {
		st.failed = true;
		Tribes::Echo("FontLoader: loading font [%s] failed.", st.name.c_str());
	}
	return st.font;
}

// the tag after "f" (":name.pft:color:shadow:dx,dy") -> its slot, or 0 when it is no good
static int TagSlot(const char* tag) {
	std::string p[4];
	int n;
	Split(tag + 1, p, 4, n);
	Style want;
	want.name = p[0];
	for (char& ch : want.name) ch = (char)tolower((unsigned char)ch);
	if (want.name.empty()) return 0;
	ParseColor("FFFFFF", want.color);
	if (n >= 2 && !p[1].empty() && !ParseColor(p[1], want.color)) return 0;
	want.hasShadow = n >= 3 && !p[2].empty();
	if (want.hasShadow && !ParseColor(p[2], want.shadow)) return 0;
	want.dx = want.dy = 1;
	if (n >= 4 && sscanf_s(p[3].c_str(), "%d,%d", &want.dx, &want.dy) != 2) return 0;

	for (int i = FIRST; i < sCount; i++) {
		const Style& s = sStyles[i];
		if (s.name == want.name && !memcmp(&s.color, &want.color, sizeof(Color)) && s.hasShadow == want.hasShadow
			&& (!s.hasShadow || (!memcmp(&s.shadow, &want.shadow, sizeof(Color)) && s.dx == want.dx && s.dy == want.dy)))
			return LoadFont(sStyles[i]) ? i : 0;
	}
	if (sCount > LAST) return 0;
	want.font = nullptr;
	want.failed = false;
	sStyles[sCount] = want;
	return LoadFont(sStyles[sCount]) ? sCount++ : 0;
}

// ---- image colors ----

static Color sImg[256];            // slot 1 up; 0 = the image is not tinted
static int sImgCount = 1;

static int ImageSlot(const std::string& hex) {
	Color c;
	if (!ParseColor(hex, c)) return 0;
	for (int i = 1; i < sImgCount; i++)
		if (!memcmp(&sImg[i], &c, sizeof(Color))) return i;
	if (sImgCount > 255) return 0;
	sImg[sImgCount] = c;
	return sImgCount++;
}

// the <B tag's name ("image.png" or "image.png:RRGGBB"): cut the color off, keep its slot
static void __cdecl ImageTagHook(unsigned char* ctrl, char* name) {
	int n = *(int*)(ctrl + 0x2b0);
	if (n < 0 || n > 7) return;
	int slot = 0;
	char* colon = name ? strchr(name, ':') : nullptr;
	if (colon) {
		*colon = 0;
		slot = ImageSlot(colon + 1);
	}
	ctrl[0x2b4 + n * 20 + 0xd] = (unsigned char)slot;
}

// the color to draw an image record with, or none for the game's own
static const Color* __cdecl ImageColorHook(unsigned char* record, unsigned char* bitmap) {
	int slot = record[0xd];
	if (slot < 1 || slot >= sImgCount) return nullptr;
	if (bitmap) *(UINT*)(bitmap + 0x2c) &= ~1u;
	return &sImg[slot];
}

// ---- what the hooks call ----

static const Style* sDrawing = nullptr;      // the slot of the text being drawn, or none

// the font for font number n of a text control (the game's own numbers 0 to 9, or a slot)
static void* FontOf(unsigned char* ctrl, UINT n) {
	if (n >= (UINT)FIRST && n < (UINT)sCount) return sStyles[n].font;
	if (n > 9) return nullptr;
	unsigned char* res = *(unsigned char**)(ctrl + 0x210 + n * 8);
	return res ? *(void**)(res + 0x14) : nullptr;
}

static void __cdecl ParseHook(unsigned char* ctrl, char* tag, int* fontNum) {
	int slot = TagSlot(tag);
	if (!slot) slot = 0;              // a bad tag gets the first font, as the game does
	*fontNum = slot;
	*(void**)(ctrl + 0x26c) = FontOf(ctrl, slot);
}

static void* __cdecl DrawFontHook(unsigned char* ctrl, UINT n) {
	sDrawing = n >= (UINT)FIRST && n < (UINT)sCount ? &sStyles[n] : nullptr;
	return FontOf(ctrl, n);
}

static void* __cdecl MeasureFontHook(unsigned char* ctrl, UINT n) {
	return FontOf(ctrl, n);
}

typedef void (__thiscall* DrawTextFn)(void* surface, void* font, int* pos, const char* text, const void* color);

static void __cdecl DrawTextHook(DrawTextFn draw, void* surface, void* font, int* pos, const char* text, const void* color) {
	const Style* st = sDrawing;
	if (st && st->hasShadow) {
		int at[2] = { pos[0] + st->dx, pos[1] + st->dy };
		draw(surface, font, at, text, &st->shadow);
	}
	draw(surface, font, pos, text, st ? (const void*)&st->color : color);
}

// ---- the hooks ----

// where each hook is, and where the game carries on (read by the stubs, so not const)
static const UINT FONT_TAG = 0x552db4, DRAW_FONT = 0x5525c3, MEASURE_FONT = 0x553873, DRAW_TEXT = 0x552617, GL_ALPHA = 0x423d01;
static const UINT IMAGE_TAG = 0x553178, DRAW_IMAGE = 0x5526a3;
static UINT IMAGE_TAG_NEXT = 0x55317e, DRAW_IMAGE_NEXT = 0x5526a8;
static UINT FONT_TAG_GAME = 0x552db9, PARSE_NEXT = 0x552c60, DRAW_FONT_NEXT = 0x5525d7, MEASURE_FONT_NEXT = 0x553883;
static UINT DRAW_TEXT_NEXT = 0x552623, GL_ALPHA_NEXT = 0x423d07;

static __declspec(naked) void FontTagStub() {
	__asm {
		cmp byte ptr [esp + 0x5d], ':'
		je mine
		lea ecx, [esp + 0x5d]          // the game's own <f0> to <f9>
		push ecx
		jmp [FONT_TAG_GAME]
	mine:
		lea eax, [esp + 0x20]
		lea ecx, [esp + 0x5d]
		push eax
		push ecx
		push esi
		call ParseHook
		add esp, 12
		jmp [PARSE_NEXT]
	}
}

static __declspec(naked) void DrawFontStub() {
	__asm {
		push edx
		push eax
		push ebx
		call DrawFontHook
		add esp, 8
		pop edx
		mov ecx, eax
		jmp [DRAW_FONT_NEXT]
	}
}

static __declspec(naked) void MeasureFontStub() {
	__asm {
		push edx
		push eax
		push esi
		call MeasureFontHook
		add esp, 8
		pop edx
		mov ecx, eax
		jmp [MEASURE_FONT_NEXT]
	}
}

// on entry: eax = the surface's vtable, ecx = font, edx = &pos, ebp = surface,
// [esp] = text, [esp+4] = color (the game's call pops both)
static __declspec(naked) void DrawTextStub() {
	__asm {
		mov eax, [eax + 0x10c]
		push dword ptr [esp + 4]
		push dword ptr [esp + 4]
		push edx
		push ecx
		push ebp
		push eax
		call DrawTextHook
		add esp, 0x20
		jmp [DRAW_TEXT_NEXT]
	}
}

// on entry: esi = the control, [esp+0x18] = the image name, ecx must be kept
static __declspec(naked) void ImageTagStub() {
	__asm {
		push ecx
		push dword ptr [esp + 0x1c]
		push esi
		call ImageTagHook
		add esp, 8
		pop ecx
		mov edx, [esp + 0x18]
		push 1
		jmp [IMAGE_TAG_NEXT]
	}
}

// on entry: eax = the bitmap, esi = its record, edx = the draw function (kept), [esp] = color
static __declspec(naked) void DrawImageStub() {
	__asm {
		push eax
		push edx
		push eax
		push esi
		call ImageColorHook
		add esp, 8
		pop edx
		test eax, eax
		je keep
		mov [esp + 4], eax
	keep:
		pop eax
		lea ecx, [esp + 0x1c]
		push ecx
		jmp [DRAW_IMAGE_NEXT]
	}
}

// on entry: ebp = the surface, [esp+0x1c] = the color
static __declspec(naked) void GlAlphaStub() {
	__asm {
		fld dword ptr [ebp + 0x20c]
		mov eax, [esp + 0x1c]
		test eax, eax
		je done
		cmp dword ptr [eax + 0xc], 0x41464c46      // ALPHA_MARK
		jne done
		fmul dword ptr [eax + 0x10]
	done:
		jmp [GL_ALPHA_NEXT]
	}
}

struct Patch { UINT at; const char* was; int len; void* to; };

static bool Matches(const Patch& p) {
	const unsigned char* code = (const unsigned char*)p.at;
	for (int i = 0; i < p.len; i++) {
		UINT b;
		sscanf_s(p.was + i * 3, "%2x", &b);
		if (code[i] != b) return false;
	}
	return true;
}

static void Write(const Patch& p) {
	DWORD old;
	unsigned char* code = (unsigned char*)p.at;
	VirtualProtect(code, p.len, PAGE_EXECUTE_READWRITE, &old);
	code[0] = 0xe9;
	*(int*)(code + 1) = (int)((UINT)p.to - (p.at + 5));
	for (int i = 5; i < p.len; i++) code[i] = 0x90;
	VirtualProtect(code, p.len, old, &old);
	FlushInstructionCache(GetCurrentProcess(), code, p.len);
}

// put the hooks in, once; not when xFont is loaded (it hooks the same places)
void Text_Install() {
	static bool tried = false;
	if (tried) return;
	tried = true;
	if (GetModuleHandleA("xFont.dll")) {
		Tribes::Echo("FontLoader: xFont is loaded, so it draws the <f:> tag (remove it to use FontLoader's own).");
		return;
	}
	const Patch patches[] = {
		{ FONT_TAG,     "8d 4c 24 5d 51",                      5,  (void*)FontTagStub },
		{ DRAW_FONT,    "8d 84 c3 10 02 00 00",                7,  (void*)DrawFontStub },
		{ MEASURE_FONT, "8d 84 c6 10 02 00 00",                7,  (void*)MeasureFontStub },
		{ DRAW_TEXT,    "8b 80 0c 01 00 00 52 51 8b cd ff d0", 12, (void*)DrawTextStub },
		{ GL_ALPHA,     "d9 85 0c 02 00 00",                   6,  (void*)GlAlphaStub },
		{ IMAGE_TAG,    "8b 54 24 18 6a 01",                   6,  (void*)ImageTagStub },
		{ DRAW_IMAGE,   "8d 4c 24 1c 51",                      5,  (void*)DrawImageStub },
	};
	for (const Patch& p : patches) {
		if (!Matches(p)) {
			Tribes::Echo("FontLoader: the game's code at 0x%x is not what was expected; the <f:> tag is off.", p.at);
			return;
		}
	}
	for (const Patch& p : patches) Write(p);
}
