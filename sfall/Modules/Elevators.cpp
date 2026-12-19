/*
 *    sfall
 *    Copyright (C) 2008-2026  The sfall team
 *
 *    This program is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    This program is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "..\main.h"
#include "..\FalloutEngine\Fallout2.h"
#include "..\Utils.h"

#include "Elevators.h"

namespace sfall
{

static const int exitsPerElevator = 4;
static const int vanillaElevatorCount = 24;
static const int elevatorCount = 50; // The maximum allowed for Elevator stub in the BIS mapper

static DWORD elevatorType[elevatorCount] = {0};
static fo::ElevatorExit elevatorExits[elevatorCount][exitsPerElevator] = {0}; // _retvals
static fo::ElevatorFrms elevatorsFrms[elevatorCount] = {0};                   // _intotal
static DWORD elevatorsBtnCount[elevatorCount] = {0};                          // _btncount
static BYTE elevatorsBtnKeys[elevatorCount][exitsPerElevator] = {0};          // _keytable

static bool Inited = false;

static long __fastcall GetCustomElevatorLevel(long type, long map) {
	fo::ElevatorExit* exits = elevatorExits[type];
	long elev = *fo::ptr::map_elevation;
	long matchingLevel = 0, mapMatches = 0;

	for (long level = 0, btnCount = elevatorsBtnCount[type]; level < btnCount; level++) {
		if (exits[level].id != map) continue;
		if (exits[level].elevation == elev) return level;
		mapMatches++;
		matchingLevel = level;
	}
	// If there is no exact map/elevation match but the current map appears only once, use its destination index
	// If the map appears multiple times and none of them have the current elevation, use the first button
	return (mapMatches == 1) ? matchingLevel : 0;
}

static __declspec(naked) void GetMenuHook() {
	static const DWORD CustomElevatorMenuRet = 0x43F04C;
	__asm {
		mov  esi, eax; // elevator type
		mov  eax, elevatorType[eax * 4];
		call fo::funcoffs::elevator_start_;
		cmp  eax, -1;
		je   end;
		cmp  esi, vanillaElevatorCount;
		jl   end;
		mov  edx, [edx]; // map number
		mov  ecx, esi;
		call GetCustomElevatorLevel;
		mov  edx, dword ptr [esp + 0x30 - 0x24 + 4]; // pointer to elevation
		mov  [edx], eax;
		add  esp, 4;
		jmp  CustomElevatorMenuRet;
end:
		retn;
	}
}

static __declspec(naked) void CheckHotKeysHook() {
	__asm {
		mov  eax, elevatorType[eax * 4];
		jmp  fo::funcoffs::Check4Keys_;
	}
}

/*
static __declspec(naked) void UnknownHook2() {
	__asm {
		mov  eax, elevatorType[eax * 4];
		jmp  fo::funcoffs::elevator_end_;
	}
}
*/

static __declspec(naked) void GetNumButtonsHack() {
	__asm {
		mov  eax, elevatorType[edi * 4];
		mov  eax, elevatorsBtnCount[eax * 4];
		retn;
	}
}

static void ResetElevators() {
	//memset(&elevatorExits[vanillaElevatorCount], 0, sizeof(fo::ElevatorExit) * (elevatorCount - vanillaElevatorCount) * exitsPerElevator);
	//memset(&elevatorsFrms[vanillaElevatorCount], 0, sizeof(fo::ElevatorFrms) * (elevatorCount - vanillaElevatorCount));
	//for (int i = vanillaElevatorCount; i < elevatorCount; i++) elevatorType[i] = 0;
}

static void LoadElevators(const char* elevFile) {
	//ResetElevators();

	memcpy(elevatorExits, (void*)FO_VAR_retvals, sizeof(fo::ElevatorExit) * vanillaElevatorCount * exitsPerElevator);
	memcpy(elevatorsFrms, (void*)FO_VAR_intotal, sizeof(fo::ElevatorFrms) * vanillaElevatorCount);
	memcpy(elevatorsBtnCount, (void*)FO_VAR_btncnt, sizeof(DWORD) * vanillaElevatorCount);
	memcpy(elevatorsBtnKeys, (void*)FO_VAR_keytable, sizeof(BYTE) * vanillaElevatorCount * exitsPerElevator);

	for (int i = 0; i < vanillaElevatorCount; i++) elevatorType[i] = i;

	char section[4];
	for (int i = 0; i < elevatorCount; i++) {
		_itoa_s(i, section, 10);
		int type = clamp(IniReader::GetInt(section, "Image", elevatorType[i], elevFile), 0, elevatorCount - 1);
		elevatorType[i] = type;
		if (i >= vanillaElevatorCount) {
			int btnCount = clamp(IniReader::GetInt(section, "ButtonCount", elevatorsBtnCount[type], elevFile), 2, exitsPerElevator);
			elevatorsBtnCount[i] = btnCount;

			std::vector<std::string> btnKeys = IniReader::GetList(section, "ButtonKeys", "", ',', elevFile);
			for (int n = 0, keyCount = btnKeys.size(); n < keyCount && n < btnCount; n++) {
				if (!btnKeys[n].empty()) {
					elevatorsBtnKeys[i][n] = static_cast<BYTE>(toupper(static_cast<BYTE>(btnKeys[n][0])));
				}
			}
		}
		elevatorsFrms[i].main = IniReader::GetInt(section, "MainFrm", elevatorsFrms[i].main, elevFile);
		elevatorsFrms[i].buttons = IniReader::GetInt(section, "ButtonsFrm", elevatorsFrms[i].buttons, elevFile);
		char setting[32];
		for (int j = 0; j < exitsPerElevator; j++) {
			sprintf(setting, "ID%d", j + 1);
			elevatorExits[i][j].id = IniReader::GetInt(section, setting, elevatorExits[i][j].id, elevFile);
			sprintf(setting, "Elevation%d", j + 1);
			elevatorExits[i][j].elevation = IniReader::GetInt(section, setting, elevatorExits[i][j].elevation, elevFile);
			sprintf(setting, "Tile%d", j + 1);
			elevatorExits[i][j].tile = IniReader::GetInt(section, setting, elevatorExits[i][j].tile, elevFile);
		}
	}
}

static void ElevatorsInit() {
	HookCall(0x43EF83, GetMenuHook);
	HookCall(0x43F141, CheckHotKeysHook);
	//HookCall(0x43F2D2, UnknownHook2); // unused

	SafeWrite8(0x43EF76, (BYTE)elevatorCount);
	const DWORD elevExitsIdAddr[] = {0x43EFA4, 0x43EFB9, 0x43F2FC};
	SafeWriteBatch<DWORD>((DWORD)elevatorExits, elevExitsIdAddr);
	const DWORD elevExitsTileAddr[] = {0x43EFEA, 0x43F315};
	SafeWriteBatch<DWORD>((DWORD)&elevatorExits[0][0].tile, elevExitsTileAddr);
	SafeWrite32(0x43F309, (DWORD)&elevatorExits[0][0].elevation);

	// _intotal
	SafeWrite32(0x43F438, (DWORD)&elevatorsFrms[0].main);
	SafeWrite32(0x43F475, (DWORD)&elevatorsFrms[0].buttons);

	// _btncnt
	const DWORD elevsBtnCountAddr[] = {0x43F65E, 0x43F6BB};
	SafeWriteBatch<DWORD>((DWORD)elevatorsBtnCount, elevsBtnCountAddr);
	MakeCall(0x43F05D, GetNumButtonsHack, 2);
	MakeCall(0x43F184, GetNumButtonsHack, 2);
	MakeCall(0x43F1E4, GetNumButtonsHack, 2);

	// _keytable
	SafeWrite32(0x43F754, (DWORD)elevatorsBtnKeys);

	Inited = true;
}

static long __fastcall Check4EscKey(long type, long map) {
	fo::ElevatorExit* exits = (Inited) ? elevatorExits[type] : (fo::ptr::retvals + (type * exitsPerElevator));
	long elev = *fo::ptr::map_elevation;
	for (long i = 0; i < exitsPerElevator; i++) {
		if (exits[i].id == map && exits[i].elevation == elev) {
			return i; // exit index
		}
	}
	return -1; // fail-safe
}

static __declspec(naked) void elevator_select_hack() {
	static const DWORD elevator_select_Ret = 0x43F2CC;
	__asm {
		cmp  eax, VK_ESCAPE;
		je   escKey;
		retn;
escKey:
//		push ecx;
		mov  edx, [ebp]; // map number
		mov  ecx, edi;   // elevator type
		call Check4EscKey;
//		pop  ecx;
		mov  [esp + 0x30 - 0x14 + 4], eax;
		add  esp, 4;
		jmp  elevator_select_Ret;
	}
}

static __declspec(naked) void scripts_check_state_hook() {
	__asm {
		call fo::funcoffs::elevator_select_;
		cmp  eax, -1;
		je   end;
		cmp  dword ptr [esp + 0x30 - 0x20 + 4], -1; // tile (-1 - invalid)
		jne  end;
		mov  eax, -1; // force error
end:
		retn;
	}
}

static __declspec(naked) void elevator_select_hook() {
	static const float half = 0.5f;
	__asm {
		fadd dword ptr [half]; // for rounding
		jmp  fo::funcoffs::__CHP;
	}
}

static __declspec(naked) void Check4Keys_hook() {
	__asm {
		call fo::funcoffs::toupper_;
		mov  ebx, eax; // store uppercase character for later use
		retn;
	}
}

void Elevators::init() {
	// Allow pressing the Esc key to cancel the elevator selection
	MakeCall(0x43F113, elevator_select_hack, 2);
	// Additional error handling
	SafeWrite32(0x43F2D7, 0x78DB8590); // cmp ebx, 27; jz > test ebx, ebx; js
	const DWORD elevatorSelectAddr[] = {0x4A40C9, 0x4A43EA};
	HookCalls(scripts_check_state_hook, elevatorSelectAddr);

	// Fix for overshoot in the dial indicator when moving from level 3 to level 2 in a 3-level elevator
	HookCall(0x43F256, elevator_select_hook);

	// Fix for elevator letter hotkeys being case-sensitive
	HookCall(0x43F744, Check4Keys_hook);

	std::string elevPath = IniReader::GetConfigString("Misc", "ElevatorsFile", "");
	if (!elevPath.empty()) {
		const char* elevFile = elevPath.insert(0, ".\\").c_str();
		if (GetFileAttributesA(elevFile) == INVALID_FILE_ATTRIBUTES) return;

		dlogr("Applying elevator patch.", DL_INIT);
		ElevatorsInit();
		LoadElevators(elevFile);
	}
}

}
