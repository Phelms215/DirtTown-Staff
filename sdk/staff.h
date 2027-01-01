// Staff SDK. This one header is all a code mod needs.
//
// Staff has trucks with drivers. With this header your mod can have something brought to a place on the map: a truck comes in at the edge, drives
// there, puts it down or tips it, and leaves. Trucks of your own need no code: see docs/sdk.md, *.trucks.toml.
//
// What the company orders in Economy comes by truck already. This is for what your mod itself brings.
//
// Since version 2 your mod can also give hired workers jobs of its own, with a machine or on foot: see StaffKind below.
//
// Staff is optional for your mod. Call StaffBind() from your first tick, not from DllMain, so it does not matter which mod loads first. It returns
// null when Staff is not installed, or is off because it does not know the game's version. What an older Staff does not have is not there to call: look at
// api->version first, Know and all after it need 2.
//
// Call everything here from the game's main thread. Texts you hand over are copied.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define STAFF_API 2

enum { STAFF_GOODS, STAFF_LOOSE, STAFF_MACHINE };                  // a thing on a truck; material in a bed; a machine that drives in by itself when it can
typedef struct StaffOrder {
    const char *item, *title;                                      // item: the game's name for it, or for the material. title: what the player reads
    int sort;
    double left;                                                   // m3 of loose material, else 1
    double at[2];                                                  // x, z: where it is wanted
} StaffOrder;

enum { STAFF_AT_DELIVERY, STAFF_AT_GATE, STAFF_AT_LOADING, STAFF_AT_TIPPING };     // the player's flags

// ---- since version 2: a kind of job that a hired worker can take. Fill in a StaffKind and hand it to Know() once, in one of your first ticks. Staff does
// the rest: the lines on the hiring site and in the quick list (Shift+F4), wages, Stop, and the save. Texts are short and for the player.
enum { STAFF_ON_FOOT, STAFF_WITH_MACHINE };
typedef struct StaffMachine {
    uint64_t machine;                                              // the game's own, as the loader gives it too. Good for this tick only
    const char *item, *name, *title;                               // "lp_bucket_truck", "lp_bucket_truck_2" on this map, "Bucket truck"
    double away;                                                   // m from the player
} StaffMachine;
typedef void (*StaffLine)(void* to, int choice, const char* text, int turns);      // turns 1: no job yet, only a choice before it ("Width: 1 m"). Taking it calls Turn
typedef struct StaffKind {
    int size;                                                      // sizeof(StaffKind)
    const char *mod, *name;                                        // "my_mod", "flagger". Both stand in saves: never change them
    int needs;                                                     // STAFF_ON_FOOT or STAFF_WITH_MACHINE
    // What can be done now, one add() for each line. m is null for work on foot. It is called often while the player looks at the list
    void (*Offers)(const StaffMachine* m, StaffLine add, void* to);
    void (*Turn)(int choice);                                      // may be null
    // A worker takes it, and `job` is its number from now on. kept: null, or what Keep() wrote when the map was saved, and choice is -1 then.
    // 0: not now, and why says why not. The job's machine and worker can be asked for already, here too
    int (*Start)(uint32_t job, int choice, const char* kept, char* why, int n);
    void (*Step)(uint32_t job, double dt);                         // 60 times a second, until it is over
    void (*Stop)(uint32_t job, int gone);                          // the player stopped it, or someone else has the machine. gone 1: the map is closed, only forget it
    int (*Doing)(uint32_t job, char* out, int n);                  // "drills the hole". 1: they are paid now, 0: they are not
    void (*Keep)(uint32_t job, char* out, int n);                  // may be null. One line of text of yours, up to n
    // What the player can tell them while they are at it, in the same two lists. Both may be null
    void (*Orders)(uint32_t job, StaffLine add, void* to);
    void (*Told)(uint32_t job, int choice);
} StaffKind;
typedef struct StaffWorker {
    uint32_t person; char name[64]; double pace;                   // pace .5 to 1: the better they are, the faster
    uint64_t machine; int taken;                                   // 0: on foot. taken 1: the player sits in it, and it does nothing that you ask for
} StaffWorker;
typedef struct StaffPerson {                                       // someone who stands on the map, of whatever mod
    uint32_t job; char mod[32], kind[32];
    double at[3], yaw;                                             // their feet. yaw 0 looks along z, as the game counts it
    double turned; int up;                                         // what they hold: degrees about its staff, and whether it is held up
} StaffPerson;
enum { STAFF_STANDS, STAFF_GOES, STAFF_WAITS, STAFF_THERE, STAFF_FAILED };      // what Going() says. STAFF_WAITS: someone or something is in the way

typedef struct StaffApi {
    int version;
    // Returns the order's number, or 0 with a reason. done() is called once: delivered 1, all of it is there. 0: `left` of it is not, and is yours to bring
    // some other way. Staff takes no money for it. Orders do not outlive the map: done() is not called when it is closed, so send what is missing again
    uint32_t (*Send)(const char* mod, const StaffOrder* order, void (*done)(uint32_t order, int delivered, double left), char* why, int n);
    void (*Cancel)(uint32_t order);                                // done() is called with what is left, and the truck leaves
    int (*Doing)(uint32_t order, char* out, int n);                // "coming to the flag". 0: it is over
    int (*Flag)(int which, double at[2]);                          // STAFF_AT_...: where the player put it. 0: nowhere
    int (*Hired)(void);                                            // how many drivers the company has
    // ---- since version 2. All of it takes the number of a job of yours, and does nothing once that is over
    int (*Know)(const StaffKind* kind);                            // texts and struct are copied. 0: it makes no sense, or there is one of that name
    int (*Worker)(uint32_t job, StaffWorker* out);                 // 0: there is no such job
    // Their machine goes there by itself, around what stands on the map, and stops for the player. from, to: how near its middle comes, and how far off it may stay.
    // It stands with its brake on whenever it does not go. 0: not with this job. Get in and out, and it goes on
    int (*GoTo)(uint32_t job, double x, double z, double from, double to);
    int (*Going)(uint32_t job, char* why, int n);                  // STAFF_... why: of STAFF_FAILED
    void (*Halt)(uint32_t job);
    // The worker themself, a plain figure that Staff draws. Trucks that Staff drives stop for them; your own cars ask People(). yaw: where they look, and
    // they turn there in a moment. at[1]: NAN for the ground, or how high they stand, for a bucket or a deck. Call it again to move them
    void (*Stand)(uint32_t job, const double at[3], double yaw);
    // In their right hand: a .mesh file, its origin where it is held, +y up its staff, +z ahead. null: nothing. turned: degrees about the staff, and it turns there
    void (*Hold)(uint32_t job, const char* mesh, double turned, int up);
    void (*Leave)(uint32_t job);                                   // off the map again, back into the machine
    int (*People)(int i, StaffPerson* out);                        // all who stand there now, from 0 on. 0: there are no more
    void (*Say)(uint32_t job, const char* text);                   // "Bill Hodge: " and the text, on the screen
    void (*End)(uint32_t job, const char* text);                   // it is done. text: said like that, or null. Stop() is not called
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
    return get ? get(1) : 0;                                       // 1: an older Staff would not answer to a higher number. It gives the newest it has
}
#endif
