#ifndef CUSTOM_CHAOS_MODELS_H
#define CUSTOM_CHAOS_MODELS_H

/* Fork: Chaos Mode, the models in chaos_models.bin (K3_Model): made by
 * scripts/chaos-models.py, do not edit, run it again */
enum
{
    K3M_BOMB,            /* Twenty units wide, its middle at the origin; the color given: its body */
    K3M_HEN,             /* Thirty units tall, her feet at the origin. The color given: her feathers. Her wings: hen_wing */
    K3M_HEN_WING,        /* The left one (+x), from its shoulder at the origin, folded back: a down shoulder, coverts over long feathers */
    K3M_HEN_HEAD,        /* Over Link's own, in his head's frame (Pack_HeadFrame's units) */
    K3M_CARTON,          /* A parcel 44 units wide over Link: its flaps not quite shut, a hole to look out of, stamps */
    K3M_POGO,            /* As the effect places it: Link's feet at the origin, the shaft 8 in front of him. Its spring: coil */
    K3M_COIL,            /* A spring 10 units long, from the origin up, 5 wide: stretched by its height */
    K3M_RUBBER_FOOT,     /* What a pogo stick lands on, its bottom at the origin: a tread, a groove, a steel collar */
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
    K3M_WRAITH_ARM,      /* The left one (+x), from its shoulder at the origin, reaching to +z: a wide torn sleeve, bony fingers */
    K3M_THUNDERCLOUD,    /* 90 wide, puff over puff, flat and dark underneath. The color given: its lit top */
    K3M_IRON_BALL,       /* Fifteen wide, the ring for its chain on top: cast in two halves, dents in it */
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
    K3M_PACIFIER,        /* Baby Link's, in his head's frame: a shield with two holes to breathe, a button with a heart, a ring in a hinge */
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
    K3M_BELT,            /* Around Link's waist, a ring behind for a band or a chain: stitched leather, a buckle with its tongue, the end put through a loop */
    K3M_GOLF_HOLE,       /* Golf Link's cup, 24 around, lying at the origin: cut grass, a white rim, dark inside, the flag's stick */
    K3M_GOLF_FLAG,       /* The flag on it, from the stick (the origin's line) to +x, 76 up: three gold triangles on red */
    K3M_GOLF_BALL,       /* Golf Link himself, 26 across: dimples, his eyes and his cap */
    K3M_TILE_ICE,        /* Patchwork Floor: ice, 98 across, lying at the origin, its cracks and a snowflake */
    K3M_TILE_MUD,        /* Patchwork Floor: mud, 98 across, lying at the origin, bubbles and a lost shoe's print */
    K3M_TILE_SPRING,     /* Patchwork Floor: a trampoline, 98 across, lying at the origin, a target on it */
    K3M_TILE_SPEED,      /* Patchwork Floor: speed, 98 across, lying at the origin, its arrows ahead */
    K3M_BIG_CANNON,      /* Grand Entrance's, on wheels, its barrel over the origin aimed up along +z: wide enough for Link, a star on it */
    K3M_WINDUP_KEY,      /* Wind-Up Link's, its stem from the origin to -z: a brass butterfly key, 22 wide */
    K3M_RING_POST,       /* Cage Match: a corner post, 58 tall, its cushion toward -z (the ring's middle), a brass ball on top */
    K3M_PARACHUTE,       /* Reinforcements: from the shoulders it hangs at (the origin) up its lines to a striped canopy, 62 wide */
    K3M_DIRT_MOUND,      /* Burrowers: earth pushed up, 46 across, 17 high, stones and a root in it, at the origin */
    K3M_PICKET_PAY,      /* On Strike: a sign on a stick, held at the origin, its board 40 up facing +z: FAIR PAY */
    K3M_PICKET_HITS,     /* The same: NO HITS */
    K3M_PICKET_DAY,      /* The same: DAY OFF */
    K3M_PICKET_HP,       /* The same: MORE HP! */
    K3M_HIDE_BUSH,       /* Hide and Seek: a bush to hide behind, 46 wide, 40 high, at the origin: leaves out of it on all sides, a few flowers */
    K3M_DOG,             /* Walk the Dog: 34 tall, facing +z, its legs' places at the origin's height; its legs: dog_leg, its tail: dog_tail */
    K3M_DOG_LEG,         /* One leg, from its hip at the origin, 14 down to the paw */
    K3M_DOG_TAIL,        /* From its root at the origin, up and to -z */
    K3M_ANGRY_SUN,       /* The sun with a face, 46 across, facing +z: brows down, teeth shown. Its rays: sun_rays */
    K3M_SUN_RAYS,        /* Twelve flames around it, in turn long and short, a brighter one inside each; they turn around z */
    K3M_INVADER_A,       /* Sky Invaders: a crab of blocks, 33 wide, facing +z; the color given: all of it */
    K3M_INVADER_B,       /* Another: a squid of blocks, 24 wide */
    K3M_DIE,             /* A die 20 wide, its corners rounded: 1 to +z, 6 to -z, 2 to +x, 5 to -x, 3 up, 4 down */
    K3M_BOARD_SPACE,     /* Board Game: a space 44 across, 3 high, at the origin, a white rim with studs, a star; the color given: its middle */
    K3M_FLY_SWATTER,     /* Its net 100 square and flat around the origin, its handle to -z and the giant glove that holds it */
    K3M_FISH_TAIL,       /* Fish Slap's back half: held by the tail at the origin, 20 along +x to where fish_front hangs from it */
    K3M_FISH_FRONT,      /* Its front half, 24 along +x from where it bends at the origin: a round eye, an open mouth */
    K3M_BIG_ARROW,       /* Ride the Arrow: 52 long, flying to +z, its middle at the origin; three red feathers */
    K3M_BOMB_LEAVES,     /* Bomb Garden: a rosette of six leaves 30 across at the origin, where the bomb sits */
    K3M_WAVE_BODY,       /* Tidal Wave: 120 wide along x, 104 tall, rolling to +z, its crest curling over; wave_foam goes on it. The color given: the water */
    K3M_WAVE_FOAM,       /* Its foam: along the curl and where it breaks on the ground, spray over it */
    K3M_WATER_SHEET,     /* Rising Flood: 100 across, flat with small waves, to be laid out much bigger; the color given: the water */
    K3M_SPIKE_WALL,      /* Crushing Walls: a slab 80 wide, 110 tall and 16 deep, its face at z 0 toward +z, nine iron spikes 22 long on it */
    K3M_BARE_FOOT,       /* Giant Foot: 120 long from its heel to its toes (+z), its sole at the origin, its leg 230 up */
    K3M_COBWEB,          /* 100 across in the plane of x and y, its middle at the origin: nine spokes, five rings that sag */
    K3M_GIANT_WEED,      /* Overgrown: a tuft of nine blades up to 96 tall, from the origin up, and two seed heads */
    K3M_THORN_VINE,      /* Its neighbor: two vines that wind around each other, 100 tall, thorns as long as a hand, a few leaves */
    K3M_WALL_EYE,        /* Eyes Everywhere: 34 across, facing +z out of what it opened in: thick lids around a white ball; its iris: eye_iris */
    K3M_EYE_IRIS,        /* Its iris, 9 across, laid on the ball at z 0: a dark ring, fibers to the pupil, a light on it */
    K3M_CRACK,           /* Fault Line: 30 of it along z, split open: broken slabs that stand up along both edges, turf on them, rubble; crack_glow lies between */
    K3M_CRACK_GLOW,      /* The lava in it: crusts afloat on it; the color given: its light */
    K3M_TWISTER,         /* Dust Devils: a funnel 130 tall from the origin up, bent, 12 wide below and 84 above; the color given: its dust */
    K3M_AIR_BUBBLE,      /* Running Out of Air: 40 across, thin, a light on its shoulder; the color given: all of it */
    K3M_COFFIN,          /* Coffin Dance: open, 78 long along z (his head to -z), 30 wide, its bottom at the origin: dark wood, a white lining, gold handles */
    K3M_SUIT_FRONT,      /* What makes a suit of a tunic: a pleated white shirt between black lapels, a bow tie, buttons, a rose; 14 wide, 16 tall, its middle at the origin, facing +z */
    K3M_NECK,            /* Skibidi Pots: ten units of a long neck, from the origin up, folds around it; the color given: its skin */
    K3M_CAGE,            /* Bonk Jail: 84 across, 92 tall, standing at the origin: round iron bars, a dome with a hook, a barred door, a lock */
    K3M_DOVE,            /* Dove Jump: 16 long, facing +z; its wings: dove_wing */
    K3M_DOVE_WING,       /* The left one (+x), from its shoulder at the origin: long feathers along its back edge, short ones over them */
    K3M_GORON_BALL,      /* Trolley Problem: a Goron rolled up, 60 across, rolling around x: a rocky back all around, spikes of stone, his arms and his face tucked in at the side */
    K3M_RAIL,            /* Its track: 60 of it along z: four sleepers, two rails 34 apart */
    K3M_SWITCH_LEVER,    /* The lever that turns it: an iron foot at the origin, an arm 34 up, a red knob */
    K3M_BEN_STATUE,      /* BEN: the Elegy's statue of Link, 50 tall, at attention, facing +z: worn plaster, wide eyes that don't blink, that grin */
    K3M_FLY,             /* Fly on the Screen: 46 long, its head to +y, its back to +z (to who looks at the glass); fly_wing goes on (+-5, 4, 6) */
    K3M_FLY_WING,        /* Its right wing (+x), from the shoulder at the origin back along -y, 27 long */
    K3M_WIPER,           /* Windshield: its hinge at the origin, its steel arm up along +y, a rubber blade from 60 to 222 */
    K3M_MUD_SPLAT,       /* Windshield: wet mud on the glass, some 40 across, in the plane of x and y: a lump with arms, drops beside it, grit in it */
    K3M_MUD_SMEAR,       /* What the blade leaves of it: 60 long along x, thin, streaked, thick where the blade let go */
    K3M_SEAWEED,         /* Fish Tank: four wavy leaves of a water plant from the origin up, the tallest 104 */
    K3M_TANK_CASTLE,     /* Fish Tank: a small stone castle, 76 tall, 64 wide, at the origin: a keep with a gate, two towers with roofs */
    K3M_TANK_FISH,       /* Fish Tank: 44 long, swimming to +x, its middle at the origin: white bands, fins; the color given: its body */
    K3M_TANK_GRAVEL,     /* Fish Tank: its bottom: 344 wide along x, a bed 12 high in front of the picture's lower edge, with round pebbles, a shell, a starfish */
    K3M_TOLL_BOOTH,      /* Toll Booth: a guard's hut 92 tall, 46 wide, at the origin, its window to +z: striped walls, a roof, a sign with a rupee */
    K3M_TOLL_ARM,        /* Toll Booth's barrier: from its hinge at the origin 120 along +x, red and white, a lamp at its end */
    K3M_POISON_SKULL,    /* Poisoned: a small skull 16 tall that rises from him, its middle at the origin, facing +z; the color given: its bone */
    K3M_BAR_HEAD,        /* The Bar Bites Back: the chaos bar's own snake, its head 22 long from the neck at the origin to +z: gilded, brows down, the bar's medal on its brow. Its lower jaw: bar_jaw */
    K3M_BAR_JAW,         /* Its lower jaw, from its hinge at the origin to +z, a forked tongue on it */
    K3M_BAR_PIECE,       /* A piece of its body, 11.5 long to +z, 5 around: glass full of light between gilded rings; the color given: its light */
    K3M_BAR_TAIL,        /* Its end, 26 long to -z from the origin, a rattle of gold rings */
    K3M_SLINKY_RING,     /* Slinky Link: one turn of the spring that is his middle, 11 across, flat around the origin; the color given: its metal */
    K3M_TOY_HEAD,        /* Toy Brick Link's, in his head's frame: a yellow drum with a printed smile, his cap pressed on it */
    K3M_TOY_CHEST,       /* His chest, from his waist at the origin, in LIMB_UPPER's frame: a slab narrower at the top, a belt and a strap printed on it; the color given: his tunic */
    K3M_TOY_HIPS,        /* What his legs hang from, in LIMB_WAIST's frame */
    K3M_TOY_LEG,         /* One leg, from its hinge at the origin down +x to its sole at 17.6, its toes to -y */
    K3M_TOY_ARM,         /* Half an arm, ten long down +x from its joint; the color given: his sleeve */
    K3M_TOY_HAND,        /* A hand like a hook, from its wrist at the origin along +x, open to its end */
    K3M_TOY_BRICK,       /* A brick on the ground, 10 long, two by three studs; the color given: all of it */
    K3M_BONE_SKULL,      /* Skeleton Link's, in his head's frame: hollow eyes with a spark in them, all his teeth, his cap still on */
    K3M_BONE_RIBS,       /* His chest, from his waist at the origin, in LIMB_UPPER's frame: a spine, six pairs of ribs, collar bones, shoulder blades */
    K3M_BONE_HIPS,       /* His pelvis, in LIMB_WAIST's frame: two wings, holes under them, the tail's bone between */
    K3M_BONE_LONG,       /* Any long bone of his, ten along +x between its joints, knobs at both ends */
    K3M_BONE_FOOT,       /* A foot, from its ankle at the origin, in LIMB_L_FOOT's frame */
    K3M_BONE_HAND,       /* A closed hand of bones, from its wrist at the origin along +x */
    K3M_GLASS_HEAD,      /* Glass Link's, in his head's frame: his head blown in one piece with its cap and ears; the color given: the glass */
    K3M_GLASS_CHEST,     /* His chest, from his waist at the origin, in LIMB_UPPER's frame; the color given: the glass */
    K3M_GLASS_HIPS,      /* His belt and the skirt of his tunic, in LIMB_WAIST's frame; the color given: the glass */
    K3M_GLASS_LIMB,      /* An arm or a leg, ten along +x between its joints; the color given: the glass */
    K3M_GLASS_FOOT,      /* A foot, from its ankle at the origin, in LIMB_L_FOOT's frame; the color given: the glass */
    K3M_GLASS_CRACK,     /* A crack, 9 across, facing +z: where it was hit, jagged lines that branch, thinner ones around, from one to the next, and chips along them */
    K3M_SNAIL_SHELL,     /* Snail Shell: a great spiral shell 44 long and 40 tall, its underside at the origin, its mouth ahead (+z) */
    K3M_SNAIL_STALK,     /* A snail's eye, 9 long from its root at the origin to +z, looking to +x */
    K3M_GUM_FACE,        /* Bubblegum: what is left of the bubble over his mouth and cheeks, in his head's frame; the color given: the gum */
    K3M_HOT_TONGUE,      /* Hot Sauce: his tongue out, swollen, a groove down it, a chili's end still on it, sweat; in his head's frame */
    K3M_RUBBER_ARM,      /* Rubber Arm: ten units of it along +z from the origin, ringed where it stretches */
    K3M_KITE,            /* Kite Link: a diamond 66 tall in the plane of x and y, its cross at the origin, facing +z: four colors, two sticks, stitched edges */
    K3M_KITE_BOW,        /* A bow on its tail, 10 wide, its knot at the origin; the color given: its ribbon */
    K3M_ROPE_LOOP,       /* Back to Back: a loop of rope around two bodies, flat around the origin, 20 along x and along z */
    K3M_BOUNCE_TILE,     /* Bouncy Castle: a square of its floor, 99 across, lying at the origin: four fat ribs full of air, seams between them; the color given: its rubber */
    K3M_FIRECRACKER,     /* Firecracker Shoes: a red stick 5 long along x, its middle at the origin, gold bands and a star on it, a fuse at its end */
    K3M_GIANT_LOG,       /* Log Rolling: 96 long along x, 38 thick, its middle at the origin: bark, cut ends with rings, a branch's stump */
    K3M_CARPET_STRIP,    /* Flying Carpet: nine of its length along z around the origin, 38 wide, a woven pattern across it */
    K3M_CARPET_END,      /* Its end toward +z: borders across, tassels bound with thread */
    K3M_ROPE_PIECE,      /* Rope Swing: 20 of a rope along +z from the origin: three strands laid around each other */
    K3M_PUCK,            /* Shuffleboard: what he stands on, 42 across, 5 high, at the origin */
    K3M_RECORD_LABEL,    /* Turntable: the middle of the record, 126 across, flat at the origin: the last grooves, a printed label, the pin */
    K3M_RECORD_WEDGE,    /* A tenth of its grooves, 61 to 131 from the middle, itself 95 from it toward -z: tracks, the gaps between them bright, each groove with a light of its own */
    K3M_RECORD_ARM,      /* The arm that plays it: its post at the origin, reaching 110 to +z, its needle down on the record */
    K3M_MIMIC_TEETH,     /* Mimics: the lower half of a mouth on a pot 17 across, its rim at the origin: gums, teeth, a tongue out over the front */
    K3M_MIMIC_LID,       /* The upper half: hinged at the origin, reaching 17 to +z: a brow, two glowing eyes, teeth down */
    K3M_CREAM_PIE,       /* Food Fight: 20 across, 9 tall, standing at the origin: a tin, a crust, cream in a swirl, a cherry */
    K3M_TOMATO,          /* Fourteen across, its middle at the origin */
    K3M_THROWN_FISH,     /* 26 long along z, its head toward +z, its middle at the origin */
    K3M_CREAM_SPLAT,     /* Food Fight: pie on the glass: whipped cream in peaks, a piece of its crust, a cherry */
    K3M_TOMATO_SPLAT,    /* ...and tomato: juice, a piece of its skin with the star of leaves, seeds in their jelly */
    K3M_HEN_REINS,       /* Cucco Cavalry: reins from her beak and a saddle blanket, on a cucco 30 tall */
    K3M_IMP_BODY,        /* An imp 30 tall without its arms and legs, facing +z; the color given: its skin */
    K3M_IMP_ARM,         /* Its arm from the shoulder at the origin down, 10 long */
    K3M_IMP_LEG,         /* Its leg from the hip at the origin down, 9 long */
    K3M_IMP_CLUB,        /* The arm with a club in its hand, the club pointing ahead of it */
    K3M_IMP_LANCE,       /* Cucco Cavalry: a striped lance along +z, its grip at the origin, its tip at 50 */
    K3M_SHADOW_ARM,      /* Grabby Shadows: 26 of an arm along z, 14 wide, flat; the color given: all of it */
    K3M_SHADOW_HAND,     /* Its hand, reaching +z, flat, 44 long, the palm at the origin */
    K3M_JACK_BOX,        /* Jack-in-the-Box: 34 to a side, standing at the origin, open at the top, striped; the color given: every other stripe */
    K3M_JACK_LID,        /* Its lid, hinged at the origin, reaching 34 to +z; the color given: as the box */
    K3M_JACK_CRANK,      /* Its crank, out of the side at the origin toward +x */
    K3M_BOXING_GLOVE,    /* A boxing glove toward +z, 24 long, its cuff at the origin: laced, a seam over the knuckles, a white patch */
    K3M_STRAW_ROLL,      /* Sumo Ring: 60 of the straw around the ring, along x, tied three times, its underside a little sunk */
    K3M_SUMO_BELT,       /* The belt of an imp who wrestles: thick cloth wound around its waist, a knot behind, strings before; a topknot, a band */
    K3M_FOLK_ARM,        /* A person's arm from the shoulder at the origin down to the wrist, 13 long, folds at the elbow, a cuff; the color given: the sleeve */
    K3M_FOLK_HAND,       /* The left hand hanging from the wrist at the origin, its fingers a little curled; the color given: all of it */
    K3M_FOLK_LEG,        /* The leg from the hip at the origin down, 17 long, folds at the knee, a turned-up hem, and its shoe with laces; the color given: the trousers */
    K3M_FOLK_MIME,       /* Mime Attack: a striped shirt, braces, a white face with a tear, a beret, no smile */
    K3M_MIME_GLOVE,      /* His right hand, flat on something in the plane of x and y, seen from +z: a white glove, 12 tall */
    K3M_FOLK_GRAN,       /* Strict Grandma: a long dress, an apron, a shawl, a bun, half-moon glasses */
    K3M_SLIPPER,         /* Her slipper, held by its heel at the origin, 12 long toward -y */
    K3M_FOLK_KID,        /* Loudmouth: a jersey with a 1, a cap turned round, freckles, a mouth wide open */
    K3M_MEGAPHONE,       /* Its mouthpiece at the origin, 17 long toward +z: a grip with a trigger, a carrying loop, bands around the horn */
    K3M_FOLK_POST,       /* Special Delivery: a uniform with brass buttons, a satchel, a peaked cap with a badge */
    K3M_PARCEL,          /* 20 across, 14 tall, standing at the origin: brown paper, string, a red seal, stamps */
    K3M_FOLK_SALE,       /* Pushy Salesman: a checkered suit, a bow tie, a pencil mustache, teeth, a straw boater */
    K3M_FOLK_MAN,        /* Mistaken Identity: a heavy man with a beard and a scowl; the color given: his shirt */
    K3M_BOWLER,          /* Tax Collectors: a black bowler hat, 20 wide, its brim at the origin */
    K3M_BRIEFCASE,       /* ...and a briefcase, 15 wide, standing at the origin: stitched edges, brass corners, locks, a rupee on it */
    K3M_COW,             /* Cow Stampede: 46 at the shoulder, facing +z, without legs (cow_leg) and tail (cow_tail) */
    K3M_COW_LEG,         /* From its joint at the origin 22 down */
    K3M_COW_TAIL,        /* From its root at the origin down, a tuft at the end */
    K3M_SKUNK,           /* Skunked: 15 tall, 30 long, facing +z, its tail apart (skunk_tail) */
    K3M_SKUNK_TAIL,      /* From its root at the origin up, 24 tall, a plume with a white stripe */
    K3M_TOY_HAMMER,      /* Squeaky Hammer: a squeaky toy hammer 36 long along +x from its grip, its head across y */
    K3M_RUBBER_HILT,     /* Rubber Sword: a hilt along +x, its guard at 4; the blade: rubber_blade, rubber_tip */
    K3M_RUBBER_BLADE,    /* 5 of its blade from the origin along +x, soft edges, a groove down its middle */
    K3M_RUBBER_TIP,      /* ...and its end, 7 long */
    K3M_PROP_BROOM,      /* Prop Sword: a broom, its stick along +x, 46 long: straw bound twice, ends sticking out */
    K3M_PROP_LADDER,     /* A ladder: 84 long along +x, rungs let into its sides, iron shoes */
    K3M_PROP_TORCH,      /* A torch along +x, 24 long, burning: cloth wound around its head in iron hoops, a flame of tongues */
    K3M_PROP_MEAT,       /* A leg of meat, its bone in the hand, 30 long along +x: browned skin, fat around the cut, the bone in it */
    K3M_FRYING_PAN,      /* Frying Pan: a black iron pan, its handle along +x, 40 long, its bottom toward +z */
    K3M_PLUNGER,         /* Plunger: its stick along +x, its rubber cup at 21 to 29 */
    K3M_LEAF_BLOWER,     /* Leaf Blower: a motor on the back (the origin: the waist, facing +z), a hose around the side, a pipe ahead */
    K3M_DEAD_LEAF,       /* A leaf blown about, 9 long, its middle at the origin, curled up at its edges; the color given: all of it */
    K3M_HAUNTED_BOW,     /* Haunted Backpack: a bow drawn by nobody, aiming along +z, 34 tall, an arrow on it */
    K3M_HAUNTED_HOOK,    /* ...and a hookshot, pointing along +z, 22 long */
    K3M_CAT_PAW,         /* Cat Toy: a giant cat's paw, 62 wide, its sole at y 0, its toes toward +z; its leg goes on at (0, 16, -30) */
    K3M_CAT_LEG,         /* ...100 of its leg, from the origin along +z, stripes around it */
    K3M_FISH_HOOK,       /* Catch of the Day: a giant fishhook, 46 tall to its eye, its bend at the origin, its point toward +x */
    K3M_BAIT_RUPEE,      /* ...and its bait: a rupee 20 tall, its middle at the origin; the color given */
    K3M_WEIGH_DIAL,      /* ...and a spring scale on the line: a dial 34 wide facing +z, its middle at the origin */
    K3M_MAGNIFY_GLASS,   /* Magnifying Glass: its ring 104 wide around the origin, its axis along y, its handle along +z to 150 */
    K3M_GIANT_FORK,      /* Dinner Table: a giant silver fork, its four tines' tips at y 0, its handle up to y 200 */
    K3M_GIANT_KNIFE,     /* ...and a giant knife, its edge at y 0 from z -70 to 76, its handle beyond, a little up */
    K3M_AXE_GATE,        /* Swinging Axes: a gate 124 wide of two posts, a beam at y 272 along x that an axe hangs from */
    K3M_PENDULUM_AXE,    /* ...and the axe: its pivot at the origin, its double blade's middle at y -238, thin along x, 84 wide along z */
    K3M_ICICLE,          /* Icicles: one 64 long, from the origin down to its point */
    K3M_FROST_CAP,       /* ...and the lump of frost it hangs from, 46 wide, its underside at y -3 */
    K3M_STONE_FACE,      /* Thwomps: a carved stone block 78 wide and 88 tall on y 0, its face toward +z; the color given: its eyes' light */
    K3M_STONE_BROWS,     /* ...and its brows, lower when it is angry */
    K3M_GEYSER_VENT,     /* Geysers: a rocky vent 58 across and 13 high around the origin, hot water in it */
    K3M_STEAM_PLUME,     /* ...and its jet: a billowing column 100 tall from the origin up, 30 wide below and 74 above; the color given: all of it */
    K3M_VOLCANO,         /* Volcano: a cone 136 across and 100 tall on y 0, lava in its crater and down its sides */
    K3M_LAVA_POOL,       /* ...80 across of the lava it pours out, flat on y 0: a crust that breaks up over the glow */
    K3M_LAVA_ROCK,       /* ...and what it spits: a rock 20 across, its cracks still glowing */
    K3M_HOLE_CRACKS,     /* Sinkholes: 80 across of ground that cracks, flat on y 0 */
    K3M_SINK_HOLE,       /* ...and the hole, 80 across: its walls darker and darker, broken ground around it */
    K3M_ROLLER_BODY,     /* Steamroller: 66 wide, 124 long, facing +z, on y 0, without its drum (at (0, 24, 38)) and wheels (at (+-27, 20, -26)) */
    K3M_ROLLER_DRUM,     /* ...its drum, 62 wide along x and 48 across, around the origin */
    K3M_ROLLER_WHEEL,    /* ...and a rear wheel, 40 across and 10 thick, its hub toward +x */
    K3M_POWDER_KEG,      /* Lit Fuse: a keg 34 tall and 30 wide on y 0, a skull painted on its front (+z) */
    K3M_PORTAL_RING,     /* Loose Portals: an oval ring 78 wide and 104 tall around the origin, facing +z; the color given: its fire */
    K3M_PORTAL_SWIRL,    /* ...and what turns in it: a whirl 100 across facing +z, sparks in it; the color given: its light arms */
    K3M_FOG_CLAW,        /* Something in the Fog: a giant claw closed around the origin, its arm up to y 300, its palm behind (-z) */
    K3M_FOG_CLAW_OPEN,   /* ...and open, coming down */
    K3M_BALL_PATCH,      /* Ball Pit: 90 by 90 of its balls, around y 0 */
    K3M_BALL_PATCH_FAR,  /* ...and the same with less to them, for farther away */
    K3M_CAT_BODY,        /* Cat in the Way: a tuxedo cat's body walking toward +x, over y 0; legs go on at (+-24, 34, +-7), its tail at (-34, 48, 0), its head at (38, 56, 0) */
    K3M_CAT_SIT,         /* ...sitting, facing +z, 66 to its neck: the head goes on at (0, 66, 6), its front legs at (+-8, 34, 13) */
    K3M_CAT_HEAD,        /* ...its head, facing +z, its neck at the origin */
    K3M_CAT_LIMB,        /* ...a leg, from the origin 34 down to its white sock, its toes toward +z */
    K3M_CAT_TAIL,        /* ...its tail, from the origin back toward -x and up, 52 tall, its tip white */
    K3M_CRANK_LAMP,      /* Hand-Crank Lamp: a brass lantern 44 tall on y 0, its light at (0, 21, 0), its crank's axle at (15, 14, 0); the color given: the light in it */
    K3M_CRANK_ARM,       /* ...and its crank, turning around x at the origin */
    K3M_TEA_TABLE,       /* This Is Fine: a small round table, 20 tall and 27 across, on y 0, a tea pot on it */
    K3M_TEA_CHAIR,       /* ...its chair, facing +z, its seat 17 up */
    K3M_TEA_CUP,         /* ...a cup of tea, 5 tall, its bottom at the origin, its handle toward -x: painted flowers, a gold rim */
    K3M_SHAKE_CUP,       /* Purple Shake: a tall cup of something purple, 17 tall, standing at the origin: a dome, a straw, drips */
    K3M_LOOSE_SIGN,      /* Freak Accidents: a wooden board off its post, 46 across, its middle at the origin, facing +y: an arrow, bent nails */
    K3M_GARDEN_RAKE,     /* ...a rake lying on its back at the origin, its tines up, its handle 52 long toward -z */
    K3M_FLOWER_POT,      /* ...a pot with a flower in it, 13 across, 25 tall, standing at the origin */
    K3M_GRAND_PIANO,     /* ...a grand piano, 84 wide, 62 tall with its lid up, its keys toward +z, standing at the origin */
    K3M_TOAST,           /* Toast Cat: a slice of toast 46 wide, 40 tall and 13 thick, its middle at the origin, facing +z, butter on both sides */
    K3M_RAINBOW_PIECE,   /* ...and 10 of its rainbow along x, 36 tall and 3 thick, its middle at the origin: six round bands, each lighter along its middle */
    K3M_HOT_PEPPER,      /* Ghost Pepper Challenge: a pepper 32 long, hanging from its stalk at the origin, its tip curling toward +x; the color given: its skin */
    K3M_RED_BUTTON,      /* Do Not Press: its console, 46 across and 16 tall, on y 0: striped steel, bolts; the cap goes on at (0, 14, 0) */
    K3M_BUTTON_CAP,      /* ...a red button 27 across and 9 high, its underside at the origin, worn in the middle by thumbs; the color given: it */
    K3M_PRESS_SIGN,      /* ...the sign beside it: DO NOT PRESS, as the pickets */
    K3M_BUTTER_WING,     /* Butterfly Effect: a right wing (+x) lying flat, 8 long, its root at the origin; the color given: it */
    K3M_BUTTER_BODY,     /* ...its body, 7 long, facing -z at the origin: furry, ringed, eyes, feelers with knobs */
    K3M_TYRANT_BODY,     /* Tyrant: a huge man in a long coat, gloves and a hat, facing +z, 96 tall over y 0; arms go on at (+-17, 74, 0), legs at (+-7, 40, 0) */
    K3M_TYRANT_ARM,      /* ...an arm, from its shoulder at the origin down to a gloved fist 42 lower */
    K3M_TYRANT_LEG,      /* ...a leg, from its hip at the origin down to a boot 40 lower */
    K3M_OWL_BODY,        /* Night Shift: a clockwork owl, a stage prop gone bad, facing +z, 58 tall to its neck, standing at the origin */
    K3M_OWL_HEAD,        /* ...its head, 44 wide, facing +z, its neck at the origin: one eye wide, one hanging by a wire, teeth where an owl has none */
    K3M_MAZE_GHOST,      /* Power Pellet: a round-headed ghost, 34 tall, 28 wide, its frayed hem at the origin; the color given: it */
    K3M_GHOST_EYES,      /* ...its eyes, over the same origin, looking to +z */
    K3M_GHOST_FRIGHT,    /* ...and when it is afraid: two small eyes that look every way and a crooked mouth */
    K3M_BIG_SLINGSHOT,   /* Angry Cuccos: a slingshot 104 tall, cut from a forked tree, facing +z, standing at the origin; its band is tied on at (+-22, 92, 0) */
    K3M_BONE_FIRE,       /* Bonfire: a mound of ash and bones with a ring of stones, 52 across, a twisted old sword stuck in it, 48 tall, at the origin */
    K3M_TALL_TORCH,      /* Sanity Meter: a torch on a stand, 58 tall at the origin; its fire goes on at (0, 56, 0) */
    K3M_SCARE_FACE,      /* ...and what isn't there: a pale face, 30 across, facing +z, its middle at the origin: long hair, hollow eyes, a mouth far too wide */
    K3M_SILENCE_SIGN,    /* Library Rules: a sign on a stick, its board 40 up facing +z: SILENCE */
    K3M_SOUL_HEART,      /* Soul Chain: a heart 10 across, its middle at the origin, facing +z, round all over; the color given: it */
    K3M_IDOL,            /* Cursed Idol: a squat golden idol 22 tall, standing at the origin, facing +z: a wide grin, ruby eyes, hands on its belly */
    K3M_PEDESTAL,        /* ...its pedestal, 30 tall and 34 across, on y 0, a dent on top for its foot */
    K3M_STEP_METER,      /* Pay per Step: a meter with a coin slot 7 wide, its back at the origin, facing +z, up +y, on a strap */
    K3M_FIREWORK,        /* Hold Your Fire: a rocket along +x, 22 long from its nozzle at the origin, its stick along it, tied on */
    K3M_SHOWER_STALL,    /* Hot Shower: a tray 44 across on y 0 with a drain, a pipe up its back (-z) with a red and a blue tap, a rubber duck; the head goes on at (0, 92, -2) */
    K3M_SHOWER_HEAD,     /* ...the head: its joint at the origin, the water comes out 7 lower */
    K3M_FORTUNE_WHEEL,   /* Wheel of Misfortune: a wheel 88 across facing +z, its hub at the origin: eight slices, the first at its top */
    K3M_WHEEL_STAND,     /* ...its stand: two legs behind the wheel, a foot at y -62, a pointer at its top (0, 47) */
    K3M_JUDGE_BENCH,     /* Order in the Court: the judge's bench, 96 wide and 46 tall, on y 0, its front facing +z; he sits behind it */
    K3M_JUDGE_POT,       /* ...the judge: a big pot in a robe and a wig, half-moon glasses, facing +z, 54 tall, on y 0 */
    K3M_GAVEL,           /* ...his gavel: its handle's end at the origin, 17 along +x, the head across y */
    K3M_POT_JUROR,       /* ...one of the jury: a small pot 20 tall with a stern face, on y 0, facing +z; the color given: its clay */
    K3M_JURY_BOX,        /* ...where the jury stands: a bench 84 wide, 20 tall, on y 0, a rail before it at +z */
    K3M_DOCK,            /* ...where he stands: a rail around him, 60 across, 26 tall, open behind (-z) */
    K3M_CHOICE_DESK,     /* Two Buttons: a control desk 172 wide, its top's middle at the origin, a front 24 high for what is written; the buttons go on at (+-42, 0, 0) */
    K3M_POINT_HAND,      /* ...a hand in a brown glove, one finger down, its tip at the origin, the sleeve up 44 */
    K3M_WHEEL_PICTURES,  /* ...what is on half of its slices, from the top on, clockwise: a rupee, two hearts, a sword, a flame */
    K3M_VOTE_FREE,       /* Order in the Court: a juror's paddle, 19 tall, held at the origin, facing +z: a white tick on green */
    K3M_VOTE_GUILTY,     /* ...and a white cross on red */
    K3M_BIG_FIRE,        /* A fire on the ground, at the origin: 30 wide and 54 tall, red outside, yellow and white within, licks and sparks that come off it */
    K3M_GOOGLY_EYE,      /* Googly Eyes: one, 10 across, its middle at the origin, looking to +z: turned as a whole, its pupil rolls */
    K3M_ICE_BLOCK,       /* An enemy frozen in ice: a rough block 22 wide and 20 tall on y 0, to be sized to who is in it; the color given: the ice */
    K3M_PLANK,           /* A board of a crate that broke, 18 long along x, its ends splintered, its middle at the origin */
    K3M_QUICKSAND,       /* Quicksand: 100 across, flat on y 0: wet sand turning in toward its middle, ridges that wind down into it, a dry rim */
    K3M_HAILSTONE,       /* Hailstorm: a lump of ice 8 across, its middle at the origin */
    K3M_BROWN_OWL,       /* Night Owl: a tawny owl 19 tall, facing +z, its feet at the origin: a speckled breast, a short tail behind; without its head (brown_owl_head at (0, 14, 0.4)) and wings (owl_wing from (+-4.6, 12, 0)) */
    K3M_BROWN_OWL_HEAD,  /* ...its head, 11 across, sitting on the origin: a pale mask around each eye, eyes (the color given), a hooked beak, two tufts */
    K3M_OWL_LIDS,        /* ...its eyes shut: two lids over them, lashes where they meet the cheek */
    K3M_OWL_WING,        /* ...its left wing, from its shoulder at the origin 17 along +x, three rows of feathers over each other, its front edge to +z */
    K3M_OWL_FOLDED,      /* ...its left wing at rest: from the shoulder at the origin down along its side, the tips crossed over the tail */
    K3M_KICK_BOOT,       /* Kick Him When He's Down: a big old boot 17 long, its toe to +z, its sole at y 0, its shaft up to 17: laces, a heel, a turned-down top */
    K3M_TROPHY,          /* One-Upper: a cup of gold 24 tall from the origin up: a stone foot with a plate, a knot, two big ears, a star in front, wine-dark inside */
    K3M_RUBBER_STAMP,    /* Auto-Renewal: a rubber stamp 20 tall, its face at y 0: a turned handle, a brass collar, a block with the arrow of what goes around under it */
    K3M_CONTRACT,        /* ...what it stamps: a sheet of parchment 24 by 32, facing +z, its ends rolled up, lines of writing, a red seal with ribbons */
    K3M_SPENT_SHELL,     /* Trigger Happy: an empty cartridge 6 long along +y from the origin: a rim, brass, a black mouth */
    K3M_DETONATOR,       /* Dead Man's Switch: held in a fist at the origin, 11 tall, its button up (+x is up, as in his hand); the color given: its button */
    K3M_BAR_CAP,         /* Runaway Bar: its gilded right end, from x 0 (the glass) out to 9, a curl on it */
    K3M_BAR_LEG,         /* Its left leg, 17 long from the hip at the origin down: striped stockings and a big boot with a buckle, its toe to +z */
    K3M_KILL_SWITCH,     /* Kill Switch: an iron cabinet 58 tall on y 0, hazard stripes around its foot, a slot in its front (+z) for kill_lever's hinge at (0, 42, 9), a lamp on top */
    K3M_KILL_LEVER,      /* ...its arm, from the hinge at the origin 26 to -y, a red grip across its end */
    K3M_RACE_FLAG,       /* Deadline: a checkered flag that waves toward +x on a white pole 100 tall, its weighted foot at the origin */
    K3M_GENERATOR,       /* Chaos Generator: 70 wide, 82 tall on y 0, facing +z: a riveted boiler with a window (the color given: what boils in it), a funnel, pipes, dials, skids; fly_wheel goes on at (34, 34, 0) */
    K3M_FLY_WHEEL,       /* ...its flywheel, 34 across, turning around x at the origin: six curved spokes, a grooved rim, a handle */
    K3M_WIRE_POST,       /* Tripwires: a steel stake 14 tall at the origin, the eye its wire goes through at y 9 toward +z, a lamp in a cage; the color given: its lamp */
    K3M_VENDING,         /* Vending Machine: 48 wide, 92 tall on y 0, its front +z: a lit window (the color given) with rows of cans, a coin slot, buttons, a flap at the bottom */
    K3M_POP_CAN,         /* ...a can lying along x, 12 long, its middle at the origin, dented; the color given: its label */
    K3M_POPCORN,         /* Popcorn Belly: one, 7 across, its middle at the origin: white puffs burst out of a brown hull, butter on them */
    K3M_MOTH_FEELER,     /* Moth Brain: a moth's left feeler, 13 long from the origin up and out (+x), combed on both sides */
    K3M_SPONGE_BODY,     /* Sponge Link: a block of sponge 17 wide, 20 tall, 11 deep around his chest at the origin (x is up his body, as in LIMB_UPPER's frame; +z his back): soft edges, holes all over, a scrubbing side in front, suds on its shoulders; the color given */
    K3M_CUCKOO_DOOR,     /* Cuckoo Clock: a carved door leaf 5 wide, 8 tall, hinged along the origin's y, reaching +x: a raised frame, a heart cut in it, iron straps */
    K3M_CLOCK_FACE,      /* Cuckoo Clock: the clock on his chest, 13 across, facing +z: a carved ring, a cream dial with a brass rim, twelve marks, its hour hand, a wreath of leaves with two cones */
    K3M_CLOCK_HAND,      /* ...its minute hand, from the origin 5 along +y: a pierced blade of brass */
    K3M_CLOCK_SWING,     /* ...the pendulum, hanging from the origin 24 down (-y): a wooden rod, a brass disc with a sun on it, a leaf over it */
    K3M_CLOCK_WEIGHT,    /* ...a weight on its chain: an iron fir cone, hanging from the origin 20 down (-y) */
    K3M_BEEHIVE,         /* Beehive Hat: a straw hive 26 across and 24 tall, its rim at the origin, its door toward +z, honey running out */
    K3M_CLAW_BASE,       /* Lobster Hands: a claw from the wrist at the origin along +x, 21 long: its joint, the swollen palm and the fixed finger (below, -y), blunt teeth along its edge, thorns outside */
    K3M_CLAW_THUMB,      /* ...its other finger, hinged at the origin, 14 along +x, curving down, its tip dark */
    K3M_FLEA,            /* Fleas: one, 6 long, facing +z, crouched to jump: a shiny ringed brown back, big hind legs, six legs in all, a snout */
    K3M_HUNGRY_HAT,      /* Hungry Hat: his cap turned into a mouth: the upper half, its hinge behind the origin, its brow over +z, 15 across: heavy-lidded eyes, gums and teeth down, the tail of the cap to -z; the color given: its cloth */
    K3M_HUNGRY_JAW,      /* ...the lower half: the brim, a lip and gums around it, teeth up, a long tongue */
    K3M_ARM_KNOT,        /* Knotted Arms: two sleeves tied into a pretzel in front of his chest, 18 wide in the plane of x and y around the origin, both hands sticking out; the color given: the sleeves */
    K3M_YOYO_HALF,       /* Yo-Yo Link: its half toward +z, 46 across, the axle's end at the origin; the color given: its shell, a gold star on it */
    K3M_HAMSTER_BALL,    /* Hamster Ball: 80 across around the origin: two ribs that cross, rivets on them, a round door in its side (+x) with hinges and a latch, a paw on the other side: the clear plastic itself is air_bubble's */
    K3M_TUTU,            /* Ballet: a tutu around his waist, 36 across, flat around the origin (y up): four ruffled layers of tulle, light from below, beads around the edge, a satin sash with a bow behind */
    K3M_HORSE_BODY,      /* Dragged Along: a horse 56 at the shoulder, galloping to +z, without legs (horse_leg at (+-7, 34, 20) and (+-7, 34, -20)): wild eyes, a flying mane, a saddle with a rope ring behind */
    K3M_HORSE_LEG,       /* ...a leg of its, 34 long from the hip at the origin down, its hoof toward +z: a strong thigh, a knee, a feathered fetlock */
    K3M_FISHING_ROD,     /* Gone Fishing: a rod 60 long, its cork grip at the origin, bending up and away along +z, a reel under it, its tip at (0, 34, 46) */
    K3M_ROCKET_PACK,     /* Rocket Packs: two rockets side by side, 26 tall, their nozzles down at y -13, straps to +z; the color given: their noses and fins */
    K3M_WAR_DRUM,        /* On the Beat: a great war drum 60 across and 44 tall on y 0, a pale skin on top, rope laced around it, red and gold */
    K3M_DRUM_STICK,      /* ...what beats it: a stick from the origin along +z, 34 long, its felt head at the end */
    K3M_MOVER_CAP,       /* Moving Day: a mover's cap on a folk's head (its frame: feet at the origin): blue, a peak to +z, a button, a badge */
    K3M_ROO_BODY,        /* Boxing Kangaroo: 64 tall, facing +z, a pouch in front, a heavy tail down to the ground behind, ears up; without its legs (roo_leg at (+-7, 17, -2)) and arms (from (+-7, 41, 4)) */
    K3M_ROO_LEG,         /* Boxing Kangaroo: its left leg, from the hip at the origin down to 17: a heavy thigh, a thin shank back to the heel, a long foot to +z with two claws */
    K3M_KICK_SIGN,       /* Kick Me: a sheet of paper 13 wide, 13 tall, facing +z, its middle at the origin, two strips of tape: KICK ME! */
    K3M_ANT,             /* Ant Colony: one, 13 long, facing +z, walking: three parts and a waist, jointed legs, pincers, two bent feelers */
    K3M_VACUUM,          /* Vacuum Cleaner: worn on his back (the origin: his waist, he faces +z): a red canister 24 tall with a chrome band, a motor cap with vents, a quilted dust bag (its color given) with a white badge, a gauge, two wheels with hubs, straps; the hose goes on at (-7, 12, -8) */
    K3M_VAC_NOZZLE,      /* ...its pipe, from the hand at the origin along +x to a wide mouth at 26, bristles in it */
    K3M_BOMB_EGG,        /* Egg Bombs: an egg 20 tall standing around the origin (its middle), speckled, a lit fuse's stub on top; the color given: its shell */
    K3M_CHICK,           /* ...what hatches: a chick 11 tall on y 0, facing +z, fat and yellow, an egg shell for a hat with a fuse */
    K3M_GUITAR,          /* Power Chord: an electric guitar 46 long along +x, held by its neck near the origin, its body from 22 on: a flying V in red, white edges, strings toward +z */
    K3M_MUSIC_NOTE,      /* Power Chord: a note 14 tall, facing +z, its middle at the origin, the color given: a head, a stem, a flag */
    K3M_MUSIC_NOTES,     /* ...two of them 14 tall under one beam */
    K3M_SPEAR_HEAD,      /* Get Over Here: a barbed kunai 22 long flying to +z, a ring for its rope at -z */
    K3M_GRAVITY_GUN,     /* Gravity Gun: 34 long along +x from its grips at the origin: a ribbed gray drum, an orange housing with vents, a coil and a glowing core (the color given), three jointed claws around its muzzle, cables, a dial */
    K3M_SPIDER_BODY,     /* Down Came the Spider: a giant spider, its head toward +y (the way it hangs is up to the frame), 70 long, its back to -z: a fat striped abdomen, eight eyes, fangs; its legs: spider_leg */
    K3M_SPIDER_LEG,      /* ...a leg, from its body at the origin out along +x, up at the knee and down: 62 wide, 34 below */
    K3M_COCOON,          /* ...Link in its silk: a white bundle 50 tall around the origin's y, from y 0 to 50, wound around and around, his face free at (0, 40, 9) */
    K3M_TUMBLEWEED,      /* Tumbleweeds: a ball of dry thorny twigs 80 across around the origin */
    K3M_BEACH_BALL,      /* Beach Ball: 100 across around the origin: six bright stripes, white caps, a valve */
    K3M_GRAVESTONE,      /* Open Grave: a mossy headstone 44 tall, 34 wide, 8 deep on y 0, facing +z: RIP LINK, a crack, grass at its foot */
    K3M_GRAVE_PIT,       /* ...the grave before it: a hole 34 wide, 68 long (its head at z -34) seen from above, flat on y 0: dark walls, earth heaped along its edges */
    K3M_SPRINKLER,       /* Sprinklers: a lawn sprinkler's head 15 tall from the origin up: a flange with bolts in torn-up turf, a ribbed riser, a brass hub with a spring, two bent arms along x with nozzles */
    K3M_SHARK,           /* Shark in the Grass: 110 long, its nose toward +z, its middle at the origin: gray over white, its mouth open with two rows of teeth, small black eyes; its fin is on it */
    K3M_SHARK_FIN,       /* ...its fin alone, as it cuts through the ground: 24 tall from y 0, 28 long, its slant to -z, torn earth in front of it */
    K3M_WELL_HOLE,       /* This Is Hyrule!: a round well level with the ground, 84 across: a rim of worn blocks, the shaft going dark */
    K3M_FOLK_BOSS,       /* Speak to the Manager: a furious customer: blonde hair cut short behind and long in front, big sunglasses up on it, a white blouse, a pearl necklace, her mouth wide open */
    K3M_IRON_BODY,       /* ...the manager: an armored knight 84 tall without his arms (from (+-17, 60, 0)) and legs (from (+-7, 28, 0)), facing +z: a horned helmet with red eyes, a breastplate, a shirt collar and a red tie, a name tag, a mug's ring of keys */
    K3M_IRON_ARM,        /* ...his right arm from the shoulder at the origin down, 30 long, in its fist a great double axe, its shaft along z, its blades at z 34 */
    K3M_HEX_TILE,        /* Disappearing Tiles: a six-sided tile 66 across its corners (they point along x), 6 high, its top at y 0: a slanted edge, a sunken groove, a raised middle with a light ring; the color given: its top */
    K3M_PIRANHA_TOP,     /* Piranha Pots: a plant's upper jaw, hinged at the origin, 24 to +z, opening up: magenta with cream spots, a white lip, teeth down */
    K3M_PIRANHA_JAW,     /* ...its lower one, a tongue in it */
    K3M_SPINY,           /* Cloud Rider: what he throws: a violet shell full of spikes, 20 across, on y 0, facing +z, small feet and a yellow face */
    K3M_WEEPER,          /* Don't Disturb Her: she sits on the ground, 34 tall, facing +z, her long pale hair over her face, a torn dress, her knees up, bony arms around them */
    K3M_WEEPER_UP,       /* ...the same, up and after him: head and torn dress, without arms (from (+-6.4, 36, 0)) and legs (from (+-3.4, 17, 0)), 50 tall */
    K3M_WEEPER_ARM,      /* ...her left arm from the shoulder at the origin down, 21 long, long red claws at its end: bent a little */
    K3M_MELON_HALF,      /* Fruit Slicer: half a melon, 34 across, cut flat at z 0 (its flesh to +z), its rind behind */
    K3M_CITRUS_HALF,     /* ...half an orange, 26 across, cut the same: ten segments full of juice, two pips */
    K3M_APPLE_HALF,      /* ...half an apple, 26 across, cut the same: its core, two pips, a stalk with a leaf */
    K3M_SCHOOL_DESK,     /* Detention: a desk with its chair in one piece, around who sits there (his hips at (0, 17, 0), facing +z): the top 26 up in front of him, a book, a groove, steel tubes, carved: 44 wide */
    K3M_RULER,           /* ...a wooden ruler 30 long along +z from the hand at the origin, flat: a brass edge let in, marks long and short, a hole at its end */
    K3M_DISH,            /* Tower of Plates: a china plate 20 across, 2.4 high, its foot at the origin, blue rings, a gold rim */
    K3M_LOOSE_POLYGON,   /* Moving Day: one polygon of the ground, half of a square 60 wide around the origin (its square corner at (-30, 0, -30)), flat on y 0, seen from both sides, its edges and corners marked; the color given: it */
    K3M_ALLEY_CAT,       /* Underfoot: a cat 13 to its ears without its legs (alley_legs at (0, 6, 4.6) and (0, 6, -4.6)) and tail (alley_tail at (0, 8.6, -6.4)), facing +z; the color given: its fur, striped */
    K3M_ALLEY_LEGS,      /* ...two of its legs, side by side, from the origin 6 down to white paws */
    K3M_ALLEY_TAIL,      /* ...its tail, from the origin back toward -z and up, 11 tall, a white tip */
    K3M_BARE_HAIR,       /* What is under Link's hat, on his head (Loony_OnHead): blond hair pressed flat, tufts at his neck, one standing up on top */
    K3M_ICE_FLOE,        /* Thin Ice: a sheet of lake ice, 6-sided, 104 across its corners (along x), 90 across its sides, flat on y 0: frost along its edge, old cracks, bubbles under it */
    K3M_ICE_CRACKS,      /* ...it cracks: white cracks 80 across, flat on y 0, chips of ice come up */
    K3M_ICE_HOLE,        /* ...it broke: a hole 76 across, dark water in it, broken ice around and floes afloat */
    K3M_MAX,
};

/* The textures they share, 512 bytes each (a big one is four) */
#define K3M_TEXTURES 116

/* What their display lists are made of (write_model, Reader_Model in Custom_Chaos_Reader/model.c) */
enum
{
    K3M_DL_PLAIN,
    K3M_DL_GLOW,
    K3M_DL_TEXTURED,
    K3M_DL_GLOWING,
    K3M_DL_SHINING,
    K3M_DL_JEWEL,
    K3M_DL_SYNC,
    K3M_DL_BOTH_SIDES,
    K3M_DL_TEXTURE,
    K3M_DL_TEXTURE_BIG,
    K3M_DL_END,
    K3M_DL_PRIM,
    K3M_DL_ENV,
    K3M_DL_PART,
};

/* The commands of those that are always the same, up to K3M_DL_END: how many, and them */
#define K3M_DL_COMMANDS \
    3, 0xfc327fff, 0xfffff638, 0xd7000000, 0x00000000, 0xd9fbffff, 0x00000000, \
    3, 0xfcffffff, 0xfffdf638, 0xd7000000, 0x00000000, 0xd9fbffff, 0x00000000, \
    3, 0xfc30fe04, 0x5ffef7f8, 0xd7000002, 0xffffffff, 0xd9fbffff, 0x00000000, \
    3, 0xfc30ffff, 0x5ffef638, 0xd7000002, 0xffffffff, 0xd9fbffff, 0x00000000, \
    3, 0xfc30fe04, 0x5ffef7f8, 0xd7000002, 0x07c007c0, 0xd9ffffff, 0x00040000, \
    3, 0xfc30ffff, 0x5ffef638, 0xd7000002, 0x07c007c0, 0xd9ffffff, 0x00040000, \
    1, 0xe7000000, 0x00000000, \
    1, 0xd9fff9ff, 0x00000000, \
    7, 0xfd900000, 0x00000000, 0xf5900000, 0x07014050, 0xe6000000, 0x00000000, 0xf3000000, 0x070ff400, 0xe7000000, 0x00000000, 0xf5800400, 0x00014050, 0xf2000000, 0x0007c07c, \
    7, 0xfd900000, 0x00000000, 0xf5900000, 0x07018060, 0xe6000000, 0x00000000, 0xf3000000, 0x073ff200, 0xe7000000, 0x00000000, 0xf5800800, 0x0001bc6f, 0xf2000000, 0x000fc0fc, \
    6, 0xe7000000, 0x00000000, 0xfc327fff, 0xfffff638, 0xd7000000, 0x00000000, 0xd9fbffff, 0x00000000, 0xd9fff9ff, 0x00000000, 0xdf000000, 0x00000000, \

#endif
