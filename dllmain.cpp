
// My GoW Infinite Health Mod made from scratch
#include <windows.h>
#include <cstdint>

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

// Offsets verified from GoW.exe 1.0.475.7534 (Ghidra image base 0x140000000)
constexpr uintptr_t OFFSET_PLAYER_GLOBAL = 0x22E7D50; // DAT_1422e7d50 - 0x140000000
constexpr uintptr_t OFFSET_ENTITY_PTR    = 0x8;       // *(player + 0x8)
constexpr uintptr_t OFFSET_CURRENT_HP    = 0x388;     // *(float*)(entity + 0x388)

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

DWORD WINAPI HealthThread(LPVOID) {
    uintptr_t gameBase = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    if (!gameBase) return 1;

    while (true) {
        uintptr_t* playerGlobalAddr = reinterpret_cast<uintptr_t*>(gameBase + OFFSET_PLAYER_GLOBAL);
        if (IsValidPtr(playerGlobalAddr)) {
            uintptr_t playerObj = *playerGlobalAddr;
            if (playerObj != 0 && IsValidPtr(reinterpret_cast<void*>(playerObj + OFFSET_ENTITY_PTR))) {
                uintptr_t entityObj = *reinterpret_cast<uintptr_t*>(playerObj + OFFSET_ENTITY_PTR);
                if (entityObj != 0 && IsValidPtr(reinterpret_cast<void*>(entityObj + OFFSET_CURRENT_HP), true)) {
                    float* currentHP = reinterpret_cast<float*>(entityObj + OFFSET_CURRENT_HP);
                    if (*currentHP > 0.0f && *currentHP < 999999.0f) {
                        *currentHP = 999999.0f;
                    }
                }
            }
        }
        Sleep(5);
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, HealthThread, nullptr, 0, nullptr);
        if (hThread) CloseHandle(hThread);
    }
    return TRUE;
}

