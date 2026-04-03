#include <windows.h>
#include <iostream>
#include <tlhelp32.h>
#include <cmath>


struct Vector3 { float x, y, z; };
struct Vector2 { float x, y; };

DWORD GetProcId(const char* procName);
uintptr_t GetModuleBaseAddress(DWORD procID, const char* modName);
bool WorldToScreen(const Vector3& world, Vector2& screen, float matrix[16], int screenWidth, int screenHeight);
float GetDistance(const Vector3& a, const Vector3& b);

int main()
{

    const char* procName = "ac_client.exe";
    DWORD procID = GetProcId(procName);

    if (!procID) {
        std::cout << "Game not found! Start Assault Cube in WINDOWED mode.\n";
        system("pause");
        return 1;
    }

    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, procID);
    uintptr_t moduleBase = GetModuleBaseAddress(procID, procName);

  
    uintptr_t localPlayerPtr = moduleBase + 0x18AC00;
    uintptr_t entityListPtr = moduleBase + 0x18AC04;
    uintptr_t viewMatrixPtr = moduleBase + 0x17DFD0;
    uintptr_t playerCountPtr = moduleBase + 0x18AC0C;

    std::cout << "Simple ESP + Aimbot loaded\n";
    std::cout << "Hold Q to aim\n";
    std::cout << "Press ESC to exit\n\n";

 
    WNDCLASS wc = { };
    wc.lpfnWndProc = DefWindowProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = L"Overlay";
    RegisterClass(&wc);

    HWND overlay = CreateWindowEx(WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED,
        L"Overlay", L"ESP", WS_POPUP, 0, 0,
        GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
        NULL, NULL, wc.hInstance, NULL);

    SetLayeredWindowAttributes(overlay, RGB(0, 0, 0), 0, LWA_COLORKEY);
    ShowWindow(overlay, SW_SHOW);

    HDC hdc = GetDC(overlay);


    HPEN redPen = CreatePen(PS_SOLID, 2, RGB(255, 0, 0));
    HPEN bluePen = CreatePen(PS_SOLID, 2, RGB(0, 100, 255));

    while (true)
    {
      
        SetWindowPos(overlay, HWND_TOPMOST, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), SWP_NOMOVE | SWP_NOSIZE);

        RECT rect = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
        FillRect(hdc, &rect, (HBRUSH)GetStockObject(BLACK_BRUSH));

      
        uintptr_t localPlayer = 0;
        ReadProcessMemory(hProcess, (LPCVOID)localPlayerPtr, &localPlayer, sizeof(localPlayer), nullptr);

        if (!localPlayer) {
            Sleep(10);
            continue;
        }

   
        float viewMatrix[16] = { 0 };
        ReadProcessMemory(hProcess, (LPCVOID)viewMatrixPtr, viewMatrix, sizeof(viewMatrix), nullptr);

     
        int playerCount = 0;
        ReadProcessMemory(hProcess, (LPCVOID)playerCountPtr, &playerCount, sizeof(int), nullptr);

   
        uintptr_t entityList = 0;
        ReadProcessMemory(hProcess, (LPCVOID)entityListPtr, &entityList, sizeof(uintptr_t), nullptr);


        int myTeam = 0;
        ReadProcessMemory(hProcess, (LPCVOID)(localPlayer + 0x30C), &myTeam, sizeof(int), nullptr);

      
        Vector3 localHead = { 0 };
        ReadProcessMemory(hProcess, (LPCVOID)(localPlayer + 0x4), &localHead, sizeof(Vector3), nullptr);

        uintptr_t bestTarget = 0;
        float bestDistance = 999999.0f;

  
        for (int i = 0; i < playerCount && i < 32; i++)
        {
            uintptr_t currentEntity = 0;
            ReadProcessMemory(hProcess, (LPCVOID)(entityList + i * 4), &currentEntity, sizeof(uintptr_t), nullptr);

            if (!currentEntity || currentEntity == localPlayer) continue;

            int health = 0, team = 0, dead = 0;
            ReadProcessMemory(hProcess, (LPCVOID)(currentEntity + 0xEC), &health, sizeof(int), nullptr);
            ReadProcessMemory(hProcess, (LPCVOID)(currentEntity + 0x30C), &team, sizeof(int), nullptr);
            ReadProcessMemory(hProcess, (LPCVOID)(currentEntity + 0x318), &dead, sizeof(int), nullptr);

            if (health < 1 || dead != 0) continue;

       
            Vector3 headPos = { 0 }, feetPos = { 0 };
            ReadProcessMemory(hProcess, (LPCVOID)(currentEntity + 0x4), &headPos, sizeof(Vector3), nullptr);
            ReadProcessMemory(hProcess, (LPCVOID)(currentEntity + 0x28), &feetPos, sizeof(Vector3), nullptr);

            Vector2 screenHead, screenFeet;
            int screenW = GetSystemMetrics(SM_CXSCREEN);
            int screenH = GetSystemMetrics(SM_CYSCREEN);

            if (WorldToScreen(headPos, screenHead, viewMatrix, screenW, screenH) &&
                WorldToScreen(feetPos, screenFeet, viewMatrix, screenW, screenH))
            {
                float boxHeight = screenFeet.y - screenHead.y;
                float boxWidth = boxHeight / 2.4f;

           
                HPEN currentPen = (team == myTeam) ? bluePen : redPen;
                SelectObject(hdc, currentPen);

            
                Rectangle(hdc,
                    (int)(screenHead.x - boxWidth / 2),
                    (int)screenHead.y,
                    (int)(screenHead.x + boxWidth / 2),
                    (int)screenFeet.y);

              
                char text[16];
                sprintf_s(text, "%d", health);
                TextOutA(hdc, (int)screenHead.x - 12, (int)screenHead.y - 22, text, (int)strlen(text));
            }

    
            if (team != myTeam)
            {
                float distance = GetDistance(localHead, headPos);
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    bestTarget = currentEntity;
                }
            }
        }

   
        if (bestTarget && (GetAsyncKeyState(0x51) & 0x8000))  
        {
            Vector3 targetHead = { 0 };
            ReadProcessMemory(hProcess, (LPCVOID)(bestTarget + 0x4), &targetHead, sizeof(Vector3), nullptr);

            Vector3 delta;
            delta.x = targetHead.x - localHead.x;
            delta.y = targetHead.y - localHead.y;
            delta.z = targetHead.z - localHead.z;

            float horizontalDist = sqrtf(delta.x * delta.x + delta.y * delta.y);
            if (horizontalDist < 0.01f) horizontalDist = 0.01f;

            float yaw = atan2f(delta.y, delta.x) * 180.0f / 3.14159265f + 90.0f;
            float pitch = atan2f(delta.z, horizontalDist) * 180.0f / 3.14159265f;

            if (yaw > 360.0f) yaw -= 360.0f;
            if (yaw < 0.0f)   yaw += 360.0f;
            if (pitch > 89.0f)  pitch = 89.0f;
            if (pitch < -89.0f) pitch = -89.0f;

          
            WriteProcessMemory(hProcess, (LPVOID)(localPlayer + 0x34), &yaw, sizeof(float), nullptr);
            WriteProcessMemory(hProcess, (LPVOID)(localPlayer + 0x38), &pitch, sizeof(float), nullptr);
        }

        Sleep(5);

        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
            break;
        }
    }


    DeleteObject(redPen);
    DeleteObject(bluePen);
    ReleaseDC(overlay, hdc);
    DestroyWindow(overlay);
    CloseHandle(hProcess);

    return 0;
}


DWORD GetProcId(const char* procName)
{
    PROCESSENTRY32 pe = { sizeof(PROCESSENTRY32) };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    wchar_t wname[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, procName, -1, wname, MAX_PATH);

    if (Process32First(snap, &pe))
    {
        do {
            if (_wcsicmp(pe.szExeFile, wname) == 0) {
                CloseHandle(snap);
                return pe.th32ProcessID;
            }
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return 0;
}

uintptr_t GetModuleBaseAddress(DWORD procID, const char* modName)
{
    MODULEENTRY32 me = { sizeof(MODULEENTRY32) };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, procID);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    wchar_t wname[MAX_PATH];
    MultiByteToWideChar(CP_ACP, 0, modName, -1, wname, MAX_PATH);

    if (Module32First(snap, &me))
    {
        do {
            if (_wcsicmp(me.szModule, wname) == 0) {
                CloseHandle(snap);
                return (uintptr_t)me.modBaseAddr;
            }
        } while (Module32Next(snap, &me));
    }
    CloseHandle(snap);
    return 0;
}

bool WorldToScreen(const Vector3& world, Vector2& screen, float matrix[16], int w, int h)
{
    float clipX = world.x * matrix[0] + world.y * matrix[4] + world.z * matrix[8] + matrix[12];
    float clipY = world.x * matrix[1] + world.y * matrix[5] + world.z * matrix[9] + matrix[13];
    float clipW = world.x * matrix[3] + world.y * matrix[7] + world.z * matrix[11] + matrix[15];

    if (clipW < 0.1f) return false;

    float ndcX = clipX / clipW;
    float ndcY = clipY / clipW;

    screen.x = (w / 2.0f) * (1.0f + ndcX);
    screen.y = (h / 2.0f) * (1.0f - ndcY);
    return true;
}

float GetDistance(const Vector3& a, const Vector3& b)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}