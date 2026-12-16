// ============================================================================
//  PetMenu.asi  -  Pet Menu for GTA VI story mode (ViceHook plugin)
//
//  F4 (configurable) opens the menu.
//    Animals       -> Dogs / Cats  -> spawn one next to you
//    Spawned Pets  -> pick a pet   -> Follow / Stay / Wander / Flee /
//                                     Invincibility / Heal / Bring to Me /
//                                     Go to Pet / Freeze / Rename / Delete
//    Hovering a pet in "Spawned Pets" draws a 3D arrow over its head with
//    its name and health.
//
//  The 46 dogs and 3 cats are built in (taken from Kerosene's peds.txt); an
//  optional Kerosene\peds.txt or PetMenu\pets.txt can add more. Names are turned
//  into 64-bit model keys with MurmurHash3_x64_128 (seed 0, low 64 bits of the
//  lower-case name). That hash was checked against the documented key of
//  player_story000_00 = 0x6B13B6B43F959856.
//
//  Everything that touches GTA VI natives lives in namespace gv (search for
//  "GAME BINDINGS"). If your natives.h names or signatures differ, that is the
//  only block you need to adjust.
// ============================================================================
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "natives.h"   // pulls in main.h, types.h, nativecaller.h

// ----------------------------------------------------------------------------
//  Small utilities
// ----------------------------------------------------------------------------
static HMODULE     g_module = nullptr;
static std::string g_dir;                 // folder the .asi lives in (the mods folder)

static void logf(const char* fmt, ...) {
    std::string path = g_dir + "PetMenu.log";
    FILE* f = fopen(path.c_str(), "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static std::string lower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}
static std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}
static std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        size_t p = s.find(sep, start);
        if (p == std::string::npos) { out.push_back(s.substr(start)); break; }
        out.push_back(s.substr(start, p - start));
        start = p + 1;
    }
    return out;
}
static bool contains(const std::string& hay, const char* needle) {
    return hay.find(needle) != std::string::npos;
}
// whole-word match on a lower-case string
static bool hasToken(const std::string& hay, const char* tok) {
    size_t n = strlen(tok), i = 0;
    while (i < hay.size()) {
        while (i < hay.size() && !isalnum((unsigned char)hay[i])) ++i;
        size_t j = i;
        while (j < hay.size() && isalnum((unsigned char)hay[j])) ++j;
        if (j - i == n && hay.compare(i, n, tok) == 0) return true;
        i = j;
    }
    return false;
}

// ----------------------------------------------------------------------------
//  Model keys: low 64 bits of MurmurHash3_x64_128(seed 0) of the lower-case name
// ----------------------------------------------------------------------------
static inline uint64_t rotl64(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
static inline uint64_t fmix64(uint64_t k) {
    k ^= k >> 33; k *= 0xff51afd7ed558ccdULL;
    k ^= k >> 33; k *= 0xc4ceb9fe1a85ec53ULL;
    k ^= k >> 33; return k;
}
static uint64_t modelKeyFromName(const std::string& name) {
    const std::string s = lower(name);
    const uint8_t* d = (const uint8_t*)s.data();
    const int len = (int)s.size(), nb = len / 16;
    uint64_t h1 = 0, h2 = 0;
    const uint64_t c1 = 0x87c37b91114253d5ULL, c2 = 0x4cf5ad432745937fULL;
    for (int i = 0; i < nb; ++i) {
        uint64_t k1, k2;
        memcpy(&k1, d + i * 16, 8);
        memcpy(&k2, d + i * 16 + 8, 8);
        k1 *= c1; k1 = rotl64(k1, 31); k1 *= c2; h1 ^= k1;
        h1 = rotl64(h1, 27); h1 += h2; h1 = h1 * 5 + 0x52dce729;
        k2 *= c2; k2 = rotl64(k2, 33); k2 *= c1; h2 ^= k2;
        h2 = rotl64(h2, 31); h2 += h1; h2 = h2 * 5 + 0x38495ab5;
    }
    const uint8_t* t = d + nb * 16;
    uint64_t k1 = 0, k2 = 0;
    switch (len & 15) {
    case 15: k2 ^= (uint64_t)t[14] << 48; [[fallthrough]];
    case 14: k2 ^= (uint64_t)t[13] << 40; [[fallthrough]];
    case 13: k2 ^= (uint64_t)t[12] << 32; [[fallthrough]];
    case 12: k2 ^= (uint64_t)t[11] << 24; [[fallthrough]];
    case 11: k2 ^= (uint64_t)t[10] << 16; [[fallthrough]];
    case 10: k2 ^= (uint64_t)t[9] << 8;   [[fallthrough]];
    case 9:  k2 ^= (uint64_t)t[8]; k2 *= c2; k2 = rotl64(k2, 33); k2 *= c1; h2 ^= k2; [[fallthrough]];
    case 8:  k1 ^= (uint64_t)t[7] << 56;  [[fallthrough]];
    case 7:  k1 ^= (uint64_t)t[6] << 48;  [[fallthrough]];
    case 6:  k1 ^= (uint64_t)t[5] << 40;  [[fallthrough]];
    case 5:  k1 ^= (uint64_t)t[4] << 32;  [[fallthrough]];
    case 4:  k1 ^= (uint64_t)t[3] << 24;  [[fallthrough]];
    case 3:  k1 ^= (uint64_t)t[2] << 16;  [[fallthrough]];
    case 2:  k1 ^= (uint64_t)t[1] << 8;   [[fallthrough]];
    case 1:  k1 ^= (uint64_t)t[0]; k1 *= c1; k1 = rotl64(k1, 31); k1 *= c2; h1 ^= k1;
    }
    h1 ^= (uint64_t)len; h2 ^= (uint64_t)len;
    h1 += h2; h2 += h1;
    h1 = fmix64(h1); h2 = fmix64(h2);
    h1 += h2;
    return h1;
}

// ============================================================================
//  PED CREATION
//  Ported from Kerosene's spawn.cpp (MIT, (c) 2026 ACDevkit and the Kerosene
//  contributors, https://github.com/ACDevkit/Kerosene). ViceHook's own spawnPed
//  assumes the game's TLS slot 16, which is wrong on some VIctory builds; this
//  finds the slot itself. If it can't, we fall back to ViceHook's spawnPed.
//  Build 1.0.2.1 only (the only build ViceHook supports).
// ============================================================================
namespace vspawn {
namespace {
constexpr uint32_t kBuild = 1794606036u;
constexpr uint64_t kPinRva = 0x381A110, kUnpinRva = 0x205D410;
constexpr uint64_t kPedTask = 0x50C400F33D4A0D55ull, kCreatePed = 0x84FAC91ED5FE7B56ull;
constexpr int kMaxFrames = 300;

uint64_t g_imgLo = 0, g_imgHi = 0;
int g_slot = -1;

bool readable(uint64_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000) {
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    }
    return true;
}
uint64_t rd64(uint64_t p) { return readable(p, 8) ? *reinterpret_cast<uint64_t*>(p) : 0; }
uint32_t rd32(uint64_t p) { return readable(p, 4) ? *reinterpret_cast<uint32_t*>(p) : 0; }

bool imageRange() {
    if (g_imgHi) return true;
    uint64_t base = reinterpret_cast<uint64_t>(getGameBase());
    if (!readable(base, 0x400)) return false;
    uint32_t pe = rd32(base + 0x3C);
    uint32_t size = rd32(base + pe + 0x18 + 0x38);   // OptionalHeader.SizeOfImage
    if (!size) return false;
    g_imgLo = base;
    g_imgHi = base + size;
    return true;
}
bool inImage(uint64_t p) { return p >= g_imgLo && p < g_imgHi; }

// The game's TLS block for this OS thread (fibers can move between OS threads at WAIT: call each time).
static inline uint64_t gsQword(uint64_t off) {
    uint64_t v;
    __asm__ __volatile__("movq %%gs:(%1), %0" : "=r"(v) : "r"(off) : "memory");
    return v;
}
uint64_t blockAt(int slot) { return rd64(gsQword(0x58) + uint64_t(slot) * 8); }

uint64_t programVia(int slot) {
    uint64_t blk = blockAt(slot);
    uint64_t ctx = blk ? rd64(blk + 0x1478) : 0;
    uint64_t vt = ctx && readable(ctx, 8) ? rd64(ctx) : 0;
    uint64_t f4 = vt && inImage(vt) ? rd64(vt + 0x20) : 0;
    if (!f4 || !inImage(f4)) return 0;
    uint64_t prog = reinterpret_cast<uint64_t (*)(uint64_t)>(f4)(ctx);
    uint32_t count = prog ? rd32(prog + 0x144) : 0;
    return (count > 0 && count <= 64 && readable(rd64(prog + 0x148), 24)) ? prog : 0;
}

uint64_t currentProgram() {
    if (!imageRange()) return 0;
    if (g_slot >= 0) {
        if (uint64_t p = programVia(g_slot)) return p;
    }
    for (int k = 0; k < 128; ++k) {
        if (uint64_t p = programVia(k)) {
            if (k != g_slot) logf("spawn: the game's TLS slot is %d (ViceHook assumes 16)", k);
            g_slot = k;
            return p;
        }
    }
    return 0;
}

uint32_t tokenFor(uint64_t prog, uint64_t typeHash) {
    static uint64_t cProg = 0, cHash = 0;
    static uint32_t cTok = 0;
    if (prog == cProg && typeHash == cHash) return cTok;
    uint64_t tab = rd64(prog + 0x148);
    uint32_t count = rd32(prog + 0x144);
    for (uint32_t i = 0; i < count && i < 64; ++i) {
        uint64_t e = tab + i * 24ull;
        if (!readable(e, 24)) break;
        uint64_t recs = rd64(rd64(e) + 0x30);
        uint32_t base = rd32(e + 0x10), end = rd32(e + 0x14);
        if (!recs || end <= base || end - base > 200000) continue;
        for (uint32_t first = base; first < end; first += 1024) {
            uint32_t n = (std::min)(1024u, end - first);
            uint64_t blk = recs + uint64_t(first - base) * 136;
            if (!readable(blk, size_t(n) * 136)) break;
            for (uint32_t t = 0; t < n; ++t)
                if (*reinterpret_cast<uint64_t*>(blk + uint64_t(t) * 136 + 0x10) == typeHash) {
                    cProg = prog, cHash = typeHash, cTok = first + t;
                    return cTok;
                }
        }
    }
    return 0;
}

uint64_t resolveStrong(uint32_t handle) {
    uint64_t blk = blockAt(g_slot);
    uint64_t heap = blk ? rd64(blk + 0x1470) : 0;
    if (!heap) return 0;
    uint64_t slots = rd64(heap + 0x1610);
    uint32_t stride = rd32(heap + 0x161C);
    if (!slots || !stride) return 0;
    return rd64(slots + uint64_t((handle >> 4) & 0xFFFFFF) * stride) & 0x00FFFFFFFFFFFFFFull;
}

bool finish(uint64_t task, Entity* out, std::string* why) {
    *out = Entity{};
    if (!readable(task, 0x40)) { *why = "the create native returned no task"; return false; }
    uint64_t holder[4] = {};
    reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kPinRva)(holder, reinterpret_cast<void*>(task));
    uint32_t handle = uint32_t(holder[0]);
    if (!handle) { *why = "couldn't hold the task (pin gave no handle)"; return false; }
    for (int frame = 0; frame < kMaxFrames; ++frame) {
        uint64_t at = resolveStrong(handle);
        if (at && readable(at, 0x40)) {
            const uint64_t* q = reinterpret_cast<const uint64_t*>(at);
            if (((q[2] >> 16) & 0xFF) == 5) {
                uint64_t err = q[4], a = q[5], b = q[6];
                reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kUnpinRva)(holder, nullptr);   // only once done
                if (err) { *why = "the game refused it"; return false; }
                out->a = a;
                out->b = b;
                if (!out->valid()) { *why = "the task finished with no entity"; return false; }
                return true;
            }
        }
        WAIT(0);
    }
    // A running task must not be released (that corrupted the heap in ViceHook's tests): leave it pinned.
    *why = "not done after 300 frames";
    return false;
}
}  // namespace

bool ped(uint64_t key, Vector3 pos, float heading, Ped* out, std::string* why) {
    if (getGameVersion() != kBuild) { *why = "only build 1.0.2.1 is known"; return false; }
    if (!imageRange()) { *why = "game image not found"; return false; }
    uint64_t prog = currentProgram();
    if (!prog) { *why = "no script program found on any TLS slot"; return false; }
    uint32_t token = tokenFor(prog, kPedTask);
    if (!token) { *why = "this script program has no ped task type"; return false; }
    // The game's own calls: model, position, heading, true, false, true, (unread), per-call u64 (0 works),
    // -15793149, true, two cells {0, managed object} (0, 0 work), type token.
    uint64_t cells[14] = {key, 0, 0, 0, 1, 0, 1, 0, 0, static_cast<uint32_t>(-15793149), 1, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    memcpy(&cells[3], &heading, 4);
    nativeInit(kCreatePed);
    for (uint64_t c : cells) nativePush64(c);
    uint64_t task = nativeCall()[0];
    return finish(task, out, why);
}
}  // namespace vspawn

// ============================================================================
//  GAME BINDINGS  (the only code that calls GTA VI natives)
//  Every call below mirrors one Kerosene makes in game; the signatures were
//  checked against ViceHook's SDK/inc/natives.h.
// ============================================================================
static float cfgRideZ        = -0.2f;    // how high a riding pet sits, relative to where you sit (metres)

namespace gv {

static bool   exists(const Ped& p)      { return p.valid() && ENTITY::DOES_ENTITY_EXIST(p); }
static Ped    player()                  { return PLAYER::PLAYER_PED_ID(); }
static Vector3 vec(float x, float y, float z) { return Vector3{x, y, z, 0.f}; }
static Vector3 pos(const Ped& p)        { return ENTITY::GET_ENTITY_COORDS(p, FALSE); }
static int    health(const Ped& p)      { return ENTITY::GET_ENTITY_HEALTH(p); }
static int    maxHealth(const Ped& p) {
    int m = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
    return m > 0 ? m : (std::max)(health(p), 1);
}
// Killed peds are often left at a few HP and not flagged dead (Kerosene's finding), so a low-health ped with a normal
// health pool counts as dead. A small animal's full health can sit under the line: hence the max-health check.
static bool   isDead(const Ped& p) {
    if (ENTITY::IS_ENTITY_DEAD(p) != FALSE) return true;
    const int hp = health(p);
    return hp <= 0 || (hp <= 20 && maxHealth(p) > 60);
}
// For someone a pet is to fight: gone, dead, nearly dead, or knocked down.
static bool   isDown(const Ped& p) {
    if (!exists(p) || ENTITY::IS_ENTITY_DEAD(p) != FALSE) return true;
    const int hp = health(p);
    return hp <= 20 || (hp <= 100 && PED::IS_PED_RAGDOLL(p) != FALSE);
}
static void   heal(const Ped& p)        { ENTITY::SET_ENTITY_HEALTH(p, maxHealth(p), Entity{}, FALSE, FALSE); }
static void   setInvincible(const Ped& p, bool on) {
    ENTITY::SET_ENTITY_INVINCIBLE(p, on ? TRUE : FALSE);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, on ? FALSE : TRUE);
}
static void   freeze(const Ped& p, bool on) { ENTITY::FREEZE_ENTITY_POSITION(p, on ? TRUE : FALSE); }
static void   teleport(const Ped& p, Vector3 v) { ENTITY::SET_ENTITY_COORDS(p, v, FALSE, FALSE, FALSE, FALSE, -1.0f); }
static Vector3 offsetOf(const Ped& p, float right, float fwd, float up) {
    return ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(right, fwd, up));
}
static float  dist(Vector3 a, Vector3 b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static bool destroy(Ped& e) {
    if (!exists(e)) { e = Ped{}; return true; }
    if (e == player()) return false;                       // never the player
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
    Entity ref = e;                                        // the DELETE_* natives take the address of a reference
    PED::DELETE_PED(reinterpret_cast<Any>(&ref));
    if (ENTITY::DOES_ENTITY_EXIST(e)) {
        ref = e;
        ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&ref));
    }
    const bool gone = !ENTITY::DOES_ENTITY_EXIST(e);
    if (gone) e = Ped{};
    return gone;
}

// ---- vehicles (same calls Kerosene's bodyguards use in game) ----
static bool   inAnyVehicle(const Ped& p) { return PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE; }
// IS_PED_IN_ANY_VEHICLE first: GET_VEHICLE_PED_IS_USING can still name the car after the ped got out.
static Entity vehicleOf(const Ped& p) {
    if (!inAnyVehicle(p)) return Entity{};
    Entity v = PED::GET_VEHICLE_PED_IS_USING(p, FALSE);
    return exists(v) ? v : Entity{};
}
static bool   occupied(const Entity& veh, int seat, const Ped& except) {
    Entity o = VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, seat);
    return o.valid() && ENTITY::DOES_ENTITY_EXIST(o) && !(o == except);
}
// Is the ped in this vehicle? Two independent answers, either one counts: the seat lookup, or the ped's own vehicle.
static bool   isInside(const Ped& p, const Entity& veh, int seat) {
    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, seat) == p) return true;
    return inAnyVehicle(p) && PED::GET_VEHICLE_PED_IS_USING(p, FALSE) == veh;
}
static int    maxPassengers(const Entity& veh) { return exists(veh) ? (int)VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(veh) : -1; }

// Puts the ped straight into a passenger seat. Seats the game calls free come first, then any seat nobody sits in
// (IS_VEHICLE_SEAT_FREE is only a hint: it is not trusted to be the last word). `log` writes what the game answers.
static bool   seatInto(const Ped& p, const Entity& veh, bool log) {
    if (!exists(veh)) return false;
    if (log) logf("ride: vehicle max passengers %d", maxPassengers(veh));
    for (int pass = 0; pass < 2; ++pass) {
        for (int s = 0; s < 8; ++s) {
            const bool flagged = VEHICLE::IS_VEHICLE_SEAT_FREE(veh, s) != FALSE;
            if ((pass == 0) != flagged) continue;               // pass 0: flagged free, pass 1: the rest
            if (occupied(veh, s, p)) { if (log && pass == 0) logf("ride: seat %d taken", s); continue; }
            PED::SET_PED_INTO_VEHICLE(p, veh, s);
            const bool ok = isInside(p, veh, s);
            if (log) logf("ride: seat %d (flagged free %d): SET_PED_INTO_VEHICLE -> %s", s, flagged ? 1 : 0, ok ? "inside" : "not inside");
            if (ok) return true;
        }
    }
    return false;
}
// GTA VI refuses to seat animal models (SET_PED_INTO_VEHICLE is accepted and nothing happens; checked in game, and the
// walk-in task does nothing either). So the pet rides ATTACHED inside the cabin instead: the game's own attach, the one
// Kerosene's Spooner uses on vehicles. Its place comes from where YOU sit, so it fits any vehicle: the seat across
// from yours first, then the rear seats; a rider on the centre line (a bike) gets the pillion spot behind.
static bool   isAttached(const Ped& p) { return ENTITY::IS_ENTITY_ATTACHED(p) != FALSE; }
static bool   attachInside(const Ped& p, const Entity& veh, const Ped& me, int slot, bool log) {
    if (!exists(veh)) return false;
    const Vector3 you = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(veh, pos(me));   // you, in the vehicle's own frame
    const bool centred = fabsf(you.x) < 0.15f;
    const float across = centred ? 0.0f : -you.x;
    Vector3 off = vec(0.0f, you.y, you.z + cfgRideZ);
    switch (slot % 4) {
    case 0:  off.x = across;  off.y = centred ? you.y - 0.7f : you.y;  break;     // seat across from yours
    case 1:  off.x = across;  off.y = you.y - (centred ? 1.4f : 0.95f); break;    // rear, that side
    case 2:  off.x = centred ? 0.0f : you.x;  off.y = you.y - (centred ? 2.1f : 0.95f); break;  // rear, your side
    default: off.x = 0.0f;    off.y = you.y - 0.95f; break;                        // rear middle
    }
    ENTITY::ATTACH_ENTITY_TO_ENTITY(p, veh, 0, off, vec(0.0f, 0.0f, 0.0f), FALSE, FALSE, FALSE, FALSE, 2);
    const bool ok = isAttached(p);
    if (log) logf("ride: attach to the vehicle at (%.2f, %.2f, %.2f), slot %d: %s", off.x, off.y, off.z, slot, ok ? "attached" : "NOT attached");
    return ok;
}
static void   detach(const Ped& p) {
    if (isAttached(p)) ENTITY::DETACH_ENTITY(p, TRUE, TRUE);
    ENTITY::SET_ENTITY_COLLISION(p, TRUE, TRUE, FALSE);
}
static void   leaveVehicle(const Ped& p) { TASK::TASK_LEAVE_ANY_VEHICLE(p, 0, 0); }

static void clearTasks(const Ped& p)   { TASK::CLEAR_PED_TASKS(p, FALSE, FALSE); }
static void stay(const Ped& p)         { TASK::CLEAR_PED_TASKS(p, FALSE, FALSE); TASK::TASK_STAND_STILL(p, -1); }
static void wander(const Ped& p)       { TASK::CLEAR_PED_TASKS(p, FALSE, FALSE); TASK::TASK_WANDER_STANDARD(p, 10.0f, 10); }
static void flee(const Ped& p, const Ped& from) { TASK::CLEAR_PED_TASKS(p, FALSE, FALSE); TASK::TASK_FLEE_PED(p, from, 0, 0); }
static void follow(const Ped& p, const Ped& who) {
    TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    // 1.5 m behind the leader, pace 3 (as Kerosene's bodyguards), no timeout, stop within 0.75 m, keep following
    TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(p, who, vec(0.0f, -1.5f, 0.0f), 3.0f, -1, 0.75f, TRUE, FALSE, FALSE, FALSE, FALSE);
}
static bool worldToScreen(Vector3 w, float& sx, float& sy) {
    alignas(16) float x[4] = {}, y[4] = {};
    const BOOL on = GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(w, reinterpret_cast<Any>(x), reinterpret_cast<Any>(y));
    if (on && x[0] >= 0.f && x[0] <= 1.f && y[0] >= 0.f && y[0] <= 1.f) { sx = x[0]; sy = y[0]; return true; }
    return false;
}

static uint32_t joaat(const char* s) {                   // the game's name hash (lower-cased Jenkins one-at-a-time)
    uint32_t h = 0;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        h += (uint8_t)c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

// ---- who is around (Kerosene's nearbyPeds: the game's own nearby-ped list, ring sampling only if it can't be read) ----
static std::vector<Ped> nearby(float radius, int maxN) {
    std::vector<Ped> out;
    const Ped me = player();
    if (!exists(me)) return out;
    const Vector3 c = pos(me);
    auto accept = [&](const Entity& e) {
        if ((int)out.size() >= maxN || e == me || !e.valid()) return false;
        for (const Ped& o : out) if (o == e) return false;
        if (!ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_PED(e) || PED::IS_PED_A_PLAYER(e)) return false;
        if (dist(pos(e), c) > radius) return false;
        out.push_back(e);
        return true;
    };
    bool managed = false;
    if (nativeExists(0x8173B594DC070A03ull)) {                       // GET_PED_NEARBY_PEDS
        alignas(16) uint64_t buf[8] = {};
        PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<Any>(buf), -1);
        const uint64_t arr = buf[0];
        if (vspawn::readable(arr, 0x30)) {
            const uint64_t* q = reinterpret_cast<const uint64_t*>(arr);
            const uint64_t count = q[2];
            if (count <= 512 && (count == 0 || vspawn::readable(arr + 0x28, size_t(count) * 16))) {
                managed = true;
                for (uint64_t i = 0; i < count; ++i) {
                    Entity e;
                    e.a = q[5 + i * 2];
                    e.b = q[6 + i * 2];
                    if (e.valid()) accept(e);
                }
            }
        }
    }
    if (!managed) {
        const float r = radius * 0.6f;
        for (int i = -1; i < 8 && (int)out.size() < maxN; ++i) {
            Vector3 p = c;
            if (i >= 0) { p.x += r * cosf(i * 0.785398f); p.y += r * sinf(i * 0.785398f); }
            Entity found;
            if (PED::GET_CLOSEST_PED(p, radius * 0.5f, TRUE, TRUE, reinterpret_cast<Any>(&found), FALSE, FALSE, FALSE, FALSE))
                accept(found);
        }
    }
    return out;
}

// ---- fighting (the calls Kerosene's animals and bodyguards use) ----
static bool   inCombatWith(const Ped& a, const Ped& b)  { return PED::IS_PED_IN_COMBAT(a, b) != FALSE; }
static bool   damagedByAnyPed(const Ped& e)             { return ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ANY_PED(e) != FALSE; }
static bool   damagedBy(const Ped& victim, const Ped& by) { return ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(victim, by, TRUE, FALSE) != FALSE; }
static void   clearDamage(const Ped& e)                 { ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(e); }
static void   harden(const Ped& p, bool on) {            // no fear of gunfire, keeps its task (Kerosene's ignoreEvents)
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, on ? TRUE : FALSE);
    PED::SET_PED_KEEP_TASK(p, on ? TRUE : FALSE);
}
static void   charge(const Ped& p, const Ped& t)        { TASK::TASK_COMBAT_ANIMAL_CHARGE_PED(p, t, 0, TRUE); }
static void   bite(const Ped& p, const Ped& t, int dmg) {
    PED::APPLY_DAMAGE_TO_PED(t, dmg, 0, p, FALSE, joaat("weapon_animal"));
    AUDIO::PLAY_PAIN(t, 1, 0.0f, FALSE, FALSE);
}
static void   resurrect(const Ped& p) {
    PED::RESURRECT_PED(p);
    PED::REVIVE_INJURED_PED(p);
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);
}

// Creates a ped. The game's async create leaves new peds invisible until a script shows them,
// and mission entities don't get cleaned up, so the pet stays until you delete it.
static bool spawn(uint64_t key, Vector3 at, Ped& out) {
    out = Ped{};
    std::string why;
    if (!vspawn::ped(key, at, 0.0f, &out, &why)) {
        logf("create ped 0x%016llX: %s; trying ViceHook's spawnPed", (unsigned long long)key, why.c_str());
        if (!spawnPed(key, at, 0.0f, &out) || !out.valid()) return false;
    }
    if (!exists(out)) return false;
    ENTITY::SET_ENTITY_VISIBLE(out, TRUE);
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(out, TRUE, TRUE);
    return true;
}

} // namespace gv

// ----------------------------------------------------------------------------
//  Config (PetMenu.ini beside the .asi)
// ----------------------------------------------------------------------------
static int  cfgMenuKey       = VK_F4;
static bool cfgBlockKeyboard = true;
static float cfgSpawnDist    = 2.5f;
static bool  cfgRide         = true;     // pets get in the vehicle you get in
static bool  cfgProtect      = true;     // pets fight whoever attacks you
static float cfgProtectDmg   = 1.0f;     // multiplier on a pet's bite damage
static float cfgRideRange    = 60.0f;    // metres: pets farther than this stay behind

static int parseKey(const std::string& s0, int fallback) {
    std::string s = lower(trim(s0));
    if (s.empty()) return fallback;
    if (s[0] == 'f' && s.size() <= 3 && isdigit((unsigned char)s[1])) {
        int n = atoi(s.c_str() + 1);
        if (n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (s.size() == 1 && isalnum((unsigned char)s[0])) return toupper((unsigned char)s[0]);
    if (s.size() > 2 && s[0] == '0' && s[1] == 'x') return (int)strtol(s.c_str(), nullptr, 16);
    if (isdigit((unsigned char)s[0])) return atoi(s.c_str());
    if (s == "insert") return VK_INSERT;
    if (s == "home") return VK_HOME;
    if (s == "end") return VK_END;
    if (s == "delete") return VK_DELETE;
    return fallback;
}

static void loadConfig() {
    std::string ini = g_dir + "PetMenu.ini";
    char buf[64] = {};
    GetPrivateProfileStringA("PetMenu", "menu_key", "F4", buf, sizeof(buf), ini.c_str());
    cfgMenuKey       = parseKey(buf, VK_F4);
    cfgBlockKeyboard = GetPrivateProfileIntA("PetMenu", "block_keyboard", 1, ini.c_str()) != 0;
    GetPrivateProfileStringA("PetMenu", "spawn_distance", "2.5", buf, sizeof(buf), ini.c_str());
    cfgSpawnDist     = (float)atof(buf);
    if (cfgSpawnDist < 1.0f || cfgSpawnDist > 15.0f) cfgSpawnDist = 2.5f;
    cfgRide = GetPrivateProfileIntA("PetMenu", "ride_along", 1, ini.c_str()) != 0;
    GetPrivateProfileStringA("PetMenu", "ride_range", "60", buf, sizeof(buf), ini.c_str());
    cfgRideRange = (float)atof(buf);
    if (cfgRideRange < 5.0f || cfgRideRange > 500.0f) cfgRideRange = 60.0f;
    GetPrivateProfileStringA("PetMenu", "ride_height", "-0.2", buf, sizeof(buf), ini.c_str());
    cfgRideZ = (float)atof(buf);
    cfgProtect = GetPrivateProfileIntA("PetMenu", "protect", 1, ini.c_str()) != 0;
    GetPrivateProfileStringA("PetMenu", "protect_damage", "1.0", buf, sizeof(buf), ini.c_str());
    cfgProtectDmg = (float)atof(buf);
    if (cfgProtectDmg < 0.0f || cfgProtectDmg > 10.0f) cfgProtectDmg = 1.0f;
    if (cfgRideZ < -1.5f || cfgRideZ > 1.0f) cfgRideZ = -0.2f;
}

// ----------------------------------------------------------------------------
//  Animal catalog (every dog and cat found in the ped list)
// ----------------------------------------------------------------------------
enum Kind { K_NONE = 0, K_DOG, K_CAT };

struct Breed {
    std::string label;    // shown in the menu
    std::string model;    // game model name
    uint64_t    key;      // 64-bit model key
    Kind        kind;
};
static std::vector<Breed> g_breeds;

static Kind classify(const std::string& name, const std::string& model) {
    // GTA VI mammal models carry their species in the model name: crm_dog_* are dogs and crm_cat_* are cats
    // (crm_cattle_*, crm_pig_*, crm_fox_* ... are other animals). That prefix is exact, so it decides.
    const std::string m = lower(model);
    if (m.compare(0, 4, "crm_") == 0) {
        if (m.compare(0, 8, "crm_dog_") == 0) return K_DOG;
        if (m.compare(0, 8, "crm_cat_") == 0) return K_CAT;
        return K_NONE;
    }
    // Anything else (older a_c_* names, your own pets.txt rows): fall back to the shown name and model words.
    const std::string h = lower(name + " " + model);

    // wild / non-pet animals that happen to share a word with a pet
    static const char* badSub[] = {
        "tiger", "lion", "leopard", "panther", "lynx", "bobcat", "cougar", "puma",
        "jaguar", "cheetah", "ocelot", "wildcat", "wild cat", "catfish", "dogfish",
        "prairie", "hot dog", "hotdog", "wolf", "coyote", "jackal", "hyena", "dingo", "sea "
    };
    for (const char* b : badSub) if (contains(h, b)) return K_NONE;
    if (hasToken(h, "fox")) return K_NONE;            // "foxhound" is a dog, "fox" is not

    static const char* dogSub[] = {
        "dog", "pit bull", "pitbull", "foxhound", "shepherd", "malinois", "collie",
        "boxer", "catahoula", "chihuahua", "doberman", "bulldog", "gloriana",
        "labrador", "retriever", "maltese", "rottweiler", "poodle", "yorkshire",
        "terrier", "husky", "pug"
    };
    for (const char* d : dogSub) if (contains(h, d)) return K_DOG;   // before cats: "catahoula" contains "cat"

    static const char* catSub[] = {
        "tabby", "shorthair", "longhair", "balinese", "bengal", "bombay", "calico",
        "persian", "ragdoll", "russian blue", "kitten", "kitty"
    };
    for (const char* c : catSub) if (contains(h, c)) return K_CAT;
    if (hasToken(h, "cat") || hasToken(h, "cats")) return K_CAT;
    return K_NONE;
}

static bool addBreed(const std::string& label, const std::string& model, uint64_t key, Kind k) {
    if (k == K_NONE || model.empty()) return false;
    if (key == 0) key = modelKeyFromName(model);
    for (const Breed& b : g_breeds) if (b.key == key) return false;   // no duplicates
    g_breeds.push_back({ label.empty() ? model : label, model, key, k });
    return true;
}

static bool readLines(const std::string& path, std::vector<std::string>& out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    std::string cur;
    int c;
    while ((c = fgetc(f)) != EOF) {
        if (c == '\n') { out.push_back(cur); cur.clear(); }
        else if (c != '\r') cur.push_back((char)c);
    }
    if (!cur.empty()) out.push_back(cur);
    fclose(f);
    return true;
}

// Kerosene peds.txt line:  Animals/<Class>/<Habitat>|model name|[0xKEY]|name=Shown Name
static void loadKerosenePeds(const std::string& path) {
    std::vector<std::string> lines;
    if (!readLines(path, lines)) return;
    int seen = 0, added = 0;
    for (const std::string& raw : lines) {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = split(line, '|');
        if (f.size() < 2) continue;
        const std::string cat = lower(trim(f[0]));
        if (cat.compare(0, 7, "animals") != 0) continue;
        std::vector<std::string> seg = split(cat, '/');
        if (seg.size() >= 2 && !contains(seg[1], "mammal")) continue;      // dogs and cats are mammals
        ++seen;
        const std::string model = trim(f[1]);
        std::string name;
        uint64_t key = 0;
        for (size_t i = 2; i < f.size(); ++i) {
            const std::string t = trim(f[i]);
            if (t.compare(0, 5, "name=") == 0) name = trim(t.substr(5));
            else if (t.size() > 2 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X'))
                key = strtoull(t.c_str(), nullptr, 16);
        }
        if (addBreed(name, model, key, classify(name, model))) ++added;
    }
    logf("peds list %s: %d mammal rows, %d dogs/cats added", path.c_str(), seen, added);
}

// Optional user file PetMenu\pets.txt:  dog|Shown Name|model_name_or_0xKEY   (or  cat|...)
static void loadCustom(const std::string& path) {
    std::vector<std::string> lines;
    if (!readLines(path, lines)) return;
    for (const std::string& raw : lines) {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f = split(line, '|');
        if (f.size() < 3) continue;
        const std::string k = lower(trim(f[0])), label = trim(f[1]), m = trim(f[2]);
        Kind kind = k == "dog" ? K_DOG : (k == "cat" ? K_CAT : K_NONE);
        if (m.size() > 2 && m[0] == '0' && (m[1] == 'x' || m[1] == 'X'))
            addBreed(label, label, strtoull(m.c_str(), nullptr, 16), kind);
        else
            addBreed(label, m, 0, kind);
    }
    logf("custom list %s loaded", path.c_str());
}

// Built in so the plugin works on its own: every crm_dog_* / crm_cat_* model in Kerosene's peds.txt
// (GTA VI build 1.0.2.1). Keys are computed from the model names at load.
struct BuiltinPet { const char* kind; const char* label; const char* model; };
static const BuiltinPet kBuiltin[] = {
    {"dog", "American Foxhound (Female)", "crm_dog_foxhoundamerican_f_00"},
    {"dog", "American Foxhound (Male)", "crm_dog_foxhoundamerican_m_00"},
    {"dog", "American Foxhound, Stray", "crm_dog_foxhoundamericanstray_m_00"},
    {"dog", "American Pit Bull Terrier (Female)", "crm_dog_terrierbullpitamerican_f_00"},
    {"dog", "American Pit Bull Terrier (Male)", "crm_dog_terrierbullpitamerican_m_00"},
    {"dog", "American Pit Bull Terrier, Stray", "crm_dog_terrierbullpitamericanstray_m_00"},
    {"dog", "Australian Shepherd", "crm_dog_shepherdaustralian_m_00"},
    {"dog", "Belgian Malinois (Female)", "crm_dog_malinoisbelgian_f_00"},
    {"dog", "Belgian Malinois (Male)", "crm_dog_malinoisbelgian_m_00"},
    {"dog", "Border Collie (Female)", "crm_dog_collieborder_f_00"},
    {"dog", "Border Collie (Male)", "crm_dog_collieborder_m_00"},
    {"dog", "Border Collie, Stray", "crm_dog_collieborderstray_m_00"},
    {"dog", "Boxer (Female)", "crm_dog_boxer_f_00"},
    {"dog", "Boxer (Male)", "crm_dog_boxer_m_00"},
    {"dog", "Boxer, Stray", "crm_dog_boxerstray_m_00"},
    {"dog", "Carolina Dog", "crm_dog_carolina_m_00"},
    {"dog", "Carolina Dog, Stray (Female)", "crm_dog_carolinastray_f_00"},
    {"dog", "Carolina Dog, Stray (Male)", "crm_dog_carolinastray_m_00"},
    {"dog", "Catahoula Cur (Female)", "crm_dog_catahoulacur_f_00"},
    {"dog", "Catahoula Cur (Male)", "crm_dog_catahoulacur_m_00"},
    {"dog", "Catahoula Cur, Stray", "crm_dog_catahoulacurstray_m_00"},
    {"dog", "Chihuahua (Female)", "crm_dog_chihuahua_f_00"},
    {"dog", "Chihuahua (Male)", "crm_dog_chihuahua_m_00"},
    {"dog", "Chihuahua, Stray", "crm_dog_chihuahuastray_m_00"},
    {"dog", "Dachshund", "crm_dog_dachshund_m_00"},
    {"dog", "Doberman Pinscher (Female)", "crm_dog_pinscherdoberman_f_00"},
    {"dog", "Doberman Pinscher (Male)", "crm_dog_pinscherdoberman_m_00"},
    {"dog", "French Bulldog (Female)", "crm_dog_bulldogfrench_f_00"},
    {"dog", "French Bulldog (Male)", "crm_dog_bulldogfrench_m_00"},
    {"dog", "French Bulldog, Stray", "crm_dog_bulldogfrenchstray_m_00"},
    {"dog", "German Shepherd (Female)", "crm_dog_shepherdgerman_f_00"},
    {"dog", "German Shepherd (Male)", "crm_dog_shepherdgerman_m_00"},
    {"dog", "German Shepherd, Stray", "crm_dog_shepherdgermanstray_m_00"},
    {"dog", "Labrador Retriever", "crm_dog_retrieverlabrador_m_00"},
    {"dog", "Labrador Retriever, Stray (Female)", "crm_dog_retrieverlabradorstray_f_00"},
    {"dog", "Labrador Retriever, Stray (Male)", "crm_dog_retrieverlabradorstray_m_00"},
    {"dog", "Maltese (Female)", "crm_dog_maltese_f_00"},
    {"dog", "Maltese (Male)", "crm_dog_maltese_m_00"},
    {"dog", "Rottweiler (Female)", "crm_dog_rottweiler_f_00"},
    {"dog", "Rottweiler (Male)", "crm_dog_rottweiler_m_00"},
    {"dog", "Rottweiler, Stray", "crm_dog_rottweilerstray_m_00"},
    {"dog", "Standard Poodle (Female)", "crm_dog_poodlestandard_f_00"},
    {"dog", "Standard Poodle (Male)", "crm_dog_poodlestandard_m_00"},
    {"dog", "Yorkshire Terrier (Female)", "crm_dog_terrieryorkshire_f_00"},
    {"dog", "Yorkshire Terrier (Male)", "crm_dog_terrieryorkshire_m_00"},
    {"dog", "Yorkshire Terrier, Stray", "crm_dog_terrieryorkshirestray_m_00"},
    {"cat", "American Shorthair Cat", "crm_cat_shorthairamerican_m_00"},
    {"cat", "Domestic Cat", "crm_cat_domestic_m_00"},
    {"cat", "Feral Cat", "crm_cat_feral_m_00"},
};

static void loadBuiltin() {
    for (const BuiltinPet& b : kBuiltin)
        addBreed(b.label, b.model, 0, strcmp(b.kind, "dog") == 0 ? K_DOG : K_CAT);
}

static void loadCatalog() {
    g_breeds.clear();
    loadBuiltin();
    loadCustom(g_dir + "PetMenu\\pets.txt");
    loadKerosenePeds(g_dir + "Kerosene\\peds.txt");
    loadKerosenePeds(g_dir + "PetMenu\\peds.txt");
    std::sort(g_breeds.begin(), g_breeds.end(), [](const Breed& a, const Breed& b) {
        if (a.kind != b.kind) return a.kind < b.kind;
        return lower(a.label) < lower(b.label);
    });
    int dogs = 0, cats = 0;
    for (const Breed& b : g_breeds) (b.kind == K_DOG ? dogs : cats)++;
    logf("catalog: %d dogs, %d cats", dogs, cats);
}

// ----------------------------------------------------------------------------
//  Pets
// ----------------------------------------------------------------------------
enum Mode { M_FREE = 0, M_FOLLOW, M_STAY, M_WANDER, M_FLEE };

struct Pet {
    Ped         ped{};
    std::string name;
    Mode        mode = M_FREE;
    bool        invincible = false;
    bool        frozen = false;
    bool        dead = false;
    DWORD       lastInv = 0;
    DWORD       lastFollow = 0;
    // riding along with you
    Entity      ride{};              // the vehicle it was seated in (so we know to let it out when you get out)
    DWORD       seatSince = 0, lastTry = 0, exitSince = 0;
    int         tries = 0;
    bool        toldNoSeat = false;
    bool        small = false;         // cat or toy breed: a lighter bite
    uint64_t    key = 0;               // model key (to bring it back if it can't be revived in place)
    bool        protect = true;        // fights for you
    bool        hardened = false, engaged = false;
    Ped         target{};
    DWORD       lastHarden = 0, lastCharge = 0, nextBite = 0;
    bool        seatRefused = false;   // the game would not seat this one: it rides attached
    bool        attached = false;      // riding attached to attachedTo
    Entity      attachedTo{};
    int         lastMaxPass = -1;
};
static std::vector<Pet> g_pets;
static int g_spawnCounter = 0;

static const char* kNames[] = {
    "Buddy", "Rex", "Luna", "Milo", "Bella", "Max", "Coco", "Charlie", "Daisy", "Oscar",
    "Lucy", "Teddy", "Ruby", "Bruno", "Nala", "Simba", "Shadow", "Peanut", "Biscuit", "Pepper"
};
static const int kNameCount = (int)(sizeof(kNames) / sizeof(kNames[0]));

static std::string uniqueName(const std::string& base) {
    int n = 1;
    for (;;) {
        std::string cand = n == 1 ? base : base + " " + std::to_string(n);
        bool taken = false;
        for (const Pet& p : g_pets) if (p.name == cand) { taken = true; break; }
        if (!taken) return cand;
        ++n;
    }
}

static void spawnPet(const Breed& b) {
    Ped me = gv::player();
    Vector3 at = gv::offsetOf(me, 0.0f, cfgSpawnDist, 0.0f);
    Ped out{};
    if (!gv::spawn(b.key, at, out)) {
        showNotification("Pet Menu: spawn failed (see PetMenu.log)");
        logf("spawn failed: %s key=%016llX", b.model.c_str(), (unsigned long long)b.key);
        return;
    }
    Pet p;
    p.ped = out;
    p.key = b.key;
    {
        const std::string m = lower(b.model + " " + b.label);
        p.small = b.kind == K_CAT || contains(m, "chihuahua") || contains(m, "maltese") || contains(m, "yorkshireterrier") ||
                  contains(m, "terrieryorkshire");
    }
    p.name = uniqueName(kNames[g_spawnCounter++ % kNameCount]);
    g_pets.push_back(p);
    char msg[128];
    snprintf(msg, sizeof(msg), "Spawned %s the %s", p.name.c_str(), b.label.c_str());
    showNotification(msg);
}

static void applyMode(Pet& p, Mode m) {
    Ped me = gv::player();
    p.mode = m;
    p.lastFollow = GetTickCount();
    if (p.attached || gv::inAnyVehicle(p.ped)) return;   // riding: the mode applies once it is out (see rideStep)
    switch (m) {
    case M_FOLLOW: gv::follow(p.ped, me); break;
    case M_STAY:   gv::stay(p.ped); break;
    case M_WANDER: gv::wander(p.ped); break;
    case M_FLEE:   gv::flee(p.ped, me); break;
    default:       gv::clearTasks(p.ped); break;
    }
}

static void deletePet(size_t i) {
    if (i >= g_pets.size()) return;
    if (gv::exists(g_pets[i].ped)) {
        gv::detach(g_pets[i].ped);
        gv::freeze(g_pets[i].ped, false);
        gv::destroy(g_pets[i].ped);
    }
    g_pets.erase(g_pets.begin() + (ptrdiff_t)i);
}

// ----------------------------------------------------------------------------
//  Protecting you
//  Who counts as an attacker follows Kerosene's bodyguards: anyone fighting you or a pet, anyone who just hurt you or a
//  pet. The pet then charges that ped (the animal charge task) and bites it (damage applied the way Kerosene's animals
//  do), and goes back to what it was doing when the ped is down.
// ----------------------------------------------------------------------------
struct Foe { Ped ped; DWORD seen; };
static std::vector<Foe> g_foes;
static DWORD g_nextScan = 0;

static bool isPetPed(const Ped& e) {
    for (const Pet& p : g_pets) if (p.ped == e) return true;
    return false;
}
static void markFoe(const Ped& e, DWORD now) {
    for (Foe& f : g_foes) if (f.ped == e) { f.seen = now; return; }
    if (g_foes.size() < 16) g_foes.push_back({ e, now });
}
static bool petProtects(const Pet& p) { return cfgProtect && p.protect && !p.dead && !p.frozen && p.mode != M_FLEE; }

static void scanFoes(DWORD now) {
    if (now < g_nextScan) return;
    g_nextScan = now + 300;
    bool any = false;
    for (const Pet& p : g_pets) if (petProtects(p)) any = true;
    if (!any) { g_foes.clear(); return; }

    const Ped me = gv::player();
    std::vector<Ped> hurt;                                        // you, and pets, if the game says someone hurt them
    if (gv::damagedByAnyPed(me)) hurt.push_back(me);
    for (const Pet& p : g_pets) if (!p.dead && gv::damagedByAnyPed(p.ped)) hurt.push_back(p.ped);

    for (const Ped& e : gv::nearby(45.0f, 64)) {
        if (isPetPed(e) || gv::isDown(e)) continue;
        bool attacks = gv::inCombatWith(e, me);
        for (const Pet& p : g_pets) { if (attacks) break; if (!p.dead) attacks = gv::inCombatWith(e, p.ped); }
        for (size_t i = 0; i < hurt.size() && !attacks; ++i) attacks = gv::damagedBy(hurt[i], e);
        if (attacks) markFoe(e, now);
    }
    for (const Ped& h : hurt) gv::clearDamage(h);                 // the flags stay set otherwise

    const Vector3 here = gv::pos(me);
    g_foes.erase(std::remove_if(g_foes.begin(), g_foes.end(), [&](const Foe& f) {
        return !gv::exists(f.ped) || gv::isDown(f.ped) || now - f.seen > 8000 || gv::dist(gv::pos(f.ped), here) > 70.0f;
    }), g_foes.end());
}

static void standDown(Pet& p) {                                    // fight over (or protection off): back to normal
    if (p.hardened) { gv::harden(p.ped, false); p.hardened = false; }
    const bool was = p.engaged;
    p.engaged = false;
    p.target = Ped{};
    if (was && !p.dead && !p.attached && !gv::inAnyVehicle(p.ped)) applyMode(p, p.mode);
}

static void protectPet(Pet& p, const Entity& myVeh, DWORD now) {
    // a pet that is about to ride with you boards first; one on Stay or frozen is not going anywhere, so it stays on guard
    const bool boarding = cfgRide && myVeh.valid() && p.mode != M_STAY && !p.frozen;
    const bool active = petProtects(p) && !boarding && !p.attached && !gv::inAnyVehicle(p.ped);
    if (!active) { if (p.engaged || p.hardened) standDown(p); return; }
    if (!p.hardened || now - p.lastHarden > 2000) {                 // no fear of gunfire; the game resets this now and then
        gv::harden(p.ped, true);
        p.hardened = true;
        p.lastHarden = now;
    }
    const Vector3 pp = gv::pos(p.ped);
    const float range = p.mode == M_STAY ? 10.0f : 40.0f;           // a pet told to stay only guards its own spot
    Ped best{};
    float bd = 1e9f;
    for (const Foe& f : g_foes) {
        if (!gv::exists(f.ped) || gv::isDown(f.ped)) continue;
        const float d = gv::dist(pp, gv::pos(f.ped));
        if (d < range && d < bd) { bd = d; best = f.ped; }
    }
    if (!best.valid()) {
        if (p.engaged) { p.engaged = false; p.target = Ped{}; applyMode(p, p.mode); }
        return;
    }
    if (!p.engaged || !(p.target == best) || now - p.lastCharge > 2500) {
        if (!p.engaged || !(p.target == best)) logf("protect: %s goes for a ped %.1f m away", p.name.c_str(), bd);
        gv::charge(p.ped, best);
        p.target = best;
        p.engaged = true;
        p.lastCharge = now;
    }
    const float reach = p.small ? 1.4f : 2.4f;
    if (bd <= reach && now >= p.nextBite) {
        const int dmg = (std::max)(1, (int)((p.small ? 10 : 45) * cfgProtectDmg + 0.5f));
        gv::bite(p.ped, best, dmg);
        p.nextBite = now + 1200;
    }
}

// ----------------------------------------------------------------------------
//  Reviving
//  First the game's own revive; if the animal is still down after that, it is brought back from its model at the
//  same spot with the same name and settings, and the body is removed.
// ----------------------------------------------------------------------------
static void restoreState(Pet& p) {                                  // after a revive or a respawn: put its settings back
    p.dead = false;
    p.attached = false; p.attachedTo = Entity{}; p.ride = Entity{};
    p.engaged = false; p.hardened = false; p.target = Ped{};
    p.exitSince = 0; p.seatSince = 0; p.tries = 0;
    if (p.invincible) { gv::setInvincible(p.ped, true); p.lastInv = GetTickCount(); }
    if (p.frozen) gv::freeze(p.ped, true);
    if (p.mode != M_FREE) applyMode(p, p.mode);
}

static bool revivePet(Pet& p) {                                     // true if it is up again
    if (!gv::exists(p.ped)) return false;
    if (!gv::isDead(p.ped)) return true;
    const Vector3 at = gv::pos(p.ped);
    if (p.attached) { gv::detach(p.ped); p.attached = false; p.attachedTo = Entity{}; }
    gv::resurrect(p.ped);
    for (int i = 0; i < 20; ++i) {
        gv::heal(p.ped);
        WAIT(0);
        if (!gv::isDead(p.ped)) {
            logf("revive: %s is up (the game's revive worked)", p.name.c_str());
            restoreState(p);
            return true;
        }
    }
    logf("revive: %s stayed down after the game's revive; bringing it back from its model", p.name.c_str());
    if (p.key == 0) return false;
    Ped fresh{};
    Vector3 up = at;
    up.z += 0.3f;
    if (!gv::spawn(p.key, up, fresh)) { logf("revive: spawning a replacement failed"); return false; }
    Ped body = p.ped;
    p.ped = fresh;
    gv::destroy(body);
    restoreState(p);
    return true;
}

static void reviveAndTell(Pet& p) {
    char msg[96];
    if (!gv::isDead(p.ped)) { snprintf(msg, sizeof(msg), "%s isn't down", p.name.c_str()); showNotification(msg); return; }
    if (revivePet(p)) snprintf(msg, sizeof(msg), "%s is back on their paws", p.name.c_str());
    else snprintf(msg, sizeof(msg), "Couldn't revive %s (see PetMenu.log)", p.name.c_str());
    showNotification(msg);
}

// ----------------------------------------------------------------------------
//  All pets at once
// ----------------------------------------------------------------------------
static bool allAlive(bool (*pred)(const Pet&)) {                    // true if every living pet satisfies pred (and there is one)
    bool any = false;
    for (const Pet& p : g_pets) { if (p.dead) continue; any = true; if (!pred(p)) return false; }
    return any;
}
static bool anyDead() { for (const Pet& p : g_pets) if (p.dead) return true; return false; }
static bool anyLiving() { for (const Pet& p : g_pets) if (!p.dead) return true; return false; }

static void allSetMode(Mode m) {
    bool every = true, any = false;
    for (const Pet& p : g_pets) if (!p.dead) { any = true; if (p.mode != m) every = false; }
    if (!any) return;
    for (Pet& p : g_pets) if (!p.dead) applyMode(p, every ? M_FREE : m);       // pressed again with all on: back to idle
}
static void allSetInvincible() {
    const bool on = !allAlive([](const Pet& p) { return p.invincible; });
    for (Pet& p : g_pets) if (!p.dead) { p.invincible = on; gv::setInvincible(p.ped, on); p.lastInv = GetTickCount(); }
}
static void allSetProtect() {
    const bool on = !allAlive([](const Pet& p) { return p.protect; });
    for (Pet& p : g_pets) p.protect = on;
}
static void allFreeze() {
    bool every = !g_pets.empty();
    for (const Pet& p : g_pets) if (!p.frozen) every = false;
    for (Pet& p : g_pets) { p.frozen = !every; gv::freeze(p.ped, p.frozen); }
}
static void allHeal() { for (Pet& p : g_pets) if (!p.dead) gv::heal(p.ped); }
static void allBring() {
    const Ped me = gv::player();
    const int n = (int)g_pets.size();
    for (int i = 0; i < n; ++i) {                                   // in a row in front of you, so they don't stack
        Pet& p = g_pets[i];
        if (p.attached) { gv::detach(p.ped); p.attached = false; p.attachedTo = Entity{}; p.ride = Entity{}; }
        gv::teleport(p.ped, gv::offsetOf(me, ((float)i - (float)(n - 1) * 0.5f) * 0.9f, cfgSpawnDist, 0.0f));
    }
}
static void allRevive() {
    int up = 0, tried = 0;
    for (size_t i = 0; i < g_pets.size(); ++i) {
        if (!gv::isDead(g_pets[i].ped)) continue;
        ++tried;
        if (revivePet(g_pets[i])) ++up;
    }
    char msg[96];
    if (tried == 0) snprintf(msg, sizeof(msg), "No pet is down");
    else snprintf(msg, sizeof(msg), "Revived %d of %d", up, tried);
    showNotification(msg);
}

// Is this pet already riding in `veh`, attached? (and still really attached, in a vehicle that still exists)
static bool attachedRiding(const Pet& p, const Entity& veh) {
    return p.attached && p.attachedTo.valid() && p.attachedTo == veh && gv::exists(veh) && gv::isAttached(p.ped);
}
// How many pets ride attached in `veh` ahead of this one (its place in the cabin).
static int slotOf(const Pet& me, const Entity& veh) {
    int n = 0;
    for (const Pet& o : g_pets) {
        if (&o == &me) break;
        if (o.attached && o.attachedTo == veh) ++n;
    }
    return n;
}
static void getOut(Pet& p, const Ped& me, DWORD now) {      // attached riding ends: down beside you, and carry on
    gv::detach(p.ped);
    gv::teleport(p.ped, gv::offsetOf(me, 1.5f, 0.0f, 0.0f));
    p.attached = false;
    p.attachedTo = Entity{};
    p.ride = Entity{};
    p.exitSince = 0;
    if (p.mode == M_FOLLOW && !p.dead) { gv::follow(p.ped, me); p.lastFollow = now; }
}

// Ride along: in when you get in, out when you get out (Kerosene's bodyguard ride-along, for pets).
static void rideStep(Pet& p, const Entity& myVeh, const Ped& me, DWORD now) {
    // ---- riding attached ----
    if (p.attached) {
        if (!myVeh.valid() || !gv::exists(p.attachedTo)) { getOut(p, me, now); return; }   // you got out (or it's gone)
        if (attachedRiding(p, myVeh)) return;
        gv::detach(p.ped);                                             // you changed vehicle, or the game let go
        p.attached = false;
        p.attachedTo = Entity{};
    }

    const bool inVeh = gv::inAnyVehicle(p.ped);
    const Entity cur = inVeh ? gv::vehicleOf(p.ped) : Entity{};
    const bool wantsRide = cfgRide && myVeh.valid() && !p.dead && !p.frozen && p.mode != M_STAY;

    if (wantsRide) {
        p.exitSince = 0;
        if (cur.valid() && cur == myVeh) { p.seatSince = 0; p.tries = 0; p.ride = myVeh; return; }   // really seated
        if (inVeh && !(cur.valid() && cur == p.ride)) return;           // in some other vehicle: not ours to move
        if (p.seatSince == 0) p.seatSince = now;                        // give it a moment first
        if (now - p.seatSince < 1500 || now - p.lastTry < 1000) return;
        if (p.tries >= 4) {
            if (!p.toldNoSeat) {
                p.toldNoSeat = true;
                char msg[112];
                snprintf(msg, sizeof(msg), "%s couldn't get in (details in PetMenu.log)", p.name.c_str());
                showNotification(msg);
            }
            return;
        }
        if (gv::dist(gv::pos(p.ped), gv::pos(me)) > cfgRideRange) return;
        p.lastTry = now;
        ++p.tries;
        p.lastMaxPass = gv::maxPassengers(myVeh);
        if (p.tries == 1) gv::clearTasks(p.ped);                        // an active follow task can fight a change of place
        if (!p.seatRefused) {                                           // a real seat first, once
            if (gv::seatInto(p.ped, myVeh, true)) { p.ride = myVeh; p.seatSince = 0; p.tries = 0; return; }
            p.seatRefused = true;
            logf("ride: the game won't seat %s; it rides attached inside instead", p.name.c_str());
        }
        if (gv::attachInside(p.ped, myVeh, me, slotOf(p, myVeh), true)) {
            p.attached = true;
            p.attachedTo = myVeh;
            p.ride = myVeh;
            p.seatSince = 0;
            p.tries = 0;
            gv::stay(p.ped);                                            // sit still while carried
            char msg[96];
            snprintf(msg, sizeof(msg), "%s hops in", p.name.c_str());
            showNotification(msg);
        } else if (p.tries >= 4) {
            logf("ride: gave up for this vehicle");
        }
        return;
    }

    // ---- not riding with you (you are on foot, or it is staying, frozen, dead, or the option is off) ----
    p.seatSince = 0;
    p.tries = 0;
    if (!myVeh.valid()) { p.toldNoSeat = false; }
    if (inVeh && p.ride.valid() && cur == p.ride && !myVeh.valid()) {
        // seated for real and you got out: it gets out too; if it is still inside after 4 s, put it beside you
        if (p.exitSince == 0) {
            p.exitSince = now;
            gv::leaveVehicle(p.ped);
        } else if (now - p.exitSince > 4000) {
            gv::teleport(p.ped, gv::offsetOf(me, 1.5f, 0.0f, 0.0f));
            p.exitSince = 0;
        }
    } else if (!inVeh && p.ride.valid()) {
        // it is out: carry on with what it was doing
        p.ride = Entity{};
        p.exitSince = 0;
        if (p.mode == M_FOLLOW && !p.dead) { gv::follow(p.ped, me); p.lastFollow = now; }
    }
}

// per-frame upkeep: drop vanished pets, keep invincibility on, keep followers following, ride along
static void tickPets() {
    const DWORD now = GetTickCount();
    Ped me = gv::player();
    const Entity myVeh = g_pets.empty() ? Entity{} : gv::vehicleOf(me);
    scanFoes(now);
    for (size_t i = 0; i < g_pets.size();) {
        Pet& p = g_pets[i];
        if (!gv::exists(p.ped)) {
            char msg[96];
            snprintf(msg, sizeof(msg), "%s is gone", p.name.c_str());
            showNotification(msg);
            g_pets.erase(g_pets.begin() + (ptrdiff_t)i);
            continue;
        }
        p.dead = gv::isDead(p.ped);
        if (!p.dead) {
            if (p.invincible && now - p.lastInv > 500) {
                gv::setInvincible(p.ped, true);          // the game's own scripts can clear it
                p.lastInv = now;
            }
        }
        rideStep(p, myVeh, me, now);
        protectPet(p, myVeh, now);
        if (!p.dead && p.mode == M_FOLLOW && now - p.lastFollow > 2500 && !p.attached && !p.engaged && !gv::inAnyVehicle(p.ped)) {
            p.lastFollow = now;
            if (gv::dist(gv::pos(p.ped), gv::pos(me)) > 6.0f) gv::follow(p.ped, me);
        }
        ++i;
    }
}

// ----------------------------------------------------------------------------
//  Input (keyboard handler -> queue, consumed in the script fiber)
// ----------------------------------------------------------------------------
enum Act { A_NONE = 0, A_TOGGLE, A_UP, A_DOWN, A_LEFT, A_RIGHT, A_SELECT, A_BACK };

static CRITICAL_SECTION g_cs;
static bool g_csReady = false;
static std::vector<int> g_queue;

static void pushAct(int a) {
    if (!g_csReady) return;
    EnterCriticalSection(&g_cs);
    if (g_queue.size() < 64) g_queue.push_back(a);
    LeaveCriticalSection(&g_cs);
}
static int popAct() {
    int a = A_NONE;
    EnterCriticalSection(&g_cs);
    if (!g_queue.empty()) { a = g_queue.front(); g_queue.erase(g_queue.begin()); }
    LeaveCriticalSection(&g_cs);
    return a;
}

static bool g_open = false;   // menu visible (only touched from the script fiber)

static void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL wasDownBefore, BOOL isUpNow) {
    if (isUpNow) return;
    if ((int)key == cfgMenuKey) { if (!wasDownBefore) pushAct(A_TOGGLE); return; }
    switch (key) {
    case VK_UP:    case VK_NUMPAD8: pushAct(A_UP);    break;     // repeats allowed
    case VK_DOWN:  case VK_NUMPAD2: pushAct(A_DOWN);  break;
    case VK_LEFT:  case VK_NUMPAD4: if (!wasDownBefore) pushAct(A_LEFT);  break;
    case VK_RIGHT: case VK_NUMPAD6: if (!wasDownBefore) pushAct(A_RIGHT); break;
    case VK_RETURN: case VK_NUMPAD5: if (!wasDownBefore) pushAct(A_SELECT); break;
    case VK_BACK:  case VK_NUMPAD0: if (!wasDownBefore) pushAct(A_BACK);   break;
    default: break;
    }
}

// ----------------------------------------------------------------------------
//  Menu model
// ----------------------------------------------------------------------------
enum Page { P_MAIN = 0, P_ANIMALS, P_DOGS, P_CATS, P_PETS, P_ACTIONS, P_ALL, P_COUNT };

struct Row {
    std::string label;
    std::string value;
    bool        enabled = true;
};

static Page g_page = P_MAIN;
static int  g_sel[P_COUNT] = {};
static int  g_actPet = -1;          // pet being managed on P_ACTIONS
static int  g_hoverPet = -1;        // pet whose arrow is drawn
static bool g_hoverAll = false;     // "All Pets" highlighted: every pet gets an arrow

// action ids on P_ACTIONS
enum { AC_FOLLOW = 0, AC_STAY, AC_WANDER, AC_FLEE, AC_PROTECT, AC_INVINC, AC_HEAL, AC_REVIVE, AC_BRING, AC_GOTO,
       AC_FREEZE, AC_RENAME, AC_DELETE, AC_COUNT };
// action ids on P_ALL (every spawned pet at once)
enum { AL_FOLLOW = 0, AL_STAY, AL_WANDER, AL_FLEE, AL_PROTECT, AL_INVINC, AL_HEAL, AL_REVIVE, AL_BRING, AL_FREEZE,
       AL_DELETE, AL_COUNT };

static const char* modeName(Mode m) {
    switch (m) {
    case M_FOLLOW: return "Following";
    case M_STAY:   return "Staying";
    case M_WANDER: return "Wandering";
    case M_FLEE:   return "Fleeing";
    default:       return "Idle";
    }
}

static std::vector<const Breed*> breedsOf(Kind k) {
    std::vector<const Breed*> v;
    for (const Breed& b : g_breeds) if (b.kind == k) v.push_back(&b);
    return v;
}

static std::vector<Row> buildRows() {
    std::vector<Row> r;
    char tmp[96];
    switch (g_page) {
    case P_MAIN:
        snprintf(tmp, sizeof(tmp), "%d", (int)g_pets.size());
        r.push_back({ "Animals", ">", true });
        r.push_back({ "Spawned Pets", tmp, true });
        r.push_back({ "Delete All Pets", "", !g_pets.empty() });
        r.push_back({ "Pets Ride With You", cfgRide ? "ON" : "OFF", true });
        r.push_back({ "Pets Protect You", cfgProtect ? "ON" : "OFF", true });
        break;
    case P_ANIMALS: {
        snprintf(tmp, sizeof(tmp), "%d", (int)breedsOf(K_DOG).size());
        r.push_back({ "Dogs", tmp, true });
        snprintf(tmp, sizeof(tmp), "%d", (int)breedsOf(K_CAT).size());
        r.push_back({ "Cats", tmp, true });
        break;
    }
    case P_DOGS:
    case P_CATS: {
        auto v = breedsOf(g_page == P_DOGS ? K_DOG : K_CAT);
        for (const Breed* b : v) r.push_back({ b->label, "", true });
        if (r.empty()) r.push_back({ "(none found - see PetMenu.log)", "", false });
        break;
    }
    case P_PETS:
        if (!g_pets.empty()) {
            snprintf(tmp, sizeof(tmp), "%d", (int)g_pets.size());
            r.push_back({ "All Pets", tmp, true });
        }
        for (const Pet& p : g_pets) {
            if (p.dead) snprintf(tmp, sizeof(tmp), "DEAD");
            else snprintf(tmp, sizeof(tmp), "%d/%d", gv::health(p.ped), gv::maxHealth(p.ped));
            r.push_back({ p.name, tmp, true });
        }
        if (r.empty()) r.push_back({ "(no pets spawned)", "", false });
        break;
    case P_ACTIONS: {
        if (g_actPet < 0 || g_actPet >= (int)g_pets.size()) break;
        const Pet& p = g_pets[g_actPet];
        r.resize(AC_COUNT);
        r[AC_FOLLOW]  = { "Follow",  p.mode == M_FOLLOW ? "ON" : "", !p.dead };
        r[AC_STAY]    = { "Stay",    p.mode == M_STAY   ? "ON" : "", !p.dead };
        r[AC_WANDER]  = { "Wander",  p.mode == M_WANDER ? "ON" : "", !p.dead };
        r[AC_FLEE]    = { "Flee",    p.mode == M_FLEE   ? "ON" : "", !p.dead };
        r[AC_PROTECT] = { "Protect Me", p.protect ? "ON" : "OFF", !p.dead };
        r[AC_INVINC]  = { "Invincibility", p.invincible ? "ON" : "OFF", !p.dead };
        r[AC_HEAL]    = { "Heal", "", !p.dead };
        r[AC_REVIVE]  = { "Revive", p.dead ? "DEAD" : "", p.dead };
        r[AC_BRING]   = { "Bring to Me", "", true };
        r[AC_GOTO]    = { "Teleport to Pet", "", true };
        r[AC_FREEZE]  = { "Freeze in Place", p.frozen ? "ON" : "OFF", true };
        r[AC_RENAME]  = { "Rename", p.name, true };
        r[AC_DELETE]  = { "Delete", "", true };
        break;
    }
    case P_ALL: {
        const bool live = anyLiving(), down = anyDead();
        r.resize(AL_COUNT);
        r[AL_FOLLOW]  = { "Follow",  allAlive([](const Pet& p) { return p.mode == M_FOLLOW; }) ? "ON" : "", live };
        r[AL_STAY]    = { "Stay",    allAlive([](const Pet& p) { return p.mode == M_STAY; })   ? "ON" : "", live };
        r[AL_WANDER]  = { "Wander",  allAlive([](const Pet& p) { return p.mode == M_WANDER; }) ? "ON" : "", live };
        r[AL_FLEE]    = { "Flee",    allAlive([](const Pet& p) { return p.mode == M_FLEE; })   ? "ON" : "", live };
        r[AL_PROTECT] = { "Protect Me", allAlive([](const Pet& p) { return p.protect; }) ? "ON" : "OFF", live };
        r[AL_INVINC]  = { "Invincibility", allAlive([](const Pet& p) { return p.invincible; }) ? "ON" : "OFF", live };
        r[AL_HEAL]    = { "Heal All", "", live };
        int nd = 0;
        for (const Pet& p : g_pets) if (p.dead) ++nd;
        snprintf(tmp, sizeof(tmp), "%d down", nd);
        r[AL_REVIVE]  = { "Revive All", down ? tmp : "", down };
        r[AL_BRING]   = { "Bring All to Me", "", !g_pets.empty() };
        bool allFrozen = !g_pets.empty();
        for (const Pet& p : g_pets) if (!p.frozen) allFrozen = false;
        r[AL_FREEZE]  = { "Freeze All", allFrozen ? "ON" : "OFF", !g_pets.empty() };
        r[AL_DELETE]  = { "Delete All", "", !g_pets.empty() };
        break;
    }
    default: break;
    }
    return r;
}

static const char* pageTitle() {
    switch (g_page) {
    case P_MAIN:    return "PET MENU";
    case P_ANIMALS: return "ANIMALS";
    case P_DOGS:    return "DOGS";
    case P_CATS:    return "CATS";
    case P_PETS:    return "SPAWNED PETS";
    case P_ACTIONS: return (g_actPet >= 0 && g_actPet < (int)g_pets.size()) ? g_pets[g_actPet].name.c_str() : "PET";
    case P_ALL:     return "ALL PETS";
    default:        return "";
    }
}

static Page parentOf(Page p) {
    switch (p) {
    case P_DOGS: case P_CATS: return P_ANIMALS;
    case P_ACTIONS: case P_ALL: return P_PETS;
    default:                  return P_MAIN;
    }
}

static void goTo(Page p) { g_page = p; if (g_sel[p] < 0) g_sel[p] = 0; }

static void renamePet(Pet& p, int dir) {
    int idx = -1;
    for (int i = 0; i < kNameCount; ++i) {
        if (p.name == kNames[i] || p.name.compare(0, strlen(kNames[i]), kNames[i]) == 0) { idx = i; break; }
    }
    idx = ((idx < 0 ? 0 : idx) + dir + kNameCount) % kNameCount;
    p.name.clear();                                   // so uniqueName doesn't collide with itself
    p.name = uniqueName(kNames[idx]);
}

static void activate(int idx) {
    switch (g_page) {
    case P_MAIN:
        if (idx == 0) goTo(P_ANIMALS);
        else if (idx == 1) goTo(P_PETS);
        else if (idx == 2) {
            while (!g_pets.empty()) deletePet(g_pets.size() - 1);
            showNotification("All pets deleted");
        } else if (idx == 3) {
            cfgRide = !cfgRide;
            showNotification(cfgRide ? "Pets will ride in your vehicle" : "Pets will stay out of your vehicle");
        } else if (idx == 4) {
            cfgProtect = !cfgProtect;
            showNotification(cfgProtect ? "Pets will protect you" : "Pets will stay out of fights");
        }
        break;
    case P_ANIMALS:
        goTo(idx == 0 ? P_DOGS : P_CATS);
        break;
    case P_DOGS:
    case P_CATS: {
        auto v = breedsOf(g_page == P_DOGS ? K_DOG : K_CAT);
        if (idx >= 0 && idx < (int)v.size()) spawnPet(*v[idx]);
        break;
    }
    case P_PETS:
        if (g_pets.empty()) break;
        if (idx == 0) { g_sel[P_ALL] = 0; goTo(P_ALL); }                   // row 0 is "All Pets"
        else if (idx - 1 < (int)g_pets.size()) { g_actPet = idx - 1; g_sel[P_ACTIONS] = 0; goTo(P_ACTIONS); }
        break;
    case P_ALL:
        switch (idx) {
        case AL_FOLLOW:  allSetMode(M_FOLLOW); break;
        case AL_STAY:    allSetMode(M_STAY);   break;
        case AL_WANDER:  allSetMode(M_WANDER); break;
        case AL_FLEE:    allSetMode(M_FLEE);   break;
        case AL_PROTECT: allSetProtect();      break;
        case AL_INVINC:  allSetInvincible();   break;
        case AL_HEAL:    allHeal(); showNotification("Healed all pets"); break;
        case AL_REVIVE:  allRevive();          break;
        case AL_BRING:   allBring();           break;
        case AL_FREEZE:  allFreeze();          break;
        case AL_DELETE:
            while (!g_pets.empty()) deletePet(g_pets.size() - 1);
            g_actPet = -1;
            showNotification("All pets deleted");
            g_sel[P_PETS] = 0;
            goTo(P_PETS);
            break;
        default: break;
        }
        break;
    case P_ACTIONS: {
        if (g_actPet < 0 || g_actPet >= (int)g_pets.size()) { goTo(P_PETS); break; }
        Pet& p = g_pets[g_actPet];
        switch (idx) {
        case AC_FOLLOW: applyMode(p, p.mode == M_FOLLOW ? M_FREE : M_FOLLOW); break;
        case AC_STAY:   applyMode(p, p.mode == M_STAY   ? M_FREE : M_STAY);   break;
        case AC_WANDER: applyMode(p, p.mode == M_WANDER ? M_FREE : M_WANDER); break;
        case AC_FLEE:   applyMode(p, p.mode == M_FLEE   ? M_FREE : M_FLEE);   break;
        case AC_PROTECT: p.protect = !p.protect; break;
        case AC_REVIVE:  reviveAndTell(p); break;
        case AC_INVINC:
            p.invincible = !p.invincible;
            gv::setInvincible(p.ped, p.invincible);
            p.lastInv = GetTickCount();
            break;
        case AC_HEAL:
            gv::heal(p.ped);
            showNotification("Healed");
            break;
        case AC_BRING:
            if (p.attached) { gv::detach(p.ped); p.attached = false; p.attachedTo = Entity{}; p.ride = Entity{}; }
            gv::teleport(p.ped, gv::offsetOf(gv::player(), 0.0f, cfgSpawnDist, 0.0f));
            break;
        case AC_GOTO: {
            Vector3 v = gv::pos(p.ped);
            v.x += 1.5f;
            gv::teleport(gv::player(), v);
            break;
        }
        case AC_FREEZE:
            p.frozen = !p.frozen;
            gv::freeze(p.ped, p.frozen);
            break;
        case AC_RENAME: renamePet(p, +1); break;
        case AC_DELETE: {
            char msg[96];
            snprintf(msg, sizeof(msg), "%s deleted", p.name.c_str());
            deletePet((size_t)g_actPet);
            g_actPet = -1;
            showNotification(msg);
            goTo(P_PETS);
            if (g_sel[P_PETS] > (int)g_pets.size()) g_sel[P_PETS] = (std::max)(0, (int)g_pets.size());   // row 0 is "All Pets"
            break;
        }
        default: break;
        }
        break;
    }
    default: break;
    }
}

static void processInput() {
    int a;
    while ((a = popAct()) != A_NONE) {
        if (a == A_TOGGLE) { g_open = !g_open; if (g_open) { g_page = P_MAIN; } continue; }
        if (!g_open) continue;

        std::vector<Row> rows = buildRows();
        int& sel = g_sel[g_page];
        const int n = (int)rows.size();
        if (n > 0) sel = (std::max)(0, (std::min)(sel, n - 1));

        switch (a) {
        case A_UP:   if (n > 0) sel = (sel + n - 1) % n; break;
        case A_DOWN: if (n > 0) sel = (sel + 1) % n;     break;
        case A_SELECT:
            if (n > 0 && rows[sel].enabled) activate(sel);
            break;
        case A_RIGHT:
            if (g_page == P_ACTIONS && sel == AC_RENAME && g_actPet >= 0 && g_actPet < (int)g_pets.size()) {
                renamePet(g_pets[g_actPet], +1);
            } else if (n > 0 && rows[sel].enabled &&
                       ((g_page == P_MAIN && sel <= 1) || g_page == P_ANIMALS || g_page == P_PETS)) {
                activate(sel);                       // Right only walks into sub-menus, never runs an action
            }
            break;
        case A_LEFT:
            if (g_page == P_ACTIONS && sel == AC_RENAME && g_actPet >= 0 && g_actPet < (int)g_pets.size()) {
                renamePet(g_pets[g_actPet], -1);
                break;
            }
            [[fallthrough]];
        case A_BACK:
            if (g_page == P_MAIN) g_open = false;
            else goTo(parentOf(g_page));
            break;
        default: break;
        }
    }

    // which pet gets the 3D arrow (row 0 of the list, "All Pets", and the All page, give every pet one)
    g_hoverPet = -1;
    g_hoverAll = false;
    if (g_open) {
        if (g_page == P_PETS && !g_pets.empty()) {
            const int sel = (std::max)(0, (std::min)(g_sel[P_PETS], (int)g_pets.size()));
            if (sel == 0) g_hoverAll = true;
            else g_hoverPet = sel - 1;
        } else if (g_page == P_ALL && !g_pets.empty()) {
            g_hoverAll = true;
        } else if (g_page == P_ACTIONS && g_actPet >= 0 && g_actPet < (int)g_pets.size()) {
            g_hoverPet = g_actPet;
        }
    }
}

// ----------------------------------------------------------------------------
//  Drawing (ViceHook overlay: coordinates 0..1, colours 0xRRGGBBAA)
// ----------------------------------------------------------------------------
static float aspect() {                       // window width / height
    HWND w = GetForegroundWindow();
    RECT r{};
    if (w && GetClientRect(w, &r) && r.bottom > 0 && r.right > 0) return (float)r.right / (float)r.bottom;
    return 16.0f / 9.0f;
}

static void drawMenu() {
    const float x = 0.03f, y = 0.14f, w = 0.27f;
    const float rowH = 0.032f, titleH = 0.045f;
    const int   maxVisible = 12;

    std::vector<Row> rows = buildRows();
    const int n = (int)rows.size();
    int& sel = g_sel[g_page];
    if (n > 0) sel = (std::max)(0, (std::min)(sel, n - 1));

    int first = 0;
    if (n > maxVisible) first = (std::max)(0, (std::min)(sel - maxVisible / 2, n - maxVisible));
    const int shown = (std::min)(n, maxVisible);

    const float bodyH = (std::max)(shown, 1) * rowH + 0.012f;
    drawRect(x, y - 0.03f, w, 0.03f, 0x101418F0);                  // credit strip above the title bar
    drawText("made by dons", x + w * 0.5f, y - 0.0235f, 0.016f, 0xFFFFFFFF, 1);
    drawRect(x, y, w, titleH, 0xC2185BF0);                         // title bar
    drawText(pageTitle(), x + w * 0.5f, y + 0.011f, 0.022f, 0xFFFFFFFF, 1);
    drawRect(x, y + titleH, w, bodyH, 0x101418E6);                 // body

    for (int i = 0; i < shown; ++i) {
        const int idx = first + i;
        const float ry = y + titleH + 0.006f + i * rowH;
        const bool hot = idx == sel;
        if (hot) drawRect(x + 0.004f, ry, w - 0.008f, rowH - 0.002f, 0xC2185BC8);
        const uint32_t col = rows[idx].enabled ? 0xFFFFFFFF : 0x888888FF;
        drawText(rows[idx].label.c_str(), x + 0.012f, ry + 0.006f, 0.018f, col, 0);
        if (!rows[idx].value.empty())
            drawText(rows[idx].value.c_str(), x + w - 0.07f, ry + 0.006f, 0.018f,
                     rows[idx].value == "ON" ? 0x7CFC00FF : (rows[idx].value == "OFF" ? 0xFF6B6BFF : 0xDDDDDDFF), 0);
    }

    // footer
    const float fy = y + titleH + bodyH;
    drawRect(x, fy, w, 0.03f, 0x101418E6);
    char foot[96];
    if (n > maxVisible) snprintf(foot, sizeof(foot), "%d/%d   Up/Down  Enter  Back", (sel + 1), n);
    else snprintf(foot, sizeof(foot), "Up/Down   Enter   Backspace");
    drawText(foot, x + w * 0.5f, fy + 0.007f, 0.014f, 0xAAAAAAFF, 1);
}

static uint32_t healthColor(float f) {
    if (f > 0.6f) return 0x4CD964FF;
    if (f > 0.3f) return 0xFFCC00FF;
    return 0xFF3B30FF;
}

static void drawPetArrow(const Pet& p) {
    const Vector3 pp = gv::pos(p.ped);
    const int hp = gv::health(p.ped), mx = gv::maxHealth(p.ped);
    const float frac = p.dead ? 0.0f : (std::max)(0.0f, (std::min)(1.0f, (float)hp / (float)mx));
    const float meters = gv::dist(pp, gv::pos(gv::player()));

    char line1[96], line2[64];
    snprintf(line1, sizeof(line1), "%s", p.name.c_str());
    if (p.dead) snprintf(line2, sizeof(line2), "DEAD");
    else        snprintf(line2, sizeof(line2), "HP %d / %d", hp, mx);

    float sx, sy;
    Vector3 head = pp; head.z += 0.9f;                       // above the head of a dog or cat
    if (!gv::worldToScreen(head, sx, sy) || sx < 0.02f || sx > 0.98f || sy < 0.05f || sy > 0.95f) {
        // off screen: pinned label at the top so the player still sees whose stats these are
        const float w = 0.26f, x = 0.5f - w * 0.5f, y = 0.03f;
        drawRect(x, y, w, 0.075f, 0x101418E6);
        drawText(line1, 0.5f, y + 0.006f, 0.02f, 0xFFFFFFFF, 1);
        drawText(line2, 0.5f, y + 0.032f, 0.016f, 0xDDDDDDFF, 1);
        char far_[64];
        snprintf(far_, sizeof(far_), "%.0f m - off screen", meters);
        drawText(far_, 0.5f, y + 0.052f, 0.013f, 0xAAAAAAFF, 1);
        return;
    }

    const float asp = aspect();
    const float bob = sinf((float)GetTickCount() * 0.006f) * 0.006f;     // gentle bounce
    const float tipY = sy - 0.012f + bob;                                // arrow tip, just above the head
    const float ah = 0.045f;                                             // arrow head height (screen)
    const float aw = ah / asp * 1.1f;                                    // arrow head width (keeps it square)
    const float shaftW = aw * 0.36f, shaftH = 0.03f;
    const uint32_t col = 0xFF4081FF;

    // arrow head: a downward triangle drawn as stacked strips
    const int strips = 12;
    for (int i = 0; i < strips; ++i) {
        const float t = (float)i / (float)strips;                        // 0 = top (wide) ... 1 = tip
        const float wi = aw * (1.0f - t);
        drawRect(sx - wi * 0.5f, tipY - ah + t * ah, wi, ah / strips + 0.0008f, col);
    }
    // shaft above the head
    drawRect(sx - shaftW * 0.5f, tipY - ah - shaftH, shaftW, shaftH + 0.001f, col);

    // label panel above the arrow
    const float pw = 0.15f, ph = 0.066f;
    const float px = sx - pw * 0.5f, py = tipY - ah - shaftH - ph - 0.004f;
    drawRect(px, py, pw, ph, 0x101418EA);
    drawRect(px, py, pw, 0.004f, col);
    drawText(line1, sx, py + 0.008f, 0.02f, 0xFFFFFFFF, 1);
    drawRect(px + 0.01f, py + 0.036f, pw - 0.02f, 0.008f, 0x333A40FF);                   // bar background
    drawRect(px + 0.01f, py + 0.036f, (pw - 0.02f) * frac, 0.008f, healthColor(frac));   // bar fill
    drawText(line2, sx, py + 0.047f, 0.014f, 0xDDDDDDFF, 1);
}

static void drawAll() {
    if (!g_open) return;
    drawMenu();
    if (g_hoverAll) { for (const Pet& p : g_pets) if (gv::exists(p.ped)) drawPetArrow(p); }
    else if (g_hoverPet >= 0 && g_hoverPet < (int)g_pets.size()) drawPetArrow(g_pets[g_hoverPet]);
}

// ----------------------------------------------------------------------------
//  Script entry
// ----------------------------------------------------------------------------
static void scriptMain() {
    loadConfig();
    loadCatalog();
    {
        char msg[128];
        int d = 0, c = 0;
        for (const Breed& b : g_breeds) (b.kind == K_DOG ? d : c)++;
        if (g_breeds.empty())
            snprintf(msg, sizeof(msg), "Pet Menu: no dogs/cats found - see PetMenu.log");
        else
            snprintf(msg, sizeof(msg), "Pet Menu ready: %d dogs, %d cats (press key to open)", d, c);
        showNotification(msg);
    }

    for (;;) {
        processInput();
        tickPets();
        if (g_open) {
            blockGameInput(VH_BLOCK_PAD_NAV | (cfgBlockKeyboard ? VH_BLOCK_KEYBOARD : 0));
            drawAll();
        }
        WAIT(0);
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        char path[MAX_PATH] = {};
        GetModuleFileNameA(module, path, MAX_PATH);
        g_dir = path;
        size_t slash = g_dir.find_last_of("\\/");
        g_dir = slash == std::string::npos ? std::string() : g_dir.substr(0, slash + 1);
        InitializeCriticalSection(&g_cs);
        g_csReady = true;
        scriptRegister(module, scriptMain);
        keyboardHandlerRegister(onKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        keyboardHandlerUnregister(onKey);
        scriptUnregister(module);
        g_csReady = false;
        DeleteCriticalSection(&g_cs);
    }
    return TRUE;
}
