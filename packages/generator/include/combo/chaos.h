#ifndef COMBO_CHAOS_H
#define COMBO_CHAOS_H

/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode").
 *
 * Every few seconds a random effect hits the player, like the chaos mods of
 * other games (GTA V's Chaos Mod, Super Mario 64 Chaos Edition, Ship of
 * Harkinian's Crowd Control). The effects run in the Versus module
 * (src/common/ovl/actors/Custom_Pranks/chaos.c), outside the payload; only the
 * settings and the draw hook are in the payload (src/common/chaos.c).
 *
 * Notes: docs/custom/chaos-mode.md.
 */

#include <ultra64.h>

typedef struct PlayState PlayState;

/* The effects, in the order of CHAOS_EFFECTS in
 * packages/core/src/settings/custom.ts (bit i of ChaosConfig.effects and
 * ChaosConfig.length[i] are effect i). Only add at the end; a new effect also
 * needs its row there, which puts its switch and length on the app's Chaos
 * page. */
#define CHAOS_REVERSE_CONTROLS  0
#define CHAOS_MIRROR_CONTROLS   1
#define CHAOS_DRUNK_CONTROLS    2
#define CHAOS_NO_B              3
#define CHAOS_NO_Z              4
#define CHAOS_PHANTOM_BUTTONS   5
#define CHAOS_MOON_GRAVITY      6
#define CHAOS_HEAVY_GRAVITY     7
#define CHAOS_GALE_FORCE        8
#define CHAOS_GIANT_LINK        9
#define CHAOS_TINY_LINK         10
#define CHAOS_PAPER_LINK        11
#define CHAOS_INVINCIBLE        12
#define CHAOS_DISCO             13
#define CHAOS_LIGHTS_OUT        14
#define CHAOS_FOG               15
#define CHAOS_FISHEYE           16
#define CHAOS_TUNNEL_VISION     17
#define CHAOS_UPSIDE_DOWN       18
#define CHAOS_DRUNK_CAMERA      19
#define CHAOS_NO_HUD            20
#define CHAOS_HEY_LISTEN        21
#define CHAOS_LOW_HEALTH_ALARM  22
#define CHAOS_OVERDRIVE         23
#define CHAOS_ICE_TRAP          24
#define CHAOS_SHOCK             25
#define CHAOS_FIRE              26
#define CHAOS_KNOCKBACK         27
#define CHAOS_ANTI_MAGIC        28
#define CHAOS_BOMB_RAIN         29
#define CHAOS_AMBUSH            30
#define CHAOS_RUPEE_RAIN        31
#define CHAOS_RUPEE_TAX         32
#define CHAOS_FULL_HEAL         33
#define CHAOS_OUCH              34
#define CHAOS_DOUBLE_TROUBLE    35
#define CHAOS_MAX               36

/* Set by the generator (CHAOS_CONFIG, lib/combo/randomizer/custom-chaos.ts) */
typedef struct
{
    u32 effects[2];         /* Bit i: effect i can be picked (its switch on the Chaos page) */
    u16 interval;           /* Seconds between two effects */
    u16 length[CHAOS_MAX];  /* Seconds effect i lasts (0: it happens once) */
}
ChaosConfig;

extern ChaosConfig gChaosConfig;

/* src/common/chaos.c: after the frame's update, before it is drawn (OoT
 * Play_Main's call of Play_Draw, MM Play_DrawMainWrapper) */
void Chaos_PreDraw(PlayState* play);

/* The module (Custom_Pranks/chaos.c) */
void Chaos_Update(PlayState* play);
void Chaos_Draw(PlayState* play, int hud);

#endif
