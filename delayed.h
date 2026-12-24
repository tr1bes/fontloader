#pragma once

#include "list.h"
//This file is from Andrew's basic mem.dll file.  Reutilizing it for the 140 as I hack into it
/*
	Simple class to queue up variables/functions in vectors until it's ok
	to add them to Tribes. They're only called with static strings so it's
	ok to save them..

	T1Sprite change: the lists are function-local statics so that a
	BuiltInFunction registered from ANY translation unit's static
	initializer is safe regardless of link/initialization order.
*/

class DelayedFunction {
public:
	DelayedFunction(const char* name, const void* address) : mName(name), mAddress(address) {}
	void Process();
private:
	const char* mName;
	const void* mAddress;
};

class DelayedVariable {
public:
	DelayedVariable(const char* name, const void* address, int type) : mName(name), mAddress(address), mType(type) {}
	void Process();
private:
	const char* mName;
	const void* mAddress;
	int mType;
};

class Delayed {
public:
	static void AddFunction(const char* name, const void* address) {
		Functions().Push(DelayedFunction(name, address));
	}

	static void AddVariable(const char* name, const void* address, int type) {
		Variables().Push(DelayedVariable(name, address, type));
	}

	static void Process() {
		List< DelayedFunction >& f = Functions();
		for (size_t i = 0; i < f.Count(); i++)
			f[i].Process();
		f.Free();

		List< DelayedVariable >& v = Variables();
		for (size_t i = 0; i < v.Count(); i++)
			v[i].Process();
		v.Free();
	}

private:
	static List< DelayedFunction >& Functions() {
		static List< DelayedFunction > functions(26);
		return functions;
	}
	static List< DelayedVariable >& Variables() {
		static List< DelayedVariable > variables(8);
		return variables;
	}
};
