#ifndef CUSTOM_CHAOS_MODELS_H
#define CUSTOM_CHAOS_MODELS_H

/* Fork: Chaos Mode, the models in chaos_models.bin (K3_Model): made by
 * scripts/chaos-models.py, do not edit, run it again */
enum
{
    K3M_BOMB,            /* Twenty units wide, its middle at the origin; the color given: its body */
    K3M_HEN,             /* Thirty units tall, her feet at the origin. The color given: her feathers. Her wings: hen_wing */
    K3M_HEN_WING,        /* The left one (+x), from its shoulder at the origin, folded back */
    K3M_HEN_HEAD,        /* Over Link's own, in his head's frame (Pack_HeadFrame's units) */
    K3M_CARTON,          /* A parcel 44 units wide over Link: its flaps not quite shut, a hole to look out of, stamps */
    K3M_POGO,            /* As the effect places it: Link's feet at the origin, the shaft 8 in front of him. Its spring: coil */
    K3M_COIL,            /* A spring 10 units long, from the origin up, 5 wide: stretched by its height */
    K3M_RUBBER_FOOT,     /* What a pogo stick lands on, its bottom at the origin */
    K3M_BALLOON,         /* From its knot at the origin; the color given: its rubber */
    K3M_PARTY_HAT,       /* Its brim around the origin; the color given: its paper */
    K3M_MUSTACHE,        /* Under Link's nose, in his head's frame: full in the middle, its ends curled up */
    K3M_SHADES,          /* Sunglasses, in Link's head's frame: heavy frames, dark lenses that catch the light */
    K3M_BULWARK,         /* An enemy's front armor: 20 units for its width and its height, sized to the enemy */
    K3M_MINE,            /* 32 units wide, its lamp's place at y 5. Hazard stripes around its side */
    K3M_EMITTER,         /* A beam's end: a lens at the origin facing +z, its housing behind it on a foot */
    K3M_BANANA,          /* A peel dropped on the ground: its stem up, four strips slumped around it */
    K3M_CONCH,           /* The Comet Conch: a sea snail's shell, coiled around y, its mouth to +z */
    K3M_HOWITZER,        /* A great brass round, 44 long, flying to +z */
    K3M_HISSBULB,        /* The Hiss Bulb, 27 units tall: a plant that walks up and bursts. The color given: its bulb. It walks on hiss_root */
    K3M_HISS_ROOT,       /* One of its legs, from its hip at the origin */
    K3M_SKIFF,           /* The Wasp Skiff: a brass hull, a glass nose, engines on two arms, sails behind */
    K3M_BEE,             /* Fat and furry, facing +z, about 20 long; its wings: bee_wing */
    K3M_BEE_WING,        /* The left ones (+x), from its back at the origin */
    K3M_WRAITH,          /* The Hollow: a cloak with nobody in it, 90 tall, its middle at the origin. Its sleeves: wraith_arm */
    K3M_WRAITH_ARM,      /* The left one (+x), from its shoulder at the origin, reaching to +z: a wide sleeve, bony fingers */
    K3M_THUNDERCLOUD,    /* 90 wide, lumpy, dark underneath. The color given: its lit top */
    K3M_IRON_BALL,       /* Fifteen wide, the ring for its chain on top */
    K3M_CHAIN_LINK,      /* Five units along z, lying flat */
    K3M_SHACKLE,         /* Around an ankle, its hinge behind, a lock in front */
    K3M_PUPPET_CROSS,    /* What a puppet hangs from: turned wood, brass where it is joined */
    K3M_RIFT_ORB,        /* The Rift Orb, 24 wide: a cut crystal (the color given) inside two brass rings */
    K3M_CLAY_POT,        /* 28 wide, 32 tall, standing at the origin: a painted band, a dark mouth */
    K3M_GRAPNEL,         /* A hook thrown into a wall, its point at the origin toward +z */
    K3M_FLAME,           /* A jet of fire, its root at the origin and its tip to -z, 5 around and 22 long; the color given: its outside */
    K3M_JAW,             /* Gigachad's, over Link's own, in his head's frame: wide at the corners, a square chin with a cleft */
    K3M_BOULDER,         /* A broken rock, 20 across, its middle at the origin */
    K3M_WISH_STAR,       /* A plump star, 30 across, facing +z, its points round and its middle raised; the color given: all of it */
    K3M_FAIRY_WING,      /* A right one (+x), its root at the origin, 17 long: light between white veins, a bright rim */
    K3M_ANTENNA,         /* The Autopilot's, on Link's head: a puck, a sprung mast and a dish facing +z; its lamp at 0, 21, 0 */
    K3M_DISC,            /* A flat round, 20 across, facing +z; the color given: all of it */
    K3M_BELLOWS,         /* Accordion Link's: ten units of pleats from the origin up, red with brass corners, wide enough for his waist */
    K3M_PUDDLE,          /* What is left of Puddle Link: 60 across, thick at its rim, lumps in it; the color given: all of it */
    K3M_LINK_CAP,        /* His hat, empty, its opening at the origin and its tail to -z; the color given: its cloth */
    K3M_FLESH_GAG,       /* Hot Pants: flesh grown over Link's mouth and down his chin, in his head's frame */
    K3M_NOSE_POLE,       /* Long Nose's, in Link's head's frame but from its root at the origin: a wooden nose 1000 long, rings along it, a leaf on a twig */
    K3M_BEARD,           /* Old Man Link's, in his head's frame: white, down to his chest, with its mustache and eyebrows */
    K3M_CANE,            /* An old man's: its crook around the hand at the origin, 24 long, a rubber tip */
    K3M_PACIFIER,        /* Baby Link's, in his head's frame */
    K3M_SNOWBALL,        /* Snowball Link's, 20 across, its middle at the origin: packed snow, lumps, grass and a twig caught in it */
    K3M_STILT,           /* The foot's place at the origin: a turned pole 47 down to the ground and 32 up along his leg, a step, a strap */
    K3M_CRATE,           /* A wooden box ten wide standing at the origin, its corners in iron */
    K3M_BEDROLL,         /* A rolled blanket across the back, tied twice, its underside at the origin */
    K3M_CHEST,           /* A small treasure chest, 14 wide, standing at the origin */
    K3M_LANTERN,         /* Eight tall, standing at the origin: glass and a flame in brass, a ring to carry it by */
    K3M_PAPER_PLANE,     /* A dart folded from a sheet of green paper, 40 long, facing +z: creases, a drawn face on its nose */
    K3M_OFFICE_CHAIR,    /* Its wheels at the origin's height, the seat 20 up, facing +z: five feet on casters, a gas spring, a stitched back, armrests */
    K3M_BUCKET,          /* Upside down over Link's head, in his head's frame: dented iron, two hoops, its handle hanging, a slit */
    K3M_GREAT_POT,       /* Stuck in a Pot: from Link's ankles (the origin) to his chin, 40 tall and 36 wide, painted bands, a rolled rim, a chip */
    K3M_STAKE,           /* Rubber Band's: a post driven into the ground, 34 tall, the band's groove at 26; the origin at the ground */
    K3M_BELT,            /* Around Link's waist, a ring behind for a band or a chain */
    K3M_GOLF_HOLE,       /* Golf Link's cup, 24 around, lying at the origin: cut grass, a white rim, dark inside, the flag's stick */
    K3M_GOLF_FLAG,       /* The flag on it, from the stick (the origin's line) to +x, 76 up */
    K3M_GOLF_BALL,       /* Golf Link himself, 26 across: dimples, his eyes and his cap */
    K3M_TILE_ICE,        /* Patchwork Floor: ice, 98 across, lying at the origin, its cracks and a snowflake */
    K3M_TILE_MUD,        /* Patchwork Floor: mud, 98 across, lying at the origin, bubbles and a lost shoe's print */
    K3M_TILE_SPRING,     /* Patchwork Floor: a trampoline, 98 across, lying at the origin, a target on it */
    K3M_TILE_SPEED,      /* Patchwork Floor: speed, 98 across, lying at the origin, its lightning */
    K3M_BIG_CANNON,      /* Grand Entrance's, on wheels, its barrel over the origin aimed up along +z: wide enough for Link, a star on it */
    K3M_WINDUP_KEY,      /* Wind-Up Link's, its stem from the origin to -z: a brass butterfly key, 22 wide */
    K3M_RING_POST,       /* Cage Match: a corner post, 58 tall, its cushion toward -z (the ring's middle), a brass ball on top */
    K3M_PARACHUTE,       /* Reinforcements: from the shoulders it hangs at (the origin) up its lines to a striped canopy, 62 wide */
    K3M_DIRT_MOUND,      /* Burrowers: earth pushed up, 46 across, 17 high, stones and a root in it, at the origin */
    K3M_PICKET_PAY,      /* On Strike: a sign on a stick, held at the origin, its board 40 up facing +z: FAIR PAY */
    K3M_PICKET_HITS,     /* The same: NO HITS */
    K3M_PICKET_DAY,      /* The same: DAY OFF */
    K3M_PICKET_HP,       /* The same: MORE HP! */
    K3M_HIDE_BUSH,       /* Hide and Seek: a bush to hide behind, 46 wide, 40 high, at the origin, a few flowers on it */
    K3M_DOG,             /* Walk the Dog: 34 tall, facing +z, its legs' places at the origin's height; its legs: dog_leg, its tail: dog_tail */
    K3M_DOG_LEG,         /* One leg, from its hip at the origin, 14 down to the paw */
    K3M_DOG_TAIL,        /* From its root at the origin, up and to -z */
    K3M_ANGRY_SUN,       /* The sun with a face, 46 across, facing +z: brows down, teeth shown. Its rays: sun_rays */
    K3M_SUN_RAYS,        /* Twelve flames around it, in turn long and short; they turn around z */
    K3M_INVADER_A,       /* Sky Invaders: a crab of blocks, 33 wide, facing +z; the color given: all of it */
    K3M_INVADER_B,       /* Another: a squid of blocks, 24 wide */
    K3M_DIE,             /* A die 20 wide, its corners rounded: 1 to +z, 6 to -z, 2 to +x, 5 to -x, 3 up, 4 down */
    K3M_BOARD_SPACE,     /* Board Game: a space 44 across, 3 high, at the origin, a white rim and a star; the color given: its middle */
    K3M_FLY_SWATTER,     /* Its net 100 square and flat around the origin, its handle to -z and the giant glove that holds it */
    K3M_FISH_TAIL,       /* Fish Slap's back half: held by the tail at the origin, 20 along +x to where fish_front hangs from it */
    K3M_FISH_FRONT,      /* Its front half, 24 along +x from where it bends at the origin: a round eye, an open mouth */
    K3M_BIG_ARROW,       /* Ride the Arrow: 52 long, flying to +z, its middle at the origin; three red feathers */
    K3M_BOMB_LEAVES,     /* Bomb Garden: a rosette of six leaves 30 across at the origin, where the bomb sits */
    K3M_WAVE_BODY,       /* Tidal Wave: 120 wide along x, 104 tall, rolling to +z, its crest curling over; wave_foam goes on it. The color given: the water */
    K3M_WAVE_FOAM,       /* Its foam: along the curl and where it breaks on the ground */
    K3M_WATER_SHEET,     /* Rising Flood: 100 across, flat with small waves, to be laid out much bigger; the color given: the water */
    K3M_SPIKE_WALL,      /* Crushing Walls: a slab 80 wide, 110 tall and 16 deep, its face at z 0 toward +z, nine iron spikes 22 long on it */
    K3M_BARE_FOOT,       /* Giant Foot: 120 long from its heel to its toes (+z), its sole at the origin, its leg 230 up */
    K3M_COBWEB,          /* 100 across in the plane of x and y, its middle at the origin: nine spokes, five rings that sag */
    K3M_GIANT_WEED,      /* Overgrown: a tuft of nine blades up to 96 tall, from the origin up, and two seed heads */
    K3M_THORN_VINE,      /* Its neighbor: two vines that wind around each other, 100 tall, thorns as long as a hand, a few leaves */
    K3M_WALL_EYE,        /* Eyes Everywhere: 34 across, facing +z out of what it opened in: thick lids around a white ball; its iris: eye_iris */
    K3M_EYE_IRIS,        /* Its iris, 9 across, laid on the ball at z 0 */
    K3M_CRACK,           /* Fault Line: 30 of it along z, split open: broken slabs that stand up along both edges; crack_glow lies between */
    K3M_CRACK_GLOW,      /* The lava in it; the color given: its light */
    K3M_TWISTER,         /* Dust Devils: a funnel 130 tall from the origin up, bent, 12 wide below and 84 above; the color given: its dust */
    K3M_AIR_BUBBLE,      /* Running Out of Air: 40 across, thin, a light on its shoulder; the color given: all of it */
    K3M_LIGHT_CONE,      /* A beam from a lamp: 100 tall from the ground at the origin (100 across) up to the lamp (6 across), open; the color given: its light */
    K3M_COFFIN,          /* Coffin Dance: open, 78 long along z (his head to -z), 30 wide, its bottom at the origin: dark wood, a white lining, gold handles */
    K3M_SUIT_FRONT,      /* What makes a suit of a tunic: a white shirt between black lapels, a bow tie, two buttons; 14 wide, 16 tall, its middle at the origin, facing +z */
    K3M_NECK,            /* Skibidi Pots: ten units of a long neck, from the origin up, ringed; the color given: its skin */
    K3M_CAGE,            /* Bonk Jail: 84 across, 92 tall, standing at the origin: round iron bars, a dome with a hook, a barred door, a lock */
    K3M_DOVE,            /* Dove Jump: 16 long, facing +z; its wings: dove_wing */
    K3M_DOVE_WING,       /* The left one (+x), from its shoulder at the origin */
    K3M_GORON_BALL,      /* Trolley Problem: a Goron rolled up, 60 across, rolling around x: a rocky back all around, spikes of stone, his arms and his face tucked in at the side */
    K3M_RAIL,            /* Its track: 60 of it along z: four sleepers, two rails 34 apart */
    K3M_SWITCH_LEVER,    /* The lever that turns it: an iron foot at the origin, an arm 34 up, a red knob */
    K3M_BEN_STATUE,      /* BEN: the Elegy's statue of Link, 50 tall, at attention, facing +z: worn plaster, wide eyes that don't blink, that grin */
    K3M_FLY,             /* Fly on the Screen: 46 long, its head to +y, its back to +z (to who looks at the glass); fly_wing goes on (+-5, 4, 6) */
    K3M_FLY_WING,        /* Its right wing (+x), from the shoulder at the origin back along -y, 27 long */
    K3M_WIPER,           /* Windshield: its hinge at the origin, its steel arm up along +y, a rubber blade from 60 to 222 */
    K3M_MUD_SPLAT,       /* Windshield: wet mud on the glass, some 40 across, in the plane of x and y: a lump with arms, four drops beside it */
    K3M_MUD_SMEAR,       /* What the blade leaves of it: 60 long along x, thin, streaked */
    K3M_SEAWEED,         /* Fish Tank: four wavy leaves of a water plant from the origin up, the tallest 104 */
    K3M_TANK_CASTLE,     /* Fish Tank: a small stone castle, 76 tall, 64 wide, at the origin: a keep with a gate, two towers with roofs */
    K3M_TANK_FISH,       /* Fish Tank: 44 long, swimming to +x, its middle at the origin: white bands, fins; the color given: its body */
    K3M_TANK_GRAVEL,     /* Fish Tank: its bottom: 344 wide along x, a bed 12 high in front of the picture's lower edge, with round pebbles */
    K3M_TOLL_BOOTH,      /* Toll Booth: a guard's hut 92 tall, 46 wide, at the origin, its window to +z: striped walls, a roof, a sign with a rupee */
    K3M_TOLL_ARM,        /* Toll Booth's barrier: from its hinge at the origin 120 along +x, red and white, a lamp at its end */
    K3M_POISON_SKULL,    /* Poisoned: a small skull 16 tall that rises from him, its middle at the origin, facing +z; the color given: its bone */
    K3M_MAX,
};

#endif
