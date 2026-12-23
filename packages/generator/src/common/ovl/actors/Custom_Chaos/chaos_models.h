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
    K3M_MAX,
};

#endif
