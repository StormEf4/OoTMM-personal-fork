#ifndef CUSTOM_PRANKS_PAGE_H
#define CUSTOM_PRANKS_PAGE_H

/*
 * Fork: how the Versus pages of the pause menu are drawn (page.c). Coordinates
 * are the page's own: x -110 to 107, y 59 down to -69, a line of text 12 high,
 * a character 8 wide. Colors are RGBA.
 */
#include <combo.h>
#include <combo/sabotage.h>

/* In the order of docs/custom/tools/versus-icons.py; the first ones are the
 * Sabotage Shop's effects, in the order of SABOTAGE_* */
enum
{
    PAGE_ICON_ICE,
    PAGE_ICON_FIRE,
    PAGE_ICON_SHOCK,
    PAGE_ICON_KNOCKBACK,
    PAGE_ICON_ANTI_MAGIC,
    PAGE_ICON_THIEF,
    PAGE_ICON_BOMB,
    PAGE_ICON_REVERSE,
    PAGE_ICON_AMBUSH,
    PAGE_ICON_DRAIN,
    PAGE_ICON_RUPEE,
    PAGE_ICON_VOICE,
    PAGE_ICON_SKY,
    PAGE_ICON_LETTER,
    PAGE_ICON_SKULL,
};

#define PAGE_W          217
#define PAGE_LEFT       (-110)
#define PAGE_RIGHT      (PAGE_LEFT + PAGE_W)
#define PAGE_ROW        12

#define PAGE_WHITE      0xffffffff
#define PAGE_DIM        0xa8a0b8ff
#define PAGE_GOLD       0xffe070ff
#define PAGE_GREEN      0x90ff90ff
#define PAGE_RED        0xff7468ff

/* The background and the title's band first, Page_End last; between them, the
 * same kind of thing in a row (all boxes, all icons, all text) is cheapest */
void Page_Begin(PlayState* play, const char* title, int icon, u32 accent);
void Page_End(PlayState* play);
void Page_Box(PlayState* play, int x, int y, int w, int h, u32 top, u32 bottom);
void Page_Row(PlayState* play, int x, int y, int w, int selected, u32 accent); /* Behind a line of text whose top is y */
void Page_Icon(PlayState* play, int icon, int x, int y, u32 tint);             /* 12x12 */
void Page_Str(PlayState* play, const char* str, int x, int y, u32 rgba);
void Page_StrBand(PlayState* play, const char* str, int x, int y, u32 rgba);   /* With a shadow: over a title's or a chosen line's color */
void Page_Num(PlayState* play, int num, int right, int y, u32 rgba);           /* Up to 3 digits, ending at right */
void Page_Status(PlayState* play, const char* str, int y, u32 rgba);           /* The band at the bottom */

#endif
