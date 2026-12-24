#include "pch.h"
#include "plugin.h"
#include "tribes_140.h"
#include "delayed.h"

UINT* Tribes_Mananger = 0;
UINT* Tribes_Return_Param = 0;
UINT* Tribes_Register_Plugin_Function = (UINT*)0x527fd0;
// Slot 1 is the engine's scalar-deleting destructor. The original table used 0x512450, which is
// mid-instruction garbage (typo of 0x521450), and 0x521450 itself would free() our static
// Plugin_Object. Use a harmless stub that returns 'this' and pops the flags argument.
__declspec(naked) static void plugin_dtor_stub() {
	_asm {
		mov eax, ecx;
		ret 4;
	}
}

// Slots (SimConsolePlugin layout, verified against Tribes.exe 1.40 RTTI):
//  [0] 0x521410 xor eax,eax / ret 0x10      [3] 0x521420 stores arg at this+4
//  [1] destructor                           [4] 0x5898c0 no-op
//  [2] init                                 [5] per-frame callback (FearPlugin implements it for real)
const UINT Plugin_VFTable[6] = { 0x521410, (UINT)plugin_dtor_stub, (UINT)plugin_init, 0x521420, 0x5898c0, (UINT)plugin_endframe };

UINT Plugin_Object[7] = { (UINT)Plugin_VFTable, 0x1337c0de, 0, 0x1337c0de, 0, 0, 0x1337c0de };

//005898C0
__declspec(naked)  void registerPlugin() {
	_asm {
		lea edi, Plugin_Object
		add edi, 0xc;
		mov esi, dword ptr ds:[0x006e284c];
		lea ecx, Plugin_Object
		push ecx;
		mov ecx, esi;
		call dword ptr[Tribes_Register_Plugin_Function];
		ret;
	}
}

/*Sim Plugin memroy
SimPlugin (0xc)
[0] = 6661a0 (replaced with own
[1] = 0
[2] = 0


vtable:
521410
521450
5898c0 //Init
521420
5898c0
5898c0
*/

void __stdcall plugin_init()
{
	Delayed::Process();
	Plugin_Object[1] = *(UINT*)0x00753194;
	Tribes_Mananger = *(UINT**)0x00753194; //Can be reliably found here
}

void Text_Install();

void __stdcall plugin_endframe() {
	Text_Install();       // once, after every plugin has loaded
}