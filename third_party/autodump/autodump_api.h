/* autodump_api.h: use AutoDump (Dirt Town) from your own code mod.   API 1.0
 *
 * LICENCE of this file: MIT No Attribution (MIT-0), see LICENSE-API.txt beside it. It covers this header, the example and
 * the API document. It does not cover AutoDump itself: you may call AutoDump through this header, you may not ship or
 * change AutoDump's DLL.
 *
 * AutoDump drives machines along a route network the player draws. With this header another mod can read what there is
 * (machines, stations, jobs), start and stop jobs, and follow them to the end. Nothing in AutoDump has to be changed.
 *
 *   static const AdApi* ad;
 *   if (!ad) ad = AdBind();                          // from your tick or frame, about every 2 s until it is there
 *   uint32_t me; ad->Connect("my_mod", "My Mod", &me);
 *   AdMachine m[64]; uint32_t n; ad->Machines(m, sizeof m[0], 64, &n);
 *
 * RULES
 *  1. Plain C, x64, __cdecl. Compiles as C and C++. No memory changes hands: you pass buffers, AutoDump copies.
 *  2. Every struct begins with 'size'. Set it to sizeof the struct (AD_INIT does) before you pass it. In lists you pass
 *     the size of one entry instead. A newer AutoDump may know more fields, an older one fewer: it fills what both know
 *     and sets the rest of your struct to 0. 'size' stays as you gave it. Smaller than in API 1.0, or above 4096: refused.
 *  3. The table only grows at its end. Ask AD_HAS(ad, Member) before you use a member newer than 1.0.
 *  4. Reading answers at once, from a copy AutoDump makes 10 times a second while the game runs, and in every step in which
 *     a request was carried out or a job ended. Changing something is a REQUEST: it gets a number and is carried out in the
 *     game's next step. AD_OK from JobStart means "taken in", not "started". Look with RequestGet.
 *  5. While the game is paused, or in the main menu, no step runs and requests wait (ttl_ms says how long). A JobStop never
 *     runs out: it is carried out before any start once the game goes on.
 *  6. Any thread may call, also from inside your loader callbacks. In your DllMain only AdBind is allowed. AutoDump never
 *     calls you back: ask with JobGet and RequestGet, once or twice a second is plenty.
 *  7. The player always wins. When the player ends a mod's job (a take-over, Stop, a job of the player's own on that machine),
 *     new ones on that machine are refused with AD_E_HELD until the player presses "Let mods go on"; after stop all (End)
 *     while a mod was at work (or had been in the last minute) on all machines. With "other mods" switched off, or your mod's
 *     own switch, your running jobs stop at once. Do not fight it: tell the player and wait.
 *  8. Ids (machines, stations, jobs, requests) are numbers without a meaning. They are never used twice, and an old one is
 *     refused (AD_E_GONE, AD_E_STALE). Do not save them. Save a machine's name; save stations by type and name.
 *  9. AutoDump is a single player mod. 1.0 does not look whether a multiplayer session runs: do not send requests in one.
 */
#ifndef AUTODUMP_API_H
#define AUTODUMP_API_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AUTODUMP_API_MAJOR 1          /* another major: old mods get no table (AdBind gives 0) */
#define AUTODUMP_API_MINOR 0          /* grows when members are added at the end */
#define AD_CALL __cdecl

typedef uint64_t AdId;                /* 0: none */

/* ---- results. 0 and above: fine. Below 0: refused, and 'text' of the request says why in words for the player -------- */
typedef int32_t AdResult;
enum {
    AD_OK = 0,
    AD_NOTHING_TO_DO = 1,             /* it is so already: go on, do not ask again */

    /* the call itself */
    AD_E_ARGUMENT = -1,               /* a null pointer, a wrong size, an unknown flag, a number out of range */
    AD_E_UNSUPPORTED = -2,            /* this AutoDump cannot do that (kind of job, flag, more than one row) */
    AD_E_NOT_CONNECTED = -3,          /* no such client number: Connect first */
    AD_E_GONE = -4,                   /* the machine, station, job or request is not there any more */
    AD_E_STALE = -5,                  /* the id belongs to another save or another route network: read the list again */
    AD_E_AMBIGUOUS = -6,              /* more than one has that name */
    AD_E_FAULT = -7,                  /* a fault inside AutoDump, caught; nothing was done */

    /* now is not the time */
    AD_E_NO_SITE = -20,               /* no site is loaded (not given by 1.0, kept for later) */
    AD_E_EXPIRED = -21,               /* no game step within ttl_ms (paused) */
    AD_E_TRY_LATER = -22,             /* no copy to read yet, or too many requests are waiting: again in a moment */
    AD_E_OFF = -23,                   /* AutoDump, or its API, is off after faults (AdStatus.reason) */
    AD_E_MULTIPLAYER = -24,           /* a multiplayer session (not given by 1.0, kept for later) */
    AD_E_WITHDRAWN = -25,             /* your own JobStop took this start back before it was carried out */

    /* the player says no */
    AD_E_NOT_ALLOWED = -30,           /* switched off for all mods or for yours (AutoDump's Settings, Other mods) */
    AD_E_HELD = -31,                  /* the player ended a mod's job on it: wait until AdMachine.flags / AdClient.held clear */
    AD_E_PLAYER_IN_IT = -32,          /* the player sits in that machine */
    AD_E_PATROL = -33,                /* the player put that machine on patrol */
    AD_E_SETTING = -34,               /* an AutoDump setting must be on for this (the text names it) */

    /* it does not go */
    AD_E_BUSY = -40,                  /* the machine has a job (AdMachine.job says which) */
    AD_E_NOT_YOURS = -41,             /* that job belongs to the player or to another mod */
    AD_E_WRONG_MACHINE = -42,         /* this machine cannot do this kind of job */
    AD_E_WRONG_STATION = -43,         /* a station is of the wrong type, or the same one twice */
    AD_E_NO_WAY = -44,                /* no route leads there, or the machine stands too far from the routes */
    AD_E_NOT_STARTED = -45            /* any other reason: read the text */
};

/* ---- what AutoDump does now ------------------------------------------------------------------------------------------ */
enum {
    AD_STATE_NO_SITE = 0,             /* no site was loaded yet (not given by 1.0: its table is there only once a site runs) */
    AD_STATE_RUNNING = 1,
    AD_STATE_PAUSED = 2,              /* no game step runs: paused, loading, or back in the main menu */
    AD_STATE_OFF = 3                  /* off after faults, until the game is started again */
};
typedef struct AdStatus {
    uint32_t size;
    int32_t state;                    /* AD_STATE_* */
    uint32_t job_kinds;               /* bit (1u << AD_JOB_HAUL) ...: the kinds this AutoDump can start for a mod */
    uint32_t ms_since_step;           /* real time since the last game step */
    uint64_t step;                    /* game steps AutoDump has seen: 60 a second of game time */
    uint32_t site_number;             /* counts up with every site or save loaded, as far as AutoDump notices it. 0: no copy yet */
    uint32_t net_number;              /* counts up with every network loaded: older station ids are stale. 0: no copy yet */
    uint64_t net_edit;                /* counts up with every change of the network */
    char reason[160];                 /* AD_STATE_OFF: why. Else "" */
} AdStatus;

/* ---- your mod as AutoDump sees it --------------------------------------------------------------------------------------- */
enum {
    AD_ACCESS_READ = 1,               /* lists: always there */
    AD_ACCESS_JOBS = 2                /* start and stop jobs: the player's setting "other mods" and your mod's own switch are on */
};
typedef struct AdClient {
    uint32_t size;
    uint32_t client;
    uint32_t access;                  /* AD_ACCESS_* the player allows now */
    uint32_t held;                    /* 1: the player pressed stop all while mods were at work: no new job of any mod until released */
    uint32_t jobs;                    /* your jobs now */
    uint32_t requests;                /* your requests not carried out yet */
} AdClient;

/* ---- machines ------------------------------------------------------------------------------------------------------------ */
enum {
    AD_CLASS_OTHER = 0, AD_CLASS_HOOKLIFT = 1, AD_CLASS_HAULER = 2, AD_CLASS_WHEEL_LOADER = 3, AD_CLASS_DOZER = 4,
    AD_CLASS_EXCAVATOR = 5, AD_CLASS_FEEDER = 6, AD_CLASS_CARRIER = 7, AD_CLASS_ROLLER = 8
};
enum {
    AD_MACHINE_PLAYER_IN_IT = 1,
    AD_MACHINE_HELD = 2,              /* the player ended a mod's job on it: not for mods until released */
    AD_MACHINE_PATROL = 4,            /* on patrol by the player: not for mods */
    AD_MACHINE_HAS_BED = 8,           /* load_kg and bed are read */
    AD_MACHINE_HAS_POSITION = 16      /* x, y, z, heading and speed are read */
};
typedef struct AdMachine {
    uint32_t size;
    int32_t cls;                      /* AD_CLASS_* */
    AdId id;                          /* good until the machine is gone or another save is loaded */
    AdId job;                         /* the job it has, whoever started it; 0 none */
    double x, y, z;                   /* m, the game's world (y is up) */
    float heading;                    /* rad: atan2(x, z) of its nose, 0 looks along +z */
    float speed;                      /* m/s, below 0 backing up */
    float load_kg;                    /* in its bed */
    float bed;                        /* 0 down .. 1 up */
    uint32_t flags;                   /* AD_MACHINE_* */
    uint32_t job_kinds;               /* bit (1u << kind): what this machine can do. Not whether it may now */
    char name[64];                    /* "hauler_2": save this one, and look it up with MachineFind */
    char label[64];                   /* "Hauler 2": as the player reads it */
} AdMachine;

/* ---- the route network and its stations --------------------------------------------------------------------------------- */
typedef struct AdNet {
    uint32_t size;
    uint32_t number;                  /* AdStatus.net_number */
    uint64_t edit;                    /* AdStatus.net_edit */
    uint32_t points, links, stations, roads, areas;
    uint32_t reserved;
    char name[64];
} AdNet;
enum {
    AD_ST_STOP = 0, AD_ST_LOAD = 1, AD_ST_TIP = 2, AD_ST_SPREAD = 3, AD_ST_WAIT = 4, AD_ST_DIG = 5, AD_ST_DUMP = 6,
    AD_ST_DROP = 7                    /* a wheel loader empties its bucket there, without a truck. In lists only: no job of 1.0 goes
                                         there (AD_E_WRONG_STATION), not AD_JOB_DRIVE_TO either. Later versions may list more types:
                                         skip the ones you do not know */
};
typedef struct AdStation {
    uint32_t size;
    int32_t type;                     /* AD_ST_* */
    AdId id;                          /* the route point it is on; good until that point is gone or another network is loaded */
    double x, y, z;
    float tonnes;                     /* Load: drives on by itself with this much aboard (0: only when sent on) */
    float seconds;                    /* Wait: how long */
    float spread_m, spread_kmh;       /* Spread */
    float heading;                    /* Dig: the way into the pile; Drop: the way it tips (rad, as AdMachine.heading); below -900 not set */
    uint32_t flags;                   /* 1: reached backing up */
    char name[64];                    /* NOT unique: the player may use a name twice */
} AdStation;

/* ---- jobs ------------------------------------------------------------------------------------------------------------------ */
enum {
    AD_JOB_OTHER = 0,                 /* in lists only: a job the player or AutoDump itself started */
    AD_JOB_HAUL = 1,                  /* from[0] (Load) to to[0] (Tip or Spread). A truck that is loaded when it starts brings
                                         that load to to[0] first */
    AD_JOB_DRIVE_TO = 2,              /* to[0], any station but a Drop station, and it is over there. It never loads, tips or digs there:
                                         a load stays aboard */
    AD_JOB_SHUTTLE = 3,               /* not in 1.0 (AD_E_UNSUPPORTED) */
    AD_JOB_DIG = 4                    /* not in 1.0 (AD_E_UNSUPPORTED) */
};
enum {
    AD_JF_LOOP = 1,                   /* HAUL: again and again (else over after one load) */
    AD_JF_STOP_IF_SILENT = 8          /* ends when your mod made no call that carries its client number (ClientGet, Jobs, JobGet,
                                         RequestGet, ...) for 60 s of game time: your mod is off, or crashed */
};
#define AD_ROWS 6
typedef struct AdJobSpec {
    uint32_t size;
    int32_t kind;                     /* AD_JOB_HAUL or AD_JOB_DRIVE_TO */
    AdId machine;
    uint32_t flags;                   /* AD_JF_* */
    uint32_t rows;                    /* HAUL: 0 or 1 in 1.0 (more: AD_E_UNSUPPORTED) */
    AdId from[AD_ROWS], to[AD_ROWS];  /* station ids; 1.0 reads from[0] and to[0] */
    AdId dig, dump;                   /* not in 1.0: leave 0 */
    AdId park;                        /* HAUL: a Wait or Stop station it drives to after its last load; the job is over there. 0: it stays where it
                                         emptied its last load and is in the way of others until it has a new job. With several
                                         trucks give each its own */
    uint32_t max_loads;               /* HAUL with AD_JF_LOOP: over after this many loads (0: until stopped). Without AD_JF_LOOP: leave 0. Only a pass
                                         that leaves more than 600 kg behind counts as a load */
    uint32_t buckets;                 /* not in 1.0: leave 0 */
    uint32_t dig_lanes;               /* not in 1.0: leave 0 */
    uint32_t ttl_ms;                  /* give up when no game step ran for this long (0: 10 s, at most 60 s) */
    uint64_t tag;                     /* yours: comes back in AdJob */
} AdJobSpec;

enum {
    AD_JS_DRIVING = 1,
    AD_JS_WAITING = 2,                /* somebody or something is in its way (waits_for), or it waits its turn */
    AD_JS_AT_LOAD = 3,                /* waits to be loaded. A Load station without tonnes never sends it off by itself: JobSendOn */
    AD_JS_TIPPING = 4,                /* tips, or spreads */
    AD_JS_AT_STATION = 5,             /* Wait, Stop */
    AD_JS_WORKING = 6,                /* digs, rolls, smooths, builds (jobs of the player) */
    AD_JS_CARRYING_ON = 9,            /* the network changed, it starts again on the new one in a moment */
    AD_JS_ENDED = 10                  /* see 'end' and 'text' */
};
enum {
    AD_END_NONE = 0,                  /* not over */
    AD_END_DONE = 1,                  /* the only one that means the work was done (HAUL: that many loads were counted; DRIVE_TO: it is there) */
    AD_END_STOPPED_BY_MOD = 2,        /* JobStop, or AD_JF_STOP_IF_SILENT */
    AD_END_STOP_ALL = 4,              /* the player's stop all key */
    AD_END_TAKEN_OVER = 5,            /* the player drives it now */
    AD_END_REPLACED = 6,              /* another job was started on the machine, by the player or by AutoDump itself */
    AD_END_MACHINE_GONE = 8,
    AD_END_NET_CHANGED = 9,           /* another network, and it could not carry on there */
    AD_END_SITE_CHANGED = 10,         /* another save, or the world was loaded again */
    AD_END_UNKNOWN = 12,              /* the player's Stop, or AutoDump gave up (its note on screen says why): treat it as failed.
                                         The machine is held, as after the player's Stop */
    AD_END_NOT_ALLOWED = 13           /* the player switched other mods off, or yours, while it ran */
};
typedef struct AdJob {
    uint32_t size;
    int32_t kind;
    AdId id;                          /* stays the same when the job carries on in another network */
    AdId machine;
    uint32_t client;                  /* your client number when it is yours, else 0 */
    int32_t state;                    /* AD_JS_* */
    int32_t end;                      /* AD_END_* */
    uint32_t flags;                   /* AD_JF_* it was started with */
    uint64_t tag;                     /* yours; 0 for the jobs of others */
    AdId goal;                        /* the station it drives to or stands at; 0 not known */
    AdId waits_for;                   /* the machine in its way; 0 none */
    float left_m;                     /* below 0: not known (always in 1.0) */
    float progress;                   /* HAUL with a load count (max_loads, or one load without AD_JF_LOOP): 0 .. 1; else below 0 */
    uint32_t loads;                   /* loads delivered by this job (HAUL); a pass without unloading does not count */
    uint32_t buckets;                 /* 0 in 1.0 */
    double moved_kg;                  /* tipped or spread by this job, also what was short of a load */
    double started, ended;            /* game seconds; ended 0: not over */
    char owner[64];                   /* "" the player or AutoDump itself, else the mod's shown name */
    char text[200];                   /* "To Tip 1"; once over: how it ended */
} AdJob;

/* ---- requests --------------------------------------------------------------------------------------------------------------- */
enum { AD_RQ_WAITING = 0, AD_RQ_DONE = 1, AD_RQ_REFUSED = 2 };
typedef struct AdRequest {
    uint32_t size;
    int32_t state;                    /* AD_RQ_* */
    AdId id;
    AdResult result;                  /* once it is not waiting any more */
    uint32_t reserved;
    AdId job;                         /* JobStart: the job that runs now */
    char text[200];                   /* refused: why, in words for the player */
} AdRequest;

/* ---- the table --------------------------------------------------------------------------------------------------------------- */
typedef struct AdApi {
    uint32_t size;                    /* of the table AutoDump has: AD_HAS */
    uint16_t major, minor;
    const char* mod_version;          /* AutoDump's own: "0.8.5" */

    /* a code as a short word for your log: "BUSY". Never null */
    const char* (AD_CALL *ResultName)(AdResult code);
    AdResult (AD_CALL *Status)(AdStatus* out);

    /* Say who you are, once. mod_id: your mod's folder name (1 to 63 letters, digits, _ or -). The same id gets the same
     * number again, so after a hot reload you find your jobs in Jobs. shown_name is what the player reads. At most 16 mods
     * a game session: a 17th gets AD_E_TRY_LATER */
    AdResult (AD_CALL *Connect)(const char* mod_id, const char* shown_name, uint32_t* client);
    AdResult (AD_CALL *ClientGet)(uint32_t client, AdClient* out);

    /* Lists. entry_size: sizeof one entry. cap: how many fit. *count: how many there are (it may be more than cap).
     * People are not in the machine list. AD_E_TRY_LATER: no step ran since the first mod connected: ask again.
     * Jobs holds the running ones of everybody; an ended one of a mod is kept for JobGet (the last 256) */
    AdResult (AD_CALL *Machines)(AdMachine* out, uint32_t entry_size, uint32_t cap, uint32_t* count);
    AdResult (AD_CALL *Stations)(AdStation* out, uint32_t entry_size, uint32_t cap, uint32_t* count);
    AdResult (AD_CALL *Jobs)(uint32_t client, AdJob* out, uint32_t entry_size, uint32_t cap, uint32_t* count);

    AdResult (AD_CALL *MachineGet)(AdId machine, AdMachine* out);
    AdResult (AD_CALL *MachineFind)(const char* name, AdId* machine);            /* "hauler_2"; two of that name: AD_E_AMBIGUOUS */
    AdResult (AD_CALL *StationGet)(AdId station, AdStation* out);
    AdResult (AD_CALL *StationFind)(int32_t type, const char* name, AdId* station);   /* two of that name: AD_E_AMBIGUOUS */
    AdResult (AD_CALL *JobGet)(uint32_t client, AdId job, AdJob* out);
    AdResult (AD_CALL *NetGet)(AdNet* out);

    /* Requests. *request gets the number. A call that is refused at once gives the reason back and no number */
    AdResult (AD_CALL *JobStart)(uint32_t client, const AdJobSpec* spec, AdId* request);
    /* only yours. It takes a job, or the number of a JobStart: one still waiting is taken back (its answer is AD_E_WITHDRAWN),
     * one carried out meanwhile has its job stopped */
    AdResult (AD_CALL *JobStop)(uint32_t client, AdId job_or_request, AdId* request);
    AdResult (AD_CALL *JobSendOn)(uint32_t client, AdId job, AdId* request);     /* waiting at a Load or Wait: go. Only yours */
    AdResult (AD_CALL *RequestGet)(uint32_t client, AdId request, AdRequest* out);   /* the last 256 are kept */
    /* ---- end of 1.0 ---- */
} AdApi;

/* AutoDump's DLL exports this one function: AutoDumpGetApi. 0: not ready yet, or another major */
typedef const AdApi* (AD_CALL *AdGetApiFn)(uint32_t major);

#ifdef __cplusplus
}   /* extern "C" */
#endif

/* does this AutoDump have that member? if (AD_HAS(ad, JobSendOn)) ... */
#define AD_HAS(api, member) ((api) && (api)->size >= offsetof(AdApi, member) + sizeof((api)->member))
/* a struct ready to be passed: AdJobSpec s; AD_INIT(s); */
#define AD_INIT(s) (memset(&(s), 0, sizeof(s)), (s).size = (uint32_t)sizeof(s))

/* A field never moves and never changes its type. New ones come only at the end of a struct (also behind a text), in steps
 * of 8 bytes. These are the sizes and the last fields of 1.0: they stay as they are when a struct grows.
 * A compiler that packs differently stops here */
enum {
    AD_SIZE_1_0_STATUS = 200, AD_SIZE_1_0_CLIENT = 24, AD_SIZE_1_0_MACHINE = 200, AD_SIZE_1_0_NET = 104, AD_SIZE_1_0_STATION = 128,
    AD_SIZE_1_0_SPEC = 168, AD_SIZE_1_0_JOB = 368, AD_SIZE_1_0_REQUEST = 232
};
#define AD_CHECK_(name, type, last, at, size10) \
    typedef char ad_check_##name[offsetof(type, last) == (at) && sizeof(type) >= (size10) && sizeof(type) % 8 == 0 ? 1 : -1]
typedef char ad_check_ptr[sizeof(void*) == 8 ? 1 : -1];
AD_CHECK_(status, AdStatus, reason, 40, AD_SIZE_1_0_STATUS);
AD_CHECK_(client, AdClient, requests, 20, AD_SIZE_1_0_CLIENT);
AD_CHECK_(machine, AdMachine, label, 136, AD_SIZE_1_0_MACHINE);
AD_CHECK_(net, AdNet, name, 40, AD_SIZE_1_0_NET);
AD_CHECK_(station, AdStation, name, 64, AD_SIZE_1_0_STATION);
AD_CHECK_(spec, AdJobSpec, tag, 160, AD_SIZE_1_0_SPEC);
AD_CHECK_(job, AdJob, text, 168, AD_SIZE_1_0_JOB);
AD_CHECK_(request, AdRequest, text, 32, AD_SIZE_1_0_REQUEST);

/* ---- finding AutoDump ---------------------------------------------------------------------------------------------------------
 * Gives the table, or 0: AutoDump is not installed, is off, or is not ready YET (mods load one after another, and the table
 * is there once a site is loaded and the game's first step ran). So ask again now and then. Once you have the table it is
 * good until the game closes. It looks for the function, not for a path: the DLL's place and name can differ. */
typedef BOOL (WINAPI *AdEnumFn_)(HANDLE, HMODULE*, DWORD, LPDWORD);
static __inline const AdApi* AdTry_(HMODULE m) {
    HMODULE keep = 0;
    const AdApi* a = 0;
    AdGetApiFn get;
    /* (a module can go away between the list and here: this holds it for the look) */
    if (!m || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)(void*)m, &keep)) return 0;
    get = (AdGetApiFn)(void*)GetProcAddress(keep, "AutoDumpGetApi");
    if (get) a = get(AUTODUMP_API_MAJOR);
    FreeLibrary(keep);
    return a && a->major == AUTODUMP_API_MAJOR ? a : 0;
}
static __inline const AdApi* AdBind(void) {
    const AdApi* a = AdTry_(GetModuleHandleW(L"autopilot.dll"));
    HMODULE* mods;
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    AdEnumFn_ list = k32 ? (AdEnumFn_)(void*)GetProcAddress(k32, "K32EnumProcessModules") : 0;
    DWORD bytes = 0, room = 1024 * (DWORD)sizeof(HMODULE), i;
    if (a || !list) return a;
    mods = (HMODULE*)HeapAlloc(GetProcessHeap(), 0, room);
    if (!mods) return 0;
    if (list(GetCurrentProcess(), mods, room, &bytes)) {
        if (bytes > room) bytes = room;
        for (i = 0; i < bytes / sizeof(HMODULE) && !a; i++) a = AdTry_(mods[i]);
    }
    HeapFree(GetProcessHeap(), 0, mods);
    return a;
}
#endif /* AUTODUMP_API_H */
