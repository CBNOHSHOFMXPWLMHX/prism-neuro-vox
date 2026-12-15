#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_subcortex.h"

#define MAP_ELITES_MAGIC 0x3145504Du /* "MPE1" */

typedef struct {
    uint32_t magic;
    uint32_t dim_x;
    uint32_t dim_y;
    uint32_t occupied;
} MapElitesHeader;

typedef struct {
    uint32_t occupied;
    uint8_t  bio_sex;
    uint8_t  generation;
    uint16_t pad0;
    float    baldwin_score;
    float    trained_fit;
    float    baldwin_delta;
    float    learn_velocity;
    float    dna_centroid[6];
    char     path[128];
} MapElitesCell;

int prism_map_elites_update(const char *archive_path, const char *champ_path,
                            const PrismBaldwinReport *br, const float dna_centroid[6],
                            uint8_t bio_sex, uint8_t generation)
{
    if (!archive_path || !champ_path || !br || !dna_centroid) return 0;

    MapElitesCell grid[PRISM_MAP_ELITES_CELLS];
    memset(grid, 0, sizeof(grid));

    FILE *f = fopen(archive_path, "rb");
    if (f) {
        MapElitesHeader hdr;
        if (fread(&hdr, sizeof(hdr), 1, f) == 1 && hdr.magic == MAP_ELITES_MAGIC &&
            hdr.dim_x == PRISM_MAP_ELITES_DIM && hdr.dim_y == PRISM_MAP_ELITES_DIM) {
            (void)fread(grid, sizeof(MapElitesCell), PRISM_MAP_ELITES_CELLS, f);
        }
        fclose(f);
    }

    uint32_t nx = (br->niche_x < PRISM_MAP_ELITES_DIM) ? br->niche_x : (PRISM_MAP_ELITES_DIM - 1u);
    uint32_t ny = (br->niche_y < PRISM_MAP_ELITES_DIM) ? br->niche_y : (PRISM_MAP_ELITES_DIM - 1u);
    uint32_t idx = ny * PRISM_MAP_ELITES_DIM + nx;

    int promoted = 0;
    if (!grid[idx].occupied || br->baldwin_score > grid[idx].baldwin_score) {
        grid[idx].occupied       = 1u;
        grid[idx].bio_sex        = bio_sex & 1u;
        grid[idx].generation     = generation;
        grid[idx].baldwin_score  = br->baldwin_score;
        grid[idx].trained_fit    = br->trained_fit;
        grid[idx].baldwin_delta  = br->baldwin_delta;
        grid[idx].learn_velocity = br->learn_velocity;
        memcpy(grid[idx].dna_centroid, dna_centroid, sizeof(grid[idx].dna_centroid));
        memset(grid[idx].path, 0, sizeof(grid[idx].path));
        strncpy(grid[idx].path, champ_path, sizeof(grid[idx].path) - 1);
        promoted = 1;
    }

    uint32_t occ = 0u;
    double qd_sum = 0.0;
    for (uint32_t i = 0u; i < PRISM_MAP_ELITES_CELLS; ++i) {
        if (grid[i].occupied) {
            occ++;
            if (grid[i].baldwin_score > 0.0f) qd_sum += (double)grid[i].baldwin_score;
        }
    }

    f = fopen(archive_path, "wb");
    if (f) {
        MapElitesHeader hdr = { MAP_ELITES_MAGIC, PRISM_MAP_ELITES_DIM, PRISM_MAP_ELITES_DIM, occ };
        fwrite(&hdr, sizeof(hdr), 1, f);
        fwrite(grid, sizeof(MapElitesCell), PRISM_MAP_ELITES_CELLS, f);
        fclose(f);
    }

    printf("[MAP-ELITES 4x4] %s | Niche(%u,%u) [Hyb=%.2f,Depth=%.2f] | Baldwin(Base=%+.1f->End=%+.1f, dFit=%+.1f, Vel=%+.1f/k, Score=%+.1f) | Fill=%u/16 | QD=%.0f | %s\n",
           archive_path, nx, ny, br->hybrid_ratio, br->temporal_depth,
           br->baseline_fit, br->trained_fit, br->baldwin_delta, br->learn_velocity,
           br->baldwin_score, occ, qd_sum, promoted ? "ELITE_STORED" : "KEPT_INCUMBENT");
    printf("  [MAP-ELITES GRID 4x4] ");
    for (uint32_t gy = 0u; gy < PRISM_MAP_ELITES_DIM; ++gy) {
        printf("D%u:[", gy);
        for (uint32_t gx = 0u; gx < PRISM_MAP_ELITES_DIM; ++gx) {
            const MapElitesCell *mc = &grid[gy * PRISM_MAP_ELITES_DIM + gx];
            if (mc->occupied) printf("%s%.0f%s", (mc->bio_sex ? "Y" : "X"), mc->baldwin_score, (gx < 3u ? "," : ""));
            else              printf(".%s", (gx < 3u ? "," : ""));
        }
        printf("]%s", (gy < 3u ? " " : "\n"));
    }
    return 1;
}

/* O(1) 64-byte PRS7 header mate compatibility check (zero full-brain load!) */
int prism_mate_check_headers(const char *path_a, const char *path_b) {
    if (!path_a || !path_b) return 0;
    PrismFileHeader ha, hb;
    FILE *fa = fopen(path_a, "rb");
    FILE *fb = fopen(path_b, "rb");
    if (!fa || !fb) {
        if (fa) fclose(fa);
        if (fb) fclose(fb);
        fprintf(stderr, "[MATE CHECK] Failed to open %s or %s\n", path_a, path_b);
        return 0;
    }
    int ra = (fread(&ha, sizeof(ha), 1, fa) == 1 && memcmp(ha.magic, PRISM_CHUNK_MAGIC, 4) == 0);
    int rb = (fread(&hb, sizeof(hb), 1, fb) == 1 && memcmp(hb.magic, PRISM_CHUNK_MAGIC, 4) == 0);
    fclose(fa);
    fclose(fb);
    if (!ra || !rb) {
        fprintf(stderr, "[MATE CHECK] Non-PRS7 header in pair (%d, %d)\n", ra, rb);
        return 0;
    }

    float d2 = 0.0f;
    for (int q = 0; q < 6; ++q) {
        float df = ha.dna_centroid[q] - hb.dna_centroid[q];
        d2 += df * df;
    }
    float dist = sqrtf(d2);
    int sex_ok = ((ha.bio_sex & 1u) != (hb.bio_sex & 1u));
    /* Allow founder pairing (when one has zero Neocortex centroid = pure Subcortex matriarch) */
    float norm_a = 0.0f, norm_b = 0.0f;
    for (int q = 0; q < 6; ++q) {
        norm_a += ha.dna_centroid[q] * ha.dna_centroid[q];
        norm_b += hb.dna_centroid[q] * hb.dna_centroid[q];
    }
    int founder_pair = (norm_a < 1e-4f || norm_b < 1e-4f);
    int dist_ok      = founder_pair || (dist >= 0.04f && dist <= 0.85f);
    int compat       = sex_ok && dist_ok;

    printf("[MATE CHECK O(1)] A(%s,Gen=%u) x B(%s,Gen=%u) | DnaDist=%.3f | SexOK=%d | DistOK=%d | -> %s\n",
           (ha.bio_sex ? "XY" : "XX"), ha.generation,
           (hb.bio_sex ? "XY" : "XX"), hb.generation,
           dist, sex_ok, dist_ok, compat ? "COMPATIBLE" : "REJECTED");
    return compat;
}
