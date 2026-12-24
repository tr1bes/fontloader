#include "pch.h"
#include "tribes_140.h"
#include "plugin.h"

const char* Tribes::False = "False";
const char* Tribes::True = "True";
const char* Tribes::Zero = "0";
const char* Tribes::One = "1";
const char* Tribes::NegOne = "-1";
const char* Tribes::Blank = "";
char Tribes::sBuffer[2048];

#define CONSOLEOBJECT 0x006e284c

__declspec(noinline) void* TribesObjectManager::GetClientObject(const char* obj_id) {
	_asm {
		push ecx
	}
	typedef void* (__stdcall* FINDOBJ)(const char*);
	FINDOBJ findobject = ((FINDOBJ*)(*Tribes_Mananger))[26]; //Hardcoded offset goodness, grab the vftable function

	_asm {
		mov ecx, Tribes_Mananger;
	}
	void* ret = findobject(obj_id);
	_asm {
		pop ecx
	}
	return ret;
}

//Easy to find a call 0053b3b4
__declspec(noinline) const char* TribesObjectManager::GetTribesClassName(void* obj) {
	typedef const char* (__stdcall* TRIBESCLASSNAME)();
	TRIBESCLASSNAME fun_classname = (TRIBESCLASSNAME)0x00413420; //Hardcoded offset goodness, grab the vftable function

	_asm {
		mov eax, obj;
	}
	auto ret = fun_classname();
	return ret;
}

static void* Tribes_Eval_Jump = (void*)0x00403850;
const char* Tribes::Eval(const char* fmt, ...) {
	char buffer[2048];
	va_list args;
	va_start(args, fmt);
	vsprintf_s(buffer, 2048, fmt, args);
	va_end(args);

	return(Tribes::Static_Eval(buffer));
}

const char* Tribes::Static_Eval(const char* statement) {
	_asm {
		push ecx
	}
	// Console::evaluate(const char* statement, bool echo, const char* fileName, int privilegeLevel)
	// VERIFIED against Tribes.exe 1.40: 0x403aa0 returns with `ret 0x10` (4 stack args) and the
	// engine's own callers push exactly statement + 3 zeros. The previous 5-argument typedef left
	// one stray dword on the stack per call and crashed on return (illegal instruction).
	typedef const char* (__stdcall* EVALFUN)(const char*, bool, const char*, int);
	EVALFUN eval = (EVALFUN)0x00403aa0;
	_asm {
		mov ecx, dword ptr ds : [CONSOLEOBJECT] ;
	}
	const char* result = eval(statement, false, NULL, 0);
	_asm {
		pop ecx
	}
	return result;
}

// The engine's own Echo (0x403850) takes (level, fmt, <inline varargs>, x) with the varargs laid out
// directly on the stack, not as a va_list. The old wrapper passed a va_list and crashed the game at
// 0x403892 as soon as it printed several lines. Format here and print through the console's echo()
// command via Static_Eval, which is verified working.
void Tribes::Echo(const char* fmt, ...) {
	char text[1024];
	va_list argptr;
	va_start(argptr, fmt);
	_vsnprintf_s(text, sizeof(text), _TRUNCATE, fmt, argptr);
	va_end(argptr);

	char stmt[2200];
	size_t n = 0;
	const char* head = "echo(\"";
	for (const char* h = head; *h; ++h) stmt[n++] = *h;
	for (const char* c = text; *c && n < sizeof(stmt) - 8; ++c) {
		if (*c == '"' || *c == '\\') { stmt[n++] = '\\'; stmt[n++] = *c; }
		else if (*c == '\n' || *c == '\r') stmt[n++] = ' ';
		else stmt[n++] = *c;
	}
	stmt[n++] = '"'; stmt[n++] = ')'; stmt[n++] = ';'; stmt[n] = 0;
	Tribes::Static_Eval(stmt);
}

//Verified working
static void* Tribes_AddVariable_Jump = (void*)0x00403560;
__declspec(naked) void Tribes::AddVariable(const char* name, const void* address, int var_type) {
	//id name, type, address
	_asm {
		mov ecx, esp;
		push[ecx + 0x08];
		push[ecx + 0x0c];
		push[ecx + 0x04];
		push 0;

		mov ecx, dword ptr ds:[CONSOLEOBJECT];

		call dword ptr[Tribes_AddVariable_Jump]
		retn;
	}
}

//Verified working
static void* Tribes_AddFunc_Jump = (void*)0x00403600;
__declspec(naked) void Tribes::AddFunction(const char* name, const void* address) {
	_asm {
		mov ecx, esp;
		push 0;
		push[ecx + 0x08];
		push[ecx + 0x04];
		push 0;

		mov ecx, dword ptr ds:[CONSOLEOBJECT];

		call dword ptr[Tribes_AddFunc_Jump]
		retn;
	}
}
