#include "prism_cavern.h"
#include <string.h>

static uint32_t cav_hash32(uint32_t x) {
    x ^= x >> 16u; x *= 0x7FEB352Du;
    x ^= x >> 15u; x *= 0x846CA68Bu;
    x ^= x >> 16u;
    return x;
}

static uint32_t cav_hash_coords(uint32_t seed, int32_t bx, int32_t by, int32_t bz, uint32_t ver) {
    uint32_t h = seed ^ (ver * 0x9E3779B9u);
    h = cav_hash32(h ^ (uint32_t)bx * 73856093u);
    h = cav_hash32(h ^ (uint32_t)by * 19349663u);
    h = cav_hash32(h ^ (uint32_t)bz * 83492791u);
    return h;
}

static uint32_t brick_hash_slot(int32_t bx, int32_t by, int32_t bz) {
    uint32_t h = ((uint32_t)bx * 73856093u) ^ ((uint32_t)by * 19349663u) ^ ((uint32_t)bz * 83492791u);
    return h & (CAVERN_HASH_CAP - 1u);
}

int32_t cavern_lookup_brick_cpu(const CavernPool *pool, int32_t bx, int32_t by, int32_t bz) {
    if (!pool) return -1;
    uint32_t slot = brick_hash_slot(bx, by, bz);
    for (uint32_t probe = 0u; probe < CAVERN_HASH_CAP; ++probe) {
        uint32_t idx = (slot + probe) & (CAVERN_HASH_CAP - 1u);
        int32_t bi = pool->brick_hash[idx];
        if (bi < 0) return -1;
        const CavernBrick *b = &pool->bricks[bi];
        if (b->bx == bx && b->by == by && b->bz == bz) return bi;
    }
    return -1;
}

static void set_asp(CavernPool *p, uint32_t id,
                    float hard, float e_cost, float f_cost, float therm,
                    float kcal, float tox, float res, uint32_t flags)
{
    if (id >= CAVERN_MAX_ASPECTS) return;
    AspectDef *a = &p->aspects[id];
    a->hardness = hard;
    a->dig_energy_cost = e_cost;
    a->dig_fatigue_cost = f_cost;
    a->thermal_emit = therm;
    a->edible_kcal = kcal;
    a->toxicity = tox;
    a->resonance_boost = res;
    a->phys_flags = flags;
}

static void add_react(CavernPool *p, uint16_t a, uint16_t b, uint16_t res,
                      uint16_t fl, float prob, float dE)
{
    if (p->reaction_count >= CAVERN_MAX_REACTIONS) return;
    ReactionRule *r = &p->reactions[p->reaction_count++];
    r->mat_a = a;
    r->mat_b = b;
    r->result_mat = res;
    r->flags = fl;
    r->prob = prob;
    r->energy_delta = dE;
}

const char *cavern_aspect_name(uint32_t mat_id) {
    static const char *NAMES[121] = {
        "Air",
        /* 1..10 Geology */
        "SoftClay", "Limestone", "CoalVein", "PorousTuff", "Quartz",
        "RockSalt", "Basalt", "Obsidian", "IronOre", "BrittleShale",
        /* 11..20 Cave Biology */
        "GlowMoss", "RootTuber", "SporeSac", "ThermoShroom", "ToxicMold",
        "CrystalLichen", "SweetResin", "FilterRoots", "SleepCocoon", "BioSlime",
        /* 21..30 Fluids, Gases, Climate */
        "GroundWater", "HotSteam", "FrostDraft", "MethanePocket", "CO2Fog",
        "MineralSpring", "HearthSmoke", "RawCondensate", "ThermalVent", "DustVeil",
        /* 31..40 Reaction Products */
        "FiredBrick", "CoalHearth", "SporeBloomFood", "SaltPreserves", "BlastRift",
        "CrackedBasalt", "ResinMasonry", "SOPocket", "SlimeTorch", "CookedMeal",
        /* 41..50 Mechanics & Engineering */
        "RoofOverload", "SupportPillar", "VentChimney", "SlipperyWetStone", "ViscousMud",
        "ThermalInsulWall", "HeatSinkSlab", "HollowEchoWall", "CaveInRubble", "SoftBedding",
        /* 51..60 Signal & Cultural Phenomena */
        "ResonantQuartz", "EchoGallery", "ScentTrap", "MineralPigment", "RelicCavity",
        "WarmNest", "VibroCrack", "StigmergyCrystal", "SaltMoldBarrier", "QuietNiche",
        /* 61..70 Deep Metallurgy & Geothermal */
        "CopperOre", "TinOre", "Magnetite", "Sulfur", "MagmaVein",
        "Pumice", "Mica", "Graphite", "Pyrite", "GeoVent",
        /* 71..80 Living Cavern Fauna */
        "RockBeetle", "BlindScavenger", "SilkWeaver", "GlowWorm", "CavernStalker",
        "ChitinCrab", "PolypColony", "MycoLeech", "BurrowLarva", "EchoBat",
        /* 81..90 Hydraulics & Pressure */
        "SubStream", "PressAquifer", "AcidSeep", "CrudeOil", "BrinePool",
        "QuickSilt", "MistSpray", "IceStalactite", "MudSlide", "HydroLock",
        /* 91..100 Proto-Tech & Crafted Products */
        "BronzeShard", "ObsidianBlade", "OilLamp", "SulfurWard", "SilkNet",
        "ChitinShield", "AcidEtchedRock", "Lodestone", "FusedGlass", "FermentPaste",
        /* 101..110 Piezo-Physics, Conduction & Vibration */
        "PiezoQuartz", "MagAnomaly", "ThermalUpdraft", "SeismicFault", "StaticDust",
        "CopperBusVein", "DeadEchoZone", "WickStone", "CrystalPrism", "FragileSlab",
        /* 111..120 Relics & Material Culture Amplifiers */
        "FossilChamber", "EchoMineral", "DualBandGeode", "PheroAmber", "BiolumTide",
        "FrescoWall", "AcousticDome", "SaltCrypt", "NeuroMycelium", "SilenceAbyss"
    };
    if (mat_id <= 120u) return NAMES[mat_id];
    return "UnknownAspect";
}

static CavernVoxel make_voxel(const CavernPool *p, uint32_t mat_id, uint32_t h) {
    CavernVoxel v;
    memset(&v, 0, sizeof(v));
    v.mat_id = (uint8_t)mat_id;
    const AspectDef *ad = &p->aspects[mat_id];
    if (mat_id == 0u) {
        v.hp_u8 = 0u;
        v.temp_u8 = 128u;
        return v;
    }
    uint32_t hp = (uint32_t)(ad->hardness * 20.0f);
    if (hp < 16u) hp = 16u;
    if (hp > 255u) hp = 255u;
    v.hp_u8 = (uint8_t)hp;
    int t = 128 + (int)(ad->thermal_emit * 40.0f);
    if (t < 10) t = 10;
    if (t > 245) t = 245;
    v.temp_u8 = (uint8_t)t;
    uint8_t fl = 0u;
    if (ad->phys_flags & PHYS_SOLID) fl |= 1u;
    if (ad->edible_kcal > 0.0f) fl |= 2u;
    if (mat_id == 32u || mat_id == 39u) fl |= 4u; /* HEARTH */
    if (ad->phys_flags & PHYS_FUEL) fl |= 8u;
    v.flags_u8 = fl;
    uint8_t glow = (mat_id == 11u || mat_id == 39u || mat_id == 51u) ? 12u : ((h & 3u) ? 1u : 2u);
    uint8_t res  = (ad->resonance_boost > 0.0f) ? 15u : 0u;
    v.light_res_u8 = (uint8_t)((res << 4u) | (glow & 0x0Fu));
    return v;
}

static int32_t alloc_brick(CavernPool *pool, uint32_t seed, uint32_t epoch_idx,
                           int32_t bx, int32_t by, int32_t bz)
{
    int32_t ex = cavern_lookup_brick_cpu(pool, bx, by, bz);
    if (ex >= 0) return ex;
    if (pool->brick_count >= CAVERN_MAX_BRICKS) return -1;

    uint32_t bi = pool->brick_count++;
    CavernBrick *b = &pool->bricks[bi];
    memset(b, 0, sizeof(*b));
    b->bx = bx;
    b->by = by;
    b->bz = bz;
    b->gen_version = pool->current_gen_ver;
    b->discovered_epoch = epoch_idx;
    b->flags = 3u; /* ALLOCATED | DIRTY_UPLOAD */

    uint32_t slot = brick_hash_slot(bx, by, bz);
    for (uint32_t probe = 0u; probe < CAVERN_HASH_CAP; ++probe) {
        uint32_t idx = (slot + probe) & (CAVERN_HASH_CAP - 1u);
        if (pool->brick_hash[idx] < 0) {
            pool->brick_hash[idx] = (int32_t)bi;
            break;
        }
    }

    uint32_t bh = cav_hash_coords(seed, bx, by, bz, b->gen_version);
    for (uint32_t z = 0u; z < 8u; ++z) {
        for (uint32_t y = 0u; y < 8u; ++y) {
            for (uint32_t x = 0u; x < 8u; ++x) {
                int32_t wx = bx * 8 + (int32_t)x;
                int32_t wy = by * 8 + (int32_t)y;
                int32_t wz = bz * 8 + (int32_t)z;
                uint32_t lv = x + (y << 3u) + (z << 6u);
                uint32_t vh = cav_hash32(bh ^ (lv * 2654435761u));

                /* Central starter cavern: |wx|<=5, |wy|<=5, |wz|<=2 is open air */
                int dist2 = wx * wx + wy * wy + wz * wz * 3;
                uint32_t mat = 0u;
                if (dist2 <= 32) {
                    mat = 0u;
                } else {
                    /* Deterministic cave pockets + veins of Pack #1 (1..30, 41..60) */
                    uint32_t r = vh % 1000u;
                    if (b->gen_version >= 2u && (vh & 1u) != 0u) {
                        /* Deep Strata v2 layer (ID 61..120): Metallurgy, Fauna, Hydraulics, Piezo, Relics */
                        uint32_t dv = (vh >> 4u) % 1000u;
                        if      (dv < 140u) mat = 0u;              /* Deep gallery air */
                        else if (dv < 240u) mat = 61u;             /* CopperOre */
                        else if (dv < 320u) mat = 62u;             /* TinOre */
                        else if (dv < 380u) mat = 63u;             /* Magnetite */
                        else if (dv < 430u) mat = 64u;             /* Sulfur */
                        else if (dv < 465u) mat = 65u;             /* MagmaVein */
                        else if (dv < 520u) mat = 66u + (dv % 4u); /* Pumice/Mica/Graphite/Pyrite */
                        else if (dv < 555u) mat = 69u;             /* Pyrite */
                        else if (dv < 630u) mat = 71u + (dv % 4u); /* RockBeetle..GlowWorm */
                        else if (dv < 660u) mat = 75u;             /* CavernStalker! */
                        else if (dv < 720u) mat = 76u + (dv % 5u); /* ChitinCrab..EchoBat */
                        else if (dv < 780u) mat = 81u + (dv % 2u); /* SubStream / PressAquifer */
                        else if (dv < 820u) mat = 82u;             /* PressAquifer */
                        else if (dv < 860u) mat = 83u + (dv % 7u); /* AcidSeep..MudSlide */
                        else if (dv < 930u) mat = 101u + (dv % 10u); /* PiezoQuartz..FragileSlab */
                        else                mat = 111u + (dv % 10u); /* FossilChamber..SilenceAbyss */
                    } else if (r < 190u && dist2 < 240) {
                        mat = 0u; /* Natural narrow tunnel */
                    } else if (r < 340u) {
                        mat = 1u; /* SoftClay */
                    } else if (r < 480u) {
                        mat = 2u; /* Limestone */
                    } else if (r < 555u) {
                        mat = 3u; /* CoalVein */
                    } else if (r < 610u) {
                        mat = 4u; /* PorousTuff */
                    } else if (r < 645u) {
                        mat = 5u; /* Quartz */
                    } else if (r < 675u) {
                        mat = 6u; /* RockSalt */
                    } else if (r < 725u) {
                        mat = (dist2 > 140) ? 7u : 10u; /* Basalt or BrittleShale */
                    } else if (r < 745u && dist2 > 200) {
                        mat = 8u; /* Obsidian */
                    } else if (r < 775u) {
                        mat = 9u; /* IronOre */
                    } else if (r < 815u) {
                        mat = 11u; /* GlowMoss */
                    } else if (r < 855u) {
                        mat = 12u; /* RootTuber (edible) */
                    } else if (r < 880u) {
                        mat = 13u; /* SporeSac */
                    } else if (r < 900u) {
                        mat = 14u; /* ThermoShroom (edible) */
                    } else if (r < 915u) {
                        mat = 15u; /* ToxicMold */
                    } else if (r < 935u) {
                        mat = 17u; /* SweetResin */
                    } else if (r < 950u) {
                        mat = 20u; /* BioSlime */
                    } else if (r < 968u) {
                        mat = 21u; /* GroundWater */
                    } else if (r < 980u) {
                        mat = 24u; /* MethanePocket */
                    } else if (r < 992u) {
                        mat = 51u; /* ResonantQuartz (+0.35 acoustic/sanctuary resonance!) */
                    } else {
                        mat = 52u + (vh % 9u); /* EchoGallery..QuietNiche */
                    }
                }
                b->vox[lv] = make_voxel(pool, mat, vh);
            }
        }
    }
    return (int32_t)bi;
}

void cavern_init_pack1(CavernPool *pool, uint32_t seed) {
    if (!pool) return;
    memset(pool, 0, sizeof(*pool));
    pool->magic = PRISM_CAVERN_MAGIC;
    pool->current_gen_ver = 1u;
    for (uint32_t i = 0u; i < CAVERN_HASH_CAP; ++i) pool->brick_hash[i] = -1;

    /* 1..10 Geology */
    set_asp(pool,  1u,  1.2f, 0.35f, 0.25f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool,  2u,  3.2f, 0.70f, 0.50f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool,  3u,  2.6f, 0.60f, 0.45f,  0.1f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_FUEL);
    set_asp(pool,  4u,  2.0f, 0.45f, 0.35f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool,  5u,  4.5f, 0.90f, 0.65f,  0.0f, 0.0f, 0.0f, 0.12f, PHYS_SOLID | PHYS_ACOUSTIC);
    set_asp(pool,  6u,  2.2f, 0.50f, 0.35f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool,  7u,  9.0f, 1.80f, 1.30f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool,  8u, 12.0f, 2.50f, 1.80f,  0.0f, 0.0f, 0.0f, 0.05f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool,  9u,  6.5f, 1.30f, 0.95f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool, 10u,  1.8f, 0.40f, 0.30f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);

    /* 11..20 Cave Biology */
    set_asp(pool, 11u,  1.0f, 0.18f, 0.12f,  0.1f, 0.18f, 0.0f, 0.02f, PHYS_SOLID);
    set_asp(pool, 12u,  1.3f, 0.25f, 0.18f,  0.0f, 0.45f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 13u,  1.0f, 0.20f, 0.15f,  0.0f, 0.15f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 14u,  1.1f, 0.22f, 0.15f,  0.3f, 0.55f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 15u,  1.0f, 0.25f, 0.20f,  0.0f, 0.0f, 0.35f, 0.0f, PHYS_SOLID);
    set_asp(pool, 16u,  1.4f, 0.28f, 0.20f,  0.0f, 0.22f, 0.0f, 0.10f, PHYS_SOLID);
    set_asp(pool, 17u,  1.5f, 0.30f, 0.22f,  0.0f, 0.30f, 0.0f, 0.0f, PHYS_SOLID | PHYS_FUEL);
    set_asp(pool, 18u,  1.6f, 0.32f, 0.22f,  0.0f, 0.10f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 19u,  2.0f, 0.40f, 0.25f,  0.1f, 0.20f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 20u,  1.0f, 0.20f, 0.15f,  0.0f, 0.05f, 0.05f, 0.0f, PHYS_SOLID | PHYS_FUEL);

    /* 21..30 Fluids, Gases, Climate */
    set_asp(pool, 21u,  1.0f, 0.15f, 0.10f, -0.2f, 0.05f, 0.0f, 0.0f, PHYS_FLUID);
    set_asp(pool, 22u,  1.0f, 0.10f, 0.10f,  0.6f, 0.0f,  0.05f, 0.0f, PHYS_GAS);
    set_asp(pool, 23u,  1.0f, 0.10f, 0.10f, -0.8f, 0.0f,  0.0f, 0.0f, PHYS_GAS);
    set_asp(pool, 24u,  1.0f, 0.15f, 0.15f,  0.0f, 0.0f,  0.25f, 0.0f, PHYS_GAS | PHYS_FUEL);
    set_asp(pool, 25u,  1.0f, 0.10f, 0.10f,  0.0f, 0.0f,  0.30f, 0.0f, PHYS_GAS);
    set_asp(pool, 26u,  1.0f, 0.15f, 0.10f,  0.1f, 0.12f, 0.0f, 0.0f, PHYS_FLUID);
    set_asp(pool, 27u,  1.0f, 0.10f, 0.10f,  0.2f, 0.0f,  0.20f, 0.0f, PHYS_GAS);
    set_asp(pool, 28u,  1.0f, 0.12f, 0.10f, -0.1f, 0.04f, 0.0f, 0.0f, PHYS_FLUID);
    set_asp(pool, 29u,  2.5f, 0.50f, 0.40f,  0.9f, 0.0f,  0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 30u,  1.0f, 0.10f, 0.10f,  0.0f, 0.0f,  0.10f, 0.0f, PHYS_GAS);

    /* 31..40 Emergent Reaction Products */
    set_asp(pool, 31u,  5.0f, 1.00f, 0.70f,  0.1f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool, 32u,  3.5f, 0.70f, 0.50f,  1.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_FUEL);
    set_asp(pool, 33u,  1.0f, 0.12f, 0.10f,  0.0f, 0.85f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 34u,  1.2f, 0.15f, 0.10f,  0.0f, 0.95f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 35u,  1.0f, 0.10f, 0.10f,  0.9f, 0.0f, 0.40f, 0.0f, PHYS_GAS);
    set_asp(pool, 36u,  2.0f, 0.45f, 0.30f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 37u,  4.0f, 0.80f, 0.55f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool, 38u,  1.0f, 0.10f, 0.10f,  0.1f, 0.0f, 0.45f, 0.0f, PHYS_GAS);
    set_asp(pool, 39u,  1.5f, 0.25f, 0.15f,  0.7f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_FUEL);
    set_asp(pool, 40u,  1.0f, 0.10f, 0.08f,  0.2f, 1.15f, 0.0f, 0.0f, PHYS_SOLID);

    /* 41..50 Mechanics & Engineering */
    set_asp(pool, 41u,  3.0f, 0.65f, 0.50f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 42u,  7.0f, 1.40f, 1.00f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool, 43u,  2.0f, 0.40f, 0.30f,  0.1f, 0.0f, 0.0f, 0.0f, PHYS_GAS);
    set_asp(pool, 44u,  3.0f, 0.60f, 0.45f, -0.1f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 45u,  1.4f, 0.45f, 0.35f, -0.1f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 46u,  4.5f, 0.90f, 0.65f,  0.2f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool, 47u,  5.5f, 1.10f, 0.80f,  0.4f, 0.0f, 0.0f, 0.0f, PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool, 48u,  1.5f, 0.30f, 0.20f,  0.0f, 0.0f, 0.0f, 0.08f, PHYS_SOLID | PHYS_ACOUSTIC);
    set_asp(pool, 49u,  3.5f, 0.85f, 0.70f,  0.0f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);
    set_asp(pool, 50u,  1.0f, 0.15f, 0.10f,  0.2f, 0.0f, 0.0f, 0.0f, PHYS_SOLID);

    /* 51..60 Signal & Cultural Phenomena */
    set_asp(pool, 51u,  4.0f, 0.80f, 0.55f,  0.0f, 0.0f, 0.0f, 0.35f, PHYS_SOLID | PHYS_ACOUSTIC);
    set_asp(pool, 52u,  2.5f, 0.50f, 0.35f,  0.0f, 0.0f, 0.0f, 0.20f, PHYS_SOLID | PHYS_ACOUSTIC);
    set_asp(pool, 53u,  1.5f, 0.30f, 0.20f,  0.0f, 0.0f, 0.0f, 0.05f, PHYS_SOLID | PHYS_PIGMENT);
    set_asp(pool, 54u,  1.8f, 0.35f, 0.25f,  0.0f, 0.0f, 0.0f, 0.05f, PHYS_SOLID | PHYS_PIGMENT);
    set_asp(pool, 55u,  3.0f, 0.60f, 0.40f,  0.0f, 0.0f, 0.0f, 0.25f, PHYS_SOLID | PHYS_ACOUSTIC);
    set_asp(pool, 56u,  1.5f, 0.25f, 0.18f,  0.5f, 0.0f, 0.0f, 0.10f, PHYS_SOLID);
    set_asp(pool, 57u,  2.0f, 0.40f, 0.30f,  0.0f, 0.0f, 0.0f, 0.0f,  PHYS_SOLID | PHYS_ACOUSTIC);
    set_asp(pool, 58u,  3.2f, 0.65f, 0.45f,  0.0f, 0.0f, 0.0f, 0.25f, PHYS_SOLID | PHYS_PIGMENT | PHYS_ACOUSTIC);
    set_asp(pool, 59u,  2.4f, 0.50f, 0.35f,  0.0f, 0.0f, 0.0f, 0.0f,  PHYS_SOLID | PHYS_SUPPORT);
    set_asp(pool, 60u,  2.2f, 0.45f, 0.30f,  0.1f, 0.0f, 0.0f, 0.18f, PHYS_SOLID | PHYS_ACOUSTIC);

    /* 10 Base Physical Reactions */
    add_react(pool,  1u, REACT_COND_HEAT,  31u, 0u,              0.35f,  0.1f); /* Clay + HEAT -> FiredBrick */
    add_react(pool,  3u, REACT_COND_SPARK, 32u, 0u,              0.45f,  0.8f); /* Coal + SPARK -> CoalHearth */
    add_react(pool, 13u, 21u,              33u, REACT_EMIT_FOOD, 0.40f,  0.0f); /* Spore + Water -> SporeBloomFood */
    add_react(pool,  6u, 12u,              34u, REACT_EMIT_FOOD, 0.35f,  0.0f); /* Salt + Root -> SaltPreserves */
    add_react(pool, 24u, REACT_COND_SPARK, 35u, REACT_BLAST_3x3, 0.80f,  2.5f); /* Methane + SPARK -> BlastRift */
    add_react(pool,  7u, 21u,              36u, REACT_SOFTEN_HP, 0.30f, -0.2f); /* Basalt + Water/Heat -> CrackedBasalt */
    add_react(pool, 17u, 10u,              37u, 0u,              0.35f,  0.0f); /* Resin + Shale -> ResinMasonry */
    add_react(pool, 27u, REACT_COND_HEAT,  38u, REACT_SUFFOCATE, 0.25f,  0.1f); /* Smoke -> SOPocket */
    add_react(pool, 20u, REACT_COND_SPARK, 39u, 0u,              0.45f,  0.6f); /* BioSlime + SPARK -> SlimeTorch */
    add_react(pool, 22u, REACT_COND_COLD,  21u, 0u,              0.40f, -0.3f); /* Steam + COLD -> GroundWater */

    cavern_register_pack2(pool->aspects, pool->reactions, &pool->reaction_count);

    /* Pre-allocate 3x3x3 bricks around origin (27 bricks) */
    for (int32_t bz = -1; bz <= 1; ++bz) {
        for (int32_t by = -1; by <= 1; ++by) {
            for (int32_t bx = -1; bx <= 1; ++bx) {
                alloc_brick(pool, seed, 0u, bx, by, bz);
            }
        }
    }
}

uint32_t cavern_ensure_bricks_near_agents(
    CavernPool *pool,
    uint32_t seed,
    uint32_t epoch_idx,
    const float agent_pos[16][3],
    const uint32_t agent_alive[16])
{
    if (!pool) return 0u;
    uint32_t newly_opened = 0u;
    for (uint32_t a = 0u; a < 16u; ++a) {
        if (!agent_alive[a]) continue;
        int32_t vx = (int32_t)agent_pos[a][0];
        int32_t vy = (int32_t)agent_pos[a][1];
        int32_t vz = (int32_t)agent_pos[a][2];
        /* Check within 2-voxel margin around agent */
        for (int32_t dz = -2; dz <= 2; dz += 2) {
            for (int32_t dy = -2; dy <= 2; dy += 2) {
                for (int32_t dx = -2; dx <= 2; dx += 2) {
                    int32_t x = vx + dx, y = vy + dy, z = vz + dz;
                    int32_t bx = (x >= 0) ? (x >> 3) : ((x - 7) >> 3);
                    int32_t by = (y >= 0) ? (y >> 3) : ((y - 7) >> 3);
                    int32_t bz = (z >= 0) ? (z >> 3) : ((z - 7) >> 3);
                    if (cavern_lookup_brick_cpu(pool, bx, by, bz) < 0) {
                        if (alloc_brick(pool, seed, epoch_idx, bx, by, bz) >= 0) {
                            newly_opened++;
                        }
                    }
                }
            }
        }
    }
    return newly_opened;
}
