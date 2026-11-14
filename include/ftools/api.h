#pragma once
#include <windows.h>
#include <d3d9.h>
#include <stdint.h>

// Rendering, source and session calls belong on the window/device thread.
// The optional native host in game_host.h installs explicitly requested hooks.
// An embedding host owns the device lifetime.
#ifdef FTOOLS_BUILD_DLL
#define FTOOLS_API extern "C" __declspec(dllexport)
#else
#define FTOOLS_API extern "C"
#endif

enum : uint32_t { FTOOLS_ABI_VERSION = 1, FTOOLS_PREVIEW = 1 };
struct FToolsInit {
    uint32_t size;
    uint32_t abiVersion;
    HWND window;
    IDirect3DDevice9* device;
    const wchar_t* settingsPath; // null: local application data, never the game folder
    uint32_t flags;             // FTOOLS_PREVIEW: visibly labelled synthetic data
    const wchar_t* gameAssetRoot; // optional, read-only client images; never bundled
};
struct FToolsSnapshot {
    uint32_t size;
    uint32_t abiVersion;
    double damage;
    double experience;
    double activeSeconds;
    double levelProgress;      // [0, 1]
    uint64_t hits;
    uint64_t criticalHits;
    double peakHit;
    uint64_t penya;            // cumulative gains; 100,000,000 penya = 1 perin
    double experiencePercent;  // gained percentage points, including level crossings
};
enum : uint32_t {
    FTOOLS_HAS_MISSES=1, FTOOLS_HAS_CRITICALS=2,
    FTOOLS_HAS_LEVEL_TARGET=4, FTOOLS_HAS_KILLS=8,
    FTOOLS_HAS_DAMAGE=16, FTOOLS_HAS_EXPERIENCE=32, FTOOLS_HAS_PENYA=64,
    FTOOLS_HAS_HITS=128, FTOOLS_HAS_PROGRESS=256, FTOOLS_HAS_XP_PERCENT=512,
    FTOOLS_TELEMETRY_CAPABILITIES=1023
};
enum : uint32_t {
    FTOOLS_HAS_INCOMING_DAMAGE=1024, FTOOLS_HAS_INCOMING_HITS=2048,
    FTOOLS_HAS_DODGES=4096, FTOOLS_HAS_BLOCKS=8192,
    FTOOLS_HAS_INCOMING_ATTEMPTS=16384, FTOOLS_HAS_LOOT=32768,
    FTOOLS_HAS_PEAK=65536, FTOOLS_DETAIL_CAPABILITIES=131071
};
// Optional extended sample. The original snapshot ABI remains supported.
struct FToolsTelemetry {
    uint32_t size;
    uint32_t abiVersion;
    FToolsSnapshot snapshot;
    uint64_t missedHits;          // cumulative confirmed misses, not inferred
    double experienceToNextLevel; // absolute XP remaining; -1 means unknown/max level
    uint64_t killedMobs;           // confirmed kills, never inferred from XP
    uint32_t capabilities;       // explicit known fields; missing fields are not zero
};
struct FToolsLootItem {
    uint64_t itemId, quantity;
    char name[128]; // optional null-terminated UTF-8 native name
};
// Additive ABI: the existing FToolsTelemetry layout remains unchanged.
struct FToolsGameplayTelemetry {
    uint32_t size, abiVersion;
    FToolsTelemetry base;
    uint64_t incomingDamage, incomingHits, dodges, blocks, incomingAttempts;
    uint32_t lootCount;
    FToolsLootItem loot[128];
};
enum : uint32_t { FTOOLS_SOURCE_EVENTS=1 };
struct FToolsSourceOptions {
    uint32_t size, abiVersion;
    uint32_t processId; // explicit PID; never persisted; no automatic process scan
    uint32_t flags; // EVENTS: current verified client only, never remote hooks
};
enum : uint32_t {
    FTOOLS_STATE_MENU = 1, FTOOLS_STATE_INTERACTIVE = 2,
    FTOOLS_STATE_PREVIEW = 4, FTOOLS_STATE_DATA = 8,
    FTOOLS_STATE_FARM_RUNNING=16, FTOOLS_STATE_FARM_PAUSED=32,
    FTOOLS_STATE_SOURCE_CONNECTED=64, FTOOLS_STATE_SOURCE_ERROR=128
};
enum : uint32_t {
    FTOOLS_SESSION_START=1, FTOOLS_SESSION_PAUSE=2,
    FTOOLS_SESSION_RESUME=3, FTOOLS_SESSION_STOP=4
};

FTOOLS_API HRESULT __cdecl FTools_Initialize(const FToolsInit* init);
// Call inside BeginScene/EndScene, after all game rendering/post-processing.
FTOOLS_API void __cdecl FTools_Render();
// Call before Reset, then AfterReset only after Reset succeeds.
FTOOLS_API void __cdecl FTools_BeforeReset();
FTOOLS_API void __cdecl FTools_AfterReset();
// Optional push-only data from a separately approved source.
FTOOLS_API HRESULT __cdecl FTools_SubmitSnapshot(const FToolsSnapshot* snapshot);
FTOOLS_API HRESULT __cdecl FTools_SubmitTelemetry(const FToolsTelemetry* telemetry);
FTOOLS_API HRESULT __cdecl FTools_SubmitGameplay(const FToolsGameplayTelemetry* telemetry);
FTOOLS_API HRESULT __cdecl FTools_ConnectSource(const FToolsSourceOptions* options);
FTOOLS_API void __cdecl FTools_DisconnectSource();
FTOOLS_API HRESULT __cdecl FTools_ControlSession(uint32_t command);
FTOOLS_API uint32_t __cdecl FTools_GetState();
// Required before destroying the window/device or unloading the DLL.
FTOOLS_API void __cdecl FTools_Shutdown();
