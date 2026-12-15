#include "prism_subcortex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t prism_crc32(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)p[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

typedef struct {
    float    raw_mean[8];
    float    raw_var[8];
    uint32_t age_steps;
    uint32_t neo_active_count;
    uint32_t sub_block_count;
    uint32_t pred_axon_count;
    uint32_t probe_samples;
} PrismMetaChunk;

static int write_chunk(FILE *f, const char tag[4], uint32_t ver,
                       const void *payload, uint32_t byte_size, uint32_t *running_crc)
{
    PrismChunkHeader ch;
    memcpy(ch.tag, tag, 4);
    ch.version   = ver;
    ch.byte_size = byte_size;
    ch.crc32     = payload && byte_size ? prism_crc32(payload, byte_size) : 0u;

    if (fwrite(&ch, sizeof(ch), 1, f) != 1) return -1;
    if (byte_size > 0 && fwrite(payload, 1, byte_size, f) != byte_size) return -1;

    uint32_t mix[2] = { *running_crc, ch.crc32 };
    *running_crc = prism_crc32(mix, sizeof(mix));
    return 0;
}

int prism_chunk_save_pnv(const char *path, const PrismBrain *b) {
    if (!path || !b) return -1;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;

    PrismFileHeader hdr = b->header;
    memcpy(hdr.magic, PRISM_CHUNK_MAGIC, 4);
    hdr.abi_version = PRISM_ABI_VER;
    hdr.chunk_count = 0;
    hdr.total_crc32 = 0;

    if (fwrite(&hdr, sizeof(hdr), 1, f) != 1) { fclose(f); return -1; }
    uint32_t running_crc = 0u;

    PrismMetaChunk meta;
    memcpy(meta.raw_mean, b->raw_mean, sizeof(meta.raw_mean));
    memcpy(meta.raw_var,  b->raw_var,  sizeof(meta.raw_var));
    meta.age_steps        = b->age_steps;
    meta.neo_active_count = b->neo_active_count;
    meta.sub_block_count  = b->sub_block_count;
    meta.pred_axon_count  = b->pred_axon_count;
    meta.probe_samples    = b->probe_samples;
    if (write_chunk(f, "META", 1u, &meta, (uint32_t)sizeof(meta), &running_crc) != 0) goto fail;
    hdr.chunk_count++;

    if (b->sub_block_count > 0 && b->sub_blocks) {
        uint32_t counts[2] = { b->sub_block_count, b->sub_node_count };
        size_t sz_blk = (size_t)b->sub_block_count * sizeof(PrismSubBlock);
        size_t sz_nod = (size_t)b->sub_node_count  * sizeof(PrismSubNode);
        size_t total  = sizeof(counts) + sz_blk + sz_nod;

        uint8_t *buf = (uint8_t *)malloc(total);
        if (!buf) goto fail;
        uint8_t *cur = buf;
        memcpy(cur, counts, sizeof(counts));          cur += sizeof(counts);
        memcpy(cur, b->sub_blocks, sz_blk);           cur += sz_blk;
        if (sz_nod && b->sub_nodes) { memcpy(cur, b->sub_nodes, sz_nod); }

        int rc = write_chunk(f, "SUBC", 1u, buf, (uint32_t)total, &running_crc);
        free(buf);
        if (rc != 0) goto fail;
        hdr.chunk_count++;
    }

    if (b->neo_active_count > 0 && b->neo_hot && b->neo_genome) {
        uint32_t n = b->neo_active_count;
        size_t sz_h = (size_t)n * sizeof(PrismHot);
        size_t sz_g = (size_t)n * sizeof(PrismGenome);
        size_t sz_p = (size_t)n * sizeof(PrismPcStats);
        size_t sz_v = (size_t)n * sizeof(PrismVitality);
        size_t total = sizeof(uint32_t) + sz_h + sz_g + sz_p + sz_v;

        uint8_t *buf = (uint8_t *)calloc(1, total);
        if (!buf) goto fail;
        uint8_t *cur = buf;
        memcpy(cur, &n, sizeof(uint32_t)); cur += sizeof(uint32_t);
        memcpy(cur, b->neo_hot, sz_h);     cur += sz_h;
        memcpy(cur, b->neo_genome, sz_g);  cur += sz_g;
        if (b->neo_pc)       memcpy(cur, b->neo_pc, sz_p);
        cur += sz_p;
        if (b->neo_vitality) memcpy(cur, b->neo_vitality, sz_v);

        int rc = write_chunk(f, "NEOC", 1u, buf, (uint32_t)total, &running_crc);
        free(buf);
        if (rc != 0) goto fail;
        hdr.chunk_count++;
    }

    if (b->pred_axon_count > 0 && b->pred_axons) {
        uint32_t bytes = b->pred_axon_count * (uint32_t)sizeof(PrismPredAxon);
        if (write_chunk(f, "PRED", 1u, b->pred_axons, bytes, &running_crc) != 0) goto fail;
        hdr.chunk_count++;
    }

    if (b->neo_vox_count > 0u && b->neo_voxels) {
        uint32_t bytes = b->neo_vox_count * (uint32_t)sizeof(PrismNeoVoxel);
        if (write_chunk(f, "NVXS", 1u, b->neo_voxels, bytes, &running_crc) != 0) goto fail;
        hdr.chunk_count++;
    }
    if (b->has_critic && b->critic_w) {
        if (write_chunk(f, "CRIT", 1u, b->critic_w, PRISM_CRITIC_WORDS * sizeof(uint32_t), &running_crc) != 0) goto fail;
        hdr.chunk_count++;
    }
    if (b->wish_count > 0u && b->wishes) {
        uint32_t bytes = b->wish_count * (uint32_t)sizeof(PrismWish);
        if (write_chunk(f, "WISH", 1u, b->wishes, bytes, &running_crc) != 0) goto fail;
        hdr.chunk_count++;
    }
    if (b->has_codebook) {
        if (write_chunk(f, "CDBC", 1u, &b->codebook, (uint32_t)sizeof(PrismCodebook), &running_crc) != 0) goto fail;
        hdr.chunk_count++;
    }
    if (b->dormant_count > 0u && b->dormant_voxels) {
        uint32_t bytes = b->dormant_count * (uint32_t)sizeof(PrismNeoVoxel);
        if (write_chunk(f, "DORM", 1u, b->dormant_voxels, bytes, &running_crc) != 0) goto fail;
        hdr.chunk_count++;
    }
    if (b->has_exec) {
        if (write_chunk(f, "EXEC", 1u, &b->exec_state, (uint32_t)sizeof(PrismExecState), &running_crc) != 0) goto fail;
        hdr.chunk_count++;
    }

    hdr.total_crc32 = running_crc;
    if (fseek(f, 0, SEEK_SET) != 0) goto fail;
    if (fwrite(&hdr, sizeof(hdr), 1, f) != 1) goto fail;
    fclose(f);
    return 0;

fail:
    fclose(f);
    return -1;
}

int prism_chunk_load_pnv(const char *path, PrismBrain *out) {
    if (!path || !out) return -1;
    memset(out, 0, sizeof(*out));

    FILE *f = fopen(path, "rb");
    if (!f) return -1;

    if (fread(&out->header, sizeof(PrismFileHeader), 1, f) != 1) goto fail;
    if (memcmp(out->header.magic, PRISM_CHUNK_MAGIC, 4) != 0) goto fail;
    if (out->header.abi_version < 700u) goto fail;

    uint32_t chunks_read = 0u;
    PrismChunkHeader ch;
    while (fread(&ch, sizeof(ch), 1, f) == 1) {
        uint8_t *payload = NULL;
        if (ch.byte_size > 0) {
            payload = (uint8_t *)malloc(ch.byte_size);
            if (!payload) goto fail;
            if (fread(payload, 1, ch.byte_size, f) != ch.byte_size) { free(payload); goto fail; }
            if (prism_crc32(payload, ch.byte_size) != ch.crc32) { free(payload); goto fail; }
        }

        if (memcmp(ch.tag, "META", 4) == 0 && ch.byte_size >= offsetof(PrismMetaChunk, probe_samples)) {
            const PrismMetaChunk *m = (const PrismMetaChunk *)payload;
            memcpy(out->raw_mean, m->raw_mean, sizeof(out->raw_mean));
            memcpy(out->raw_var,  m->raw_var,  sizeof(out->raw_var));
            out->age_steps     = m->age_steps;
            out->probe_samples = (ch.byte_size >= sizeof(PrismMetaChunk)) ? m->probe_samples : 32u;
        } else if (memcmp(ch.tag, "SUBC", 4) == 0 && ch.byte_size >= 8u) {
            uint32_t counts[2];
            memcpy(counts, payload, sizeof(counts));
            size_t sz_blk = (size_t)counts[0] * sizeof(PrismSubBlock);
            size_t sz_nod = (size_t)counts[1] * sizeof(PrismSubNode);
            if (sizeof(counts) + sz_blk + sz_nod > ch.byte_size) { free(payload); goto fail; }

            out->sub_block_count = counts[0];
            out->sub_node_count  = counts[1];
            out->sub_blocks = sz_blk ? (PrismSubBlock *)malloc(sz_blk) : NULL;
            out->sub_nodes  = sz_nod ? (PrismSubNode  *)malloc(sz_nod) : NULL;

            const uint8_t *cur = payload + sizeof(counts);
            if (sz_blk) { memcpy(out->sub_blocks, cur, sz_blk); cur += sz_blk; }
            if (sz_nod) { memcpy(out->sub_nodes,  cur, sz_nod); }
        } else if (memcmp(ch.tag, "NEOC", 4) == 0 && ch.byte_size >= sizeof(uint32_t)) {
            uint32_t n = 0;
            memcpy(&n, payload, sizeof(uint32_t));
            size_t sz_h = (size_t)n * sizeof(PrismHot);
            size_t sz_g = (size_t)n * sizeof(PrismGenome);
            size_t sz_p = (size_t)n * sizeof(PrismPcStats);
            size_t sz_v = (size_t)n * sizeof(PrismVitality);
            if (sizeof(uint32_t) + sz_h + sz_g + sz_p + sz_v > ch.byte_size) { free(payload); goto fail; }

            out->neo_active_count = n;
            out->neo_hot      = (PrismHot      *)malloc(sz_h);
            out->neo_genome   = (PrismGenome   *)malloc(sz_g);
            out->neo_pc       = (PrismPcStats  *)malloc(sz_p);
            out->neo_vitality = (PrismVitality *)malloc(sz_v);

            const uint8_t *cur = payload + sizeof(uint32_t);
            memcpy(out->neo_hot,      cur, sz_h); cur += sz_h;
            memcpy(out->neo_genome,   cur, sz_g); cur += sz_g;
            memcpy(out->neo_pc,       cur, sz_p); cur += sz_p;
            memcpy(out->neo_vitality, cur, sz_v);
        } else if (memcmp(ch.tag, "PRED", 4) == 0) {
            out->pred_axon_count = ch.byte_size / (uint32_t)sizeof(PrismPredAxon);
            if (out->pred_axon_count > 0) {
                out->pred_axons = (PrismPredAxon *)malloc(ch.byte_size);
                memcpy(out->pred_axons, payload, ch.byte_size);
            }
        } else if (memcmp(ch.tag, "NVXS", 4) == 0) {
            out->neo_vox_count = ch.byte_size / (uint32_t)sizeof(PrismNeoVoxel);
            if (out->neo_vox_count > 0u) {
                out->neo_voxels = (PrismNeoVoxel *)malloc(ch.byte_size);
                if (!out->neo_voxels) { free(payload); goto fail; }
                memcpy(out->neo_voxels, payload, ch.byte_size);
            }
        } else if (memcmp(ch.tag, "CRIT", 4) == 0 && ch.byte_size == PRISM_CRITIC_WORDS * sizeof(uint32_t)) {
            out->critic_w = (uint32_t *)malloc(ch.byte_size);
            if (!out->critic_w) { free(payload); goto fail; }
            memcpy(out->critic_w, payload, ch.byte_size);
            out->has_critic = 1u;
        } else if (memcmp(ch.tag, "WISH", 4) == 0) {
            out->wish_count = ch.byte_size / (uint32_t)sizeof(PrismWish);
            if (out->wish_count > 0u) {
                out->wishes = (PrismWish *)malloc(ch.byte_size);
                if (!out->wishes) { free(payload); goto fail; }
                memcpy(out->wishes, payload, ch.byte_size);
            }
        } else if (memcmp(ch.tag, "CDBC", 4) == 0 && ch.byte_size == sizeof(PrismCodebook)) {
            memcpy(&out->codebook, payload, sizeof(PrismCodebook));
            out->has_codebook = 1u;
        } else if (memcmp(ch.tag, "DORM", 4) == 0) {
            out->dormant_count = ch.byte_size / (uint32_t)sizeof(PrismNeoVoxel);
            if (out->dormant_count > 0u) {
                out->dormant_voxels = (PrismNeoVoxel *)malloc(ch.byte_size);
                if (!out->dormant_voxels) { free(payload); goto fail; }
                memcpy(out->dormant_voxels, payload, ch.byte_size);
            }
        } else if (memcmp(ch.tag, "EXEC", 4) == 0 && ch.byte_size == sizeof(PrismExecState)) {
            memcpy(&out->exec_state, payload, sizeof(PrismExecState));
            out->has_exec = 1u;
        } else {
            out->skipped_unknown_chunks++;
        }

        free(payload);
        chunks_read++;
    }

    fclose(f);
    return (chunks_read >= out->header.chunk_count) ? 0 : -1;

fail:
    fclose(f);
    prism_brain_free(out);
    return -1;
}

void prism_brain_free(PrismBrain *b) {
    if (!b) return;
    free(b->sub_blocks);
    free(b->sub_nodes);
    free(b->neo_hot);
    free(b->neo_genome);
    free(b->neo_pc);
    free(b->neo_vitality);
    free(b->pred_axons);
    free(b->neo_voxels);
    free(b->critic_w);
    free(b->wishes);
    free(b->dormant_voxels);
    memset(b, 0, sizeof(*b));
}
