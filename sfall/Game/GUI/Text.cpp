/*
 *    sfall
 *    Copyright (C) 2008-2027  The sfall team
 *
 */

#include "..\..\main.h"
#include "..\..\FalloutEngine\Fallout2.h"

#include "..\..\Modules\Console.h"

#include "..\..\HRP\InterfaceBar.h"

#include "Text.h"

namespace game
{
namespace gui
{

namespace sf = sfall;

// Returns the position of the newline character, or the position of the character within the specified width (implementation from HRP)
static long GetPositionWidth(const char* text, long width, bool lineBreak) {
	long gapWidth;
	__asm {
		call dword ptr ds:[FO_VAR_text_spacing];
		mov  gapWidth, eax;
	}

	long wordCharCount = 0;
	long position = 0;
	long w = 0;

	char c = text[position];
	while (c) {
		if (lineBreak && c == '\\' && text[position + 1] == 'n') return position;

		if (c != ' ') wordCharCount++; else wordCharCount = 0;

		w += gapWidth + fo::util::GetCharWidth(c);
		if (w > width) {
			// set the position to the beginning of the current word
			if (wordCharCount > 1 && ((wordCharCount - 1) != position)) {
				position -= wordCharCount; // position at the space char
			}
			break;
		}
		c = text[++position];
	}
	return position;
}

// Replaces the implementation of display_print_ function from HRP with support for the newline control character '\n'
// Works with vanilla and HRP 4.1.8
static void __fastcall DisplayPrint(const char* message, bool lineBreak) {
	if (*message == 0 || !fo::var::getInt(FO_VAR_disp_init)) return;

	sf::Console::PrintFile(message);

	const long max_lines = 100; // aka FO_VAR_max
	long max_disp_chars = 256;  // HRP value (vanilla 80)
	char* display_string_buf_addr = HRP::IFaceBar::display_string_buf; // array size: 100x80 (or 100x256 for sfall HRP)

	long width = (HRP::Setting::ExternalEnabled()) ? sf::GetIntHRPValue(HRP_VAR_disp_width) : HRP::IFaceBar::display_width;
	if (width == 0) {
		width = 167; // vanilla size
		max_disp_chars = 80;
	} else if (HRP::Setting::ExternalEnabled()) {
		display_string_buf_addr = (char*)HRP::Setting::GetAddress(HRP_VAR_display_string_buf); // array size 100x256, allocated by Mash's HRP
	}

	if (!(fo::var::combat_state & fo::CombatStateFlag::InCombat)) {
		long time = fo::var::getInt(FO_VAR_bk_process_time);
		if ((time - fo::var::getInt(FO_VAR_lastTime)) >= 500) {
			fo::var::setInt(FO_VAR_lastTime) = time;
			fo::func::gsound_play_sfx_file((const char*)0x50163C); // "monitor"
		}
	}

	long font = fo::var::curr_font_num;
	fo::func::text_font(101);

	unsigned char bulletChar = 149;
	long wChar = fo::util::GetCharWidth(bulletChar);
	width -= (wChar + fo::var::getInt(FO_VAR_max_disp));

	do {
		char* display_string_buf = &display_string_buf_addr[max_disp_chars * fo::var::getInt(FO_VAR_disp_start)];

		long pos = GetPositionWidth(message, width, lineBreak);

		if (bulletChar) {
			*display_string_buf = bulletChar;
			display_string_buf++;
			bulletChar = 0;
			width += wChar;
		}

		std::strncpy(display_string_buf, message, pos);
		display_string_buf[pos] = 0;

		if (message[pos] == ' ') {
			pos++;
		} else if (lineBreak && message[pos] == '\\' && message[pos + 1] == 'n') {
			pos += 2; // position after the 'n' character
		}
		message += pos;

		fo::var::setInt(FO_VAR_disp_start) = (fo::var::getInt(FO_VAR_disp_start) + 1) % max_lines;
	} while (*message);

	fo::var::setInt(FO_VAR_disp_curr) = fo::var::getInt(FO_VAR_disp_start);

	fo::func::text_font(font);
	__asm call fo::funcoffs::display_redraw_;
}

static __declspec(naked) void display_print_hack_replacemet() {
	__asm {
		push ecx;
		push edx;
		mov  ecx, eax; // message
		xor  edx, edx;
		call DisplayPrint;
		pop  edx;
		pop  ecx;
		retn;
	}
}

static __declspec(naked) void display_print_line_break() {
	__asm {
		push ecx;
		mov  dl, 1;    // with line break
		mov  ecx, eax; // message
		call DisplayPrint;
		pop  ecx;
		retn;
	}
}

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

static __declspec(naked) void inven_display_msg_line_break() {
	__asm {
		push ecx;
		push fo::funcoffs::inven_display_msg_;
		push eax; // message
		call SplitPrintMessage;
		pop  ecx;
		retn;
	}
}

static __declspec(naked) void display_print_line_break_extHRP() {
	__asm {
		push ecx;
		push fo::funcoffs::display_print_; // func replaced by Mash's HRP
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
	void* printFunc = display_print_line_break; // for vanilla and HRP 4.1.8

	if (!sf::versionCHI && HRP::Setting::IsEnabled()) {
		sf::MakeJump(fo::funcoffs::display_print_, display_print_hack_replacemet); // 0x43186C
	} else {
		if (sf::versionCHI || (HRP::Setting::ExternalEnabled() && !HRP::Setting::VersionIsValid)) {
			printFunc = display_print_line_break_extHRP;
		}
	}

	// Support for the newline control character '\n' in the object description in pro_*.msg files
	sf::SafeWriteBatch<DWORD>((DWORD)printFunc, {0x46ED87, 0x49AD7A}); // setup_inventory_, obj_examine_
	sf::SafeWrite32(0x472F9A, (DWORD)&inven_display_msg_line_break);   // inven_obj_examine_func_

	// Prevent text buffer overflow when printing some formatted strings
	sf::HookCalls(sprintf_hook_safe_260c, {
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
	});
	sf::HookCall(0x49B1D0, sprintf_hook_safe_80c); // obj_examine_func_ (combine format strings)
	sf::HookCall(0x445E36, sprintf_hook_safe_60c); // gdReviewDisplay_ (NPC name)
}

}
}
