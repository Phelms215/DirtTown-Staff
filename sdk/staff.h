// Staff SDK. This one header is all a code mod needs.
//
// Staff has trucks with drivers. With this header your mod can have something brought to a place on the map: a truck comes in at the edge, drives
// there, puts it down or tips it, and leaves. Trucks of your own need no code: see docs/sdk.md, *.trucks.toml.
//
// What the company orders in Economy comes by truck already. This is for what your mod itself brings.
//
// Staff is optional for your mod. Call StaffBind() from your first tick, not from DllMain, so it does not matter which mod loads first. It returns
// null when Staff is not installed, or is off because it does not know the game's version.
//
// Call everything here from the game's main thread. Texts you hand over are copied.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define STAFF_API 1

enum { STAFF_GOODS, STAFF_LOOSE, STAFF_MACHINE };                  // a thing on a truck; material in a bed; a machine that drives in by itself when it can
typedef struct StaffOrder {
    const char *item, *title;                                      // item: the game's name for it, or for the material. title: what the player reads
    int sort;
    double left;                                                   // m3 of loose material, else 1
    double at[2];                                                  // x, z: where it is wanted
} StaffOrder;

enum { STAFF_AT_DELIVERY, STAFF_AT_GATE, STAFF_AT_LOADING, STAFF_AT_TIPPING };     // the player's flags
typedef struct StaffApi {
    int version;
    // Returns the order's number, or 0 with a reason. done() is called once: delivered 1, all of it is there. 0: `left` of it is not, and is yours to bring
    // some other way. Staff takes no money for it. Orders do not outlive the map: done() is not called when it is closed, so send what is missing again
    uint32_t (*Send)(const char* mod, const StaffOrder* order, void (*done)(uint32_t order, int delivered, double left), char* why, int n);
    void (*Cancel)(uint32_t order);                                // done() is called with what is left, and the truck leaves
    int (*Doing)(uint32_t order, char* out, int n);                // "coming to the flag". 0: it is over
    int (*Flag)(int which, double at[2]);                          // STAFF_AT_...: where the player put it. 0: nowhere
    int (*Hired)(void);                                            // how many drivers the company has
} StaffApi;

typedef const StaffApi* (*StaffGetFn)(int version);
#ifdef __cplusplus
}
#endif
#ifdef _WIN32
#include <windows.h>
static inline const StaffApi* StaffBind(void) {
    HMODULE h = GetModuleHandleA("staff.dll");
    StaffGetFn get = h ? (StaffGetFn)(void*)GetProcAddress(h, "StaffGet") : 0;
    return get ? get(STAFF_API) : 0;
}
#endif
