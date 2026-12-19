// My GoW Infinite Health + Toggleable Enemy Damage Multiplier Mod (GoW.exe 1.0.475.7534)
#include <windows.h>
#include <cstdint>
#include <cstring>

// Forward all Windows version.dll exports so GoW.exe boots cleanly
#pragma comment(linker, "/export:GetFileVersionInfoA=C:\\Windows\\System32\\version.GetFileVersionInfoA")
#pragma comment(linker, "/export:GetFileVersionInfoByHandle=C:\\Windows\\System32\\version.GetFileVersionInfoByHandle")
#pragma comment(linker, "/export:GetFileVersionInfoExA=C:\\Windows\\System32\\version.GetFileVersionInfoExA")
#pragma comment(linker, "/export:GetFileVersionInfoExW=C:\\Windows\\System32\\version.GetFileVersionInfoExW")
#pragma comment(linker, "/export:GetFileVersionInfoSizeA=C:\\Windows\\System32\\version.GetFileVersionInfoSizeA")
#pragma comment(linker, "/export:GetFileVersionInfoSizeExA=C:\\Windows\\System32\\version.GetFileVersionInfoSizeExA")
#pragma comment(linker, "/export:GetFileVersionInfoSizeExW=C:\\Windows\\System32\\version.GetFileVersionInfoSizeExW")
#pragma comment(linker, "/export:GetFileVersionInfoSizeW=C:\\Windows\\System32\\version.GetFileVersionInfoSizeW")
#pragma comment(linker, "/export:GetFileVersionInfoW=C:\\Windows\\System32\\version.GetFileVersionInfoW")
#pragma comment(linker, "/export:VerFindFileA=C:\\Windows\\System32\\version.VerFindFileA")
#pragma comment(linker, "/export:VerFindFileW=C:\\Windows\\System32\\version.VerFindFileW")
#pragma comment(linker, "/export:VerInstallFileA=C:\\Windows\\System32\\version.VerInstallFileA")
#pragma comment(linker, "/export:VerInstallFileW=C:\\Windows\\System32\\version.VerInstallFileW")
#pragma comment(linker, "/export:VerLanguageNameA=C:\\Windows\\System32\\version.VerLanguageNameA")
#pragma comment(linker, "/export:VerLanguageNameW=C:\\Windows\\System32\\version.VerLanguageNameW")
#pragma comment(linker, "/export:VerQueryValueA=C:\\Windows\\System32\\version.VerQueryValueA")
#pragma comment(linker, "/export:VerQueryValueW=C:\\Windows\\System32\\version.VerQueryValueW")

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "gdi32.lib")

constexpr float ENEMY_DAMAGE_MULTIPLIER = 5.0f;

// Offsets verified from GoW.exe 1.0.475.7534 (Ghidra image base 0x140000000)
constexpr uintptr_t OFFSET_PLAYER_GLOBAL = 0x22E7D50; // DAT_1422e7d50 - 0x140000000
constexpr uintptr_t OFFSET_ENTITY_PTR    = 0x8;       // *(player + 0x8)
constexpr uintptr_t OFFSET_CURRENT_HP    = 0x388;     // *(float*)(entity + 0x388)
constexpr uintptr_t OFFSET_SET_HP_FUNC   = 0x725600;  // FUN_140725600 - 0x140000000

using SetHitPoints_t = void(__fastcall*)(uintptr_t entity, float newHP, uint8_t flag);
SetHitPoints_t OriginalSetHitPoints = nullptr;
uintptr_t g_gameBase = 0;

volatile bool g_godModeEnabled    = true; // Toggle with F1 or Numpad 1
volatile bool g_damageMultEnabled = true; // Toggle with F2 or Numpad 2
DWORD g_bannerExpireTick          = 0;

bool IsValidPtr(void* ptr, bool requireWrite = false) {
    if (!ptr) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    DWORD prot = mbi.Protect & ~(PAGE_GUARD | PAGE_NOCACHE);
    if (requireWrite) {
        return (prot == PAGE_READWRITE || prot == PAGE_EXECUTE_READWRITE);
    }
    return (prot == PAGE_READWRITE || prot == PAGE_READONLY ||
            prot == PAGE_EXECUTE_READ || prot == PAGE_EXECUTE_READWRITE);
}

uintptr_t GetKratosEntity() {
    uintptr_t* playerGlobalAddr = reinterpret_cast<uintptr_t*>(g_gameBase + OFFSET_PLAYER_GLOBAL);
    if (!IsValidPtr(playerGlobalAddr)) return 0;
    uintptr_t playerObj = *playerGlobalAddr;
    if (!playerObj || !IsValidPtr(reinterpret_cast<void*>(playerObj + OFFSET_ENTITY_PTR))) return 0;
    return *reinterpret_cast<uintptr_t*>(playerObj + OFFSET_ENTITY_PTR);
}

void __fastcall HookedSetHitPoints(uintptr_t entity, float newHP, uint8_t flag) {
    if (entity != 0 && IsValidPtr(reinterpret_cast<void*>(entity + OFFSET_CURRENT_HP))) {
        uintptr_t kratosEntity = GetKratosEntity();
        if (kratosEntity != 0 && entity == kratosEntity) {
            if (g_godModeEnabled && newHP > 0.0f && 999999.0f > newHP) {
                newHP = 999999.0f;
            }
        } else if (g_damageMultEnabled) {
            float oldHP = *reinterpret_cast<float*>(entity + OFFSET_CURRENT_HP);
            if (oldHP > 0.0f && oldHP > newHP) {
                float damageDealt = oldHP - newHP;
                newHP = oldHP - (damageDealt * ENEMY_DAMAGE_MULTIPLIER);
                if (0.0f > newHP) {
                    newHP = 0.0f;
                }
            }
        }
    }
    if (OriginalSetHitPoints) {
        OriginalSetHitPoints(entity, newHP, flag);
    }
}

void InstallSetHitPointsHook() {
    uint8_t* targetFunc = reinterpret_cast<uint8_t*>(g_gameBase + OFFSET_SET_HP_FUNC);
    if (!IsValidPtr(targetFunc)) return;

    const uint8_t expectedPrologue[15] = {
        0x48, 0x89, 0x5C, 0x24, 0x08,
        0x48, 0x89, 0x74, 0x24, 0x10,
        0x57,
        0x48, 0x83, 0xEC, 0x70
    };
    if (memcmp(targetFunc, expectedPrologue, 15) != 0) return;

    uint8_t* trampoline = reinterpret_cast<uint8_t*>(
        VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)
    );
    if (!trampoline) return;

    memcpy(trampoline, expectedPrologue, 15);
    trampoline[15] = 0xFF;
    trampoline[16] = 0x25;
    *reinterpret_cast<uint32_t*>(trampoline + 17) = 0;
    *reinterpret_cast<uintptr_t*>(trampoline + 21) = reinterpret_cast<uintptr_t>(targetFunc + 15);

    OriginalSetHitPoints = reinterpret_cast<SetHitPoints_t>(trampoline);

    DWORD oldProtect = 0;
    if (VirtualProtect(targetFunc, 15, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        targetFunc[0] = 0xFF;
        targetFunc[1] = 0x25;
        *reinterpret_cast<uint32_t*>(targetFunc + 2) = 0;
        *reinterpret_cast<uintptr_t*>(targetFunc + 6) = reinterpret_cast<uintptr_t>(&HookedSetHitPoints);
        targetFunc[14] = 0x90;

        VirtualProtect(targetFunc, 15, oldProtect, &oldProtect);
        FlushInstructionCache(GetCurrentProcess(), targetFunc, 15);
    }
}

HWND FindGameWindow() {
    HWND hwnd = GetForegroundWindow();
    if (hwnd) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == GetCurrentProcessId()) return hwnd;
    }
    return nullptr;
}

HWND g_overlayWnd = nullptr;

void UpdateOverlayBanner() {
    if (!g_overlayWnd) {
        WNDCLASSA wc{};
        wc.lpfnWndProc   = DefWindowProcA;
        wc.hInstance     = GetModuleHandleA(nullptr);
        wc.lpszClassName = "GoWModBannerClass";
        RegisterClassA(&wc);

        g_overlayWnd = CreateWindowExA(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT | WS_EX_LAYERED,
            "GoWModBannerClass", "",
            WS_POPUP,
            20, 20, 440, 32,
            nullptr, nullptr, wc.hInstance, nullptr
        );
        SetLayeredWindowAttributes(g_overlayWnd, RGB(0, 0, 0), 220, LWA_COLORKEY | LWA_ALPHA);
    }

    if (GetTickCount() > g_bannerExpireTick) {
        ShowWindow(g_overlayWnd, SW_HIDE);
        return;
    }

    ShowWindow(g_overlayWnd, SW_SHOWNA);
    HDC hdc = GetDC(g_overlayWnd);
    if (hdc) {
        RECT rc{ 0, 0, 440, 32 };
        HBRUSH bg = CreateSolidBrush(RGB(15, 15, 15));
        FillRect(hdc, &rc, bg);
        DeleteObject(bg);

        char msg[128];
        wsprintfA(
            msg,
            " [F1/Num1] GodMode: %s  |  [F2/Num2] 5x Damage: %s ",
            g_godModeEnabled ? "ON" : "OFF",
            g_damageMultEnabled ? "ON" : "OFF"
        );
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(0, 255, 120));
        TextOutA(hdc, 8, 8, msg, lstrlenA(msg));
        ReleaseDC(g_overlayWnd, hdc);
    }
}

void TriggerFeedback(bool turnedOn) {
    g_bannerExpireTick = GetTickCount() + 2500;
    if (turnedOn) {
        PlaySoundA("SystemAsterisk", nullptr, SND_ALIAS | SND_ASYNC);
    } else {
        PlaySoundA("SystemHand", nullptr, SND_ALIAS | SND_ASYNC);
    }
}

DWORD WINAPI ModThread(LPVOID) {
    g_gameBase = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    if (!g_gameBase) return 1;

    InstallSetHitPointsHook();
    Sleep(3000);
    g_bannerExpireTick = GetTickCount() + 4000;

    bool key1WasDown = false;
    bool key2WasDown = false;

    while (true) {
        // F1 or Numpad 1 toggles Infinite Health
        bool key1Down = ((GetAsyncKeyState(VK_F1) | GetAsyncKeyState(VK_NUMPAD1)) & 0x8000) != 0;
        if (key1Down && !key1WasDown) {
            g_godModeEnabled = !g_godModeEnabled;
            TriggerFeedback(g_godModeEnabled);
        }
        key1WasDown = key1Down;

        // F2 or Numpad 2 toggles 5x Enemy Damage
        bool key2Down = ((GetAsyncKeyState(VK_F2) | GetAsyncKeyState(VK_NUMPAD2)) & 0x8000) != 0;
        if (key2Down && !key2WasDown) {
            g_damageMultEnabled = !g_damageMultEnabled;
            TriggerFeedback(g_damageMultEnabled);
        }
        key2WasDown = key2Down;

        UpdateOverlayBanner();

        if (g_godModeEnabled) {
            uintptr_t kratosEntity = GetKratosEntity();
            if (kratosEntity != 0 && IsValidPtr(reinterpret_cast<void*>(kratosEntity + OFFSET_CURRENT_HP), true)) {
                float* currentHP = reinterpret_cast<float*>(kratosEntity + OFFSET_CURRENT_HP);
                if (*currentHP > 0.0f && 999999.0f > *currentHP) {
                    *currentHP = 999999.0f;
                }
            }
        }
        Sleep(10);
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, ModThread, nullptr, 0, nullptr);
        if (hThread) CloseHandle(hThread);
    }
    return TRUE;
}
