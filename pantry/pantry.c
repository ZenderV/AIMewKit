// MewKitPantry. Game-local Mewjector v3 / MewUI extension for Steam 25143593.
// No files, saves or executable code are edited by the food replenisher.
#include "mew_ui_api.h"
#include <commctrl.h>
#include <string.h>
#define OWNER "MewKitPantry"
static MewjectorAPI api;
static uintptr_t base;
static volatile LONG enabled, failed;
static uintptr_t currentScene, currentDB;
static uint64_t generation;
static ULONGLONG nextCheck;
static HWND gameWindow;

static int supported(void){
    const IMAGE_DOS_HEADER *dos=(const IMAGE_DOS_HEADER*)base;
    if (!base || dos->e_magic!=IMAGE_DOS_SIGNATURE) return 0;
    const IMAGE_NT_HEADERS64 *nt=(const IMAGE_NT_HEADERS64*)(base+dos->e_lfanew);
    return nt->Signature==IMAGE_NT_SIGNATURE && nt->FileHeader.TimeDateStamp==1788629477u &&
        nt->OptionalHeader.SizeOfImage==22495232u &&
        !memcmp((void*)(base+0x1e36e0),"\x48\x89\x5c\x24\x10\x48\x89\x74\x24\x18\x57\x48\x83\xec\x70",15) &&
        !memcmp((void*)(base+0x1e8fb4),"\xe8\x27\xa7\xff\xff\x48\x8b\x15\xe0\x19\x1f\x01\x8b\x8a\xb0\x00\x00\x00\x3b\xc8\x0f\x4c\xc1\x89\x82\xb0\x00\x00\x00",29) &&
        !memcmp((void*)(base+0x206099),"\x49\x63\x9e\xb0\x00\x00\x00",7) &&
        !memcmp((void*)(base+0x20680f),"\x89\x86\xb0\x00\x00\x00",6) &&
        !memcmp((void*)(base+0xefe998),"house_food",11);
}

// -1 queries, 0 disables, 1 enables. The actual write runs on the game UI tick.
__declspec(dllexport) int __cdecl MKPantryControl(int command){
    if(failed) return -1;
    if(command==0 || command==1) InterlockedExchange(&enabled,command);
    return enabled;
}
static uintptr_t ptr(uintptr_t p){return *(const uintptr_t*)p;}
static LRESULT CALLBACK pantryProc(HWND window,UINT message,WPARAM key,LPARAM bits,
                                   UINT_PTR id,DWORD_PTR data){
    (void)data;
    if(message==WM_NCDESTROY){
        RemoveWindowSubclass(window,pantryProc,id);
        gameWindow=NULL;
    }
    if(message==WM_KEYDOWN && key==VK_F8 && !(bits & (1L<<30)) &&
       window==GetForegroundWindow() && currentScene && currentDB && !failed){
        MKPantryControl(!enabled);
        api.Log(OWNER,"F8: %s",enabled?"ON":"OFF");
        return 0;
    }
    return DefSubclassProc(window,message,key,bits);
}
static void tick(void *unused){
    (void)unused;
    if(failed) return;
    __try {
        uintptr_t scene=(uintptr_t)MewUI_GetSceneByName("House");
        uintptr_t director=ptr(base+0x13dac30);
        uintptr_t db=director?ptr(director+0x598):0;
        uint64_t gen=scene?ptr(scene-8):0;
        // A normal night destroys the House scene but keeps the campaign database.
        if(enabled && (db!=currentDB || !db ||
           (!scene && (MewUI_GetSceneByName("MainMenu") ||
                       MewUI_GetSceneByName("TitleScreen") ||
                       MewUI_GetSceneByName("SaveSelection"))))){
            InterlockedExchange(&enabled,0);
            api.Log(OWNER,"Save session ended: OFF");
        }
        if(scene!=currentScene || gen!=generation || db!=currentDB){
            currentScene=scene;currentDB=db;generation=gen;nextCheck=0;
        }
        if(!scene || !db || !MewUI_IsSceneReadyForUITick((void*)scene))return;
        if(!gameWindow){
            HWND window=GetActiveWindow();
            if(window && GetWindowThreadProcessId(window,NULL)==GetCurrentThreadId() &&
               SetWindowSubclass(window,pantryProc,(UINT_PTR)&pantryProc,0)){
                gameWindow=window;
                api.Log(OWNER,"House shortcut ready.");
            }
        }
        if(!enabled || GetTickCount64()<nextCheck)return;
        nextCheck=GetTickCount64()+500;
        if(*(uint8_t*)(scene+0x4b0) || *(uint8_t*)(scene+0x4d8) ||
           *(uint8_t*)(scene+0x4da) || *(uint8_t*)(scene+0x4db))return;
        // Check the save-session owner twice, and require exactly one active House.
        uintptr_t inventory=ptr(director+0x5a0);
        if(!inventory || inventory!=ptr(base+0x13da9a0))return;
        uintptr_t table=ptr(scene+0x20);
        if(!table)return;
        uintptr_t list=ptr(table+0x4460);
        if(!list || *(uint32_t*)(list+12)!=1 || !ptr(list+16))return;
        uintptr_t house=ptr(ptr(list+16));
        if(!house || ptr(house)!=base+0xf10158 || ptr(house+0x20)!=scene ||
           !MewUI_IsComponentInScene((void*)scene,(void*)house))return;
        typedef int (__fastcall *Capacity)(void*);
        int maxFood=((Capacity)(base+0x1e36e0))((void*)house);
        int* food=(int*)(inventory+0xb0);
        int before=*food;
        if(maxFood<1 || maxFood>100000 || before<0 || before>=maxFood)return;
        if(enabled && ptr(director+0x598)==db && ptr(director+0x5a0)==inventory){
            *food=maxFood;
            api.Log(OWNER,"House food %d -> %d (day %d)",before,maxFood,*(int*)(director+0x580));
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        InterlockedExchange(&failed,1);
        InterlockedExchange(&enabled,0);
        api.Log(OWNER,"Unexpected game state; disabled for this session.");
    }
}
BOOL WINAPI DllMain(HMODULE mod,DWORD reason,LPVOID reserved){
    (void)reserved;
    if(reason==DLL_PROCESS_ATTACH){
        DisableThreadLibraryCalls(mod);
        failed=1;
        if(!MJ_Resolve(&api))return TRUE;
        base=api.GetGameBase();
        if(!supported()){api.Log(OWNER,"Unsupported build, staying disabled.");return TRUE;}
        MewUI_SetDebugLogsEnabled(false);
        if(MewUI_Start(OWNER,40,100,16,tick,NULL)){
            failed=0;
            api.Log(OWNER,"Ready. Default OFF. Toggle in House with F8 or RoomCatList.");
        }
    }
    return TRUE;
}
