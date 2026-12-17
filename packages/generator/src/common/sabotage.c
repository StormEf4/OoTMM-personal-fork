/*
 * Fork: Rupee Sabotage Shop (Custom > Versus > "Rupee Sabotage Shop").
 *
 * A page of the pause menu's info screens (Map page, L or C-Up) sells effects
 * for rupees. Buying one sends it through the multiplayer client as a WAL item
 * entry for SABOTAGE_TO (multi.c, Multi_SendVersus). Every other player in
 * the session gets it in Sabotage_Receive: a text box says who sent what, then
 * the effect hits.
 *
 * MM's payload is nearly full, so the shop itself is in the Versus module
 * (src/common/ovl/actors/Custom_Pranks/sabotage.c, loaded by pranks.c). Only
 * what the generator patches (it can't patch a module) and the page order of
 * the pause menu are here.
 *
 * Notes: docs/custom/sabotage-shop.md.
 */
#include <combo.h>
#include <combo/config.h>
#include <combo/global.h>
#include <combo/menu.h>
#include <combo/pranks.h>
#include <combo/sabotage.h>

SabotageConfig gSabotageConfig;
EXPORT_SYMBOL(SABOTAGE_CONFIG, gSabotageConfig);

/* The Versus pages come first: the shop, then the pranks for a host, then
 * upstream's pages. Both need the module (Multi_Update loads it). */
int Sabotage_MenuNext(void)
{
    int screen;

    screen = g.menuScreen;
    if (screen != MENU_NONE && screen < MENU_SABOTAGE)
        return 0;

    for (;;)
    {
        screen = screen ? screen + 1 : MENU_SABOTAGE;
        if (screen > MENU_PRANKS)
        {
            g.menuScreen = MENU_NONE;
            return 0;
        }
        if (gPranks && (screen == MENU_SABOTAGE ? Config_Flag(CFG_CUSTOM_SABOTAGE_SHOP) : (Config_Flag(CFG_CUSTOM_PRANKS) && SaveFlag_Get(SAVE_FLAG_PRANKS_HOST))))
            break;
    }

    PlaySound(0x4809);
    g.menuScreen = screen;
    return 1;
}
