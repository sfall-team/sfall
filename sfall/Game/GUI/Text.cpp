/*
 *    sfall
 *    Copyright (C) 2008-2026  The sfall team
 *
 */

#include "..\..\main.h"
#include "..\..\FalloutEngine\Fallout2.h"

#include "Text.h"

namespace game
{
namespace gui
{

namespace sf = sfall;

static void __stdcall SplitPrintMessage(char* message, void* printFunc) {
	char* text = message;
	while (*text) {
		if (text[0] == '\\' && text[1] == 'n') {
			*text = '\0'; // set null terminator

			__asm mov  eax, message;
			__asm call printFunc;

			*text = '\\';
			text += 2; // position after the 'n' character
			message = text;
		} else {
			text++;
		}
	}
	// print the last line or all the text if there is no line break
	if (message != text) {
		__asm mov  eax, message;
		__asm call printFunc;
	}
}

static __declspec(naked) void sf_inven_display_msg() {
	__asm {
		push ecx;
		push fo::funcoffs::inven_display_msg_;
		push eax; // message
		call SplitPrintMessage;
		pop  ecx;
		retn;
	}
}

static __declspec(naked) void sf_display_print_alt() {
	__asm {
		push ecx;
		push fo::funcoffs::display_print_; // func replaced by HRP
		push eax; // message
		call SplitPrintMessage;
		pop  ecx;
		retn;
	}
}

////////////////////////////////////////////////////////////////////////////////

static __declspec(naked) void sprintf_hook_safe_260c() {
	static DWORD sprintf260c_Ret;
	__asm {
		pop  sprintf260c_Ret;
		pop  eax; // buf
		push -1;  // _TRUNCATE
		push MAX_PATH;
		push eax;
		call _snprintf_s;
		add  esp, 8; // adjust stack
		jmp  sprintf260c_Ret;
	}
}

static __declspec(naked) void sprintf_hook_safe_80c() {
	static DWORD sprintf80c_Ret;
	__asm {
		pop  sprintf80c_Ret;
		pop  eax; // buf
		push -1;  // _TRUNCATE
		push 80;
		push eax;
		call _snprintf_s;
		add  esp, 8; // adjust stack
		jmp  sprintf80c_Ret;
	}
}

static __declspec(naked) void sprintf_hook_safe_60c() {
	static DWORD sprintf60c_Ret;
	__asm {
		pop  sprintf60c_Ret;
		pop  eax; // buf
		push -1;  // _TRUNCATE
		push 60;
		push eax;
		call _snprintf_s;
		add  esp, 8; // adjust stack
		jmp  sprintf60c_Ret;
	}
}

void Text::init() {
	// Support for the newline control character '\n' in the object description in pro_*.msg files
	const DWORD displayPrintAltAddr[] = {0x46ED87, 0x49AD7A}; // setup_inventory_, obj_examine_
	sf::SafeWriteBatch<DWORD>((DWORD)&sf_display_print_alt, displayPrintAltAddr);
	sf::SafeWrite32(0x472F9A, (DWORD)&sf_inven_display_msg); // inven_obj_examine_func_

	// Prevent text buffer overflow when printing some formatted strings
	const DWORD sprintf260cAddr[] = {
		0x49AD55, // obj_look_at_func_
		0x49B03C, // obj_examine_func_ (dude description)
		0x49B0DD, // obj_examine_func_ (target description w/o awareness)
		0x49B22F, // obj_examine_func_ (target hp + weapon with ammo)
		0x49B26B, // obj_examine_func_ (target hp + weapon)
		0x49B2EA, // obj_examine_func_ (target hp w/o weapon)
		0x49B446, // obj_examine_func_ (examine weapon with ammo)
//		0x49B4A1, // obj_examine_func_ (examine ammo: AC mod)
//		0x49B4F8, // obj_examine_func_ (examine ammo: DR mod)
//		0x49B557, // obj_examine_func_ (examine ammo: Dmg mod)
		0x49B60D  // obj_examine_func_ (car gas)
	};
	sf::HookCalls(sprintf_hook_safe_260c, sprintf260cAddr);
	sf::HookCall(0x49B1D0, sprintf_hook_safe_80c); // obj_examine_func_ (combine format strings)
	sf::HookCall(0x445E36, sprintf_hook_safe_60c); // gdReviewDisplay_ (NPC name)
}

}
}
