#ifndef COMBO_CHAOS_H
#define COMBO_CHAOS_H

/*
 * Fork: Chaos Mode (Custom > General > "Chaos Mode", and the Custom > Chaos
 * page with a switch and a length for each effect).
 *
 * Every few seconds a random effect hits the player, like the chaos mods of
 * other games (GTA V's Chaos Mod, Super Mario 64 Chaos Edition, Ship of
 * Harkinian's Crowd Control). The effects run in their own module
 * (src/common/ovl/actors/Custom_Chaos/), outside the payload, loaded only in
 * seeds with Chaos Mode on. The payload (src/common/chaos.c) only loads it
 * and calls it: every frame of normal play, and around the frame's drawing.
 * The settings are a file in the ROM (CHAOS_CONFIG_VROM), not in the payload.
 *
 * Notes: docs/custom/chaos-mode.md.
 */

#include <ultra64.h>
#include <combo/math/vec.h>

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
#define CHAOS_NO_A              36
#define CHAOS_NO_SHIELD         37
#define CHAOS_NO_ITEMS          38
#define CHAOS_AB_SWAP           39
#define CHAOS_BUTTON_SHUFFLE    40
#define CHAOS_INPUT_LAG         41
#define CHAOS_STICKY_STICK      42
#define CHAOS_SNAIL_PACE        43
#define CHAOS_TANK_CONTROLS     44
#define CHAOS_FORCED_Z          45
#define CHAOS_ROLL_ADDICT       46
#define CHAOS_C_CAROUSEL        47
#define CHAOS_SUPER_SPEED       48
#define CHAOS_SLOW_MOTION       49
#define CHAOS_ICE_FLOORS        50
#define CHAOS_SUPER_JUMP        51
#define CHAOS_POGO              52
#define CHAOS_FLOOR_IS_LAVA     53
#define CHAOS_CONVEYOR          54
#define CHAOS_WHIRLPOOL         55
#define CHAOS_ENEMY_MAGNET      56
#define CHAOS_REPULSOR          57
#define CHAOS_REWIND            58
#define CHAOS_RANDOM_BONKS      59
#define CHAOS_FEATHERWEIGHT     60
#define CHAOS_SPIN_CYCLE        61
#define CHAOS_INVISIBLE_LINK    62
#define CHAOS_BIG_HEAD          63
#define CHAOS_STRETCHED_LINK    64
#define CHAOS_HEADSTAND         65
#define CHAOS_MOONWALK          66
#define CHAOS_RAINBOW_TUNIC     67
#define CHAOS_SHADOW_LINK       68
#define CHAOS_JELLY_LINK        69
#define CHAOS_BARREL_ROLL       70
#define CHAOS_DUTCH_ANGLE       71
#define CHAOS_CAMERA_SHAKE      72
#define CHAOS_EARTHQUAKE        73
#define CHAOS_WOBBLE_VISION     74
#define CHAOS_BIRDS_EYE         75
#define CHAOS_FAR_CAMERA        76
#define CHAOS_ORBIT_CAM         77
#define CHAOS_LAGGY_CAMERA      78
#define CHAOS_LETTERBOX         79
#define CHAOS_FLASHBANG         80
#define CHAOS_BLINK             81
#define CHAOS_NIGHT_VISION      82
#define CHAOS_SEPIA             83
#define CHAOS_BLOOD_MOON        84
#define CHAOS_NAVI_TIPS         85
#define CHAOS_BLACK_AND_WHITE   86
#define CHAOS_HEART_DRAIN       87
#define CHAOS_REGENERATION      88
#define CHAOS_DOUBLE_DAMAGE     89
#define CHAOS_ONE_HEART         90
#define CHAOS_MAGIC_DRAIN       91
#define CHAOS_RUPEE_DRAIN       92
#define CHAOS_JACKPOT           93
#define CHAOS_HEART_RAIN        94
#define CHAOS_FREE_FAIRY        95
#define CHAOS_AMMO_SPILL        96
#define CHAOS_BOMBCHU_PANIC     97
#define CHAOS_NO_SWORD          98
#define CHAOS_ITEM_ROULETTE     99
#define CHAOS_DEKU_FLASH        100
#define CHAOS_CUCCO_STORM       101
#define CHAOS_ARWING            102
#define CHAOS_GIANT_ENEMIES     103
#define CHAOS_TINY_ENEMIES      104
#define CHAOS_IRON_ENEMIES      105
#define CHAOS_ENEMY_HEAL        106
#define CHAOS_FREEZE_TAG        107
#define CHAOS_LIKE_LIKE         108
#define CHAOS_REDEAD            109
#define CHAOS_STALCHILD         110
#define CHAOS_FAST_CLOCK        111
#define CHAOS_FROZEN_CLOCK      112
#define CHAOS_DAY_NIGHT_FLIP    113
#define CHAOS_MOON_TREMORS      114
#define CHAOS_TIME_SKIP         115
#define CHAOS_FAKE_CRASH        116
#define CHAOS_FAKE_GAME_OVER    117
#define CHAOS_RUDE_NAVI         118
#define CHAOS_TRIPLE_TROUBLE    119
#define CHAOS_SLOWDOWN          120
#define CHAOS_INSTANT_CHAOS     121
#define CHAOS_ENCORE            122
#define CHAOS_EXTEND            123
#define CHAOS_CLEAN_SLATE       124
#define CHAOS_HIDDEN_CHAOS      125
#define CHAOS_REROLL            126
#define CHAOS_SUDDEN_DEATH      127
#define CHAOS_PACIFIST            128
#define CHAOS_EXPLOSIVE_COMBAT    129
#define CHAOS_EXPLOSIVE_ARROWS    130
#define CHAOS_FLAMETHROWER        131
#define CHAOS_RAPID_FIRE          132
#define CHAOS_ONE_BULLET          133
#define CHAOS_AUTO_AIM            134
#define CHAOS_AIMBOT_ENEMIES      135
#define CHAOS_ITCHY_TRIGGER       136
#define CHAOS_HEAVY_RECOIL        137
#define CHAOS_ONE_HIT_KO          138
#define CHAOS_USE_THE_FORCE       139
#define CHAOS_IGNITE              140
#define CHAOS_SMART_BOMB          141
#define CHAOS_EXPLOSIVE_KILLS     142
#define CHAOS_RAGDOLL             143
#define CHAOS_CUCCO_CANNON        144
#define CHAOS_RAINBOW_SWORD       145
#define CHAOS_MIDAS_TOUCH         146
#define CHAOS_STUCK_DIRECTION     147
#define CHAOS_LAUNCH              148
#define CHAOS_U_TURN              149
#define CHAOS_AUTOPILOT           150
#define CHAOS_AFK                 151
#define CHAOS_SO_TIRED            152
#define CHAOS_UNTIED_SHOES        153
#define CHAOS_CRUISE_CONTROL      154
#define CHAOS_KICKFLIP            155
#define CHAOS_SENSITIVE_TOUCH     156
#define CHAOS_TELEPORTER          157
#define CHAOS_LAG                 158
#define CHAOS_HYPER_LINK          159
#define CHAOS_RANDOM_GRAVITY      160
#define CHAOS_SMOKE_TRAIL         161
#define CHAOS_BLACK_HOLE          162
#define CHAOS_SKYFALL             163
#define CHAOS_NO_OCARINA          164
#define CHAOS_NO_MASKS            165
#define CHAOS_GHOST_TOWN          166
#define CHAOS_RIOT                167
#define CHAOS_SCAREDY_CATS        168
#define CHAOS_STOP_AND_STARE      169
#define CHAOS_WANTED              170
#define CHAOS_SPINNING_ENEMIES    171
#define CHAOS_JUMP_JUMP           172
#define CHAOS_SLIDY_ENEMIES       173
#define CHAOS_INVISIBLE_ENEMIES   174
#define CHAOS_PROP_HUNT           175
#define CHAOS_DOGGO               176
#define CHAOS_DANCE_TROUPE        177
#define CHAOS_FAMOUS              178
#define CHAOS_FISH_RAIN           179
#define CHAOS_STORMY_WEATHER      180
#define CHAOS_AIRSTRIKE           181
#define CHAOS_FIREWORKS           182
#define CHAOS_BEES                183
#define CHAOS_SNOW                184
#define CHAOS_JUMPY_POTS          185
#define CHAOS_FLYING_POTS         186
#define CHAOS_SIMON_SAYS          187
#define CHAOS_HEAT_VISION         188
#define CHAOS_LOW_RENDER          189
#define CHAOS_FULLBRIGHT          190
#define CHAOS_NO_SKY              191
#define CHAOS_SHATTERED_SCREEN    192
#define CHAOS_TV_STATIC           193
#define CHAOS_PORTRAIT_MODE       194
#define CHAOS_AUTO_ROTATE         195
#define CHAOS_BINOCULARS          196
#define CHAOS_LOCK_CAMERA         197
#define CHAOS_NO_MINIMAP          198
#define CHAOS_NEED_GLASSES        199
#define CHAOS_DVD_SCREENSAVER     200
#define CHAOS_ROLL_CREDITS        201
#define CHAOS_BULLET_TIME         202
#define CHAOS_FAKE_TELEPORT       203
#define CHAOS_PAUSE               204
#define CHAOS_NO_CHAOS            205
#define CHAOS_HALF_DURATION       206
#define CHAOS_DOUBLE_DURATION     207
#define CHAOS_DOOMSDAY            208
#define CHAOS_RE_INVOKE           209
#define CHAOS_T_POSE                  210
#define CHAOS_TINY_LEGS               211
#define CHAOS_NOODLE_ARMS             212
#define CHAOS_BOBBLEHEAD              213
#define CHAOS_OWL_HEAD                214
#define CHAOS_LONG_NECK               215
#define CHAOS_PANCAKE_LANDING         216
#define CHAOS_BALLOON_LINK            217
#define CHAOS_HICCUPS                 218
#define CHAOS_SNEEZES                 219
#define CHAOS_DIZZY_ROLLS             220
#define CHAOS_DRAMA_QUEEN             221
#define CHAOS_VICTORY_POSE            222
#define CHAOS_BREAKDANCE              223
#define CHAOS_GLITCHY_LINK            224
#define CHAOS_CARTOON_LEDGE           225
#define CHAOS_PARTY_HATS              226
#define CHAOS_GOOGLY_EYES             227
#define CHAOS_MUSTACHE_DAY            228
#define CHAOS_UPSIDE_DOWN_WORLD       229
#define CHAOS_MOONWALKING_ENEMIES     230
#define CHAOS_FLAT_ENEMIES            231
#define CHAOS_NOODLE_ENEMIES          232
#define CHAOS_JELLY_ENEMIES           233
#define CHAOS_HOME_RUN                234
#define CHAOS_PANCAKE_ENEMIES         235
#define CHAOS_HUGE_NAVI               236
#define CHAOS_CLINGY_FAIRY            237
#define CHAOS_KAMIKAZE                238
#define CHAOS_TINY_SWORD              239
#define CHAOS_GIANT_SWORD             240
#define CHAOS_SWORD_BEAM              241
#define CHAOS_BALLOON_BOMBS           242
#define CHAOS_BOUNCY_BOMBS            243
#define CHAOS_GIANT_BOMBS             244
#define CHAOS_TICKING_HEAD            245
#define CHAOS_OCARINA_SOLO            246
#define CHAOS_RUPEE_SPLASH            247
#define CHAOS_SHY_ITEMS               248
#define CHAOS_CONFETTI_SWORD          249
#define CHAOS_PARTY_POPPERS           250
#define CHAOS_EXPLOSIVE_LANDING       251
#define CHAOS_ROCKET_JUMP             252
#define CHAOS_EXPLODING_RUPEES        253
#define CHAOS_ACHIEVEMENTS            254
#define CHAOS_COMMENTATOR             255
#define CHAOS_DAMAGE_NUMBERS          256
#define CHAOS_POPUP_ADS               257
#define CHAOS_FAKE_CHAT               258
#define CHAOS_MEME_TEXT               259
#define CHAOS_CENSORED                260
#define CHAOS_RATE_ROOM               261
#define CHAOS_TRANSLATION_ERROR       262
#define CHAOS_SLOW_TALKER             263
#define CHAOS_WINGDINGS               264
#define CHAOS_LOADING_SCREEN          265
#define CHAOS_BUFFERING               266
#define CHAOS_EMOJI                   267
#define CHAOS_CAPTCHA                 268
#define CHAOS_SLOT_MACHINE            269
#define CHAOS_COIN_FLIP               270
#define CHAOS_ARE_YOU_SURE            271
#define CHAOS_PINBALL                 272
#define CHAOS_TRAMPOLINE_WALLS        273
#define CHAOS_HELICOPTER              274
#define CHAOS_JETPACK                 275
#define CHAOS_TORNADO                 276
#define CHAOS_BUBBLE_LINK             277
#define CHAOS_RUBBER_LINK             278
#define CHAOS_KILL_CAM                279
#define CHAOS_HIT_STOP                280
#define CHAOS_DRAMATIC_ZOOM           281
#define CHAOS_SPEED_LINES             282
#define CHAOS_CONFETTI_RAIN           283
#define CHAOS_BUBBLES                 284
#define CHAOS_GIANT_FOOTSTEPS         285
#define CHAOS_SLIP_N_SLIDE            286
#define CHAOS_FIRE_TRAIL                287
#define CHAOS_FROST_TOUCH               288
#define CHAOS_DINS_HICCUPS              289
#define CHAOS_LENS_LOCK                 290
#define CHAOS_HOOKSHOT_YANK             291
#define CHAOS_MEGATON_STEPS             292
#define CHAOS_SPIN_TO_WIN               293
#define CHAOS_JUMP_ATTACK_ONLY          294
#define CHAOS_LEAKY_BOMB_BAG            295
#define CHAOS_ARROW_RAIN                296
#define CHAOS_OWL_ADVICE                297
#define CHAOS_STATUE_LINK               298
#define CHAOS_STORM_CLOUD               299
#define CHAOS_HEAT_WAVE                 300
#define CHAOS_QUICKSAND                 301
#define CHAOS_NORTHERN_LIGHTS           302
#define CHAOS_ECLIPSE                   303
#define CHAOS_REWIND_HOUR               304
#define CHAOS_HAUNTED_ROOM              305
#define CHAOS_HAILSTORM                 306
#define CHAOS_METEOR_SHOWER             307
#define CHAOS_SNEAKY_BOMB               308
#define CHAOS_FALLING_CRATE             309
#define CHAOS_SHADOW_HAND               310
#define CHAOS_YOU_DIED                  311
#define CHAOS_STAMINA_BAR               312
#define CHAOS_DODGE_MASTER              313
#define CHAOS_GLASS_ANKLES              314
#define CHAOS_JUMP_BUTTON               315
#define CHAOS_GOOMBA_STOMP              316
#define CHAOS_STAR_POWER                317
#define CHAOS_LIGHTNING_BOLT            318
#define CHAOS_STORM_CIRCLE              319
#define CHAOS_HUNGER                    320
#define CHAOS_NOTHING_PERSONAL          321
#define CHAOS_SWAP_PLACES               322
#define CHAOS_STOP_MOTION               323
#define CHAOS_GRID_WALK                 324
#define CHAOS_ORBIT                     325
#define CHAOS_ROLLING_STONE             326
#define CHAOS_LUNGE                     327
#define CHAOS_BELLY_FLOP                328
#define CHAOS_SLIPPERY_GRIP             329
#define CHAOS_STICKY_WALLS              330
#define CHAOS_HUMAN_CANNONBALL          331
#define CHAOS_GLUED_FEET                332
#define CHAOS_HEALTH_BARS               333
#define CHAOS_ELITE_ENEMY               334
#define CHAOS_BOO_RULES                 335
#define CHAOS_SHRINKING_ENEMIES         336
#define CHAOS_GROWING_ENEMIES           337
#define CHAOS_ENEMY_PINATA              338
#define CHAOS_ENEMY_SWAP                339
#define CHAOS_EXPLODING_POTS            340
#define CHAOS_GRASS_BOMBS               341
#define CHAOS_LIVING_BUSHES             342
#define CHAOS_DROP_IN                   343
#define CHAOS_RESPECTFUL_ENEMIES        344
#define CHAOS_CLUMSY_ENEMIES            345
#define CHAOS_CRT_SCANLINES             346
#define CHAOS_SILENT_FILM               347
#define CHAOS_ENEMY_CAM                 348
#define CHAOS_SURVIVAL_HORROR           349
#define CHAOS_SELFIE_CAM                350
#define CHAOS_ANKLE_CAM                 351
#define CHAOS_SIDE_SCROLLER             352
#define CHAOS_DOLLY_ZOOM                353
#define CHAOS_MOUSE_CURSOR              354
#define CHAOS_INK_SPLATS                355
#define CHAOS_RAINDROPS                 356
#define CHAOS_DEAL_WITH_IT              357
#define CHAOS_BUTTON_MASH               358
#define CHAOS_RED_LIGHT                 359
#define CHAOS_SEARCHLIGHT               360
#define CHAOS_BALANCE_BEAM              361
#define CHAOS_QUICK_DRAW                362
#define CHAOS_BOMB_DEFUSE               363
#define CHAOS_STARING_CONTEST           364
#define CHAOS_THICK_SKIN                365
#define CHAOS_GOLDEN_HOUR               366
#define CHAOS_AMMO_CRATE                367
#define CHAOS_MAGIC_REFILL              368
#define CHAOS_SHARP_SWORD               369
#define CHAOS_FREE_SHOPPING             370
#define CHAOS_BODYGUARD_FAIRY           371
#define CHAOS_TO_BE_CONTINUED           372
#define CHAOS_MUCH_WOW                  373
#define CHAOS_EMERGENCY_MEETING         374
#define CHAOS_WIDE_LINK                 375
#define CHAOS_STONKS                    376
#define CHAOS_THATS_ILLEGAL             377
#define CHAOS_POWER_LEVEL               378
#define CHAOS_DIRECTED_BY               379
#define CHAOS_DEEP_FRIED                380
#define CHAOS_TOUCH_GRASS               381
#define CHAOS_UNSKIPPABLE               382
#define CHAOS_BLUE_SHELL                383
#define CHAOS_BANANA_PEELS              384
#define CHAOS_BULLET_BILL               385
#define CHAOS_KATAMARI                  386
#define CHAOS_FINISH_HIM                387
#define CHAOS_SMASH_PERCENT             388
#define CHAOS_SPIN_DASH                 389
#define CHAOS_CARDBOARD_BOX             390
#define CHAOS_WILD_ENCOUNTER            391
#define CHAOS_INVASION                  392
#define CHAOS_HONK                      393
#define CHAOS_HEARTBEAT                 394
#define CHAOS_COMIC_BOOK                395
#define CHAOS_DIGITAL_RAIN              396
#define CHAOS_CAMCORDER                 397
#define CHAOS_SHRINKING_SCREEN          398
#define CHAOS_GIANT_HUD                 399
#define CHAOS_SPEEDING_TICKET           400
#define CHAOS_COMMERCIAL_BREAK          401
#define CHAOS_MOTION_BLUR               402
#define CHAOS_OVER_THE_SHOULDER         403
#define CHAOS_JUMP_CUTS                 404
#define CHAOS_FLASHLIGHT                405
#define CHAOS_NEWS_TICKER               406
#define CHAOS_GAME_BOY                  407
#define CHAOS_DOUBLE_JUMP               408
#define CHAOS_BLJ                       409
#define CHAOS_MOMENTUM                  410
#define CHAOS_WIDE_TURNS                411
#define CHAOS_CRAB_WALK                 412
#define CHAOS_SIDEHOPS                  413
#define CHAOS_HYDRA                     414
#define CHAOS_BULLET_HELL               415
#define CHAOS_PICKPOCKETS               416
#define CHAOS_PRICE_SURGE               417
#define CHAOS_PANIC_MODE                418
#define CHAOS_TRASH_TALK                419
#define CHAOS_TINY_ARMY                 420
#define CHAOS_FLOATING_ENEMIES          421
#define CHAOS_MAGNETIC_ENEMIES          422
#define CHAOS_LOVESTRUCK                423
#define CHAOS_GIANT_NPCS                424
#define CHAOS_WRONG_LINES               425
#define CHAOS_SPREAD_SHOT               426
#define CHAOS_NEGATIVE_RUPEES           427
#define CHAOS_SWORD_TOSS                428
#define CHAOS_BLOOD_MAGIC               429
#define CHAOS_RUSTY_SWORD               430
#define CHAOS_BOMBCHU_SWAP              431
#define CHAOS_LONGEST_HOOKSHOT          432
#define CHAOS_STUCK_MASK                433
#define CHAOS_HOT_POTATO                434
#define CHAOS_ELECTRIC_WALLS            435
#define CHAOS_DONT_STOP                 436
#define CHAOS_BLOODLUST                 437
#define CHAOS_GLASS_CANNON              438
#define CHAOS_SNIPER_DOT                439
#define CHAOS_GET_OUT                   440
#define CHAOS_NO_HEALING                441
#define CHAOS_HOLD_IT                   442
#define CHAOS_CURSED_TRAIL              443
#define CHAOS_MINE_FIELD                444
#define CHAOS_FORBIDDEN_BUTTON          445
#define CHAOS_MEDUSA                    446
#define CHAOS_STALKER                   447
#define CHAOS_RUPEE_ARMOR               448
#define CHAOS_BOMB_PROOF                449
#define CHAOS_BIG_HEARTS                450
#define CHAOS_THREE_HIT_SHIELD          451
#define CHAOS_SLOW_ENEMIES              452
#define CHAOS_UNSHAKABLE                453
#define CHAOS_PRESS_F                 454
#define CHAOS_SUS                     455
#define CHAOS_HEAD_OUT                456
#define CHAOS_UNO_REVERSE             457
#define CHAOS_ONLY_IN_OHIO            458
#define CHAOS_POV                     459
#define CHAOS_CLICKBAIT               460
#define CHAOS_YEET                    461
#define CHAOS_CREEPER                 462
#define CHAOS_TETRIS                  463
#define CHAOS_WEAPON_DURABILITY       464
#define CHAOS_DOOM_FACE               465
#define CHAOS_GRUNT_BIRTHDAY          466
#define CHAOS_HOTLINE                 467
#define CHAOS_KIRBY                   468
#define CHAOS_BATTLE_SCREEN           469
#define CHAOS_RING_LOSS               470
#define CHAOS_SMASH_BALL              471
#define CHAOS_NOOK_LOAN               472
#define CHAOS_GETTING_OVER_IT         473
#define CHAOS_QWOP                    474
#define CHAOS_FLASHBACK               475
#define CHAOS_PLOT_TWIST              476
#define CHAOS_STUDIO_AUDIENCE         477
#define CHAOS_PREVIOUSLY_ON           478
#define CHAOS_DRAMATIC_DEATH          479
#define CHAOS_DREAM_SEQUENCE          480
#define CHAOS_VILLAIN_MONOLOGUE       481
#define CHAOS_CLIFFHANGER             482
#define CHAOS_BEHIND_THE_SCENES       483
#define CHAOS_OPENING_CREDITS         484
#define CHAOS_COOL_GUYS               485
#define CHAOS_PHOTO_FILTERS           486
#define CHAOS_HELPFUL_ASSISTANT       487
#define CHAOS_HELMET_CAM              488
#define CHAOS_FILM_NOIR               489
#define CHAOS_JUMPSCARE               490
#define CHAOS_GIGACHAD                491
#define CHAOS_ENEMY_SHIELDS           492
#define CHAOS_TWINS                   493
#define CHAOS_HUNGRY_ENEMIES          494
#define CHAOS_SORE_LOSERS             495
#define CHAOS_HECKLERS                496
#define CHAOS_BOUNTY_TARGET           497
#define CHAOS_PACK_TACTICS            498
#define CHAOS_GRUDGE_HOLDER           499
#define CHAOS_HEALERS                 500
#define CHAOS_ADAPTIVE_ENEMIES        501
#define CHAOS_REVENGE                 502
#define CHAOS_HIT_AND_RUN             503
#define CHAOS_FRONT_ARMOR             504
#define CHAOS_ELEMENTAL_ENEMIES       505
#define CHAOS_MEGA_ARROWS             506
#define CHAOS_STICKY_BOMBS            507
#define CHAOS_HOMING_BOMBCHUS         508
#define CHAOS_BOOMERANG_THROWS        509
#define CHAOS_HEAVY_SWORD             510
#define CHAOS_MYSTERY_ARROWS          511
#define CHAOS_ITEM_COOLDOWN           512
#define CHAOS_LOOT_BOXES              513
#define CHAOS_PAY_TO_WIN              514
#define CHAOS_DLC_ITEMS               515
#define CHAOS_TRIPLE_BOMBS            516
#define CHAOS_MIRROR_DAMAGE           517
#define CHAOS_EXPLODING_DOORS         518
#define CHAOS_LASER_GRID              519
#define CHAOS_SQUARE_ONE              520
#define CHAOS_VAMPIRE                 521
#define CHAOS_NO_PAUSE                522
#define CHAOS_CURSED_BLADE            523
#define CHAOS_OVERHEAT                524
#define CHAOS_ANKLE_WEIGHTS           525
#define CHAOS_MUSCLE_LINK             526
#define CHAOS_PUPPET_STRINGS          527
#define CHAOS_CUCCO_HEAD              528
#define CHAOS_ANIME_RUN               529
#define CHAOS_SWEATY_LINK             530
#define CHAOS_CLOWN_SHOES             531
#define CHAOS_TRIVIA_TIME             532
#define CHAOS_ACCORDION_LINK          533
#define CHAOS_WRONG_WAY_JOINTS        534
#define CHAOS_PUDDLE_LINK             535
#define CHAOS_SNOWBALL_LINK           536
#define CHAOS_HOT_PANTS               537
#define CHAOS_STILTS                  538
#define CHAOS_LONG_NOSE               539
#define CHAOS_OVERPACKED              540
#define CHAOS_PAPER_PLANE             541
#define CHAOS_SLEEPY_LINK             542
#define CHAOS_BAD_BEANS               543
#define CHAOS_SPARE_PARTS             544
#define CHAOS_TWO_HEADED_LINK         545
#define CHAOS_HES_A_PHANTOM           546
#define CHAOS_OFFICE_CHAIR            547
#define CHAOS_BUCKET_HEAD             548
#define CHAOS_STUCK_IN_A_POT          549
#define CHAOS_OLD_MAN_LINK            550
#define CHAOS_BABY_LINK               551
#define CHAOS_RUBBER_BAND             552
#define CHAOS_WRECKING_BALL           553
#define CHAOS_FROG_HOPS               554
#define CHAOS_GOLF_LINK               555
#define CHAOS_ROUGH_SEAS              556
#define CHAOS_PATCHWORK_FLOOR         557
#define CHAOS_GRAND_ENTRANCE          558
#define CHAOS_EPONA_MODE              559
#define CHAOS_WIND_UP_LINK            560
#define CHAOS_CAGE_MATCH              561
#define CHAOS_SLIME_TRAILS            562
#define CHAOS_EVERYONE_IS_LINK        563
#define CHAOS_REINFORCEMENTS          564
#define CHAOS_TIME_BOMB_ENEMIES       565
#define CHAOS_VENGEFUL_GHOSTS         566
#define CHAOS_ROLLING_ENEMIES         567
#define CHAOS_HONORABLE_DUEL          568
#define CHAOS_CEILING_CRAWLERS        569
#define CHAOS_HUG_IT_OUT              570
#define CHAOS_BURROWERS               571
#define CHAOS_ON_STRIKE               572
#define CHAOS_SHAPESHIFTERS           573
#define CHAOS_BACKWARDS_DAY           574
#define CHAOS_HIDE_AND_SEEK           575
#define CHAOS_WILL_YOU_MARRY_ME       576
#define CHAOS_GIANT_CUCCO             577
#define CHAOS_WALK_THE_DOG            578
#define CHAOS_FLASH_MOB               579
#define CHAOS_FISH_SLAP               580
#define CHAOS_FLAIL                   581
#define CHAOS_STUCK_SWORD             582
#define CHAOS_HEALING_BLADE           583
#define CHAOS_RIDE_THE_ARROW          584
#define CHAOS_ENDLESS_POTS            585
#define CHAOS_BOMB_GARDEN             586
#define CHAOS_TIDAL_WAVE              587
#define CHAOS_CRUSHING_WALLS          588
#define CHAOS_RISING_FLOOD            589
#define CHAOS_GIANT_FOOT              590
#define CHAOS_FIREFLY_NIGHT           591
#define CHAOS_COBWEBS                 592
#define CHAOS_OVERGROWN               593
#define CHAOS_POLTERGEIST             594
#define CHAOS_EYES_EVERYWHERE         595
#define CHAOS_FAULT_LINE              596
#define CHAOS_DUST_DEVILS             597
#define CHAOS_LIGHTNING_ROD           598
#define CHAOS_ANGRY_SUN               599
#define CHAOS_SKY_INVADERS            600
#define CHAOS_CHAINED_TOGETHER        601
#define CHAOS_BOARD_GAME              602
#define CHAOS_FLY_SWATTER             603
#define CHAOS_SHIELD_THROW            604
#define CHAOS_COFFIN_DANCE            605
#define CHAOS_SKIBIDI_POTS            606
#define CHAOS_BONK_JAIL               607
#define CHAOS_LASER_EYES              608
#define CHAOS_DOVE_JUMP               609
#define CHAOS_TROLLEY_PROBLEM         610
#define CHAOS_BEN                     611
#define CHAOS_BLANK_WORLD             612
#define CHAOS_ARROW_CAM               613
#define CHAOS_CLUMSY_CAMERAMAN        614
#define CHAOS_WINDSHIELD              615
#define CHAOS_FLY_ON_THE_SCREEN       616
#define CHAOS_FISH_TANK               617
#define CHAOS_GETTING_CLOSER          618
#define CHAOS_SILHOUETTE              619
#define CHAOS_DOUBLE_VISION           620
#define CHAOS_YO_YO_CAM               621
#define CHAOS_POISONED                622
#define CHAOS_TOLL_BOOTH              623
#define CHAOS_DANCE_BATTLE            624
#define CHAOS_KARMA                   625
#define CHAOS_POP_QUIZ                626
#define CHAOS_DAMAGE_DICE             627
#define CHAOS_SPOTLIGHT_HOG           628
#define CHAOS_RUNNING_OUT_OF_AIR      629
#define CHAOS_BOMB_JUGGLER            630
#define CHAOS_FEED_THE_CHAOS          631
#define CHAOS_CHAIN_REACTION          632
#define CHAOS_BRIBE                   633
#define CHAOS_MOTION_METER            634
#define CHAOS_WHO_KNOWS_HOW_LONG      635
#define CHAOS_CHANNEL_SURFING         636
#define CHAOS_FIGHT_IT_OFF            637
#define CHAOS_SLINKY_LINK       638
#define CHAOS_BUBBLEGUM         639
#define CHAOS_LEAKY_BALLOON     640
#define CHAOS_TOY_BRICK_LINK    641
#define CHAOS_SNAIL_SHELL       642
#define CHAOS_HOT_SAUCE         643
#define CHAOS_GIANT_HANDS       644
#define CHAOS_SKELETON_LINK     645
#define CHAOS_GLASS_LINK        646
#define CHAOS_BONELESS          647
#define CHAOS_RUNAWAY_LEGS      648
#define CHAOS_SUNBURN           649
#define CHAOS_RUBBER_ARM        650
#define CHAOS_GOTTA_GO          651
#define CHAOS_KITE_LINK         652
#define CHAOS_BACK_TO_BACK      653
#define CHAOS_STOP_HITTING_YOURSELF   654
#define CHAOS_BOUNCY_CASTLE     655
#define CHAOS_FIRECRACKER_SHOES 656
#define CHAOS_LOG_ROLLING       657
#define CHAOS_FLYING_CARPET     658
#define CHAOS_ROPE_SWING        659
#define CHAOS_SHUFFLEBOARD      660
#define CHAOS_MIMICS            661
#define CHAOS_ANGRY_PARENTS     662
#define CHAOS_FOOD_FIGHT        663
#define CHAOS_SUBSTITUTION      664
#define CHAOS_CUCCO_CAVALRY     665
#define CHAOS_GRABBY_SHADOWS    666
#define CHAOS_JACK_IN_THE_BOX   667
#define CHAOS_SUMO_RING         668
#define CHAOS_CONGA_LINE        669
#define CHAOS_TAX_COLLECTORS    670
#define CHAOS_COW_STAMPEDE      671
#define CHAOS_DOGPILE           672
#define CHAOS_MIME_ATTACK       673
#define CHAOS_STRICT_GRANDMA    674
#define CHAOS_LOUDMOUTH         675
#define CHAOS_SPECIAL_DELIVERY  676
#define CHAOS_PUSHY_SALESMAN    677
#define CHAOS_MISTAKEN_IDENTITY 678
#define CHAOS_SKUNKED           679
#define CHAOS_SQUEAKY_HAMMER    680
#define CHAOS_OVERGROWN_SWORD   681
#define CHAOS_RUBBER_SWORD      682
#define CHAOS_PROP_SWORD        683
#define CHAOS_FRYING_PAN        684
#define CHAOS_PLUNGER           685
#define CHAOS_LEAF_BLOWER       686
#define CHAOS_BACKFIRE          687
#define CHAOS_HAUNTED_BACKPACK  688
#define CHAOS_HEARTS_FOR_AMMO   689
#define CHAOS_CAT_TOY           690
#define CHAOS_CATCH_OF_THE_DAY  691
#define CHAOS_MAGNIFYING_GLASS  692
#define CHAOS_DINNER_TABLE      693
#define CHAOS_GEYSERS           694
#define CHAOS_VOLCANO           695
#define CHAOS_SINKHOLES         696
#define CHAOS_FALLING_UP        697
#define CHAOS_SWINGING_AXES     698
#define CHAOS_STEAMROLLER       699
#define CHAOS_GAS_LEAK          700
#define CHAOS_LIT_FUSE          701
#define CHAOS_TURNTABLE         702
#define CHAOS_LOOSE_PORTALS     703
#define CHAOS_SOMETHING_IN_THE_FOG    704
#define CHAOS_BALL_PIT          705
#define CHAOS_ICICLES           706
#define CHAOS_SLIDING_PUZZLE    707
#define CHAOS_ECHOLOCATION      708
#define CHAOS_CAT_IN_THE_WAY    709
#define CHAOS_SWORD_CAM         710
#define CHAOS_WRONG_HERO        711
#define CHAOS_FAIRY_CAM         712
#define CHAOS_MOSAIC            713
#define CHAOS_HAND_CRANK_LAMP   714
#define CHAOS_THIS_IS_FINE      715
#define CHAOS_PURPLE_SHAKE      716
#define CHAOS_FREAK_ACCIDENTS   717
#define CHAOS_TOAST_CAT         718
#define CHAOS_GHOST_PEPPER      719
#define CHAOS_DO_NOT_PRESS      720
#define CHAOS_TYRANT            721
#define CHAOS_NIGHT_SHIFT       722
#define CHAOS_POWER_PELLET      723
#define CHAOS_CROSS_BLAST       724
#define CHAOS_ANGRY_CUCCOS      725
#define CHAOS_BONFIRE           726
#define CHAOS_THWOMPS           727
#define CHAOS_SANITY_METER      728
#define CHAOS_TWO_BUTTONS       729
#define CHAOS_ORDER_IN_THE_COURT      730
#define CHAOS_WHEEL_OF_MISFORTUNE     731
#define CHAOS_LIBRARY_RULES     732
#define CHAOS_SOUL_CHAIN        733
#define CHAOS_CURSED_IDOL       734
#define CHAOS_PAY_PER_STEP      735
#define CHAOS_BUTTERFLY_EFFECT  736
#define CHAOS_HOLD_YOUR_FIRE    737
#define CHAOS_HOT_SHOWER        738
#define CHAOS_DAM_BREAK         739
#define CHAOS_BROKEN_TIMER      740
#define CHAOS_AFTERSHOCKS       741
#define CHAOS_NEW_ROOM_NEW_RULES      742
#define CHAOS_BAR_BITES_BACK    743
#define CHAOS_LATE_NOTICE       744
#define CHAOS_SALT_IN_THE_WOUND 745
#define CHAOS_NO_REST           746
#define CHAOS_CHAOS_FORECAST    747
#define CHAOS_STUCK_ON_REPEAT   748
#define CHAOS_RUNAWAY_BAR       749
#define CHAOS_KILL_SWITCH       750
#define CHAOS_ONE_UPPER         751
#define CHAOS_MUSICAL_CHAIRS    752
#define CHAOS_SWING_AND_SWAP    753
#define CHAOS_RAINING_CHAOS     754
#define CHAOS_DEADLINE          755
#define CHAOS_TRIGGER_HAPPY     756
#define CHAOS_NIGHT_OWL         757
#define CHAOS_KICK_HIM_WHEN_DOWN      758
#define CHAOS_CUT_OFF_ONE_HEAD  759
#define CHAOS_SLEEPER_AGENTS    760
#define CHAOS_PERFECT_PAIRS     761
#define CHAOS_CHAOS_GENERATOR   762
#define CHAOS_SNOWBALL_EFFECT   763
#define CHAOS_NO_LOITERING      764
#define CHAOS_TRIPWIRES         765
#define CHAOS_AUTO_RENEWAL      766
#define CHAOS_SIDE_EFFECTS      767
#define CHAOS_WINNING_STREAK    768
#define CHAOS_FOUR_LITTLE_BARS  769
#define CHAOS_DEAD_MANS_SWITCH  770
#define CHAOS_VENDING_MACHINE   771
#define CHAOS_NEEDY_BAR         772
#define CHAOS_FALSE_ALARMS      773
#define CHAOS_POPCORN_BELLY     774
#define CHAOS_TOP_HEAVY         775
#define CHAOS_MOTH_BRAIN        776
#define CHAOS_SPONGE_LINK       777
#define CHAOS_CUCKOO_CLOCK      778
#define CHAOS_INCHWORM          779
#define CHAOS_BEEHIVE_HAT       780
#define CHAOS_GOLDFISH_BRAIN    781
#define CHAOS_SHAKEN_SODA       782
#define CHAOS_LOBSTER_HANDS     783
#define CHAOS_FLEAS             784
#define CHAOS_MOLE_ROLLS        785
#define CHAOS_TWO_LEFT_FEET     786
#define CHAOS_HUNGRY_HAT        787
#define CHAOS_BURIED_TO_THE_NECK      788
#define CHAOS_YO_YO_LINK        789
#define CHAOS_KNOTTED_ARMS      790
#define CHAOS_HAMSTER_BALL      791
#define CHAOS_SKIPPING_STONE    792
#define CHAOS_BALLET            793
#define CHAOS_DRAGGED_ALONG     794
#define CHAOS_HOPSCOTCH         795
#define CHAOS_WRESTLERS         796
#define CHAOS_GONE_FISHING      797
#define CHAOS_BELLY_FLOPPERS    798
#define CHAOS_BAD_BREATH        799
#define CHAOS_ROCKET_PACKS      800
#define CHAOS_ON_THE_BEAT       801
#define CHAOS_MOVING_DAY        802
#define CHAOS_BOXING_KANGAROO   803
#define CHAOS_UNDERFOOT         804
#define CHAOS_KICK_ME           805
#define CHAOS_ANT_COLONY        806
#define CHAOS_VACUUM_CLEANER    807
#define CHAOS_EGG_BOMBS         808
#define CHAOS_POWER_CHORD       809
#define CHAOS_REACTIVE_SHIELD   810
#define CHAOS_DOWN_CAME_THE_SPIDER    811
#define CHAOS_TUMBLEWEEDS       812
#define CHAOS_SPRING_CLEANING   813
#define CHAOS_THIN_ICE          814
#define CHAOS_BEACH_BALL        815
#define CHAOS_OPEN_GRAVE        816
#define CHAOS_SPRINKLERS        817
#define CHAOS_KALEIDOSCOPE      818
#define CHAOS_GLASS_FLOOR       819
#define CHAOS_SWING_SET         820
#define CHAOS_STOLEN_CAMERA     821
#define CHAOS_MAP_ONLY          822
#define CHAOS_PERISCOPE         823
#define CHAOS_BORING            824
#define CHAOS_SHARK_IN_THE_GRASS      825
#define CHAOS_ITS_RAINING_LINKS 826
#define CHAOS_THIS_IS_HYRULE    827
#define CHAOS_HYRULE_MAN        828
#define CHAOS_SPEAK_TO_THE_MANAGER    829
#define CHAOS_SLAP_CONTEST      830
#define CHAOS_GET_OVER_HERE     831
#define CHAOS_DISAPPEARING_TILES      832
#define CHAOS_PIRANHA_POTS      833
#define CHAOS_CLOUD_RIDER       834
#define CHAOS_DONT_DISTURB_HER  835
#define CHAOS_GRAVITY_GUN       836
#define CHAOS_PONG              837
#define CHAOS_FRUIT_SLICER      838
#define CHAOS_JUMP_ROPE         839
#define CHAOS_MANUAL_BREATHING  840
#define CHAOS_DETENTION         841
#define CHAOS_TOWER_OF_PLATES   842
#define CHAOS_COLOR_CALL        843
#define CHAOS_MAX               844

/* Words of ChaosConfig.effects: room for CHAOS_MAX effects, one bit each */
#define CHAOS_WORDS             ((CHAOS_MAX + 31) / 32)

/* The settings: a file the generator adds at this address
 * (lib/combo/randomizer/custom-chaos.ts), read by the module once */
#define CHAOS_CONFIG_VROM       0xf1600000

/* The effects' names, as the Chaos page has them: a file the generator adds
 * at this address, read by the module only when it shows a name, as the game
 * reads a text box. First a ChaosNameAt for each effect in its order: where in
 * the file its name is, and the sound it starts with (0: none, it makes its
 * own, or Chaos Sounds is off). There: a byte for its icon (GLYPH_*), the name
 * (less than CHAOS_NAME_SIZE characters and a zero), its hint (what shows next
 * to the name: less than CHAOS_HINT_SIZE and a zero; none with Chaos Hints
 * off). (FAIRY_NAME: the file says "Navi", the module puts "Tatl" in
 * Majora's Mask.)
 * In a hint, 1 to 14 are the font's button icons (ART_A...), and: */
#define CHAOS_HINT_BADGE        0x10    /* + ART_HEART...: a badge */
#define CHAOS_HINT_PAD          0x14    /* The small stick */
#define CHAOS_NAMES_VROM        0xf1700000
#define CHAOS_NAME_SIZE         24
#define CHAOS_HINT_SIZE         16

typedef struct
{
    u16 name;
    u16 sound;
}
ChaosNameAt;

typedef struct
{
    u32 effects[CHAOS_WORDS];   /* Bit i: effect i can be picked (its switch on the Chaos page) */
    u16 interval;               /* Seconds between two effects */
    u16 metaInterval;           /* Seconds between two meta effects (0: none) */
    u16 length[CHAOS_MAX];      /* Seconds effect i lasts (0: it happens once) */
}
ChaosConfig;

/* Entry points of the module, called by the payload (src/common/chaos.c) */
typedef struct
{
    void (*update)(PlayState* play);            /* Every frame of normal play, pause included (Multi_Update) */
    void (*draw)(PlayState* play, int hud);     /* After the frame's update, before its drawing. hud: draw the effect timer */
    void (*postDraw)(PlayState* play);          /* Right after the frame's drawing */
    void (*limb)(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);  /* A limb of Link, while ChaosInfo.limbHook is set */
#if defined(GAME_OOT)
    void (*leave)(PlayState* play);             /* The game goes to the title or file select screen */
#endif
}
ChaosApi;

/*
 * Effect packs: more effects in modules of their own
 * (src/common/ovl/actors/Custom_Chaos_<Name>/), which the Chaos module loads
 * only while one of their effects is on, and frees again a little after. The
 * module calls the packs in this order (the Basic ones first: they read the
 * pad before the others, as when they were in the module).
 */
#define CHAOS_PACKS             67
#define CHAOS_PACK_BASIC        0       /* Custom_Chaos_Basic: controls.c and link.c of the first two lists */
#define CHAOS_PACK_BASIC_SCREEN 1       /* Custom_Chaos_BasicScreen: screen.c of the first two lists */
#define CHAOS_PACK_BASIC_WORLD  2       /* Custom_Chaos_BasicWorld: world.c and combat.c of the first two lists */
#define CHAOS_PACK_BASIC_CROWD  3       /* Custom_Chaos_BasicCrowd: crowd.c of the first two lists */
#define CHAOS_PACK_FUN          4       /* Custom_Chaos_Fun: gags.c of the third list */
#define CHAOS_PACK_PLUS         5       /* Custom_Chaos_Plus: view.c of the fourth list */
#define CHAOS_PACK_MEME         6       /* Custom_Chaos_Meme: games.c of the fifth list */
#define CHAOS_PACK_DARE         7       /* Custom_Chaos_Dare: dares.c of the fifth list */
#define CHAOS_PACK_SHOW         8       /* Custom_Chaos_Show: games.c of the sixth list */
#define CHAOS_PACK_BRAWL        9       /* Custom_Chaos_Brawl: foes.c of the sixth list */
#define CHAOS_PACK_FUN_BODY     10      /* Custom_Chaos_FunBody: body.c and moves.c of the third list */
#define CHAOS_PACK_FUN_PROPS    11      /* Custom_Chaos_FunProps: props.c of the third list */
#define CHAOS_PACK_PLUS_GEAR    12      /* Custom_Chaos_PlusGear: gear.c of the fourth list */
#define CHAOS_PACK_PLUS_SKY     13      /* Custom_Chaos_PlusSky: sky.c of the fourth list */
#define CHAOS_PACK_PLUS_FOES    14      /* Custom_Chaos_PlusFoes: foes.c of the fourth list */
#define CHAOS_PACK_PLUS_ARCADE  15      /* Custom_Chaos_PlusArcade: arcade.c and motion.c of the fourth list */
#define CHAOS_PACK_PLUS_TRIALS  16      /* Custom_Chaos_PlusTrials: trials.c of the fourth list */
#define CHAOS_PACK_MEME_JOKES   17      /* Custom_Chaos_MemeJokes: jokes.c of the fifth list */
#define CHAOS_PACK_MEME_TV      18      /* Custom_Chaos_MemeTv: tv.c of the fifth list */
#define CHAOS_PACK_DARE_MOBS    19      /* Custom_Chaos_DareMobs: mobs.c of the fifth list */
#define CHAOS_PACK_DARE_GEAR    20      /* Custom_Chaos_DareGear: moves.c, items.c and luck.c of the fifth list, and crossover.c (Bees in OoT, Arwing Attack in MM) */
#define CHAOS_PACK_SHOW_MEMES   21      /* Custom_Chaos_ShowMemes: memes.c of the sixth list */
#define CHAOS_PACK_SHOW_SCREEN  22      /* Custom_Chaos_ShowScreen: screen.c of the sixth list */
#define CHAOS_PACK_SHOW_SCENES  23      /* Custom_Chaos_ShowScenes: scenes.c of the sixth list */
#define CHAOS_PACK_BRAWL_GEAR   24      /* Custom_Chaos_BrawlGear: gear.c of the sixth list */
#define CHAOS_PACK_BRAWL_BODY   25      /* Custom_Chaos_BrawlBody: body.c and dares.c of the sixth list */
#define CHAOS_PACK_BRAWL_TRIVIA 26      /* Custom_Chaos_BrawlTrivia: trivia.c of the third list */
#define CHAOS_PACK_WILD_BODY    27      /* Custom_Chaos_WildBody: body.c of the seventh list */
#define CHAOS_PACK_WILD_WEAR    28      /* Custom_Chaos_WildWear: wear.c of the seventh list */
#define CHAOS_PACK_WILD_MOVES   29      /* Custom_Chaos_WildMoves: moves.c of the seventh list */
#define CHAOS_PACK_WILD_FOES    30      /* Custom_Chaos_WildFoes: foes.c of the seventh list */
#define CHAOS_PACK_WILD_CROWD   31      /* Custom_Chaos_WildCrowd: crowd.c of the seventh list */
#define CHAOS_PACK_WILD_BEASTS  32      /* Custom_Chaos_WildBeasts: beasts.c of the seventh list */
#define CHAOS_PACK_WILD_GEAR    33      /* Custom_Chaos_WildGear: gear.c of the seventh list */
#define CHAOS_PACK_WILD_WORLD   34      /* Custom_Chaos_WildWorld: world.c of the seventh list */
#define CHAOS_PACK_WILD_HAUNT   35      /* Custom_Chaos_WildHaunt: haunt.c of the seventh list */
#define CHAOS_PACK_WILD_MEMES   36      /* Custom_Chaos_WildMemes: memes.c of the seventh list */
#define CHAOS_PACK_WILD_LENS    37      /* Custom_Chaos_WildLens: lens.c of the seventh list */
#define CHAOS_PACK_WILD_DARES   38      /* Custom_Chaos_WildDares: dares.c of the seventh list */
#define CHAOS_PACK_ZANY_META    39      /* Custom_Chaos_ZanyMeta: bar.c of the eighth list */
#define CHAOS_PACK_ZANY_BODY    40      /* Custom_Chaos_ZanyBody: body.c of the eighth list */
#define CHAOS_PACK_ZANY_LIMBS   41      /* Custom_Chaos_ZanyLimbs: limbs.c of the eighth list */
#define CHAOS_PACK_ZANY_MOVES   42      /* Custom_Chaos_ZanyMoves: moves.c of the eighth list */
#define CHAOS_PACK_ZANY_FOES    43      /* Custom_Chaos_ZanyFoes: foes.c of the eighth list */
#define CHAOS_PACK_ZANY_FOLK    44      /* Custom_Chaos_ZanyFolk: folk.c of the eighth list */
#define CHAOS_PACK_ZANY_GEAR    45      /* Custom_Chaos_ZanyGear: gear.c of the eighth list */
#define CHAOS_PACK_ZANY_SKY     46      /* Custom_Chaos_ZanySky: sky.c of the eighth list */
#define CHAOS_PACK_ZANY_GROUND  47      /* Custom_Chaos_ZanyGround: ground.c of the eighth list */
#define CHAOS_PACK_ZANY_LENS    48      /* Custom_Chaos_ZanyLens: lens.c of the eighth list */
#define CHAOS_PACK_ZANY_MEMES   49      /* Custom_Chaos_ZanyMemes: memes.c of the eighth list */
#define CHAOS_PACK_ZANY_GAMES   50      /* Custom_Chaos_ZanyGames: games.c of the eighth list */
#define CHAOS_PACK_ZANY_DARES   51      /* Custom_Chaos_ZanyDares: dares.c of the eighth list */
#define CHAOS_PACK_ZANY_CROWD   52      /* Custom_Chaos_ZanyCrowd: crowd.c of the eighth list */
#define CHAOS_PACK_ZANY_TRIALS  53      /* Custom_Chaos_ZanyTrials: trials.c of the eighth list */
#define CHAOS_PACK_LOONY_META   54      /* Custom_Chaos_LoonyMeta: rules.c of the ninth list */
#define CHAOS_PACK_LOONY_THINGS 55      /* Custom_Chaos_LoonyThings: things.c of the ninth list */
#define CHAOS_PACK_LOONY_BODY   56      /* Custom_Chaos_LoonyBody: body.c of the ninth list */
#define CHAOS_PACK_LOONY_LIMBS  57      /* Custom_Chaos_LoonyLimbs: limbs.c of the ninth list */
#define CHAOS_PACK_LOONY_MOVES  58      /* Custom_Chaos_LoonyMoves: moves.c of the ninth list */
#define CHAOS_PACK_LOONY_FOES   59      /* Custom_Chaos_LoonyFoes: foes.c of the ninth list */
#define CHAOS_PACK_LOONY_FOLK   60      /* Custom_Chaos_LoonyFolk: folk.c of the ninth list */
#define CHAOS_PACK_LOONY_GEAR   61      /* Custom_Chaos_LoonyGear: gear.c of the ninth list */
#define CHAOS_PACK_LOONY_WORLD  62      /* Custom_Chaos_LoonyWorld: world.c of the ninth list */
#define CHAOS_PACK_LOONY_LENS   63      /* Custom_Chaos_LoonyLens: lens.c of the ninth list */
#define CHAOS_PACK_LOONY_MEMES  64      /* Custom_Chaos_LoonyMemes: memes.c of the ninth list */
#define CHAOS_PACK_LOONY_GAMES  65      /* Custom_Chaos_LoonyGames: games.c of the ninth list */
#define CHAOS_PACK_LOONY_DARES  66      /* Custom_Chaos_LoonyDares: dares.c of the ninth list */
#define CHAOS_PACK_TEST         CHAOS_PACKS     /* Custom_Chaos_Test: no effects, Chaos Test Mode's picker. In the ROM, and always in memory, with the mode on */

/*
 * The module and its packs are files that the generator adds, only to seeds
 * with Chaos Mode, and only the packs that one of the effects that can be
 * picked is in (lib/combo/randomizer/custom-chaos.ts): a game's module at
 * CHAOS_MODULE_VROM, pack i at CHAOS_PACK_VROM(i)
 */
#if defined(GAME_OOT)
# define CHAOS_MODULE_VROM      0xf1800000
#else
# define CHAOS_MODULE_VROM      0xf1b00000
#endif
#define CHAOS_PACK_VROM(pack)   (CHAOS_MODULE_VROM + 0x20000 + (pack) * 0x8000)

/* A pack's file is packed (lib/build/pack-chaos.ts, Custom_Chaos_Reader),
 * after how long it was: 4 bytes. Majora's Mask's are what they have of their
 * own after Ocarina of Time's of the same number, at this address. The codes
 * all of them are written with are in one more file */
#define CHAOS_PACK_OOT_VROM(pack)   (0xf1800000 + 0x20000 + (pack) * 0x8000)
#define CHAOS_CODES_VROM            0xf1e70000

/* What reads the packs and the models (Custom_Chaos_Reader), in a file like the module's: there only while it does */
#if defined(GAME_OOT)
# define CHAOS_READER_VROM      0xf1e40000
#else
# define CHAOS_READER_VROM      0xf1e50000
#endif

/* Their little textures (Custom_Chaos/art.c), then their models
 * (Custom_Chaos/chaos_3d.inc), the same for both games */
#define CHAOS_ART_VROM          0xf1e00000
#define CHAOS_MODELS_VROM       0xf1e80000

/* The end of the module's or a pack's file, made by packages/tools/src/zovlc.c:
 * its code and data come first, then its relocations */
typedef struct
{
    u32 image;      /* How long its code and data are */
    u32 memory;     /* What it takes in memory, with what starts as zeros (never more than its whole file) */
    u32 vram;       /* The address it was linked for */
    u32 api;        /* What it offers, at that address: its ChaosApi, or a pack's parts (Custom_Chaos/chaos_local.h) */
}
ChaosModuleEnd;

/* What the payload and the module share */
typedef struct
{
    u32 move;       /* How far the module is loaded from where it was linked: its packs use it by name */
    u8  limbHook;   /* Set by the module while it draws Link with an effect that changes his limbs (Big Head Mode, T-Pose...) */
    u8  hudHidden;  /* The same: no HUD this frame, for what the payload adds to it (OoT's D-pad items, drawn after the frame) */
    u8  places;     /* Counts the places loaded (hookPlay_Init): each has new lights, actors and a new Link, and in MM the game's own memory starts over */
}
ChaosInfo;

extern ChaosInfo        gChaosInfo;
extern const ChaosApi*  gChaos;     /* NULL until the module is loaded (Chaos_Load) */

/* src/common/chaos.c */
const ChaosApi* Chaos_Load(void);
const void* Chaos_LoadModule(void* dst, u32 size);      /* Its file is at dst, from malloc. Returns its `api` */
void Chaos_Update(PlayState* play);     /* Multi_Update, after Pranks_Update */
void Chaos_PreDraw(PlayState* play);    /* OoT: Play_Main's call of Play_Draw. MM: Play_DrawMainWrapper */
void Chaos_PostDraw(PlayState* play);
#if defined(GAME_OOT)
void Chaos_Leave(PlayState* play);      /* Play_MainWrapper's last frame, when what comes next isn't normal play */
#endif
void Chaos_Limb(PlayState* play, int limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot);  /* The end of the player's override limb hooks, while ChaosInfo.limbHook is set */

#endif
