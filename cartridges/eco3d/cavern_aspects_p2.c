#include "prism_cavern.h"

/* Pack #2 (ID 61..120) — Deep Strata, Fauna, Hydraulics, Proto-Tech, Piezo & Relics */
void cavern_register_pack2(AspectDef *A, ReactionRule *R, uint32_t *r_cnt) {
    /* 61..70: Deep Metallurgy & Geothermal */
    A[61] = (AspectDef){ 6.5f, 0.22f, 0.18f,  0.00f, 0.00f, 0.00f, 0.05f, PHYS_SOLID };              /* CopperOre */
    A[62] = (AspectDef){ 5.5f, 0.19f, 0.16f,  0.00f, 0.00f, 0.00f, 0.00f, PHYS_SOLID };              /* TinOre */
    A[63] = (AspectDef){ 7.0f, 0.24f, 0.20f,  0.00f, 0.00f, 0.00f, 0.12f, PHYS_SOLID | PHYS_MAG };   /* Magnetite */
    A[64] = (AspectDef){ 3.0f, 0.10f, 0.09f,  0.10f, 0.00f, 0.18f, 0.00f, PHYS_SOLID | PHYS_FUEL };  /* Sulfur */
    A[65] = (AspectDef){12.0f, 0.45f, 0.35f,  1.80f, 0.00f, 0.45f, 0.00f, PHYS_FLUID | PHYS_HEAT };  /* MagmaVein */
    A[66] = (AspectDef){ 2.0f, 0.06f, 0.05f,  0.05f, 0.00f, 0.00f, 0.00f, PHYS_SOLID };              /* Pumice */
    A[67] = (AspectDef){ 2.5f, 0.08f, 0.06f, -0.05f, 0.00f, 0.00f, 0.08f, PHYS_SOLID };              /* Mica */
    A[68] = (AspectDef){ 3.5f, 0.11f, 0.09f,  0.00f, 0.00f, 0.00f, 0.06f, PHYS_SOLID | PHYS_FUEL };  /* Graphite */
    A[69] = (AspectDef){ 5.0f, 0.18f, 0.15f,  0.15f, 0.00f, 0.00f, 0.00f, PHYS_SOLID | PHYS_SPARK }; /* Pyrite */
    A[70] = (AspectDef){ 9.0f, 0.30f, 0.25f,  1.25f, 0.00f, 0.10f, 0.00f, PHYS_GAS   | PHYS_HEAT };  /* GeoVent */

    /* 71..80: Living Cavern Fauna (75 = Vibration-hunting Stalker!) */
    A[71] = (AspectDef){ 2.0f, 0.08f, 0.06f,  0.05f, 0.45f, 0.00f, 0.00f, PHYS_SOLID | PHYS_FAUNA };              /* RockBeetle */
    A[72] = (AspectDef){ 2.5f, 0.09f, 0.08f,  0.08f, 0.55f, 0.05f, 0.00f, PHYS_SOLID | PHYS_FAUNA };              /* BlindScavenger */
    A[73] = (AspectDef){ 1.5f, 0.05f, 0.04f,  0.05f, 0.20f, 0.00f, 0.00f, PHYS_SOLID | PHYS_FAUNA | PHYS_SILK };  /* SilkWeaver */
    A[74] = (AspectDef){ 1.2f, 0.04f, 0.03f,  0.10f, 0.35f, 0.00f, 0.05f, PHYS_SOLID | PHYS_FAUNA };              /* GlowWorm */
    A[75] = (AspectDef){ 5.5f, 0.25f, 0.22f,  0.12f, 0.85f, 0.55f, 0.00f, PHYS_SOLID | PHYS_FAUNA | PHYS_PRED };  /* CavernStalker */
    A[76] = (AspectDef){ 4.5f, 0.18f, 0.15f,  0.05f, 0.60f, 0.15f, 0.00f, PHYS_SOLID | PHYS_FAUNA | PHYS_ARMOR }; /* ChitinCrab */
    A[77] = (AspectDef){ 2.0f, 0.07f, 0.06f,  0.00f, 0.30f, 0.12f, 0.00f, PHYS_SOLID | PHYS_FAUNA };              /* PolypColony */
    A[78] = (AspectDef){ 1.5f, 0.06f, 0.05f,  0.00f, 0.25f, 0.22f, 0.00f, PHYS_SOLID | PHYS_FAUNA };              /* MycoLeech */
    A[79] = (AspectDef){ 1.8f, 0.06f, 0.05f,  0.05f, 0.50f, 0.00f, 0.00f, PHYS_SOLID | PHYS_FAUNA };              /* BurrowLarva */
    A[80] = (AspectDef){ 1.2f, 0.04f, 0.04f,  0.05f, 0.30f, 0.00f, 0.10f, PHYS_SOLID | PHYS_FAUNA | PHYS_ECHO };  /* EchoBat */

    /* 81..90: Hydraulics & Pressure */
    A[81] = (AspectDef){ 1.0f, 0.08f, 0.08f, -0.25f, 0.00f, 0.08f, 0.00f, PHYS_FLUID };              /* SubStream */
    A[82] = (AspectDef){ 3.5f, 0.14f, 0.12f, -0.35f, 0.00f, 0.18f, 0.00f, PHYS_SOLID | PHYS_FLUID | PHYS_FLOOD }; /* PressAquifer */
    A[83] = (AspectDef){ 1.0f, 0.05f, 0.05f,  0.10f, 0.00f, 0.48f, 0.00f, PHYS_FLUID | PHYS_ACID };  /* AcidSeep */
    A[84] = (AspectDef){ 1.5f, 0.08f, 0.07f,  0.00f, 0.00f, 0.10f, 0.00f, PHYS_SOLID | PHYS_FLUID | PHYS_FUEL };  /* CrudeOil */
    A[85] = (AspectDef){ 1.0f, 0.06f, 0.05f, -0.15f, 0.00f, 0.05f, 0.00f, PHYS_FLUID };              /* BrinePool */
    A[86] = (AspectDef){ 2.2f, 0.15f, 0.16f, -0.10f, 0.00f, 0.12f, 0.00f, PHYS_SOLID | PHYS_FLUID }; /* QuickSilt */
    A[87] = (AspectDef){ 0.5f, 0.02f, 0.02f, -0.15f, 0.00f, 0.00f, 0.00f, PHYS_GAS };                /* MistSpray */
    A[88] = (AspectDef){ 4.0f, 0.14f, 0.12f, -0.65f, 0.00f, 0.12f, 0.00f, PHYS_SOLID };              /* IceStalactite */
    A[89] = (AspectDef){ 2.5f, 0.14f, 0.14f, -0.10f, 0.00f, 0.18f, 0.00f, PHYS_FLUID };              /* MudSlide */
    A[90] = (AspectDef){ 4.5f, 0.18f, 0.15f, -0.20f, 0.00f, 0.05f, 0.00f, PHYS_SOLID | PHYS_FLOOD }; /* HydroLock */

    /* 91..100: Proto-Tech & Crafted Products (ONLY born from ReactionRules!) */
    A[91] = (AspectDef){ 8.0f, 0.08f, 0.06f,  0.00f, 0.00f, 0.00f, 0.05f, PHYS_TOOL  | PHYS_SOLID }; /* BronzeShard */
    A[92] = (AspectDef){ 9.0f, 0.09f, 0.07f,  0.00f, 0.00f, 0.00f, 0.05f, PHYS_TOOL  | PHYS_SOLID }; /* ObsidianBlade */
    A[93] = (AspectDef){ 2.0f, 0.05f, 0.04f,  0.85f, 0.00f, 0.00f, 0.05f, PHYS_HEARTH };             /* OilLamp */
    A[94] = (AspectDef){ 0.5f, 0.02f, 0.02f,  0.20f, 0.00f, 0.12f, 0.00f, PHYS_GAS   | PHYS_REPEL }; /* SulfurWard */
    A[95] = (AspectDef){ 1.5f, 0.05f, 0.04f,  0.00f, 0.00f, 0.00f, 0.00f, PHYS_TRAP };               /* SilkNet */
    A[96] = (AspectDef){ 6.0f, 0.08f, 0.06f,  0.00f, 0.00f, 0.00f, 0.00f, PHYS_ARMOR | PHYS_SOLID }; /* ChitinShield */
    A[97] = (AspectDef){ 2.5f, 0.08f, 0.06f,  0.00f, 0.00f, 0.05f, 0.00f, PHYS_SOLID };              /* AcidEtchedRock */
    A[98] = (AspectDef){ 5.0f, 0.07f, 0.05f,  0.00f, 0.00f, 0.00f, 0.15f, PHYS_MAG   | PHYS_TOOL };  /* Lodestone */
    A[99] = (AspectDef){ 5.5f, 0.12f, 0.10f,  0.00f, 0.00f, 0.00f, 0.10f, PHYS_SOLID | PHYS_GLASS }; /* FusedGlass */
    A[100]= (AspectDef){ 0.8f, 0.02f, 0.02f,  0.10f, 1.10f, 0.00f, 0.00f, PHYS_EDIBLE };             /* FermentPaste */

    /* 101..110: Piezo-Physics, Conduction & Vibration */
    A[101]= (AspectDef){ 6.0f, 0.18f, 0.14f,  0.00f, 0.00f, 0.00f, 0.25f, PHYS_SOLID | PHYS_PIEZO }; /* PiezoQuartz */
    A[102]= (AspectDef){ 5.0f, 0.15f, 0.12f,  0.00f, 0.00f, 0.00f, 0.18f, PHYS_MAG };                /* MagAnomaly */
    A[103]= (AspectDef){ 0.5f, 0.02f, 0.02f,  0.55f, 0.00f, 0.00f, 0.00f, PHYS_GAS   | PHYS_DRAFT }; /* ThermalUpdraft */
    A[104]= (AspectDef){ 4.0f, 0.12f, 0.12f,  0.00f, 0.00f, 0.15f, 0.00f, PHYS_SOLID | PHYS_QUAKE }; /* SeismicFault */
    A[105]= (AspectDef){ 0.8f, 0.04f, 0.04f,  0.05f, 0.00f, 0.05f, 0.10f, PHYS_GAS   | PHYS_SPARK }; /* StaticDust */
    A[106]= (AspectDef){ 6.0f, 0.20f, 0.16f,  0.00f, 0.00f, 0.00f, 0.20f, PHYS_SOLID | PHYS_WIRE };  /* CopperBusVein */
    A[107]= (AspectDef){ 1.0f, 0.03f, 0.03f,  0.00f, 0.00f, 0.00f, 0.15f, PHYS_QUIET };              /* DeadEchoZone */
    A[108]= (AspectDef){ 3.5f, 0.10f, 0.08f,  0.00f, 0.00f, 0.00f, 0.00f, PHYS_SOLID };              /* WickStone */
    A[109]= (AspectDef){ 5.0f, 0.16f, 0.12f,  0.00f, 0.00f, 0.00f, 0.30f, PHYS_SOLID | PHYS_GLASS }; /* CrystalPrism */
    A[110]= (AspectDef){ 1.5f, 0.06f, 0.05f,  0.00f, 0.00f, 0.20f, 0.00f, PHYS_SOLID | PHYS_TRAP };  /* FragileSlab */

    /* 111..120: Relics & Material Culture Amplifiers */
    A[111]= (AspectDef){ 4.0f, 0.12f, 0.10f,  0.05f, 0.00f, 0.00f, 0.22f, PHYS_SOLID };              /* FossilChamber */
    A[112]= (AspectDef){ 5.5f, 0.16f, 0.14f,  0.00f, 0.00f, 0.00f, 0.32f, PHYS_SOLID | PHYS_ECHO };  /* EchoMineral */
    A[113]= (AspectDef){ 6.5f, 0.20f, 0.16f,  0.00f, 0.00f, 0.00f, 0.45f, PHYS_SOLID | PHYS_PIEZO }; /* DualBandGeode */
    A[114]= (AspectDef){ 3.0f, 0.09f, 0.07f,  0.05f, 0.00f, 0.00f, 0.12f, PHYS_SOLID };              /* PheroAmber */
    A[115]= (AspectDef){ 1.0f, 0.03f, 0.03f,  0.15f, 0.25f, 0.00f, 0.10f, PHYS_GAS };                /* BiolumTide */
    A[116]= (AspectDef){ 5.0f, 0.14f, 0.10f,  0.00f, 0.00f, 0.00f, 0.20f, PHYS_SOLID | PHYS_PIGM };  /* FrescoWall */
    A[117]= (AspectDef){ 4.5f, 0.14f, 0.12f,  0.00f, 0.00f, 0.00f, 0.28f, PHYS_ECHO };               /* AcousticDome */
    A[118]= (AspectDef){ 5.0f, 0.15f, 0.12f, -0.10f, 0.00f, 0.00f, 0.35f, PHYS_SOLID | PHYS_TOMB };  /* SaltCrypt */
    A[119]= (AspectDef){ 2.0f, 0.06f, 0.05f,  0.05f, 0.15f, 0.00f, 0.25f, PHYS_SOLID | PHYS_ECHO | PHYS_FAUNA }; /* NeuroMycelium */
    A[120]= (AspectDef){ 1.0f, 0.02f, 0.02f,  0.00f, 0.00f, 0.00f, 0.50f, PHYS_QUIET };              /* SilenceAbyss */

    /* 10 Cross-Pack Reactions (#11..#20): */
    ReactionRule p2[10] = {
        {  61,  62,  91, 0x00, 0.35f,  0.40f }, /* Copper + Tin -> BronzeShard(91) */
        {   5,  65,  99, 0x00, 0.40f,  0.50f }, /* Quartz + Magma -> FusedGlass(99) */
        {  83,   8,  97, 0x02, 0.45f, -0.20f }, /* Acid + Obsidian -> AcidEtchedRock(97) */
        {  84,  32,  93, 0x00, 0.50f,  0.80f }, /* CrudeOil + Hearth -> OilLamp(93) */
        {  64,  32,  94, 0x00, 0.55f,  0.30f }, /* Sulfur + Hearth -> SulfurWard(94) */
        {  73,  17,  95, 0x00, 0.40f,  0.10f }, /* Silk + Resin -> SilkNet(95) */
        {  12,  21, 100, 0x04, 0.35f,  0.60f }, /* RootTuber + Water -> FermentPaste(100) */
        {  54,  32, 116, 0x00, 0.50f,  0.10f }, /* Pigment + Hearth -> FrescoWall(116) */
        { 101, 106, 106, 0x08, 0.85f,  0.90f }, /* PiezoQuartz + CopperBus -> Signal Pulse! */
        {  69,  24,  35, 0x01, 0.90f,  1.50f }, /* Pyrite + Methane -> BLAST_3x3 Cave Breach! */
    };
    for (int i = 0; i < 10 && *r_cnt < CAVERN_MAX_REACTIONS; ++i) R[(*r_cnt)++] = p2[i];
}
