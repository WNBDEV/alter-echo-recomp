/*
 * Survival mode -- an extra, not part of the original game.
 *
 * The main menu has a Survival entry. It starts a run: Nevin with every
 * upgrade, on no save, in the arena of the first Paavo Echo fight (L05_A3),
 * against waves of enemies until he dies. Every enemy in the game turns up:
 * the first nine waves bring in the ordinary ones, the elites follow, and
 * from wave 10 every fifth wave has a boss. Then the run is over and the
 * game goes back to the main menu. Nothing is saved.
 *
 * A level file only has the enemies its own story needs, and L05_A3 has
 * three. tools/make_survival_level.py makes a copy with all of them from the
 * player's own files, TDATA/Survival.clf in the game folder; during a run
 * the level loader (sub_000A75D0) is given that path instead. Without the
 * file the waves use what L05_A3 has.
 *
 * What the game keeps, read off default.xbe and the level scripts:
 *
 *   0x52F4C4   the spawners ("matcens"), 0x2DC bytes each, the handle at +4
 *              (the index is handle & [0x541454]): +0x10 how many it has
 *              spawned since its limits were reset, +0x22C how many of those
 *              are alive, +0x248 the type of object it makes, +0x270 how many
 *              it makes before it stops, +0x280 flags (1 on). It has one
 *              enemy alive at a time and makes the next when that one dies
 *   0x1E94EC   the objects, 0x30C bytes each, the handle at +4 (the index is
 *              handle & [0x21929C]): +0xB8 hit points, +0xBC the most
 *   0x546F38   the 50 upgrade slots (see new_game_plus.c); the bytes at
 *              0x546F28 and 0x547000 turn the gun and stealth forms on
 *
 * Starting a run does what Start Game does (sub_000B56B0), with the arena
 * as the area to load: the same path the game's own level warp takes.
 *
 * The arena's level script would play the story, so during a run it gets
 * only its handle bookkeeping (event 0x202). Survival does the rest through
 * the engine's script functions: it moves Nevin to the arena, tells the
 * spawners what to make and runs the waves. (The bridge to the arena, which
 * the story blows up, is not in the made level file.) The bosses stand still
 * until told what to do. A Paavo Echo is told once to fight; Gherran, whom
 * the story's level leads step by step, is given one attack after another
 * here (gherran()).
 *
 * The menu entry is the cut "Secrets" entry (code 3, string 0x51F3), which
 * only played the menu sound, with its text replaced. The run's own text
 * ("Wave" and so on) is added to the game's string table under new IDs.
 *
 * For testing: RECOMP_SURVIVAL_WAVE=n starts a run at wave n.
 */
#include <xbox/xboxrecomp.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "survival.h"

extern RECOMP_TLS uint32_t g_eax, g_ecx, g_esp;
extern int guest_vmem_allocate(uint32_t *base, uint32_t *size,
                               uint32_t alloc_type, uint32_t protect,
                               uint32_t *status);

#define GBYTES(va) ((uint8_t *)((uintptr_t)(uint32_t)(va) + (uintptr_t)xbox_GetMemoryOffset()))
#define G32(va)  (*(uint32_t *)GBYTES(va))
#define G8(va)   (*GBYTES(va))
#define GF(va)   (*(float *)GBYTES(va))

#define MENUS       0x1E7BD0u   /* menu manager: menu n at [+0x1718 + 4n] */
#define MENU_SWITCH 0x1E7B20u   /* this for sub_00017850 (go to menu n) */
#define MENU_INPUT  0x1E7BE4u   /* byte: the front end takes input */
#define PAD         0x1E94C4u   /* this for sub_0002DD00 (A pressed) */
#define STRINGS     0x46BDBCu   /* sorted {id, text} pairs ... */
#define NSTRINGS    0x46BDB8u   /* ... and how many */
#define MAIN_MENU   12
#define LOADING     0x1A        /* the menu that loads an area */
#define LEAVE_AREA  0x23        /* unloads it, then the main menu (pause menu's Quit) */
#define CODE_SURV   3           /* the cut "Secrets" entry */
#define CODE_NGP    4           /* New Game+ (new_game_plus.c) */
#define CODE_LOAD   1
#define STR_SECRETS 0x51F3u
#define STR_SPACE   0x5C15u

#define CAMPAIGN    0x2500A8u   /* this for the new-game reset and armour */
#define SLOTS       0x546F38u
#define NSLOTS      50
#define GUN_FORM    0x546F28u
#define STEALTH     0x547000u
#define SWORD       0x250150u
#define FORM_GUN    1           /* SA_Morph_AddPlayerMorphForm */
#define FORM_STEALTH 2
#define PLAYER      0x2500A0u   /* Nevin's object */
#define OBJECTS     0x1E94ECu
#define OBJECT_MASK 0x21929Cu
#define OBJECT_SIZE 0x30Cu
#define NOBJECTS    250
#define OBJ_HANDLE  0x04
#define OBJ_HP      0xB8
#define OBJ_MAXHP   0xBC
#define CUTSCENE    0x1E4A7Cu   /* non-zero while a cutscene runs */

#define MATCENS     0x52F4C4u
#define MATCEN_MASK 0x541454u
#define MATCEN_SIZE 0x2DCu
#define M_HANDLE    0x04
#define M_SPAWNED   0x10
#define M_ALIVE     0x22C
#define M_TYPE      0x248
#define M_LIMIT     0x270

#define EV_REMAP    0x202       /* level scripts: a handle they keep has changed */
#define EV_HANDLED  0x100       /* what they return for an event they took */

/* Guest memory for the run: text the game reads, and the string table with
 * the run's strings added. */
#define PAGE        0x756B0000u /* above New Game+'s page */
#define PAGE_SIZE   0x10000u
#define P_LABEL     0x000       /* L"Survival" */
#define P_TEXT      0x040       /* the run's strings, 0x40 bytes each */
#define P_HANDLE    0x200       /* screen text handle, as it is made */
#define P_VECTOR    0x210       /* a position the engine returns */
#define P_NAMES     0x400       /* names passed to the engine, 0x20 each */
#define P_TABLE     0x1000      /* the string table */

#define FPS         60          /* the frame hook runs once a frame */

#define NONE        0xFFFFFFFFu /* what the engine returns for no handle */

#define AREA        "L05_A3"
#define AREA_FILE   "l05_a3.clf"
/* From ODB Data\ODB MEDIA\clf, which the engine puts before a .clf's name. */
#define FULL_FILE   "..\\..\\..\\TDATA\\Survival.clf"
#define SPOT        "CenterOfArena"
#define FALL_Y      1300.0f     /* the arena's floor is at 1553 */
#define FAR_OUT     700.0f      /* from the middle; the edge is at 400 */

/* The arena's spawners: four on the ground, then where the story has its
 * gun drone and gun pods. Any of them can make anything. */
#define NSPAWNERS   8
static const char *const SPAWNERS[NSPAWNERS] = {
    "matcen_BossFodder1", "matcen_BossFodder2", "matcen_BossFodder3",
    "matcen_BossFodder4", "matcen_BossGun1", "matcen_BossGunpod1",
    "matcen_BossGunpod2", "matcen_BossGunpod3",
};

/* Every enemy, by the object type a spawner makes. All but the last column's
 * three come from the made level file: tools/make_survival_level.py has the
 * same list. */
enum {
    PLASTID, GUN, GRENADE, LASER, ARMADILLO, DEFLECTOR, STONE, MULTI, MIMIC,
    POD,
    PLASTID_E, GUN_E, GRENADE_E, LASER_E, ARMADILLO_E, DEFLECTOR_E, STONE_E,
    ECHO, GHERRAN, NTYPES
};
static const struct {
    uint32_t type;
    int cost;                   /* of a wave's budget, once they are drawn */
    int most;                   /* in one such wave */
    int in_arena;               /* L05_A3 has it itself */
} ENEMIES[NTYPES] = {
    [PLASTID]     = { 0x60F1, 1, 10, 0 },
    [GUN]         = { 0x2989, 1, 5, 0 },
    [GRENADE]     = { 0x41A9, 2, 4, 0 },
    [LASER]       = { 0x2E88, 2, 4, 0 },
    [ARMADILLO]   = { 0x6529, 2, 4, 1 },
    [DEFLECTOR]   = { 0x6566, 2, 4, 0 },
    [STONE]       = { 0x2E66, 3, 3, 0 },
    [MULTI]       = { 0x6533, 3, 3, 0 },
    [MIMIC]       = { 0x658D, 3, 3, 0 },
    [POD]         = { 0x4566, 1, 4, 1 },
    [PLASTID_E]   = { 0x60F6, 2, 8, 0 },
    [GUN_E]       = { 0x6186, 2, 5, 0 },
    [GRENADE_E]   = { 0x618B, 3, 4, 0 },
    [LASER_E]     = { 0x6190, 3, 4, 0 },
    [ARMADILLO_E] = { 0x9F71, 3, 3, 0 },
    [DEFLECTOR_E] = { 0xA1B4, 3, 3, 0 },
    [STONE_E]     = { 0x619A, 4, 3, 0 },
    [ECHO]        = { 0x43D8, 0, 0, 1 },
    [GHERRAN]     = { 0x3286, 0, 0, 0 },
};
#define IS_BOSS(t) ((t) == ECHO || (t) == GHERRAN)

/* The waves up to 15 bring in every enemy, a kind or two at a time. After
 * that they are drawn (draw_wave). */
typedef struct {
    int type, n;
} Group;
#define NGROUPS 5
static const Group WAVES[][NGROUPS] = {
    { { PLASTID, 5 } },
    { { PLASTID, 5 }, { GUN, 2 } },
    { { PLASTID, 4 }, { ARMADILLO, 2 }, { POD, 2 } },
    { { GUN, 3 }, { DEFLECTOR, 2 }, { PLASTID, 4 } },
    { { GRENADE, 3 }, { PLASTID, 6 } },
    { { STONE, 2 }, { GUN, 3 }, { PLASTID, 4 } },
    { { MULTI, 2 }, { ARMADILLO, 2 }, { POD, 3 } },
    { { LASER, 3 }, { DEFLECTOR, 2 }, { PLASTID, 5 } },
    { { MIMIC, 2 }, { STONE, 2 }, { GRENADE, 3 }, { PLASTID, 4 } },
    { { ECHO, 1 }, { POD, 3 } },
    { { PLASTID_E, 5 }, { GUN_E, 3 }, { ARMADILLO, 2 } },
    { { ARMADILLO_E, 2 }, { GRENADE_E, 2 }, { PLASTID_E, 4 } },
    { { DEFLECTOR_E, 2 }, { LASER_E, 3 }, { MULTI, 2 }, { PLASTID_E, 3 } },
    { { STONE_E, 2 }, { MIMIC, 2 }, { GUN_E, 4 }, { PLASTID_E, 4 } },
    { { GHERRAN, 1 }, { PLASTID, 6 } },
};
#define NWAVES ((int)(sizeof WAVES / sizeof WAVES[0]))
#define BOSS_EVERY 5            /* from wave 10 on */

/* Streamed music, so it costs the level nothing: the training arenas' three
 * battle mixes, and the last levels' boss tracks. */
static const uint32_t MUSIC[] = { 0xBB25, 0xBB1E, 0xBF4F };
#define MUSIC_BOSS  0xB929u
#define MUSIC_LATE  0xD93Au     /* two bosses at once */
#define MUSIC_ARENA 0xCB0Au     /* L05_A3's own, without the made file */

enum { T_WAVE, T_CLEARED, T_REACHED, T_BOSS, NTEXTS };
static const char *const TEXTS[NTEXTS] = {
    "Wave", "cleared", "You reached wave", "- Boss"
};

enum { OFF, LOADING_AREA, ARRIVING, RESTING, FIGHTING, OVER };

/* An enemy on the field, from when it is first seen. */
typedef struct {
    uint32_t h;
    int type;
    int frames;                 /* since then */
    int out;                    /* half seconds out of the arena */
    int next;                   /* a boss: when its next order is due */
    int last;                   /* ... and which one it had */
} Seen;

static int s_state = OFF;
static int s_full;              /* the made level file is there */
static int s_wave;
static int s_frames;            /* frames left in this state, or counted */
static uint32_t s_page;         /* 0 not yet, 1 none to be had */
static uint32_t s_shown = NONE; /* the screen text up, or none */
static uint32_t s_ids[NTEXTS];
static uint32_t s_matcen[NSPAWNERS];
static int s_type[NSPAWNERS];   /* what each makes this wave, or -1 */
static int s_limit[NSPAWNERS];  /* ... and how many */
static uint32_t s_spot;
static int s_placed;            /* Nevin has been put on it */
static Seen s_seen[NSPAWNERS];  /* one enemy at a time each */
static uint32_t s_music = NONE; /* the handle of what is playing */
static uint32_t s_playing;      /* ... which track that is */
static uint32_t s_track;        /* ... and which it should be */
static int s_music_wait;
static uint32_t s_random;
static int s_meter;             /* the boss meter is up */

static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[SURV] ");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    fflush(stderr);
    va_end(ap);
}

/* ---- calls into translated code ----------------------------------------
 * A dummy return address on the guest stack: each callee pops it itself
 * (and its arguments, unless cdecl). */

static uint32_t call_args(void (*fn)(void), int n, const uint32_t *args)
{
    int i;
    g_esp -= 4 * (uint32_t)(n + 1);
    G32(g_esp) = 0;
    for (i = 0; i < n; i++)
        G32(g_esp + 4 + 4 * (uint32_t)i) = args[i];
    fn();
    g_esp += 4 * (uint32_t)n;
    return g_eax;
}

static uint32_t call_cdecl(void (*fn)(void), int n, uint32_t a, uint32_t b,
                           uint32_t c, uint32_t d)
{
    uint32_t args[4] = { a, b, c, d };
    return call_args(fn, n, args);
}

static uint32_t call_this(void (*fn)(void), uint32_t self, int n, uint32_t arg)
{
    g_esp -= 4 * (uint32_t)(n + 1);
    G32(g_esp) = 0;
    if (n)
        G32(g_esp + 4) = arg;
    g_ecx = self;
    fn();
    return g_eax;
}

extern void sub_0003CE50(void);  /* new game: reset the campaign (this CAMPAIGN) */
extern void sub_00027300(void);  /* ... (this 0x1E8FE0), as Start Game does */
extern void sub_00026820(void);
extern void sub_0003C810(void);  /* armour from slots 36-39 (this CAMPAIGN) */
extern void sub_00017420(void);  /* menu n (this [MENUS]) */
extern void sub_0001D5A0(void);  /* the area the loading menu loads (this that menu) */
extern void sub_00017850(void);  /* go to menu n (this MENU_SWITCH) */
extern void sub_0002DD00(void);  /* A pressed (this [PAD]) */
extern void sub_00076FE0(void);  /* does this file exist */
extern void sub_00125010(void);  /* VSS_GetObjectHandle(name) */
extern void sub_00125040(void);  /* VSS_GetMatcenHandle(name) */
extern void sub_0015D5C0(void);  /* SQ_Player_GetPlayerObject() */
extern void sub_001265E0(void);  /* SA_Obj_InstantlyMoveObjectToObject(obj, to) */
extern void sub_00129410(void);  /* SA_Camera_ResetCameraAngleBehindPlayer */
extern void sub_00161F00(void);  /* SA_Morph_AddPlayerMorphForm(form) */
extern void sub_00126790(void);  /* SQ_Obj_GetPosition(out, obj) */
extern void sub_00160770(void);  /* SA_Command_GetToObjOrientToObj(obj, to, face, 0, 0) */
extern void sub_00161250(void);  /* SA_Command_PaavoEchoFight(obj) */
extern void sub_001612A0(void);  /* SA_Command_PaavoEchoSetDifficultyLevel(obj, n, 1) */
extern void sub_001614D0(void);  /* SA_Command_GherranShootLaser(obj, f, at, f) */
extern void sub_00161540(void);  /* SA_Command_GherranDoGunSmashDown(obj, at) */
extern void sub_00161590(void);  /* SA_Command_GherranShootGrenade(obj, at) */
extern void sub_001615E0(void);  /* SA_Command_GherranWhirlLaserAround(obj, at) */
extern void sub_00161630(void);  /* SA_Command_GherranShootMissileBurst(obj, at) */
extern void sub_001617F0(void);  /* SQ_Sound_PlayMusicAndGetHandle(id, volume, loop, 0) */
extern void sub_00161840(void);  /* SA_Sound_FadeOutSound(handle, seconds) */
extern void sub_00161EA0(void);  /* SA_Hud_AttachAndShowBossMeterInstantly(obj) */
extern void sub_00161EB0(void);  /* SA_Hud_DetachAndHideBossMeterInstantly() */
extern void sub_00162670(void);  /* SA_Matcen_ActivateMatcen(on, h) */
extern void sub_001626B0(void);  /* SA_Matcen_EnableMatcen(on, h) */
extern void sub_001626F0(void);  /* SA_Matcen_ResetMatcenLimits(h) */
extern void sub_001627B0(void);  /* SA_Matcen_RecycleObject(obj, h) */
extern void sub_00162AA0(void);  /* SQ_Matcen_DoesObjectBelongToMatcen(h, obj) */
extern void sub_00164370(void);  /* SA_ScreenText_CreateInstance(int *) */
extern void sub_00164390(void);  /* SA_ScreenText_SetScreenPos(h, x, y) */
extern void sub_001643B0(void);  /* SA_ScreenText_ClearString(h) */
extern void sub_001643C0(void);  /* SA_ScreenText_AppendText(h, string) */
extern void sub_001643E0(void);  /* SA_ScreenText_AppendInteger(h, n) */
extern void sub_00164420(void);  /* SA_ScreenText_InitTimers(h, in, out, hold) */
extern void sub_00164450(void);  /* SA_ScreenText_KillInstance(h) */

static uint32_t fbits(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

static uint32_t menu(int n)
{
    uint32_t mgr = G32(MENUS);
    return mgr ? G32(mgr + 0x1718 + 4 * n) : 0;
}

/* ---- guest memory and text ---------------------------------------------- */

static void put_wide(uint32_t at, const char *s)
{
    size_t i;
    for (i = 0; i <= strlen(s); i++) {
        GBYTES(at)[2 * i] = (uint8_t)s[i];
        GBYTES(at)[2 * i + 1] = 0;
    }
}

/* An ASCII name for the engine, in slot i of the names area. */
static uint32_t guest_name(int i, const char *s)
{
    uint32_t at = s_page + P_NAMES + 0x20u * (uint32_t)i;
    memcpy(GBYTES(at), s, strlen(s) + 1);
    return at;
}

static int page(void)
{
    if (!s_page) {
        uint32_t b = PAGE, size = PAGE_SIZE, status = 0;
        int i;
        if (!guest_vmem_allocate(&b, &size, 0x3000, 0x04, &status) || status) {
            b = 0, size = PAGE_SIZE, status = 0;
            if (!guest_vmem_allocate(&b, &size, 0x3000, 0x04, &status) || status) {
                say("no guest memory (status %08X)", status);
                s_page = 1;
                return 0;
            }
        }
        s_page = b;
        put_wide(s_page + P_LABEL, "Survival");
        for (i = 0; i < NTEXTS; i++)
            put_wide(s_page + P_TEXT + 0x40u * (uint32_t)i, TEXTS[i]);
    }
    return s_page > 1;
}

/* The string table's entry for id, or 0. */
static uint32_t string_entry(uint32_t id)
{
    uint32_t base = G32(STRINGS), lo = 0, hi = G32(NSTRINGS);
    while (base && lo < hi) {               /* the game's own lookup is a bsearch */
        uint32_t mid = (lo + hi) / 2, v = G32(base + 8 * mid);
        if (v == id)
            return base + 8 * mid;
        if (v < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return 0;
}

/* The game's string table, copied into the page with the run's strings
 * added after the highest ID (so it stays sorted), and the menu entry's
 * text pointed at "Survival". Done again if the game ever replaces it. */
static int strings(void)
{
    uint32_t base, n, top, room = (PAGE_SIZE - P_TABLE) / 8;
    int i;

    if (!page())
        return 0;
    base = G32(STRINGS);
    n = G32(NSTRINGS);
    if (!base || !n)
        return 0;
    if (base != s_page + P_TABLE) {
        if (n + NTEXTS > room) {
            say("string table too big (%u)", n);
            return 0;
        }
        memmove(GBYTES(s_page + P_TABLE), GBYTES(base), 8 * n);
        top = G32(base + 8 * (n - 1));
        for (i = 0; i < NTEXTS; i++) {
            s_ids[i] = top + 1 + (uint32_t)i;
            G32(s_page + P_TABLE + 8 * (n + (uint32_t)i)) = s_ids[i];
            G32(s_page + P_TABLE + 8 * (n + (uint32_t)i) + 4) =
                s_page + P_TEXT + 0x40u * (uint32_t)i;
        }
        G32(STRINGS) = s_page + P_TABLE;
        G32(NSTRINGS) = n + NTEXTS;
    }
    {
        uint32_t e = string_entry(STR_SECRETS);
        if (e)
            G32(e + 4) = s_page + P_LABEL;
    }
    return 1;
}

/* Text in the middle of the screen for `hold` seconds: a string, then,
 * unless n < 0, a space and n, then another string unless it's -1. */
static void show(int text, int n, int after, float hold)
{
    uint32_t h, slot;
    if (!strings())
        return;
    slot = s_page + P_HANDLE;
    if (s_shown != NONE)
        call_cdecl(sub_00164450, 1, s_shown, 0, 0, 0);
    G32(slot) = NONE;
    call_cdecl(sub_00164370, 1, slot, 0, 0, 0);
    if ((s_shown = h = G32(slot)) == NONE) {
        say("no screen text");
        return;
    }
    call_cdecl(sub_001643B0, 1, h, 0, 0, 0);
    call_cdecl(sub_001643C0, 2, h, s_ids[text], 0, 0);
    if (n >= 0) {
        call_cdecl(sub_001643C0, 2, h, STR_SPACE, 0, 0);
        call_cdecl(sub_001643E0, 2, h, (uint32_t)n, 0, 0);
    }
    if (after >= 0) {
        call_cdecl(sub_001643C0, 2, h, STR_SPACE, 0, 0);
        call_cdecl(sub_001643C0, 2, h, s_ids[after], 0, 0);
    }
    call_cdecl(sub_00164420, 4, h, fbits(0.3f), fbits(0.5f), fbits(hold));
    call_cdecl(sub_00164390, 3, h, fbits(0.5f), fbits(0.3f), 0);
}

/* ---- the menu entry ------------------------------------------------------ */

/* Put the entry after New Game+, or after Load Game. The list: [+0] cursor,
 * [+4] count, [+8] entry codes (room for 14). */
static void add_entry(void)
{
    uint32_t m = menu(MAIN_MENU), count, i, at, after = CODE_LOAD;

    if (!m)
        return;
    count = G32(m + 4);
    if (count == 0 || count >= 14)
        return;
    for (i = 0; i < count; i++) {
        if (G32(m + 8 + 4 * i) == CODE_SURV)
            return;
        if (G32(m + 8 + 4 * i) == CODE_NGP)
            after = CODE_NGP;
    }
    for (at = 0; at < count && G32(m + 8 + 4 * at) != after; at++)
        ;
    at = at < count ? at + 1 : count;
    for (i = count; i > at; i--)
        G32(m + 8 + 4 * i) = G32(m + 8 + 4 * (i - 1));
    G32(m + 8 + 4 * at) = CODE_SURV;
    G32(m + 4) = count + 1;
    say("Survival added to the main menu");
}

void survival_menu_enter(void)
{
    s_state = OFF;
    if (strings())
        add_entry();
}

/* A on the entry. The menu's own input then plays the menu sound (all the
 * cut entry ever did) and survival_start() follows. */
int survival_menu_pressed(void)
{
    uint32_t m;

    if (G8(MENU_INPUT) != 1 || (m = menu(MAIN_MENU)) == 0
            || G32(m + 0x48) == 5 || G32(m) >= G32(m + 4)
            || G32(m + 8 + 4 * G32(m)) != CODE_SURV)
        return 0;
    g_ecx = G32(PAD);
    g_esp -= 4;
    G32(g_esp) = 0;
    sub_0002DD00();
    return (g_eax & 0xFF) != 0;
}

/* ---- the run ------------------------------------------------------------- */

/* Every upgrade, both forms, the best sword. Again on each area load, which
 * sets the forms by area. */
static void give_everything(void)
{
    int i;
    for (i = 0; i < NSLOTS; i++)
        G32(SLOTS + 4 * i) = 2;
    G8(GUN_FORM) = 1;
    G8(STEALTH) = 1;
    G32(SWORD) = 3;
    call_this(sub_0003C810, CAMPAIGN, 0, 0);
}

void survival_start(void)
{
    uint32_t load;

    if (!page())
        return;
    s_wave = getenv("RECOMP_SURVIVAL_WAVE") ? atoi(getenv("RECOMP_SURVIVAL_WAVE")) - 1 : 0;
    if (s_wave < 0)
        s_wave = 0;
    s_shown = s_music = NONE;   /* the area they were in goes */
    s_track = s_playing = 0;
    s_music_wait = 0;
    s_meter = 0;
    s_random = (uint32_t)time(NULL);
    s_full = call_cdecl(sub_00076FE0, 1, guest_name(1, FULL_FILE), 0, 0, 0) != 0;
    s_state = LOADING_AREA;
    call_this(sub_0003CE50, CAMPAIGN, 0, 0);
    call_this(sub_00027300, 0x1E8FE0u, 0, 0);
    call_this(sub_00026820, 0x1E8FE0u, 0, 0);
    give_everything();
    load = call_this(sub_00017420, G32(MENUS), 1, LOADING);
    call_this(sub_0001D5A0, load, 1, guest_name(0, AREA));
    call_this(sub_00017850, MENU_SWITCH, 1, LOADING);
    say("run started%s", s_full ? "" : ": no " FULL_FILE ", so only the arena's own enemies");
}

void survival_stop(void)
{
    s_state = OFF;
}

void survival_area_loaded(uint32_t name)
{
    (void)name;
    if (s_state == OFF)
        return;
    give_everything();
    if (s_state == LOADING_AREA) {
        s_state = ARRIVING;
        s_frames = s_placed = 0;
    }
}

static uint32_t spawner(int i)
{
    uint32_t h = s_matcen[i], n = h & G32(MATCEN_MASK);
    uint32_t m = MATCENS + MATCEN_SIZE * n;
    return h != 0 && h != NONE && n < 100 && G32(m + M_HANDLE) == h ? m : 0;
}

static uint32_t object(uint32_t h)
{
    uint32_t n = h & G32(OBJECT_MASK), o = OBJECTS + OBJECT_SIZE * n;
    return h != 0 && h != NONE && n < NOBJECTS && G32(o + OBJ_HANDLE) == h ? o : 0;
}

static void position(uint32_t h, float p[3])
{
    uint32_t at = s_page + P_VECTOR;
    int i;
    call_cdecl(sub_00126790, 2, at, h, 0, 0);
    for (i = 0; i < 3; i++)
        p[i] = GF(at + 4 * (uint32_t)i);
}

static uint32_t nevin(void)
{
    return call_cdecl(sub_0015D5C0, 0, 0, 0, 0, 0);
}

/* The music goes over to s_track: the old track fades, and the new one is
 * asked for until it starts. (The engine's own crossfade never does; no
 * level uses it.) */
static void play(uint32_t track)
{
    s_track = s_full ? track : MUSIC_ARENA;
}

static void music(void)
{
    if (s_playing == s_track || --s_music_wait > 0)
        return;
    if (s_music != NONE) {
        call_cdecl(sub_00161840, 2, s_music, fbits(1.0f), 0, 0);
        s_music = NONE;
        s_music_wait = FPS;
        return;
    }
    s_music = call_cdecl(sub_001617F0, 4, s_track, fbits(1.0f), 1, 0);
    s_music_wait = FPS / 2;
    if (s_music != NONE) {
        s_playing = s_track;
        say("music %X", s_track);
    }
}

/* With the camera, which would otherwise sweep over from where he was. */
static void put_on_spot(uint32_t me)
{
    call_cdecl(sub_001265E0, 2, me, s_spot, 0, 0);
    call_cdecl(sub_00129410, 0, 0, 0, 0, 0);
}

/* Nevin to the middle of the arena. The level starts him on the story's
 * elevator, which survival leaves out, so he would drop past the edge: this
 * is done the first moment he is there. 0 until it could be. */
static int to_the_middle(void)
{
    uint32_t me = nevin();

    if (me == 0 || me == NONE)
        return 0;
    s_spot = call_cdecl(sub_00125010, 1, guest_name(1, SPOT), 0, 0, 0);
    if (!s_spot || s_spot == NONE)
        return 0;
    put_on_spot(me);
    return 1;
}

/* The arena: find its spawners, shut the door to the cave beside it (the
 * story's way on) and give Nevin his other forms. Upgrades don't: a form is
 * there to change into once a level's start event has added it, and survival
 * keeps that event from running. */
static void arrive(void)
{
    uint32_t door, shut;
    int i, n = 0;

    for (i = 0; i < NSPAWNERS; i++) {
        s_matcen[i] = call_cdecl(sub_00125040, 1, guest_name(1, SPAWNERS[i]), 0, 0, 0);
        if (spawner(i))
            n++;
        else
            say("no spawner %s", SPAWNERS[i]);
    }
    door = call_cdecl(sub_00125010, 1, guest_name(1, "SyncDoor"), 0, 0, 0);
    shut = call_cdecl(sub_00125010, 1, guest_name(1, "SyncDoorClosedMarker"), 0, 0, 0);
    if (object(door) && object(shut))
        call_cdecl(sub_001265E0, 2, door, shut, 0, 0);
    call_cdecl(sub_00161F00, 1, FORM_GUN, 0, 0, 0);
    call_cdecl(sub_00161F00, 1, FORM_STEALTH, 0, 0, 0);
    if (!s_placed)
        say("no %s to start at", SPOT);
    play(MUSIC[0]);
    say("%d spawners", n);
}

/* ---- what a wave is made of ---------------------------------------------- */

static int draw(int n)
{
    s_random = s_random * 1664525u + 1013904223u;
    return (int)((s_random >> 16) % (uint32_t)n);
}

static int boss_wave(int w)
{
    return w >= 10 && w % BOSS_EVERY == 0;
}

/* A wave after the written ones: four kinds drawn from everything, the
 * elites as likely as the rest together, until the wave's budget is spent.
 * On a boss wave the bosses come first and the budget is halved. */
static int draw_wave(int w, Group g[NGROUPS])
{
    int n = 0, budget = 16 + w / 2 + (w - NWAVES), i, tries;

    if (boss_wave(w)) {
        int turn = (w / BOSS_EVERY) % 3;    /* 20: 1, 25: 2, 30: 0 ... */
        g[n].type = turn == 2 ? GHERRAN : ECHO;
        g[n++].n = turn == 0 ? 2 : 1;
        if (turn == 1) {
            g[n].type = GHERRAN;
            g[n++].n = 1;
        }
        budget /= 2;
    }
    if (budget > 48)
        budget = 48;
    for (tries = 0; n < 4 && budget > 0 && tries < 40; tries++) {
        int t = draw(2) ? PLASTID_E + draw(ECHO - PLASTID_E) : draw(PLASTID_E), most, k;
        for (i = 0; i < n && g[i].type != t; i++)
            ;
        if (i < n)
            continue;
        most = ENEMIES[t].most + (w - NWAVES) / 10;
        k = budget / (2 * ENEMIES[t].cost);
        k = k < 1 ? 1 : k > most ? most : k;
        g[n].type = t;
        g[n++].n = k;
        budget -= k * ENEMIES[t].cost;
    }
    return n;
}

/* Share the wave out among the spawners: one kind each, and a kind that is
 * many gets more spawners, so that more of it is out at once. */
static void deal(int w)
{
    Group g[NGROUPS];
    int spawners[NGROUPS], n = 0, used, i, k, at;

    if (w <= NWAVES)
        while (n < NGROUPS && WAVES[w - 1][n].n) {
            g[n] = WAVES[w - 1][n];
            n++;
        }
    else
        n = draw_wave(w, g);
    for (i = 0; i < n; i++) {
        if (!s_full && !ENEMIES[g[i].type].in_arena)
            g[i].type = IS_BOSS(g[i].type) ? ECHO : i % 2 ? POD : ARMADILLO;
        spawners[i] = 1;
    }
    for (used = n; used < NSPAWNERS; used++) {
        int most = -1;
        for (i = 0; i < n; i++)
            if (g[i].n > spawners[i] && (most < 0 || g[i].n * spawners[most]
                                                     > g[most].n * spawners[i]))
                most = i;
        if (most < 0)
            break;
        spawners[most]++;
    }
    for (i = 0; i < NSPAWNERS; i++) {
        s_type[i] = -1;
        s_limit[i] = 0;
    }
    /* A different corner first each wave. */
    at = w * 3;
    for (i = 0; i < n; i++)
        for (k = 0; k < spawners[i]; k++, at++) {
            s_type[at % NSPAWNERS] = g[i].type;
            s_limit[at % NSPAWNERS] = g[i].n / spawners[i] + (k < g[i].n % spawners[i]);
        }
}

static void start_wave(void)
{
    int i, all = 0;

    s_wave++;
    deal(s_wave);
    memset(s_seen, 0, sizeof s_seen);
    for (i = 0; i < NSPAWNERS; i++) {
        uint32_t m = spawner(i);
        if (!m)
            s_limit[i] = 0;
        if (!s_limit[i])
            continue;
        all += s_limit[i];
        call_cdecl(sub_001626F0, 1, s_matcen[i], 0, 0, 0);
        G32(m + M_TYPE) = ENEMIES[s_type[i]].type;
        G32(m + M_LIMIT) = (uint32_t)s_limit[i];
        call_cdecl(sub_001626B0, 2, 1, s_matcen[i], 0, 0);
        /* It only starts from off, and stays on after a wave. */
        call_cdecl(sub_00162670, 2, 0, s_matcen[i], 0, 0);
        call_cdecl(sub_00162670, 2, 1, s_matcen[i], 0, 0);
    }
    show(T_WAVE, s_wave, boss_wave(s_wave) ? T_BOSS : -1, 2.5f);
    if (boss_wave(s_wave))
        play(s_wave >= 20 ? MUSIC_LATE : MUSIC_BOSS);
    else
        play(MUSIC[s_wave / BOSS_EVERY % (int)(sizeof MUSIC / sizeof MUSIC[0])]);
    s_state = FIGHTING;
    s_frames = 0;
    say("wave %d: %d enemies", s_wave, all);
}

/* ---- the enemies on the field -------------------------------------------- */

/* Past the written waves they also last longer: 5% a wave, to twice. */
static float toughness(void)
{
    float f = 1.0f + 0.05f * (float)(s_wave - NWAVES);
    return f < 1.0f ? 1.0f : f > 2.0f ? 2.0f : f;
}

/* Gherran's next attack. Close by, the gun as a club or the laser swept
 * round; further off, the laser, missiles or a grenade, or they come
 * nearer. Never the same twice running. */
static void gherran(Seen *e, uint32_t me)
{
    enum { SMASH, WHIRL, LASER_SHOT, MISSILES, BOMB, WALK };
    static const int WAIT[] = { 150, 240, 210, 210, 150, 120 };
    float a[3], b[3], d;
    int pick;

    position(e->h, a);
    position(me, b);
    d = (a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2]);
    do {
        if (d < 130.0f * 130.0f)
            pick = draw(3) ? SMASH : WHIRL;
        else
            pick = LASER_SHOT + draw(4);
        if (d < 130.0f * 130.0f && pick == e->last)
            pick = pick == SMASH ? WHIRL : SMASH;
    } while (pick == e->last);
    e->last = pick;
    e->next = e->frames + WAIT[pick] - (s_wave > NWAVES ? 30 : 0);
    switch (pick) {
    case SMASH:
        call_cdecl(sub_00161540, 2, e->h, me, 0, 0);
        break;
    case WHIRL:
        call_cdecl(sub_001615E0, 2, e->h, me, 0, 0);
        break;
    case LASER_SHOT:
        call_cdecl(sub_001614D0, 4, e->h, fbits(2.0f), me, fbits(1.0f));
        break;
    case MISSILES:
        call_cdecl(sub_00161630, 2, e->h, me, 0, 0);
        break;
    case BOMB:
        call_cdecl(sub_00161590, 2, e->h, me, 0, 0);
        break;
    default: {
        uint32_t w[5] = { e->h, me, me, 0, 0 };
        call_args(sub_00160770, 5, w);
    }
    }
}

static void enemy(int i, uint32_t h, uint32_t o, uint32_t me)
{
    Seen *e = &s_seen[i];
    float p[3];

    if (e->h != h) {            /* new on the field */
        float f = toughness();
        memset(e, 0, sizeof *e);
        e->h = h;
        e->type = s_type[i];
        e->last = -1;
        e->next = FPS;
        GF(o + OBJ_HP) *= f;
        GF(o + OBJ_MAXHP) *= f;
    }
    if (GF(o + OBJ_HP) <= 0.0f)
        return;
    e->frames++;
    if (IS_BOSS(e->type) && e->frames >= e->next) {
        if (!s_meter) {
            call_cdecl(sub_00161EA0, 1, h, 0, 0, 0);
            s_meter = 1;
        }
        if (e->type == GHERRAN) {
            gherran(e, me);
        } else {
            call_cdecl(sub_00161250, 1, h, 0, 0, 0);
            call_cdecl(sub_001612A0, 3, h, s_wave > NWAVES ? 2 : 1, 1, 0);
            e->next = 0x7FFFFFFF;
        }
    }
    if (e->frames % 30 == 0) {
        /* Off the edge it would fall for ever, and out of reach it would
         * hold up the wave for ever. */
        float mid[3], x, z;
        position(h, p);
        position(s_spot, mid);
        x = p[0] - mid[0];
        z = p[2] - mid[2];
        e->out = p[1] < FALL_Y ? 99 : x * x + z * z > FAR_OUT * FAR_OUT ? e->out + 1 : 0;
        if (e->out > 10) {
            say("enemy %X is out of the arena", ENEMIES[e->type].type);
            call_cdecl(sub_001627B0, 2, h, s_matcen[i], 0, 0);
        }
    }
}

/* Each spawner's enemy, from the engine's object table. */
static void enemies(void)
{
    uint32_t me = nevin(), n;
    int i;

    for (n = 0; n < NOBJECTS; n++) {
        uint32_t o = OBJECTS + OBJECT_SIZE * n, h = G32(o + OBJ_HANDLE);
        if (!object(h))
            continue;
        for (i = 0; i < NSPAWNERS; i++)
            if (s_limit[i] && (call_cdecl(sub_00162AA0, 2, s_matcen[i], h, 0, 0) & 0xFF)) {
                enemy(i, h, o, me);
                break;
            }
    }
}

/* Every spawner has made its number and all of them are dead. */
static int wave_cleared(void)
{
    int i, spawned = 0, alive = 0, left = 0;
    for (i = 0; i < NSPAWNERS; i++) {
        uint32_t m = s_limit[i] ? spawner(i) : 0;
        if (!m)
            continue;
        spawned += (int)G32(m + M_SPAWNED);
        alive += (int)G32(m + M_ALIVE);
        if ((int)G32(m + M_SPAWNED) < s_limit[i])
            left++;
    }
    if (++s_frames % (10 * FPS) == 0)
        say("wave %d: %d spawned, %d alive, %d spawner(s) not done",
            s_wave, spawned, alive, left);
    return spawned > 0 && alive == 0 && left == 0;
}

/* A breather, and some health back: more after a boss. */
static void end_wave(void)
{
    uint32_t me = object(nevin());
    int i;

    for (i = 0; i < NSPAWNERS; i++)
        if (spawner(i))
            call_cdecl(sub_001626B0, 2, 0, s_matcen[i], 0, 0);
    if (s_meter) {
        call_cdecl(sub_00161EB0, 0, 0, 0, 0, 0);
        s_meter = 0;
    }
    if (me) {
        float hp = GF(me + OBJ_HP), most = GF(me + OBJ_MAXHP);
        hp += most * (boss_wave(s_wave) ? 0.6f : 0.25f);
        GF(me + OBJ_HP) = hp > most ? most : hp;
    }
    show(T_WAVE, s_wave, T_CLEARED, 2.0f);
    say("wave %d cleared", s_wave);
    s_state = RESTING;
    s_frames = 4 * FPS;
}

/* Nevin off the edge: back to the middle, a quarter of the health gone. If
 * that was the last of it, the fall is the end. */
static void catch_nevin(void)
{
    uint32_t me = nevin(), o = object(me);
    float p[3], hp;

    if (!o)
        return;
    position(me, p);
    if (p[1] >= FALL_Y)
        return;
    hp = GF(o + OBJ_HP) - 0.25f * GF(o + OBJ_MAXHP);
    say("Nevin fell: %.0f left", hp);
    GF(o + OBJ_HP) = hp > 0.0f ? hp : 0.0f;
    if (hp > 0.0f)
        put_on_spot(me);
}

static int nevin_dead(void)
{
    uint32_t obj = G32(PLAYER);
    return obj && GF(obj + OBJ_HP) <= 0.0f;
}

void survival_frame(void)
{
    switch (s_state) {
    case ARRIVING:
        if (!s_placed)
            s_placed = to_the_middle();
        /* the area's arrival: wait for play, then a second more */
        if (G32(CUTSCENE) != 0 || !G32(PLAYER))
            s_frames = 0;
        else if (++s_frames == FPS) {
            arrive();
            s_state = RESTING;
            s_frames = 2 * FPS;
        }
        break;
    case RESTING:
    case FIGHTING:
        if (nevin_dead()) {
            show(T_REACHED, s_wave, -1, 5.0f);
            say("run over at wave %d", s_wave);
            s_state = OVER;
            s_frames = 6 * FPS;
            break;
        }
        catch_nevin();
        music();
        if (s_state == RESTING) {
            if (--s_frames <= 0)
                start_wave();
        } else {
            enemies();
            if (wave_cleared())
                end_wave();
        }
        break;
    case OVER:
        if (--s_frames <= 0) {
            s_state = OFF;
            call_this(sub_00017850, MENU_SWITCH, 1, LEAVE_AREA);
            say("back to the main menu");
        }
        break;
    default:
        break;
    }
}

/* ---- the arena's files and script ---------------------------------------- */

/* The level loader (cdecl, the file's path first). */
extern void sub_000A75D0_gen(void);
void sub_000A75D0(void)
{
    const char *path = (const char *)GBYTES(G32(g_esp + 4));
    size_t n = strlen(path), k = strlen(AREA_FILE), i = 0;

    if (s_state == LOADING_AREA && s_full && n >= k) {
        while (i < k && tolower((unsigned char)path[n - k + i]) == AREA_FILE[i])
            i++;
        if (i == k) {
            say("%s -> " FULL_FILE, path);
            G32(g_esp + 4) = guest_name(1, FULL_FILE);
        }
    }
    sub_000A75D0_gen();
}

/* level_L05_A3's CallInstanceEvent (cdecl: +8 the instance, +0xC the event,
 * +0x10 its data). */
extern void sub_742C2560_gen(void);
void sub_742C2560(void)
{
    if (s_state == OFF || G32(g_esp + 0xC) == EV_REMAP) {
        sub_742C2560_gen();
        return;
    }
    g_eax = EV_HANDLED;
    g_esp += 4;                 /* ret */
}
