#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "prism_engine.h"
#include "prism_subcortex.h"

/* ============================================================================
 * PRISM v8.5.1 CINEMATIC HDR 1080p RENDERER + FFMPEG VIDEO PIPE
 * Linear HDR RGB Buffer -> ACES Filmic Tonemapping -> Gamma 2.2 -> PNG / MP4
 * ============================================================================ */

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >>  8); p[3] = (uint8_t)(v);
}

static uint32_t png_crc32_chunk(const char type[4], const uint8_t *data, size_t len) {
    static uint32_t tbl[256];
    static int init = 0;
    if (!init) {
        for (uint32_t i = 0; i < 256u; ++i) {
            uint32_t c = i;
            for (int b = 0; b < 8; ++b) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            tbl[i] = c;
        }
        init = 1;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (int i = 0; i < 4; ++i) c = tbl[(c ^ (uint8_t)type[i]) & 0xFFu] ^ (c >> 8);
    for (size_t i = 0; i < len; ++i) c = tbl[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static uint32_t adler32_raw(const uint8_t *data, size_t len) {
    uint32_t s1 = 1u, s2 = 0u;
    for (size_t i = 0; i < len; ++i) {
        s1 += data[i]; if (s1 >= 65521u) s1 -= 65521u;
        s2 += s1;      if (s2 >= 65521u) s2 -= 65521u;
    }
    return (s2 << 16) | s1;
}

static void write_png_chunk(FILE *f, const char type[4], const uint8_t *data, uint32_t len) {
    uint8_t hdr[8], crcb[4];
    put_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    fwrite(hdr, 1, 8, f);
    if (len > 0u) fwrite(data, 1, len, f);
    put_be32(crcb, png_crc32_chunk(type, data, len));
    fwrite(crcb, 1, 4, f);
}

int prism_write_png_rgb24(const char *path, const uint32_t *rgba, uint32_t w, uint32_t h) {
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "[ERR] Cannot open %s\n", path); return 0; }
    size_t row_bytes = 1u + (size_t)w * 3u;
    size_t raw_len   = (size_t)h * row_bytes;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw) { fclose(f); return 0; }

    for (uint32_t y = 0; y < h; ++y) {
        uint8_t *row = raw + (size_t)y * row_bytes;
        row[0] = 0u;
        const uint32_t *src = rgba + (size_t)y * w;
        for (uint32_t x = 0; x < w; ++x) {
            uint32_t p = src[x];
            row[1u + x * 3u + 0u] = (uint8_t)(p & 0xFFu);
            row[1u + x * 3u + 1u] = (uint8_t)((p >> 8) & 0xFFu);
            row[1u + x * 3u + 2u] = (uint8_t)((p >> 16) & 0xFFu);
        }
    }

    size_t nblocks  = (raw_len + 65534u) / 65535u;
    size_t idat_len = 2u + raw_len + nblocks * 5u + 4u;
    uint8_t *idat = (uint8_t *)malloc(idat_len);
    if (!idat) { free(raw); fclose(f); return 0; }

    size_t p = 0u, off = 0u;
    idat[p++] = 0x78u; idat[p++] = 0x01u;
    while (off < raw_len) {
        size_t blk = raw_len - off;
        if (blk > 65535u) blk = 65535u;
        uint16_t blen = (uint16_t)blk;
        uint16_t nlen = (uint16_t)(~blen);
        idat[p++] = (off + blk == raw_len) ? 1u : 0u;
        idat[p++] = (uint8_t)(blen & 0xFFu); idat[p++] = (uint8_t)(blen >> 8);
        idat[p++] = (uint8_t)(nlen & 0xFFu); idat[p++] = (uint8_t)(nlen >> 8);
        memcpy(idat + p, raw + off, blk);
        p += blk; off += blk;
    }
    put_be32(idat + p, adler32_raw(raw, raw_len));
    p += 4u;

    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    uint8_t ihdr[13] = {0};
    put_be32(ihdr + 0, w); put_be32(ihdr + 4, h);
    ihdr[8] = 8u; ihdr[9] = 2u;
    write_png_chunk(f, "IHDR", ihdr, 13u);
    write_png_chunk(f, "IDAT", idat, (uint32_t)p);
    write_png_chunk(f, "IEND", NULL, 0u);

    free(idat); free(raw); fclose(f);
    return 1;
}

int prism_video_open(PrismVideoPipe *vp, const char *out_path, uint32_t w, uint32_t h, uint32_t fps) {
    memset(vp, 0, sizeof(*vp));
    if (!out_path || !out_path[0]) return 0;
    if (system("command -v ffmpeg >/dev/null 2>&1") != 0) {
        fprintf(stderr, "[VIDEO] ffmpeg not found — skipping video '%s'\n", out_path);
        return 0;
    }
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "ffmpeg -y -f rawvideo -pix_fmt rgb24 -s %ux%u -r %u -i - "
             "-c:v libx264 -preset fast -crf 18 -pix_fmt yuv420p \"%s\" 2>/dev/null",
             w, h, fps, out_path);
    vp->fp = popen(cmd, "w");
    if (!vp->fp) {
        fprintf(stderr, "[VIDEO] Failed to launch ffmpeg pipe for '%s'\n", out_path);
        return 0;
    }
    vp->rgb_tmp = (uint8_t *)malloc((size_t)w * (size_t)h * 3u);
    if (!vp->rgb_tmp) {
        pclose(vp->fp);
        vp->fp = NULL;
        return 0;
    }
    vp->width  = w;
    vp->height = h;
    return 1;
}

void prism_video_write_frame(PrismVideoPipe *vp, const uint32_t *rgba) {
    if (!vp || !vp->fp || !vp->rgb_tmp || !rgba) return;
    size_t n = (size_t)vp->width * (size_t)vp->height;
    uint8_t *dst = vp->rgb_tmp;
    for (size_t i = 0; i < n; ++i) {
        uint32_t p = rgba[i];
        dst[i * 3u + 0u] = (uint8_t)(p & 0xFFu);
        dst[i * 3u + 1u] = (uint8_t)((p >> 8) & 0xFFu);
        dst[i * 3u + 2u] = (uint8_t)((p >> 16) & 0xFFu);
    }
    if (fwrite(dst, 1, n * 3u, vp->fp) != n * 3u) {
        fprintf(stderr, "[VIDEO] ffmpeg pipe write error\n");
    }
}

void prism_video_close(PrismVideoPipe *vp) {
    if (!vp) return;
    if (vp->fp) { pclose(vp->fp); vp->fp = NULL; }
    if (vp->rgb_tmp) { free(vp->rgb_tmp); vp->rgb_tmp = NULL; }
}

/* ============================================================================
 * 1. HDR LINEAR BUFFER, ACES FILMIC TONEMAPPING & CINEMATIC PRIMITIVES
 * ============================================================================ */

static inline float clampf01(float v) { return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v); }

static inline float aces_tonemap(float x) {
    if (x < 0.0f) x = 0.0f;
    float num = x * (2.51f * x + 0.03f);
    float den = x * (2.43f * x + 0.59f) + 0.14f;
    return clampf01(num / fmaxf(den, 1e-6f));
}

static void hdr_init_vignette(float *hdr, int W, int H) {
    const float c_r = 0.035f, c_g = 0.067f, c_b = 0.133f; /* #091122 */
    const float e_r = 0.012f, e_g = 0.020f, e_b = 0.047f; /* #03050C */
    const float inv_hw = 1.0f / (0.5f * (float)W);
    const float inv_hh = 1.0f / (0.5f * (float)H);
    for (int y = 0; y < H; ++y) {
        float dy = ((float)y - 0.5f * (float)H) * inv_hh;
        for (int x = 0; x < W; ++x) {
            float dx = ((float)x - 0.5f * (float)W) * inv_hw;
            float r2 = dx * dx + dy * dy;
            float t = clampf01(r2 * 0.58f);
            size_t idx = ((size_t)y * (size_t)W + (size_t)x) * 3u;
            hdr[idx + 0u] = c_r + (e_r - c_r) * t;
            hdr[idx + 1u] = c_g + (e_g - c_g) * t;
            hdr[idx + 2u] = c_b + (e_b - c_b) * t;
        }
    }
}

static void hdr_to_rgba(const float *hdr, uint32_t *rgba, int W, int H) {
    static uint8_t lut_done = 0;
    static float   gamma_inv = 1.0f / 2.2f;
    (void)lut_done;
    size_t n = (size_t)W * (size_t)H;
    for (size_t i = 0; i < n; ++i) {
        float r = powf(aces_tonemap(hdr[i * 3u + 0u]), gamma_inv);
        float g = powf(aces_tonemap(hdr[i * 3u + 1u]), gamma_inv);
        float b = powf(aces_tonemap(hdr[i * 3u + 2u]), gamma_inv);
        uint32_t ur = (uint32_t)lroundf(r * 255.0f); if (ur > 255u) ur = 255u;
        uint32_t ug = (uint32_t)lroundf(g * 255.0f); if (ug > 255u) ug = 255u;
        uint32_t ub = (uint32_t)lroundf(b * 255.0f); if (ub > 255u) ub = 255u;
        rgba[i] = 0xFF000000u | (ub << 16) | (ug << 8) | ur;
    }
}

static inline void hdr_add_px(float *hdr, int W, int H, int x0, int y0, int x1, int y1,
                              int px, int py, float r, float g, float b, float w) {
    if (px < x0 || px >= x1 || py < y0 || py >= y1 || px < 0 || px >= W || py < 0 || py >= H) return;
    size_t idx = ((size_t)py * (size_t)W + (size_t)px) * 3u;
    hdr[idx + 0u] += r * w;
    hdr[idx + 1u] += g * w;
    hdr[idx + 2u] += b * w;
}

static inline void hdr_blend_px(float *hdr, int W, int H, int x0, int y0, int x1, int y1,
                                int px, int py, float r, float g, float b, float a) {
    if (px < x0 || px >= x1 || py < y0 || py >= y1 || px < 0 || px >= W || py < 0 || py >= H) return;
    size_t idx = ((size_t)py * (size_t)W + (size_t)px) * 3u;
    float inv = 1.0f - a;
    hdr[idx + 0u] = hdr[idx + 0u] * inv + r * a;
    hdr[idx + 1u] = hdr[idx + 1u] * inv + g * a;
    hdr[idx + 2u] = hdr[idx + 2u] * inv + b * a;
}

static void hdr_add_glow_dot(float *hdr, int W, int H, int x0, int y0, int x1, int y1,
                             float fx, float fy, float r_core, float r_bloom,
                             float cr, float cg, float cb, float intensity) {
    int cx = (int)lroundf(fx), cy = (int)lroundf(fy);
    int ir = (int)ceilf(r_bloom);
    float inv_sig = 1.0f / fmaxf(0.28f * r_bloom * r_bloom, 0.5f);
    for (int dy = -ir; dy <= ir; ++dy) {
        for (int dx = -ir; dx <= ir; ++dx) {
            float d2 = (float)(dx * dx + dy * dy);
            if (d2 > r_bloom * r_bloom) continue;
            int px = cx + dx, py = cy + dy;
            if (px < x0 || px >= x1 || py < y0 || py >= y1 || px < 0 || px >= W || py < 0 || py >= H) continue;
            float d = sqrtf(d2);
            if (d <= r_core) {
                float core_t = 1.0f - (d / fmaxf(r_core, 0.5f));
                float wr = cr + (1.0f - cr) * (0.55f * core_t);
                float wg = cg + (1.0f - cg) * (0.55f * core_t);
                float wb = cb + (1.0f - cb) * (0.55f * core_t);
                float k = intensity * (1.15f + 0.55f * core_t);
                size_t idx = ((size_t)py * (size_t)W + (size_t)px) * 3u;
                hdr[idx + 0u] += wr * k;
                hdr[idx + 1u] += wg * k;
                hdr[idx + 2u] += wb * k;
            } else {
                float bl = expf(-d2 * inv_sig) * 0.42f * intensity;
                size_t idx = ((size_t)py * (size_t)W + (size_t)px) * 3u;
                hdr[idx + 0u] += cr * bl;
                hdr[idx + 1u] += cg * bl;
                hdr[idx + 2u] += cb * bl;
            }
        }
    }
}

static void hdr_add_glow_line(float *hdr, int W, int H, int x0, int y0, int x1, int y1,
                              float ax, float ay, float bx, float by, float width,
                              float cr, float cg, float cb, float alpha) {
    float dx = bx - ax, dy = by - ay;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 0.25f) return;
    int steps = (int)ceilf(len * 1.2f);
    if (steps < 1) steps = 1;
    int ir = (int)ceilf(width);
    float inv_sig = 1.0f / fmaxf(0.45f * width * width, 0.4f);
    for (int s = 0; s <= steps; ++s) {
        float t = (float)s / (float)steps;
        int px0 = (int)lroundf(ax + dx * t);
        int py0 = (int)lroundf(ay + dy * t);
        for (int oy = -ir; oy <= ir; ++oy) {
            for (int ox = -ir; ox <= ir; ++ox) {
                float d2 = (float)(ox * ox + oy * oy);
                if (d2 > width * width) continue;
                float w = alpha * expf(-d2 * inv_sig);
                hdr_add_px(hdr, W, H, x0, y0, x1, y1, px0 + ox, py0 + oy, cr, cg, cb, w);
            }
        }
    }
}

static void hdr_add_bezier_fiber(float *hdr, int W, int H, int x0, int y0, int x1, int y1,
                                 float ax, float ay, float cx, float cy, float bx, float by,
                                 int steps, float cr, float cg, float cb, float alpha) {
    if (steps < 4) steps = 4;
    float px_prev = ax, py_prev = ay;
    for (int s = 1; s <= steps; ++s) {
        float t  = (float)s / (float)steps;
        float it = 1.0f - t;
        float fx = it * it * ax + 2.0f * it * t * cx + t * t * bx;
        float fy = it * it * ay + 2.0f * it * t * cy + t * t * by;
        hdr_add_glow_line(hdr, W, H, x0, y0, x1, y1, px_prev, py_prev, fx, fy, 1.4f, cr, cg, cb, alpha);
        px_prev = fx;
        py_prev = fy;
    }
}

static void hdr_draw_iso_cube(float *hdr, int W, int H, int x0, int y0, int x1, int y1,
                              int sx, int sy, int hw, int hh,
                              float r, float g, float b, float alpha) {
    /* Top diamond: (sx, sy-hh*2), (sx+hw, sy-hh), (sx, sy), (sx-hw, sy-hh) */
    for (int dy = -hh * 2; dy <= 0; ++dy) {
        int span = (dy <= -hh) ? ((dy + 2 * hh) * hw / (hh ? hh : 1)) : ((-dy) * hw / (hh ? hh : 1));
        for (int dx = -span; dx <= span; ++dx) {
            int edge = (abs(dx) == span || dy == -hh * 2 || dy == 0);
            float mul = edge ? 1.40f : 1.25f;
            hdr_blend_px(hdr, W, H, x0, y0, x1, y1, sx + dx, sy + dy, r * mul, g * mul, b * mul, alpha);
        }
    }
    /* Left & Right vertical faces: y in [0..hh*2] skewed by dy_skew */
    for (int dx = -hw; dx <= hw; ++dx) {
        int skew = (hw - abs(dx)) * hh / (hw ? hw : 1);
        float fmul = (dx <= 0) ? 0.85f : 0.55f;
        for (int y = 0; y <= hh * 2; ++y) {
            int py = sy + skew + y;
            int edge = (abs(dx) == hw || dx == 0 || y == hh * 2);
            float mul = edge ? (fmul * 1.25f) : fmul;
            hdr_blend_px(hdr, W, H, x0, y0, x1, y1, sx + dx, py, r * mul, g * mul, b * mul, alpha);
        }
    }
}

static void hdr_fill_rect(float *hdr, int W, int H, int x0, int y0, int x1, int y1,
                          float r, float g, float b, float alpha) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            hdr_blend_px(hdr, W, H, 0, 0, W, H, x, y, r, g, b, alpha);
        }
    }
}

/* Minimal built-in 5x7 bitmap font (A-Z, 0-9, ., :, /, -, %, +, space) */
static void glyph_5x7(char ch, uint8_t rows[7]) {
    memset(rows, 0, 7);
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    switch (ch) {
        case 'A': { uint8_t g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(rows,g,7); } break;
        case 'B': { uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; memcpy(rows,g,7); } break;
        case 'C': { uint8_t g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; memcpy(rows,g,7); } break;
        case 'D': { uint8_t g[7]={0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; memcpy(rows,g,7); } break;
        case 'E': { uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; memcpy(rows,g,7); } break;
        case 'F': { uint8_t g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; memcpy(rows,g,7); } break;
        case 'G': { uint8_t g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; memcpy(rows,g,7); } break;
        case 'H': { uint8_t g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; memcpy(rows,g,7); } break;
        case 'I': { uint8_t g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; memcpy(rows,g,7); } break;
        case 'J': { uint8_t g[7]={0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; memcpy(rows,g,7); } break;
        case 'K': { uint8_t g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; memcpy(rows,g,7); } break;
        case 'L': { uint8_t g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; memcpy(rows,g,7); } break;
        case 'M': { uint8_t g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; memcpy(rows,g,7); } break;
        case 'N': { uint8_t g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; memcpy(rows,g,7); } break;
        case 'O': { uint8_t g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(rows,g,7); } break;
        case 'P': { uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; memcpy(rows,g,7); } break;
        case 'Q': { uint8_t g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; memcpy(rows,g,7); } break;
        case 'R': { uint8_t g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; memcpy(rows,g,7); } break;
        case 'S': { uint8_t g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; memcpy(rows,g,7); } break;
        case 'T': { uint8_t g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; memcpy(rows,g,7); } break;
        case 'U': { uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; memcpy(rows,g,7); } break;
        case 'V': { uint8_t g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; memcpy(rows,g,7); } break;
        case 'W': { uint8_t g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; memcpy(rows,g,7); } break;
        case 'X': { uint8_t g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; memcpy(rows,g,7); } break;
        case 'Y': { uint8_t g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; memcpy(rows,g,7); } break;
        case 'Z': { uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; memcpy(rows,g,7); } break;
        case '0': { uint8_t g[7]={0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; memcpy(rows,g,7); } break;
        case '1': { uint8_t g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; memcpy(rows,g,7); } break;
        case '2': { uint8_t g[7]={0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}; memcpy(rows,g,7); } break;
        case '3': { uint8_t g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; memcpy(rows,g,7); } break;
        case '4': { uint8_t g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; memcpy(rows,g,7); } break;
        case '5': { uint8_t g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; memcpy(rows,g,7); } break;
        case '6': { uint8_t g[7]={0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; memcpy(rows,g,7); } break;
        case '7': { uint8_t g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; memcpy(rows,g,7); } break;
        case '8': { uint8_t g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; memcpy(rows,g,7); } break;
        case '9': { uint8_t g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; memcpy(rows,g,7); } break;
        case '.': { uint8_t g[7]={0x00,0x00,0x00,0x00,0x00,0x06,0x06}; memcpy(rows,g,7); } break;
        case ':': { uint8_t g[7]={0x00,0x06,0x06,0x00,0x06,0x06,0x00}; memcpy(rows,g,7); } break;
        case '/': { uint8_t g[7]={0x01,0x01,0x02,0x04,0x08,0x10,0x10}; memcpy(rows,g,7); } break;
        case '-': { uint8_t g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; memcpy(rows,g,7); } break;
        case '%': { uint8_t g[7]={0x18,0x19,0x02,0x04,0x08,0x13,0x03}; memcpy(rows,g,7); } break;
        case '+': { uint8_t g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; memcpy(rows,g,7); } break;
        default: break;
    }
}

static void hdr_draw_text(float *hdr, int W, int H, int x, int y, int scale,
                          float r, float g, float b, float alpha, const char *txt) {
    if (!txt) return;
    int cx = x;
    for (const char *p = txt; *p; ++p) {
        uint8_t rows[7];
        glyph_5x7(*p, rows);
        for (int ry = 0; ry < 7; ++ry) {
            for (int rx = 0; rx < 5; ++rx) {
                if (rows[ry] & (1u << (4 - rx))) {
                    for (int sy = 0; sy < scale; ++sy) {
                        for (int sx = 0; sx < scale; ++sx) {
                            hdr_blend_px(hdr, W, H, 0, 0, W, H,
                                         cx + rx * scale + sx, y + ry * scale + sy,
                                         r, g, b, alpha);
                        }
                    }
                }
            }
        }
        cx += 6 * scale;
    }
}

/* ============================================================================
 * 2. LEGACY MAZE3D ARENA RENDERER (with HDR + ACES)
 * ============================================================================ */

static void proj_3d_iso_arena(float x, float y, float z, int *sx, int *sy) {
    float rx = x * 0.78f - y * 0.62f;
    float ry = x * 0.62f + y * 0.78f;
    float px = rx * 34.0f;
    float py = ry * 14.5f + z * 34.0f;
    *sx = 1500 + (int)lroundf(px);
    *sy = 540  - (int)lroundf(py);
}

void prism_render_arena_3d_png(const char *path, const float *traj, uint32_t count) {
    const int W = 1920, H = 1080;
    float    *hdr = (float *)malloc((size_t)W * (size_t)H * 3u * sizeof(float));
    uint32_t *fb  = (uint32_t *)malloc((size_t)W * (size_t)H * sizeof(uint32_t));
    if (!hdr || !fb) { free(hdr); free(fb); return; }

    hdr_init_vignette(hdr, W, H);
    hdr_fill_rect(hdr, W, H, 1080, 0, 1082, H, 0.18f, 0.28f, 0.48f, 0.7f);

    static const float ep_rgb[4][3] = {
        { 0.15f, 0.85f, 1.00f },
        { 0.25f, 1.00f, 0.45f },
        { 1.00f, 0.60f, 0.22f },
        { 0.92f, 0.28f, 1.00f }
    };
    for (uint32_t ep = 0u; ep < 4u; ++ep) {
        int prev_x = -1, prev_y = -1, prev_ix = -1, prev_iy = -1;
        for (uint32_t i = 0u; i < count; ++i) {
            uint32_t code = (uint32_t)(traj[i * 4u + 3u] + 0.5f);
            if ((code & 3u) != ep) continue;
            uint32_t ev = code & 48u;
            float wx = traj[i * 4u + 0u], wy = traj[i * 4u + 1u], wz = traj[i * 4u + 2u];
            int sx = (int)lroundf((wx / 10.8f * 0.5f + 0.5f) * 1079.0f);
            int sy = 1079 - (int)lroundf((wy / 10.8f * 0.5f + 0.5f) * 1079.0f);
            if (prev_x >= 0) {
                hdr_add_glow_line(hdr, W, H, 0, 0, 1080, 1080,
                                  (float)prev_x, (float)prev_y, (float)sx, (float)sy, 2.2f,
                                  ep_rgb[ep][0], ep_rgb[ep][1], ep_rgb[ep][2], 0.55f);
            }
            int ix, iy; proj_3d_iso_arena(wx, wy, wz, &ix, &iy);
            if (prev_ix >= 0) {
                hdr_add_glow_line(hdr, W, H, 1082, 0, 1920, 1080,
                                  (float)prev_ix, (float)prev_iy, (float)ix, (float)iy, 2.2f,
                                  ep_rgb[ep][0], ep_rgb[ep][1], ep_rgb[ep][2], 0.55f);
            }
            if (ev == 16u) {
                hdr_add_glow_dot(hdr, W, H, 0, 0, 1080, 1080, (float)sx, (float)sy, 4.0f, 12.0f, 0.15f, 0.95f, 1.0f, 1.4f);
                hdr_add_glow_dot(hdr, W, H, 1082, 0, 1920, 1080, (float)ix, (float)iy, 4.0f, 12.0f, 0.15f, 0.95f, 1.0f, 1.4f);
            } else if (ev >= 32u) {
                hdr_add_glow_dot(hdr, W, H, 0, 0, 1080, 1080, (float)sx, (float)sy, 3.5f, 10.0f, 1.0f, 0.22f, 0.22f, 1.3f);
                hdr_add_glow_dot(hdr, W, H, 1082, 0, 1920, 1080, (float)ix, (float)iy, 3.5f, 10.0f, 1.0f, 0.22f, 0.22f, 1.3f);
            }
            prev_x = sx; prev_y = sy; prev_ix = ix; prev_iy = iy;
        }
    }
    hdr_draw_text(hdr, W, H, 28, 24, 2, 0.72f, 0.88f, 1.0f, 0.85f, "PRISM V8.5.1 // MAZE3D 6-DOF FLIGHT");
    hdr_to_rgba(hdr, fb, W, H);
    prism_write_png_rgb24(path, fb, (uint32_t)W, (uint32_t)H);
    free(hdr); free(fb);
}

/* ============================================================================
 * 3. PROCEDURAL CAVERN RENDERER (HDR + DYNAMIC LIGHT + ISO CUBES + BEZIER)
 * ============================================================================ */

static void cavern_mat_rgb(uint8_t mat, float *r, float *g, float *b, int *glow_type) {
    /* glow_type: 0=solid, 1=hearth/magma(amber), 2=quartz/relic(cyan), 3=moss/food(emerald), 4=stalker(crimson), 5=water */
    *glow_type = 0;
    if (mat == 0u) { *r = 0.055f; *g = 0.082f; *b = 0.145f; return; }
    if (mat == 75u) { *glow_type = 4; *r = 0.95f; *g = 0.14f; *b = 0.26f; return; }
    if (mat == 5u || mat == 51u || mat == 101u || mat == 113u || mat == 120u) {
        *glow_type = 2; *r = 0.12f; *g = 0.94f; *b = 1.00f; return;
    }
    if (mat == 32u || mat == 39u || mat == 65u || mat == 93u) {
        *glow_type = 1; *r = 1.00f; *g = 0.54f; *b = 0.12f; return;
    }
    if (mat == 21u || mat == 81u || mat == 82u) {
        *glow_type = 5; *r = 0.16f; *g = 0.50f; *b = 0.95f; return;
    }
    if ((mat >= 11u && mat <= 14u) || mat == 33u || mat == 34u || mat == 100u) {
        *glow_type = 3; *r = 0.14f; *g = 0.80f; *b = 0.46f; return;
    }
    if (mat >= 61u) {
        float t = (float)((mat - 61u) % 16u) * 0.015f;
        *r = 0.58f + t; *g = 0.34f + t * 0.5f; *b = 0.20f; /* v2 warm copper/bronze */
        return;
    }
    float s = 0.22f + (float)(mat % 24u) * 0.006f;
    *r = s; *g = s + 0.025f; *b = s + 0.065f; /* v1 cool slate */
}

static uint8_t cavern_sample_mat(const CavernPool *pool, int wx, int wy, int wz) {
    if (!pool) return 0u;
    int32_t bx = (wx >= 0) ? (wx / 8) : ((wx - 7) / 8);
    int32_t by = (wy >= 0) ? (wy / 8) : ((wy - 7) / 8);
    int32_t bz = (wz >= 0) ? (wz / 8) : ((wz - 7) / 8);
    int32_t bi = cavern_lookup_brick_cpu(pool, bx, by, bz);
    if (bi < 0 || (uint32_t)bi >= pool->brick_count) return 255u; /* Fog-of-War */
    int lx = wx - bx * 8, ly = wy - by * 8, lz = wz - bz * 8;
    return pool->bricks[bi].vox[(lz * 8 + ly) * 8 + lx].mat_id;
}

typedef struct {
    int   type; /* 0=iso_cube, 1=glow_dot */
    float depth;
    int   sx, sy, hw, hh;
    float r, g, b, a;
    float r_core, r_bloom;
} CavernDrawItem;

static int cmp_cavern_item(const void *a, const void *b) {
    float da = ((const CavernDrawItem *)a)->depth;
    float db = ((const CavernDrawItem *)b)->depth;
    return (da < db) ? -1 : ((da > db) ? 1 : 0);
}

void prism_render_cavern_frame(uint32_t *fb, const EcoWorldState *w,
                               const CavernPool *pool, const float agent_pos[16][3],
                               float night_phase, uint32_t step, uint32_t day_num) {
    const int W = 1920, H = 1080;
    float *hdr = (float *)malloc((size_t)W * (size_t)H * 3u * sizeof(float));
    if (!hdr) return;
    hdr_init_vignette(hdr, W, H);
    hdr_fill_rect(hdr, W, H, 1080, 0, 1082, H, 0.14f, 0.24f, 0.42f, 0.8f);

    /* Static 24-point trail ring buffer for agents */
    static float    trails[16][24][3];
    static uint32_t trail_len[16] = {0};
    static uint32_t trail_ptr[16] = {0};
    if (step == 0u) {
        memset(trail_len, 0, sizeof(trail_len));
        memset(trail_ptr, 0, sizeof(trail_ptr));
    }
    if (w && agent_pos) {
        for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
            if (!w->agents[i].alive) continue;
            uint32_t p = trail_ptr[i];
            trails[i][p][0] = agent_pos[i][0];
            trails[i][p][1] = agent_pos[i][1];
            trails[i][p][2] = agent_pos[i][2];
            trail_ptr[i] = (p + 1u) % 24u;
            if (trail_len[i] < 24u) trail_len[i]++;
        }
    }

    /* 1. LEFT PANEL: Auto-centered 2D Cavern Slice (z=0) with Dynamic Lighting & Bevels */
    int min_wx = -16, max_wx = 15, min_wy = -12, max_wy = 11;
    if (pool && pool->brick_count > 0u) {
        int found = 0;
        for (uint32_t bi = 0u; bi < pool->brick_count; ++bi) {
            if (!(pool->bricks[bi].flags & 1u) || pool->bricks[bi].bz != 0) continue;
            int x0 = pool->bricks[bi].bx * 8, x1 = x0 + 7;
            int y0 = pool->bricks[bi].by * 8, y1 = y0 + 7;
            if (!found) { min_wx = x0; max_wx = x1; min_wy = y0; max_wy = y1; found = 1; }
            else {
                if (x0 < min_wx) min_wx = x0;
                if (x1 > max_wx) max_wx = x1;
                if (y0 < min_wy) min_wy = y0;
                if (y1 > max_wy) max_wy = y1;
            }
        }
    }
    min_wx -= 2; max_wx += 2; min_wy -= 2; max_wy += 2;
    int span_x = max_wx - min_wx + 1;
    int span_y = max_wy - min_wy + 1;
    int cell = 1040 / ((span_x > span_y) ? span_x : span_y);
    if (cell < 8) cell = 8; else if (cell > 34) cell = 34;
    int ox = (1080 - span_x * cell) / 2;
    int oy = (1080 - span_y * cell) / 2;

    /* Collect up to 64 point lights in z=0 slice for fast 4-tile radial lighting */
    typedef struct { float x, y, r, g, b, rad; } SliceLight;
    SliceLight lights[64];
    int n_lights = 0;
    for (int wy = min_wy; wy <= max_wy; ++wy) {
        for (int wx = min_wx; wx <= max_wx; ++wx) {
            uint8_t mat = cavern_sample_mat(pool, wx, wy, 0);
            if (mat == 255u) continue;
            float lr, lg, lb; int gt;
            cavern_mat_rgb(mat, &lr, &lg, &lb, &gt);
            if (gt >= 1 && gt <= 3 && n_lights < 64) {
                float rad = (gt == 1) ? 4.4f : 2.8f;
                lights[n_lights++] = (SliceLight){ (float)wx, (float)wy, lr, lg, lb, rad };
            }
        }
    }

    float amb_r = 1.0f - 0.58f * night_phase;
    float amb_g = 1.0f - 0.52f * night_phase;
    float amb_b = 1.0f - 0.18f * night_phase; /* Night shifts rock to deep cold blue */

    for (int wy = min_wy; wy <= max_wy; ++wy) {
        for (int wx = min_wx; wx <= max_wx; ++wx) {
            uint8_t mat = cavern_sample_mat(pool, wx, wy, 0);
            int px0 = ox + (wx - min_wx) * cell;
            int py0 = oy + (max_wy - wy) * cell;

            if (mat == 255u) {
                /* Soft Fog-of-War gradient near discovered border */
                int near_open = (cavern_sample_mat(pool, wx + 1, wy, 0) != 255u)
                             || (cavern_sample_mat(pool, wx - 1, wy, 0) != 255u)
                             || (cavern_sample_mat(pool, wx, wy + 1, 0) != 255u)
                             || (cavern_sample_mat(pool, wx, wy - 1, 0) != 255u);
                if (near_open) {
                    hdr_fill_rect(hdr, W, H, px0, py0, px0 + cell, py0 + cell, 0.032f, 0.056f, 0.115f, 0.85f);
                }
                continue;
            }

            float r, g, b; int gt;
            cavern_mat_rgb(mat, &r, &g, &b, &gt);

            /* Sub-layer z=-1 visibility inside dug empty tunnels */
            if (mat == 0u) {
                uint8_t sub_m = cavern_sample_mat(pool, wx, wy, -1);
                if (sub_m != 255u && sub_m != 0u) {
                    float sr, sg, sb; int sgt;
                    cavern_mat_rgb(sub_m, &sr, &sg, &sb, &sgt);
                    r = r * 0.72f + sr * 0.28f;
                    g = g * 0.72f + sg * 0.28f;
                    b = b * 0.72f + sb * 0.28f;
                }
            }

            /* Dynamic radial light accumulation */
            float lr = amb_r, lg = amb_g, lb = amb_b;
            for (int li = 0; li < n_lights; ++li) {
                float dx = (float)wx - lights[li].x;
                float dy = (float)wy - lights[li].y;
                float d2 = dx * dx + dy * dy;
                float rad2 = lights[li].rad * lights[li].rad;
                if (d2 < rad2) {
                    float f = (1.0f - d2 / rad2);
                    f *= f * 1.45f;
                    lr += lights[li].r * f;
                    lg += lights[li].g * f;
                    lb += lights[li].b * f;
                }
            }

            float cr = r * lr, cg = g * lg, cb = b * lb;
            if (gt == 1 || gt == 2 || gt == 4) { cr = r * 1.35f; cg = g * 1.35f; cb = b * 1.35f; }
            hdr_fill_rect(hdr, W, H, px0, py0, px0 + cell - 1, py0 + cell - 1, cr, cg, cb, 0.96f);

            /* Subtle bevel highlight on solid blocks */
            if (mat != 0u && cell >= 10) {
                hdr_fill_rect(hdr, W, H, px0, py0, px0 + cell - 1, py0 + 2, cr * 1.35f, cg * 1.35f, cb * 1.35f, 0.85f);
                hdr_fill_rect(hdr, W, H, px0, py0, px0 + 2, py0 + cell - 1, cr * 1.20f, cg * 1.20f, cb * 1.20f, 0.85f);
            }
            if (gt >= 1 && gt <= 4) {
                hdr_add_glow_dot(hdr, W, H, 0, 0, 1080, 1080,
                                 (float)px0 + 0.5f * cell, (float)py0 + 0.5f * cell,
                                 0.22f * cell, 0.85f * cell, r, g, b, (gt == 1) ? 1.5f : 1.0f);
            }
        }
    }

    /* Agent 24-step fading trails & luminous cores on 2D slice */
    if (w && agent_pos) {
        for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
            if (!w->agents[i].alive) continue;
            float ar, ag, ab;
            if (w->agents[i].mode_state > 0u) { ar = 0.52f; ag = 0.38f; ab = 0.95f; }
            else if (w->agents[i].bio_sex == 0u) { ar = 1.00f; ag = 0.22f; ab = 0.66f; } /* #FF38A8 */
            else { ar = 0.00f; ag = 0.94f; ab = 1.00f; } /* #00F0FF */

            uint32_t cnt = trail_len[i];
            if (cnt > 1u) {
                uint32_t oldest = (trail_ptr[i] + 24u - cnt) % 24u;
                for (uint32_t k = 1u; k < cnt; ++k) {
                    uint32_t p0 = (oldest + k - 1u) % 24u;
                    uint32_t p1 = (oldest + k) % 24u;
                    float sx0 = (float)ox + (trails[i][p0][0] - (float)min_wx + 0.5f) * (float)cell;
                    float sy0 = (float)oy + ((float)max_wy - trails[i][p0][1] + 0.5f) * (float)cell;
                    float sx1 = (float)ox + (trails[i][p1][0] - (float)min_wx + 0.5f) * (float)cell;
                    float sy1 = (float)oy + ((float)max_wy - trails[i][p1][1] + 0.5f) * (float)cell;
                    float fade = (float)k / (float)cnt;
                    hdr_add_glow_line(hdr, W, H, 0, 0, 1080, 1080, sx0, sy0, sx1, sy1, 1.8f, ar, ag, ab, fade * 0.45f);
                }
            }
            float ax = (float)ox + (agent_pos[i][0] - (float)min_wx + 0.5f) * (float)cell;
            float ay = (float)oy + ((float)max_wy - agent_pos[i][1] + 0.5f) * (float)cell;
            hdr_add_glow_dot(hdr, W, H, 0, 0, 1080, 1080, ax, ay, 5.0f, 16.0f, ar, ag, ab, 1.8f);
        }
    }

    /* 2. RIGHT PANEL: Hollow Volumetric 3D Isometric Cavern (Crust + Veins + Social Bezier) */
    float iso_cx = 0.5f * (float)(min_wx + max_wx);
    float iso_cy = 0.5f * (float)(min_wy + max_wy);
    float iso_scale = 520.0f / fmaxf((float)((span_x > span_y) ? span_x : span_y), 16.0f);
    int hw = (int)fmaxf(lroundf(iso_scale * 0.48f), 3);
    int hh = (int)fmaxf(lroundf(iso_scale * 0.25f), 2);

    uint32_t max_items = 32768u;
    CavernDrawItem *items = (CavernDrawItem *)malloc((size_t)max_items * sizeof(CavernDrawItem));
    uint32_t icnt = 0u;

    if (items && pool) {
        for (uint32_t bi = 0u; bi < pool->brick_count && icnt < max_items; ++bi) {
            const CavernBrick *br = &pool->bricks[bi];
            if (!(br->flags & 1u)) continue;
            for (int lz = 0; lz < 8; lz += 2) {
                for (int ly = 0; ly < 8; ly += 2) {
                    for (int lx = 0; lx < 8; lx += 2) {
                        uint8_t mat = br->vox[(lz * 8 + ly) * 8 + lx].mat_id;
                        if (mat == 0u) continue;
                        int wx = br->bx * 8 + lx, wy = br->by * 8 + ly, wz = br->bz * 8 + lz;
                        float r, g, b; int gt;
                        cavern_mat_rgb(mat, &r, &g, &b, &gt);

                        int exposed = (gt >= 1)
                                   || (cavern_sample_mat(pool, wx + 1, wy, wz) == 0u)
                                   || (cavern_sample_mat(pool, wx - 1, wy, wz) == 0u)
                                   || (cavern_sample_mat(pool, wx, wy + 1, wz) == 0u)
                                   || (cavern_sample_mat(pool, wx, wy - 1, wz) == 0u)
                                   || (cavern_sample_mat(pool, wx, wy, wz + 1) == 0u);
                        if (!exposed) continue;

                        float dx = (float)wx - iso_cx, dy = (float)wy - iso_cy, dz = (float)wz;
                        int sx = 1500 + (int)lroundf((dx - dy) * iso_scale * 0.55f);
                        int sy = 480  + (int)lroundf((dx + dy) * iso_scale * 0.28f - dz * iso_scale * 0.50f);
                        if (sx < 1082 || sx >= 1918 || sy < 20 || sy >= 960) continue;

                        float depth = dx + dy - dz * 0.8f;
                        float alpha = ((gt >= 1) ? 0.88f : 0.34f) * 0.55f;
                        r *= 0.55f; g *= 0.55f; b *= 0.55f;
                        if (gt == 0) { r *= amb_r; g *= amb_g; b *= amb_b; }
                        if (icnt < max_items) {
                            items[icnt++] = (CavernDrawItem){
                                .type = 0, .depth = depth, .sx = sx, .sy = sy, .hw = hw, .hh = hh,
                                .r = r, .g = g, .b = b, .a = alpha, .r_core = 0.0f, .r_bloom = 0.0f
                            };
                        }
                        if (gt >= 1 && gt <= 4 && icnt < max_items) {
                            items[icnt++] = (CavernDrawItem){
                                .type = 1, .depth = depth + 0.05f, .sx = sx, .sy = sy, .hw = hw, .hh = hh,
                                .r = r, .g = g, .b = b, .a = 1.25f * 0.55f, .r_core = 2.5f, .r_bloom = 9.0f
                            };
                        }
                    }
                }
            }
        }
        qsort(items, icnt, sizeof(CavernDrawItem), cmp_cavern_item);
        for (uint32_t i = 0u; i < icnt; ++i) {
            if (items[i].type == 0) {
                hdr_draw_iso_cube(hdr, W, H, 1082, 0, 1920, 975,
                                  items[i].sx, items[i].sy, items[i].hw, items[i].hh,
                                  items[i].r, items[i].g, items[i].b, items[i].a);
            } else {
                hdr_add_glow_dot(hdr, W, H, 1082, 0, 1920, 975,
                                 (float)items[i].sx, (float)items[i].sy,
                                 items[i].r_core, items[i].r_bloom,
                                 items[i].r, items[i].g, items[i].b, items[i].a);
            }
        }
    }
    free(items);

    /* Social Bezier curves + Agents with vertical floor projection lines in 3D view */
    if (w && agent_pos) {
        for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
            if (!w->agents[i].alive) continue;
            float dx0 = agent_pos[i][0] - iso_cx, dy0 = agent_pos[i][1] - iso_cy, dz0 = agent_pos[i][2];
            float sx0 = 1500.0f + (dx0 - dy0) * iso_scale * 0.55f;
            float sy0 = 480.0f  + (dx0 + dy0) * iso_scale * 0.28f - dz0 * iso_scale * 0.50f;
            for (uint32_t j = i + 1u; j < PRISM_ECO_AGENTS; ++j) {
                if (!w->agents[j].alive) continue;
                float bnd = w->social.bond[i * PRISM_ECO_AGENTS + j];
                if (bnd <= 0.15f) continue;
                float dx1 = agent_pos[j][0] - iso_cx, dy1 = agent_pos[j][1] - iso_cy, dz1 = agent_pos[j][2];
                float sx1 = 1500.0f + (dx1 - dy1) * iso_scale * 0.55f;
                float sy1 = 480.0f  + (dx1 + dy1) * iso_scale * 0.28f - dz1 * iso_scale * 0.50f;
                float cx  = 0.5f * (sx0 + sx1);
                float cy  = 0.5f * (sy0 + sy1) - 42.0f - 28.0f * bnd;
                int is_kin = (w->social.kin_r[i * PRISM_ECO_AGENTS + j] >= 0.5f);
                float cr = is_kin ? 1.00f : 0.00f;
                float cg = is_kin ? 0.82f : 0.96f;
                float cb = is_kin ? 0.40f : 0.83f;
                hdr_add_bezier_fiber(hdr, W, H, 1082, 0, 1920, 975,
                                     sx0, sy0, cx, cy, sx1, sy1, 24, cr, cg, cb, 0.25f + 0.55f * bnd);
            }
        }
        for (uint32_t i = 0u; i < PRISM_ECO_AGENTS; ++i) {
            if (!w->agents[i].alive) continue;
            float dx = agent_pos[i][0] - iso_cx, dy = agent_pos[i][1] - iso_cy, dz = agent_pos[i][2];
            float sx = 1500.0f + (dx - dy) * iso_scale * 0.55f;
            float sy = 480.0f  + (dx + dy) * iso_scale * 0.28f - dz * iso_scale * 0.50f;
            float sy_floor = 480.0f + (dx + dy) * iso_scale * 0.28f;
            float ar = (w->agents[i].mode_state > 0u) ? 0.52f : ((w->agents[i].bio_sex == 0u) ? 1.00f : 0.00f);
            float ag = (w->agents[i].mode_state > 0u) ? 0.38f : ((w->agents[i].bio_sex == 0u) ? 0.22f : 0.94f);
            float ab = (w->agents[i].mode_state > 0u) ? 0.95f : ((w->agents[i].bio_sex == 0u) ? 0.66f : 1.00f);
            hdr_add_glow_line(hdr, W, H, 1082, 0, 1920, 975, sx, sy, sx, sy_floor, 1.2f, ar, ag, ab, 0.35f);
            hdr_add_glow_dot(hdr, W, H, 1082, 0, 1920, 975, sx, sy, 4.5f, 15.0f, ar, ag, ab, 1.85f);
        }
    }

    /* 3. BOTTOM-RIGHT CLEAN HUD WITH BITMAP LABELS */
    uint32_t v1_cnt = 0u, v2_cnt = 0u, asp_cnt = 0u;
    if (pool) {
        for (uint32_t bi = 0u; bi < pool->brick_count; ++bi) {
            if (pool->bricks[bi].gen_version >= 2u) v2_cnt++;
            else v1_cnt++;
        }
        const uint32_t *dmask = w ? w->discovered_mask : pool->discovered_mask;
        for (uint32_t id = 1u; id <= 120u; ++id) {
            if (dmask[id >> 5u] & (1u << (id & 31u))) asp_cnt++;
        }
    }
    char hud1[64], hud2[64], hud3[64];
    snprintf(hud1, sizeof(hud1), "DAY %u // %s", day_num, (night_phase > 0.55f) ? "NIGHT" : "DAY");
    snprintf(hud2, sizeof(hud2), "BRICKS V1:%u V2:%u", v1_cnt, v2_cnt);
    snprintf(hud3, sizeof(hud3), "ASPECTS %u/120", asp_cnt);

    hdr_fill_rect(hdr, W, H, 1100, 978, 1900, 1068, 0.03f, 0.05f, 0.10f, 0.82f);
    hdr_draw_text(hdr, W, H, 1116, 988, 2, 0.85f, 0.92f, 1.0f, 0.9f, hud1);
    hdr_draw_text(hdr, W, H, 1410, 988, 2, 0.45f, 0.88f, 1.0f, 0.9f, hud2);
    hdr_draw_text(hdr, W, H, 1690, 988, 2, 0.98f, 0.82f, 0.35f, 0.9f, hud3);

    const int bx0 = 1116, bx1 = 1884, bw = bx1 - bx0;
    hdr_fill_rect(hdr, W, H, bx0, 1014, bx1, 1028, 0.08f, 0.12f, 0.20f, 0.95f);
    int dn_w = (int)lroundf((1.0f - night_phase) * (float)bw);
    float dnr = (night_phase > 0.55f) ? 0.38f : 1.00f;
    float dng = (night_phase > 0.55f) ? 0.45f : 0.72f;
    float dnb = (night_phase > 0.55f) ? 0.92f : 0.20f;
    hdr_fill_rect(hdr, W, H, bx0, 1014, bx0 + dn_w, 1028, dnr, dng, dnb, 0.95f);

    hdr_fill_rect(hdr, W, H, bx0, 1038, bx1, 1052, 0.08f, 0.12f, 0.20f, 0.95f);
    if (pool) {
        float frac = (float)pool->brick_count / (float)CAVERN_MAX_BRICKS;
        if (frac > 1.0f) frac = 1.0f;
        int ch_w = (int)lroundf(frac * (float)bw);
        if (ch_w < 6 && pool->brick_count > 0u) ch_w = 6;
        hdr_fill_rect(hdr, W, H, bx0, 1038, bx0 + ch_w, 1052, 0.16f, 0.90f, 0.96f, 0.95f);
    }

    hdr_draw_text(hdr, W, H, 24, 20, 2, 0.72f, 0.90f, 1.0f, 0.88f, "PRISM V8.5.1 // CAVERN GENESIS");
    hdr_to_rgba(hdr, fb, W, H);
    free(hdr);
}

/* ============================================================================
 * 4. CINEMATIC 3D BRAIN TURNTABLE (AUTO-ZOOM + CSR/AXON BEZIER FIBERS + DNA)
 * ============================================================================ */

typedef struct {
    float x, y, z;
    float sx, sy, depth;
    float r, g, b;
    float rad;
    int   is_motor;
} BrainNode;

typedef struct {
    float sx, sy, depth, r, g, b, rad;
    int   is_motor;
} BrainDrawPt;

static int cmp_brain_draw_pt(const void *a, const void *b) {
    float da = ((const BrainDrawPt *)a)->depth;
    float db = ((const BrainDrawPt *)b)->depth;
    return (db > da) ? 1 : ((db < da) ? -1 : 0);
}

static void proj_brain_pt(float wx, float wy, float wz, float cx, float cy, float cz,
                          float ca, float sa, float ct, float st, float focal, float cam_dist,
                          float *out_sx, float *out_sy, float *out_depth) {
    float x = wx - cx, y = wy - cy, z = wz - cz;
    float rx = x * ca - z * sa;
    float rz = x * sa + z * ca;
    float ry = y * ct - rz * st;
    float dp = y * st + rz * ct + cam_dist;
    float inv_d = focal / fmaxf(dp, 2.0f);
    *out_sx    = 960.0f + rx * inv_d;
    *out_sy    = 530.0f - ry * inv_d;
    *out_depth = dp;
}

int prism_render_brain_turntable(const char *pnv_path, const char *out_png, const char *out_mp4) {
    PrismBrain br;
    if (prism_chunk_load_pnv(pnv_path, &br) != 0) {
        fprintf(stderr, "[RENDER_BRAIN] Failed to load '%s'\n", pnv_path);
        return 0;
    }

    const int W = 1920, H = 1080;
    float    *hdr = (float *)malloc((size_t)W * (size_t)H * 3u * sizeof(float));
    uint32_t *fb  = (uint32_t *)malloc((size_t)W * (size_t)H * sizeof(uint32_t));
    if (!hdr || !fb) { free(hdr); free(fb); prism_brain_free(&br); return 0; }

    uint32_t sub_n = br.sub_node_count;
    uint32_t neo_n = br.neo_vox_count;
    uint32_t tot_n = sub_n + neo_n;
    BrainNode *nodes = (BrainNode *)malloc((size_t)(tot_n + 1u) * sizeof(BrainNode));
    BrainDrawPt *dpts = (BrainDrawPt *)malloc((size_t)(tot_n + 1u) * sizeof(BrainDrawPt));
    if (!nodes || !dpts) {
        free(hdr); free(fb); free(nodes); free(dpts);
        prism_brain_free(&br);
        return 0;
    }

    /* Decode 3D coordinates + role/DNA colors & compute exact center of mass */
    double sum_x = 0.0, sum_y = 0.0, sum_z = 0.0;
    for (uint32_t i = 0u; i < sub_n; ++i) {
        const PrismSubNode *sn = &br.sub_nodes[i];
        uint32_t orig_v = sn->extra_meta >> 16u;
        float x, y, z;
        if (orig_v > 0u) {
            x = (float)(orig_v & 31u);
            y = (float)((orig_v >> 5u) & 31u);
            z = (float)((orig_v >> 10u) & 31u);
        } else {
            uint32_t xlay = (sn->layout_meta >> 12u) & 31u;
            uint32_t bid  = sn->layout_meta & 511u;
            uint32_t lid  = (sn->layout_meta >> 9u) & 7u;
            x = (float)xlay * 1.4f + 4.0f;
            y = (float)(bid % 24u) + 4.0f;
            z = (float)lid * 2.2f + 8.0f;
        }
        uint32_t role = sn->flags_role & 3u;
        uint32_t xlay = (sn->layout_meta >> 12u) & 31u;
        float r = 0.17f, g = 0.50f, b = 1.00f; /* Deep sapphire / ice blue */
        float rad = 2.8f;
        int is_m = 0;
        if (role == 2u) { r = 0.00f; g = 0.94f; b = 1.00f; rad = 4.2f; } /* SelfBornEyes #00F0FF */
        else if (role == 3u || xlay == 12u) { r = 1.00f; g = 1.00f; b = 1.00f; rad = 4.6f; is_m = 1; } /* Motors X12 */
        else if ((i & 1u) != 0u) { r = 0.37f; g = 0.78f; b = 1.00f; }

        nodes[i] = (BrainNode){ x, y, z, 0, 0, 0, r, g, b, rad, is_m };
        sum_x += x; sum_y += y; sum_z += z;
    }

    /* Hash map from 32x32x32 voxel_idx -> neo node index for LongAxons */
    int32_t vox_to_neo[32768];
    for (uint32_t i = 0u; i < 32768u; ++i) vox_to_neo[i] = -1;

    for (uint32_t i = 0u; i < neo_n; ++i) {
        const PrismNeoVoxel *nv = &br.neo_voxels[i];
        uint32_t v = nv->voxel_idx;
        if (v < 32768u) vox_to_neo[v] = (int32_t)i;
        float x = (float)(v & 31u);
        float y = (float)((v >> 5u) & 31u);
        float z = (float)((v >> 10u) & 31u);
        uint32_t role = nv->cell_words[12] & 3u;
        float r, g, b, rad = 3.8f;
        int is_m = 0;
        if (role == 2u) {
            r = 0.00f; g = 0.94f; b = 1.00f; rad = 4.4f;
        } else if (role == 3u) {
            r = 1.00f; g = 1.00f; b = 1.00f; rad = 5.0f; is_m = 1;
        } else {
            /* Cognitive DNA gradient: Gold #FFB830 -> Neon Magenta #FF2E93 -> UV #B366FF */
            uint32_t h = (nv->dna_lo ^ nv->dna_hi) & 255u;
            if (h < 96u)       { r = 1.00f; g = 0.72f; b = 0.19f; }
            else if (h < 192u) { r = 1.00f; g = 0.18f; b = 0.58f; }
            else               { r = 0.70f; g = 0.40f; b = 1.00f; }
        }
        nodes[sub_n + i] = (BrainNode){ x, y, z, 0, 0, 0, r, g, b, rad, is_m };
        sum_x += x; sum_y += y; sum_z += z;
    }

    float cx = (tot_n > 0u) ? (float)(sum_x / (double)tot_n) : 15.5f;
    float cy = (tot_n > 0u) ? (float)(sum_y / (double)tot_n) : 15.5f;
    float cz = (tot_n > 0u) ? (float)(sum_z / (double)tot_n) : 15.5f;

    /* Stretch local X axis by 1.8x so X6..X12 layers separate cleanly in 3D depth */
    for (uint32_t i = 0u; i < tot_n; ++i) {
        nodes[i].x = cx + (nodes[i].x - cx) * 1.8f;
    }

    float min_x = cx, max_x = cx, min_y = cy, max_y = cy, min_z = cz, max_z = cz, max_r = 4.0f;
    float *dists = (float *)malloc((size_t)(tot_n + 1u) * sizeof(float));
    for (uint32_t i = 0u; i < tot_n; ++i) {
        float dx = nodes[i].x - cx, dy = nodes[i].y - cy, dz = nodes[i].z - cz;
        float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dists) dists[i] = dist;
        if (dist > max_r) max_r = dist;
        if (nodes[i].x < min_x) min_x = nodes[i].x; if (nodes[i].x > max_x) max_x = nodes[i].x;
        if (nodes[i].y < min_y) min_y = nodes[i].y; if (nodes[i].y > max_y) max_y = nodes[i].y;
        if (nodes[i].z < min_z) min_z = nodes[i].z; if (nodes[i].z > max_z) max_z = nodes[i].z;
    }
    float r85 = max_r;
    if (dists && tot_n > 0u) {
        /* Insertion/selection or quick sort via simple qsort */
        for (uint32_t i = 1u; i < tot_n; ++i) {
            float key = dists[i];
            int32_t j = (int32_t)i - 1;
            while (j >= 0 && dists[j] > key) { dists[j + 1] = dists[j]; j--; }
            dists[j + 1] = key;
        }
        uint32_t idx85 = (uint32_t)((double)(tot_n - 1u) * 0.85);
        r85 = fmaxf(dists[idx85], 4.0f);
    }
    free(dists);
    float cam_dist = r85 * 2.4f + 8.0f;
    /* Fill ~80% of 1080p height (~864px diameter -> ~432px radius) based on 85th percentile radius */
    float focal = 432.0f * cam_dist / r85;

    PrismVideoPipe vp;
    int has_vid = (out_mp4 && out_mp4[0]) ? prism_video_open(&vp, out_mp4, (uint32_t)W, (uint32_t)H, 30u) : 0;
    const uint32_t frames = has_vid ? 180u : 1u;

    for (uint32_t f = 0u; f < frames; ++f) {
        hdr_init_vignette(hdr, W, H);
        float ang = 0.72f + (float)f * (6.2831853f / 180.0f);
        float ca = cosf(ang), sa = sinf(ang);
        float tilt = 0.28f, ct = cosf(tilt), st = sinf(tilt);

        /* 1. Holographic floor grid & bounding box corners (#1A3A60, alpha 0.25) */
        float floor_y = min_y - 2.0f;
        float gspan = max_r * 1.15f;
        for (int g = -4; g <= 4; ++g) {
            float off = (float)g * (gspan * 0.25f);
            float x0, y0, d0, x1, y1, d1;
            proj_brain_pt(cx - gspan, floor_y, cz + off, cx, cy, cz, ca, sa, ct, st, focal, cam_dist, &x0, &y0, &d0);
            proj_brain_pt(cx + gspan, floor_y, cz + off, cx, cy, cz, ca, sa, ct, st, focal, cam_dist, &x1, &y1, &d1);
            hdr_add_glow_line(hdr, W, H, 0, 0, W, H, x0, y0, x1, y1, 1.0f, 0.10f, 0.23f, 0.38f, 0.25f);
            proj_brain_pt(cx + off, floor_y, cz - gspan, cx, cy, cz, ca, sa, ct, st, focal, cam_dist, &x0, &y0, &d0);
            proj_brain_pt(cx + off, floor_y, cz + gspan, cx, cy, cz, ca, sa, ct, st, focal, cam_dist, &x1, &y1, &d1);
            hdr_add_glow_line(hdr, W, H, 0, 0, W, H, x0, y0, x1, y1, 1.0f, 0.10f, 0.23f, 0.38f, 0.25f);
        }

        /* Project all nodes */
        for (uint32_t i = 0u; i < tot_n; ++i) {
            proj_brain_pt(nodes[i].x, nodes[i].y, nodes[i].z, cx, cy, cz,
                          ca, sa, ct, st, focal, cam_dist,
                          &nodes[i].sx, &nodes[i].sy, &nodes[i].depth);
        }

        /* 2. Glowing Neural Fibers BEFORE Spheres */
        /* 2A. Subcortex CSR connections (src_pack[0..3] local indices) */
        for (uint32_t i = 0u; i < sub_n; ++i) {
            const PrismSubNode *sn = &br.sub_nodes[i];
            for (int w = 0; w < 4; ++w) {
                uint32_t pk = sn->src_pack[w];
                for (int h = 0; h < 2; ++h) {
                    uint32_t src = (pk >> (h * 16)) & 0xFFFFu;
                    if (src >= sub_n || src == i) continue;
                    float df = clampf01(1.35f - (0.5f * (nodes[i].depth + nodes[src].depth) - cam_dist * 0.5f) / cam_dist);
                    hdr_add_glow_line(hdr, W, H, 0, 0, W, H,
                                      nodes[src].sx, nodes[src].sy, nodes[i].sx, nodes[i].sy,
                                      1.1f, 0.12f, 0.62f, 1.00f, (0.16f + 0.12f * df) * 0.35f);
                }
            }
        }

        /* 2B. Neocortex LongAxons (axon_dst0, axon_dst1, parent crc32c) as Bezier fibers */
        for (uint32_t i = 0u; i < neo_n; ++i) {
            const PrismNeoVoxel *nv = &br.neo_voxels[i];
            uint32_t u = sub_n + i;
            uint32_t dst_vox[2] = { nv->cell_words[7], nv->cell_words[8] };
            for (int k = 0; k < 2; ++k) {
                uint32_t dv = dst_vox[k];
                if (dv >= 32768u) continue;
                int32_t di = vox_to_neo[dv];
                if (di < 0) continue;
                uint32_t v = sub_n + (uint32_t)di;
                float mx = 0.5f * (nodes[u].sx + nodes[v].sx);
                float my = 0.5f * (nodes[u].sy + nodes[v].sy) - 24.0f;
                float fr, fg, fb;
                if (nodes[u].is_motor || nodes[v].is_motor) {
                    fr = 0.72f; fg = 1.00f; fb = 1.00f; /* #B8FFFF motor-bound */
                } else if (k == 0) {
                    fr = 1.00f; fg = 0.72f; fb = 0.19f; /* #FFB830 gold relay */
                } else {
                    fr = 1.00f; fg = 0.18f; fb = 0.58f; /* #FF2E93 deep cognitive magenta */
                }
                hdr_add_bezier_fiber(hdr, W, H, 0, 0, W, H,
                                     nodes[u].sx, nodes[u].sy, mx, my, nodes[v].sx, nodes[v].sy,
                                     12, fr, fg, fb, 0.34f * 0.35f);
            }
        }

        /* 3. Depth-Sorted Volumetric Neurons */
        for (uint32_t i = 0u; i < tot_n; ++i) {
            dpts[i] = (BrainDrawPt){
                nodes[i].sx, nodes[i].sy, nodes[i].depth,
                nodes[i].r, nodes[i].g, nodes[i].b, nodes[i].rad, nodes[i].is_motor
            };
        }
        qsort(dpts, tot_n, sizeof(BrainDrawPt), cmp_brain_draw_pt);
        for (uint32_t i = 0u; i < tot_n; ++i) {
            float df = clampf01(1.25f - (dpts[i].depth - (cam_dist - r85)) / (2.2f * r85 + 1.0f));
            float intens = (0.55f + 0.95f * df) * 0.25f;
            if (dpts[i].is_motor) {
                hdr_add_glow_dot(hdr, W, H, 0, 0, W, H, dpts[i].sx, dpts[i].sy,
                                 dpts[i].rad, dpts[i].rad * 3.2f, 0.25f, 0.92f, 1.00f, intens * 1.1f);
            }
            hdr_add_glow_dot(hdr, W, H, 0, 0, W, H, dpts[i].sx, dpts[i].sy,
                             dpts[i].rad, dpts[i].rad * 2.5f, dpts[i].r, dpts[i].g, dpts[i].b, intens);
        }

        /* 4. Minimalist Badge & Bottom-Left Legend */
        hdr_draw_text(hdr, W, H, 32, 26, 2, 0.72f, 0.90f, 1.0f, 0.90f, "PRISM V8.5.1 // PRS7 CORTEX");
        hdr_fill_rect(hdr, W, H, 28, 1022, 690, 1058, 0.03f, 0.05f, 0.10f, 0.78f);
        hdr_add_glow_dot(hdr, W, H, 0, 0, W, H, 48,  1040, 4.0f, 9.0f, 0.00f, 0.94f, 1.00f, 1.3f);
        hdr_draw_text(hdr, W, H, 62, 1033, 2, 0.85f, 0.96f, 1.0f, 0.9f, "EYES");
        hdr_add_glow_dot(hdr, W, H, 0, 0, W, H, 146, 1040, 4.0f, 9.0f, 0.25f, 0.65f, 1.00f, 1.3f);
        hdr_draw_text(hdr, W, H, 160, 1033, 2, 0.85f, 0.96f, 1.0f, 0.9f, "SUBC");
        hdr_add_glow_dot(hdr, W, H, 0, 0, W, H, 244, 1040, 4.0f, 9.0f, 1.00f, 0.72f, 0.19f, 1.3f);
        hdr_draw_text(hdr, W, H, 258, 1033, 2, 0.85f, 0.96f, 1.0f, 0.9f, "NEOC");
        hdr_add_glow_dot(hdr, W, H, 0, 0, W, H, 344, 1040, 4.0f, 9.0f, 1.00f, 1.00f, 1.00f, 1.4f);
        hdr_draw_text(hdr, W, H, 358, 1033, 2, 0.85f, 0.96f, 1.0f, 0.9f, "MOTORS");
        hdr_add_glow_dot(hdr, W, H, 0, 0, W, H, 474, 1040, 4.0f, 9.0f, 1.00f, 0.18f, 0.58f, 1.3f);
        hdr_draw_text(hdr, W, H, 488, 1033, 2, 0.85f, 0.96f, 1.0f, 0.9f, "AXONS");

        hdr_to_rgba(hdr, fb, W, H);
        if (f == 0u && out_png && out_png[0]) {
            prism_write_png_rgb24(out_png, fb, (uint32_t)W, (uint32_t)H);
            printf("[RENDER_BRAIN] Saved HDR PNG -> %s (sub=%u, neo=%u, center=(%.1f,%.1f,%.1f), R=%.1f)\n",
                   out_png, sub_n, neo_n, cx, cy, cz, max_r);
        }
        if (has_vid) prism_video_write_frame(&vp, fb);
    }

    if (has_vid) {
        prism_video_close(&vp);
        printf("[RENDER_BRAIN] Saved HDR MP4 (180 frames @ 30fps) -> %s\n", out_mp4);
    }
    free(hdr); free(fb); free(nodes); free(dpts);
    prism_brain_free(&br);
    return 1;
}
