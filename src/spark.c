/* Sparse Braille, glyph, and semantic HUD animation engine for built-in + Lua sparks. */
#include "spark_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RELAY_WINDOW_MS 380
#define CHOMP_WINDOW_MS 500

typedef struct {
    const char *name;
    bool by_default;
} EffectMeta;

static const EffectMeta EFFECT_META[SPARK_EFFECT_COUNT] = {
    /* Type (8) */
    {"scope", true},
    {"ember", false},
    {"fountain", false},
    {"relay", false},
    {"fireflies", false},
    {"prism", false},
    {"typewriter", false},
    {"plasma", false},
    /* Move 1 char (2) */
    {"chevron", true},
    {"afterimage", false},
    /* Jump (9) */
    {"comet", true},
    {"shadow", true},
    {"grapple", true},
    {"portals", false},
    {"lightcycle", false},
    {"comic-panels", false},
    {"lightning", false},
    {"warp", false},
    {"laser", false},
    /* Complete (7) */
    {"overprint", true},
    {"hard-drop", true},
    {"flipboard", false},
    {"zipper", false},
    {"inkbrush", false},
    {"terrain-scan", false},
    {"neon-sweep", false},
    /* Backspace (4) */
    {"vortex", true},
    {"chomp", false},
    {"implode", false},
    {"vaporize", false},
    /* Forward delete (3) */
    {"shatter", true},
    {"supernova", false},
    {"glitch", false},
    /* Cut word (5) */
    {"slash", true},
    {"swallow", false},
    {"gravity-well", false},
    {"rollup", false},
    {"blackhole", false},
    /* Yank / paste (5) */
    {"rejoin", true},
    {"release", false},
    {"gravity-return", false},
    {"unroll", false},
    {"materialize", false},
    /* Space (2) */
    {"ripples", true},
    {"seismic", false},
    /* History (6) */
    {"tape-seek", true},
    {"etching", true},
    {"hard-cut", true},
    {"pages", false},
    {"dither-drift", false},
    {"timewarp", false},
    /* Transpose (3) */
    {"cube-turn", true},
    {"crossing", false},
    {"orbit", false},
    /* Lifecycle & pane triggers (6) */
    {"launch-flare", true},
    {"shockwave", false},
    {"abort-crackle", true},
    {"exit-burst", true},
    {"error-glitch", true},
    {"focus-frame", true},
    /* Semantic command & environment HUD (15) */
    {"unknown-flash", true},
    {"valid-ping", false},
    {"macro-peek", true},
    {"missing-path", true},
    {"clobber-warn", true},
    {"unclosed-mark", true},
    {"sudo-aura", true},
    {"danger-pulse", true},
    {"branch-guard", true},
    {"secret-shield", true},
    {"context-frame", true},
    {"jobs-badge", true},
    {"direnv-pulse", true},
    {"long-done", true},
    {"exit-cue", true},
    /* Multiplexer & pane native HUDs (13) */
    {"pane-status", true},
    {"progress-bar", true},
    {"sync-broadcast", true},
    {"password-shield", true},
    {"zoom-burst", true},
    {"copy-mode", true},
    {"search-mode", true},
    {"tab-sweep", false},
    {"chip-slide", false},
    {"bell-ripple", true},
    {"scroll-edge", true},
    {"share-badge", true},
    {"running-pulse", true},
    /* Extended shell, editor & lifecycle effects (16) */
    {"vi-mode", true},
    {"lang-toggle", true},
    {"pair-glimmer", true},
    {"glob-nomatch", true},
    {"glob-expand", true},
    {"coord-ping", true},
    {"abbr-sweep", true},
    {"hint-glide", true},
    {"repair-flash", true},
    {"chain-stopped", true},
    {"job-notify", true},
    {"cd-sweep", true},
    {"veto-flash", true},
    {"secret-pulse", true},
    {"sync-pulse", true},
    {"copy-flash", true},
    /* Outer-border mux & editor polish effects (12) */
    {"capture-pulse", true},
    {"split-flash", true},
    {"resize-edge", true},
    {"prompt-jump", true},
    {"config-reload", true},
    {"unset-var", true},
    {"operator-glint", true},
    {"recall-arg", true},
    {"undo-wave", true},
    {"case-flip", true},
    {"search-accept", true},
    {"vi-op", true},
    /* Screen-space multiplexer UI effects (6) */
    {"tab-spark", true},
    {"split-zip", true},
    {"focus-hop", true},
    {"float-pop", true},
    {"float-matrix", true},
    {"split-matrix", true},
    {"zoom-shockwave", true},
    {"chip-spark", true},
    {"bar-click", true},
    {"focus-wake", true},
    /* Round 2 Oslo & clear effects (13) */
    {"clear-trail", true},
    {"trash-whoosh", true},
    {"job-stash", true},
    {"finder-lens", true},
    {"menu-fan", true},
    {"scratch-portal", true},
    {"mark-pin", true},
    {"make-forge", true},
    {"nav-warp", true},
    {"ssh-tunnel", true},
    {"rewrite-wink", true},
    {"idle-drift", true},
    {"user-spark", true},
    {"trek-glide", true},
    {"trek-warp", true},
    {"trek-fold", true},
    {"trek-tab", true},
    {"trek-preview", true},
    {"trek-create", true},
    {"trek-rename", true},
    {"trek-yank", true},
    {"trek-danger", true},
    {"trek-delete", true},
    {"trek-git", true},
    {"trek-scan", true},
    {"trek-bounce", true},
    {"trek-mode", true},
    {"trek-boot", true},
    {"trek-dialog", true},
    {"trek-type", true},
    {"trek-click", true},
    {"trek-scroll", true},
    {"trek-graph", true},
};

typedef struct {
    char pane[33];
    int64_t type_ms[4];
    int type_x[4];
    int type_y[4];
    int type_count;
    int64_t last_bs_ms;
    int bs_streak;
    int64_t last_type_ms;
    double cadence_heat;
    int64_t last_edit_ms;
    int repeat_count;
    char last_edit_action[16];
} PaneHistory;

typedef struct {
    char topic[16];
    char action[24];
    int32_t duration_ms;
    int lua_ref;
} CustomSparkDef;

struct PixySparkState {
    PixySparkConfig config;
    SparkTermPalette term_pal;
    SparkInstance items[MAX_INSTANCES];
    PaneHistory panes[MAX_PANES];
    SparkSemanticPane semantic[MAX_PANES];
    CustomSparkDef custom[MAX_CUSTOM_DEFS];
    size_t custom_count;
    uint32_t seq;
};

/* ----------------------------------------------------------- math helpers */

double spark_clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

double spark_ease_out(double t) {
    double u = 1.0 - spark_clamp01(t);
    return 1.0 - u * u * u;
}

double spark_ease_in_out(double t) {
    t = spark_clamp01(t);
    return t < 0.5 ? 4.0 * t * t * t : 1.0 - pow(-2.0 * t + 2.0, 3.0) / 2.0;
}

SparkRgb spark_rgb(uint8_t r, uint8_t g, uint8_t b) {
    SparkRgb c = {r, g, b};
    return c;
}

SparkRgb spark_rgb_lerp(SparkRgb a, SparkRgb b, double t) {
    t = spark_clamp01(t);
    SparkRgb c;
    c.r = (uint8_t)(a.r + (b.r - a.r) * t + 0.5);
    c.g = (uint8_t)(a.g + (b.g - a.g) * t + 0.5);
    c.b = (uint8_t)(a.b + (b.b - a.b) * t + 0.5);
    return c;
}

SparkRgb spark_hsv(double h_deg, double s, double v) {
    double h = fmod(h_deg, 360.0);
    if (h < 0.0) h += 360.0;
    double c = v * s;
    double x = c * (1.0 - fabs(fmod(h / 60.0, 2.0) - 1.0));
    double m = v - c;
    double r = 0.0, g = 0.0, b = 0.0;
    if (h < 60.0) {
        r = c;
        g = x;
    } else if (h < 120.0) {
        r = x;
        g = c;
    } else if (h < 180.0) {
        g = c;
        b = x;
    } else if (h < 240.0) {
        g = x;
        b = c;
    } else if (h < 300.0) {
        r = x;
        b = c;
    } else {
        r = c;
        b = x;
    }
    return spark_rgb((uint8_t)((r + m) * 255.0 + 0.5), (uint8_t)((g + m) * 255.0 + 0.5),
                     (uint8_t)((b + m) * 255.0 + 0.5));
}

static uint32_t hash_u32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

double spark_rand01(uint32_t seed, uint32_t idx) {
    return (double)(hash_u32(seed ^ (idx * 2654435761u)) & 0xFFFFu) / 65535.0;
}

uint8_t spark_alpha(double v) {
    if (v <= 0.0) return 0;
    if (v >= 1.0) return 100;
    return (uint8_t)(v * 100.0 + 0.5);
}

int spark_iabs(int v) {
    return v < 0 ? -v : v;
}

int spark_count(int base, double intensity, int min_v, int max_v) {
    int n = (int)round((double)base * intensity);
    if (n < min_v) n = min_v;
    if (n > max_v) n = max_v;
    return n;
}

static void copy_str(char *dst, size_t cap, const char *src, size_t len) {
    if (!dst || cap == 0) return;
    if (!src || len == 0) {
        dst[0] = '\0';
        return;
    }
    if (len >= cap) len = cap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

size_t spark_utf8_at(const char *text, size_t idx, char out[8]) {
    size_t i = 0;
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        size_t clen = 1;
        if ((*p & 0xE0) == 0xC0) clen = 2;
        else if ((*p & 0xF0) == 0xE0) clen = 3;
        else if ((*p & 0xF8) == 0xF0) clen = 4;
        for (size_t k = 1; k < clen; k++) {
            if (!p[k]) {
                clen = k;
                break;
            }
        }
        if (i == idx) {
            memcpy(out, p, clen);
            out[clen] = '\0';
            return clen;
        }
        p += clen;
        i++;
    }
    out[0] = '\0';
    return 0;
}

size_t spark_utf8_len(const char *text) {
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        if ((*p & 0xC0) != 0x80) n++;
        p++;
    }
    return n;
}

/* ----------------------------------------------------------- sparse canvas */

static void canvas_init(PixySparkCanvas *cv, uint16_t w, uint16_t h) {
    cv->width = w;
    cv->height = h;
    cv->has_row_clip = false;
    cv->clip_min_y = 0;
    cv->clip_max_y = (int)h - 1;
    cv->has_accent = false;
    cv->accent = spark_rgb(0, 0, 0);
    cv->term_pal = NULL;
    cv->heat = 0.0;
    cv->has_border = false;
    cv->border = spark_rgb(0, 0, 0);
    cv->border_alpha = 0;
    cv->border_mode = PIXY_BORDER_SOLID;
    cv->border_pos = 0;
    cv->border_span = 220;
    cv->border_dir = 1;
    cv->count = 0;
}

static bool parse_hex_color(const char *s, size_t len, SparkRgb *out) {
    if (!s || !out) return false;
    if (len == 7 && s[0] == '#') {
        s++;
        len--;
    }
    if (len != 6) return false;
    unsigned int v = 0;
    for (int i = 0; i < 6; i++) {
        char ch = s[i];
        unsigned int d;
        if (ch >= '0' && ch <= '9') d = (unsigned int)(ch - '0');
        else if (ch >= 'a' && ch <= 'f') d = (unsigned int)(ch - 'a' + 10);
        else if (ch >= 'A' && ch <= 'F') d = (unsigned int)(ch - 'A' + 10);
        else return false;
        v = (v << 4) | d;
    }
    out->r = (uint8_t)((v >> 16) & 0xFFu);
    out->g = (uint8_t)((v >> 8) & 0xFFu);
    out->b = (uint8_t)(v & 0xFFu);
    return true;
}

static SparkRgb pal_pick(const SparkTermPalette *tp, int idx, int alt, SparkRgb fallback) {
    if (idx >= 0 && idx < 256 && tp->has[idx]) return tp->c[idx];
    if (alt >= 0 && alt < 256 && tp->has[alt]) return tp->c[alt];
    return fallback;
}

static SparkRgb spark_remap_term(const SparkTermPalette *tp, SparkRgb c) {
    double r = (double)c.r / 255.0;
    double g = (double)c.g / 255.0;
    double b = (double)c.b / 255.0;
    double maxv = r > g ? (r > b ? r : b) : (g > b ? g : b);
    double minv = r < g ? (r < b ? r : b) : (g < b ? g : b);
    double delta = maxv - minv;
    double sat = maxv > 0.001 ? delta / maxv : 0.0;
    SparkRgb fg = tp->has_fg ? tp->fg : pal_pick(tp, 15, 7, spark_rgb(235, 240, 245));
    SparkRgb bg = tp->has_bg ? tp->bg : pal_pick(tp, 0, 234, spark_rgb(18, 20, 24));

    if (sat < 0.16) {
        if (tp->is_lule) {
            int ramp = 236 + (int)round(spark_clamp01(maxv) * 18.0);
            if (ramp < 232) ramp = 232;
            if (ramp > 255) ramp = 255;
            SparkRgb rc = pal_pick(tp, ramp, 15, fg);
            return maxv > 0.85 ? spark_rgb_lerp(rc, fg, 0.45) : rc;
        }
        if (maxv > 0.78) return fg;
        if (maxv > 0.45) return pal_pick(tp, 7, 15, fg);
        if (maxv > 0.20) return pal_pick(tp, 8, 7, spark_rgb_lerp(bg, fg, 0.45));
        return bg;
    }

    double h = 0.0;
    if (delta > 0.0001) {
        if (maxv == r) h = 60.0 * fmod((g - b) / delta, 6.0);
        else if (maxv == g) h = 60.0 * ((b - r) / delta + 2.0);
        else h = 60.0 * ((r - g) / delta + 4.0);
        if (h < 0.0) h += 360.0;
    }

    SparkRgb mapped;
    if (tp->is_lule) {
        SparkRgb p1 = pal_pick(tp, 1, 9, c);
        SparkRgb p2 = pal_pick(tp, 2, 10, p1);
        SparkRgb p3 = pal_pick(tp, 3, 11, p2);
        SparkRgb p4 = pal_pick(tp, 4, 12, p3);
        SparkRgb p5 = pal_pick(tp, 5, 13, p4);
        SparkRgb p6 = pal_pick(tp, 6, 14, p5);

        if (h < 22.0 || h >= 335.0) {
            mapped = (h >= 335.0 && h < 350.0) ? pal_pick(tp, 35, 37, c) : pal_pick(tp, 37, 35, c);
        } else if (h < 52.0) {
            double u = (h - 22.0) / 30.0;
            SparkRgb lo = pal_pick(tp, 21, 38, c);
            SparkRgb hi = pal_pick(tp, 38, 19, lo);
            mapped = spark_rgb_lerp(lo, hi, u);
        } else if (h < 82.0) {
            mapped = pal_pick(tp, 20, 19, c);
        } else if (h < 162.0) {
            SparkRgb grn = (h < 130.0) ? pal_pick(tp, 25, 27, c) : pal_pick(tp, 27, 28, c);
            mapped = spark_rgb_lerp(grn, p1, 0.22);
        } else if (h < 194.0) {
            double u = (h - 162.0) / 32.0;
            mapped = spark_rgb_lerp(p1, p2, u);
        } else if (h < 222.0) {
            double u = (h - 194.0) / 28.0;
            mapped = spark_rgb_lerp(p2, p3, u);
        } else if (h < 258.0) {
            double u = (h - 222.0) / 36.0;
            SparkRgb blu = pal_pick(tp, 31, 29, p4);
            mapped = spark_rgb_lerp(spark_rgb_lerp(blu, p4, 0.45), p5, u * 0.35);
        } else if (h < 310.0) {
            double u = (h - 258.0) / 52.0;
            SparkRgb v0 = pal_pick(tp, 33, 39, p5);
            SparkRgb v1 = pal_pick(tp, 34, 39, p6);
            mapped = spark_rgb_lerp(v0, v1, u);
        } else {
            mapped = pal_pick(tp, 36, 23, p6);
        }
        if (sat < 0.42 && maxv > 0.82) {
            SparkRgb hi = pal_pick(tp, 252, 15, fg);
            mapped = spark_rgb_lerp(mapped, hi, ((0.42 - sat) / 0.42) * 0.60);
        } else if (maxv < 0.58) {
            mapped = spark_rgb_lerp(bg, mapped, 0.35 + maxv);
        }
    } else {
        bool bright = maxv >= 0.58;
        if (h < 25.0 || h >= 335.0) mapped = pal_pick(tp, bright ? 9 : 1, 1, c);
        else if (h < 72.0) mapped = pal_pick(tp, bright ? 11 : 3, 3, c);
        else if (h < 158.0) mapped = pal_pick(tp, bright ? 10 : 2, 2, c);
        else if (h < 212.0) mapped = pal_pick(tp, bright ? 14 : 6, 6, c);
        else if (h < 262.0) mapped = pal_pick(tp, bright ? 12 : 4, 4, c);
        else mapped = pal_pick(tp, bright ? 13 : 5, 5, c);
        if (sat < 0.38 && maxv > 0.82) {
            mapped = spark_rgb_lerp(mapped, fg, ((0.38 - sat) / 0.38) * 0.55);
        }
    }
    return mapped;
}

static SparkRgb spark_mod_color(const PixySparkCanvas *cv, SparkRgb c) {
    if (!cv) return c;
    if (cv->term_pal && cv->term_pal->active) {
        c = spark_remap_term(cv->term_pal, c);
        if (cv->heat > 0.01) {
            SparkRgb warm = cv->term_pal->is_lule
                                ? pal_pick(cv->term_pal, 38, 19, spark_rgb(255, 195, 95))
                                : pal_pick(cv->term_pal, 11, 3, spark_rgb(255, 195, 95));
            c = spark_rgb_lerp(c, warm, cv->heat * 0.42);
        }
        return c;
    }
    if (cv->has_accent && (int)c.b > (int)c.r + 35 && c.g > 130) {
        c = spark_rgb_lerp(c, cv->accent, 0.45);
    }
    if (cv->heat > 0.01) {
        c = spark_rgb_lerp(c, spark_rgb(255, 195, 95), cv->heat * 0.42);
    }
    return c;
}

static SparkRgb spark_mod_bg(const PixySparkCanvas *cv, SparkRgb bg) {
    if (!cv || !cv->term_pal || !cv->term_pal->active) return bg;
    const SparkTermPalette *tp = cv->term_pal;
    SparkRgb base = tp->has_bg ? tp->bg : pal_pick(tp, 0, 234, spark_rgb(18, 20, 24));
    uint8_t m = bg.r > bg.g ? (bg.r > bg.b ? bg.r : bg.b) : (bg.g > bg.b ? bg.g : bg.b);
    if (m < 8) return base;
    double boost = 220.0 / (double)m;
    SparkRgb vivid = spark_rgb((uint8_t)fmin(255.0, (double)bg.r * boost),
                               (uint8_t)fmin(255.0, (double)bg.g * boost),
                               (uint8_t)fmin(255.0, (double)bg.b * boost));
    SparkRgb hue = spark_remap_term(tp, vivid);
    return spark_rgb_lerp(base, hue, 0.28);
}

static SparkCell *canvas_cell(PixySparkCanvas *cv, int cx, int cy) {
    if (cx < 0 || cy < 0 || cx >= (int)cv->width || cy >= (int)cv->height) return NULL;
    if (cv->has_row_clip && (cy < cv->clip_min_y || cy > cv->clip_max_y)) return NULL;
    for (size_t i = 0; i < cv->count; i++) {
        if (cv->cells[i].x == (uint16_t)cx && cv->cells[i].y == (uint16_t)cy) return &cv->cells[i];
    }
    if (cv->count >= MAX_CANVAS_CELLS) return NULL;
    SparkCell *c = &cv->cells[cv->count++];
    memset(c, 0, sizeof(*c));
    c->x = (uint16_t)cx;
    c->y = (uint16_t)cy;
    return c;
}

static uint8_t braille_bit(int sx, int sy) {
    static const uint8_t map[2][4] = {
        {0x01, 0x02, 0x04, 0x40},
        {0x08, 0x10, 0x20, 0x80},
    };
    return map[sx & 1][sy & 3];
}

void spark_dot(PixySparkCanvas *cv, double px, double py, SparkRgb color, uint8_t alpha) {
    if (!cv || alpha == 0) return;
    int ix = (int)floor(px + 0.5);
    int iy = (int)floor(py + 0.5);
    int cx = ix >= 0 ? ix / 2 : (ix - 1) / 2;
    int cy = iy >= 0 ? iy / 4 : (iy - 3) / 4;
    SparkCell *c = canvas_cell(cv, cx, cy);
    if (!c) return;
    int sx = ix - cx * 2;
    int sy = iy - cy * 4;
    c->braille |= braille_bit(sx, sy);
    if (!c->has_glyph && alpha >= c->alpha) {
        c->fg = spark_mod_color(cv, color);
        c->alpha = alpha;
    }
}

void spark_dot_glow(PixySparkCanvas *cv, double px, double py, SparkRgb color, uint8_t alpha,
                    double intensity) {
    spark_dot(cv, px, py, color, alpha);
    if (intensity > 1.25 && alpha > 20) {
        uint8_t halo = (uint8_t)(alpha / 2);
        spark_dot(cv, px + 1.0, py, color, halo);
        spark_dot(cv, px - 1.0, py, color, halo);
    }
}

void spark_dot_sym(PixySparkCanvas *cv, double px, int y0, double offset, SparkRgb color,
                   uint8_t alpha, double intensity) {
    int od = (int)floor(fabs(offset) + 0.5);
    double y_top = (double)(y0 * 4 + 1 - od);
    double y_bot = (double)(y0 * 4 + 2 + od);
    spark_dot_glow(cv, px, y_top, color, alpha, intensity);
    spark_dot_glow(cv, px, y_bot, color, alpha, intensity);
}

void spark_line(PixySparkCanvas *cv, double x0, double y0, double x1, double y1, SparkRgb color,
                uint8_t alpha) {
    double dx = x1 - x0;
    double dy = y1 - y0;
    double dist = sqrt(dx * dx + dy * dy);
    int steps = (int)ceil(dist);
    if (steps < 1) steps = 1;
    if (steps > 180) steps = 180;
    for (int i = 0; i <= steps; i++) {
        double u = (double)i / (double)steps;
        spark_dot(cv, x0 + dx * u, y0 + dy * u, color, alpha);
    }
}

void spark_line_sym(PixySparkCanvas *cv, double x0, double off0, double x1, double off1, int y0,
                    SparkRgb color, uint8_t alpha) {
    double dx = x1 - x0;
    double doff = off1 - off0;
    double dist = sqrt(dx * dx + doff * doff);
    int steps = (int)ceil(dist);
    if (steps < 1) steps = 1;
    if (steps > 180) steps = 180;
    for (int i = 0; i <= steps; i++) {
        double u = (double)i / (double)steps;
        spark_dot_sym(cv, x0 + dx * u, y0, off0 + doff * u, color, alpha, 1.0);
    }
}

void spark_ring(PixySparkCanvas *cv, double cx, double cy, double rx, double ry, int samples,
                SparkRgb color, uint8_t alpha) {
    if (samples < 8) samples = 8;
    for (int i = 0; i < samples; i++) {
        double a = (2.0 * PIXY_PI * (double)i) / (double)samples;
        spark_dot(cv, cx + cos(a) * rx, cy + sin(a) * ry, color, alpha);
    }
}

void spark_arc(PixySparkCanvas *cv, double cx, double cy, double rx, double ry, double a0,
               double a1, int samples, SparkRgb color, uint8_t alpha) {
    if (samples < 4) samples = 4;
    for (int i = 0; i <= samples; i++) {
        double u = (double)i / (double)samples;
        double a = a0 + (a1 - a0) * u;
        spark_dot(cv, cx + cos(a) * rx, cy + sin(a) * ry, color, alpha);
    }
}

void spark_glyph(PixySparkCanvas *cv, int cx, int cy, const char *glyph, SparkRgb fg,
                 uint8_t alpha) {
    if (!cv || alpha == 0 || !glyph || !glyph[0]) return;
    SparkCell *c = canvas_cell(cv, cx, cy);
    if (!c) return;
    if (!c->has_glyph || alpha >= c->alpha) {
        c->has_glyph = true;
        c->has_fg = true;
        copy_str(c->glyph, sizeof(c->glyph), glyph, strlen(glyph));
        c->fg = spark_mod_color(cv, fg);
        c->alpha = alpha;
    }
}

void spark_glyph_bg(PixySparkCanvas *cv, int cx, int cy, const char *glyph, SparkRgb fg,
                    SparkRgb bg, uint8_t alpha) {
    if (!cv || alpha == 0 || !glyph || !glyph[0]) return;
    SparkCell *c = canvas_cell(cv, cx, cy);
    if (!c) return;
    if (!c->has_glyph || alpha >= c->alpha) {
        c->has_glyph = true;
        c->has_fg = true;
        copy_str(c->glyph, sizeof(c->glyph), glyph, strlen(glyph));
        c->fg = spark_mod_color(cv, fg);
        c->alpha = alpha;
        c->has_bg = true;
        c->bg = spark_mod_bg(cv, bg);
    }
}

void spark_tint(PixySparkCanvas *cv, int cx, int cy, bool has_fg, SparkRgb fg, bool has_bg,
                SparkRgb bg, uint8_t alpha) {
    if (!cv || alpha == 0 || (!has_fg && !has_bg)) return;
    SparkCell *c = canvas_cell(cv, cx, cy);
    if (!c || c->has_glyph || c->braille != 0) return;
    if (!c->is_tint || alpha >= c->alpha) {
        c->is_tint = true;
        c->has_fg = has_fg;
        c->fg = has_fg ? spark_mod_color(cv, fg) : fg;
        c->has_bg = has_bg;
        c->bg = has_bg ? spark_mod_bg(cv, bg) : bg;
        c->alpha = alpha;
    }
}

void spark_border_ex(PixySparkCanvas *cv, SparkRgb color, uint8_t alpha, PixyBorderMode mode,
                     uint16_t pos, uint16_t span, int8_t dir) {
    if (!cv || alpha == 0) return;
    if (!cv->has_border || alpha >= cv->border_alpha) {
        cv->has_border = true;
        cv->border = spark_mod_color(cv, color);
        cv->border_alpha = alpha;
        cv->border_mode = mode;
        cv->border_pos = pos > 1000 ? 1000 : pos;
        cv->border_span = span < 1 ? 1 : (span > 1000 ? 1000 : span);
        cv->border_dir = dir < -2 ? -2 : (dir > 2 ? 2 : dir);
    }
}

void spark_border(PixySparkCanvas *cv, SparkRgb color, uint8_t alpha) {
    spark_border_ex(cv, color, alpha, PIXY_BORDER_SOLID, 0, 220, 1);
}

/* Public canvas bindings for Lua callbacks. */
void pixy_spark_canvas_dot(PixySparkCanvas *cv, double px, double py, uint8_t r, uint8_t g,
                           uint8_t b, uint8_t alpha) {
    spark_dot(cv, px, py, spark_rgb(r, g, b), alpha);
}

void pixy_spark_canvas_line(PixySparkCanvas *cv, double x0, double y0, double x1, double y1,
                            uint8_t r, uint8_t g, uint8_t b, uint8_t alpha) {
    spark_line(cv, x0, y0, x1, y1, spark_rgb(r, g, b), alpha);
}

void pixy_spark_canvas_ring(PixySparkCanvas *cv, double cx, double cy, double rx, double ry,
                            int samples, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha) {
    spark_ring(cv, cx, cy, rx, ry, samples, spark_rgb(r, g, b), alpha);
}

void pixy_spark_canvas_arc(PixySparkCanvas *cv, double cx, double cy, double rx, double ry,
                           double a0, double a1, int samples, uint8_t r, uint8_t g, uint8_t b,
                           uint8_t alpha) {
    spark_arc(cv, cx, cy, rx, ry, a0, a1, samples, spark_rgb(r, g, b), alpha);
}

void pixy_spark_canvas_glyph(PixySparkCanvas *cv, int cx, int cy, const char *glyph, uint8_t r,
                             uint8_t g, uint8_t b, uint8_t alpha, bool has_bg, uint8_t br,
                             uint8_t bg, uint8_t bb) {
    if (has_bg) spark_glyph_bg(cv, cx, cy, glyph, spark_rgb(r, g, b), spark_rgb(br, bg, bb), alpha);
    else spark_glyph(cv, cx, cy, glyph, spark_rgb(r, g, b), alpha);
}

void pixy_spark_canvas_tint(PixySparkCanvas *cv, int cx, int cy, bool has_fg, uint8_t r, uint8_t g,
                            uint8_t b, bool has_bg, uint8_t br, uint8_t bg, uint8_t bb,
                            uint8_t alpha) {
    spark_tint(cv, cx, cy, has_fg, spark_rgb(r, g, b), has_bg, spark_rgb(br, bg, bb), alpha);
}

void pixy_spark_canvas_border(PixySparkCanvas *cv, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha) {
    spark_border(cv, spark_rgb(r, g, b), alpha);
}

void pixy_spark_canvas_border_ex(PixySparkCanvas *cv, uint8_t r, uint8_t g, uint8_t b,
                                 uint8_t alpha, PixyBorderMode mode, uint16_t pos, uint16_t span,
                                 int8_t dir) {
    spark_border_ex(cv, spark_rgb(r, g, b), alpha, mode, pos, span, dir);
}

uint16_t pixy_spark_canvas_width(const PixySparkCanvas *cv) {
    return cv ? cv->width : 0;
}

uint16_t pixy_spark_canvas_height(const PixySparkCanvas *cv) {
    return cv ? cv->height : 0;
}

static void encode_braille(uint8_t mask, char out[4]) {
    out[0] = (char)0xE2;
    out[1] = (char)(0xA0 | ((mask >> 6) & 0x03));
    out[2] = (char)(0x80 | (mask & 0x3F));
    out[3] = '\0';
}

/* ------------------------------------------------------ config & registry */

static double clamp_knob(double v, double lo, double hi, double fallback) {
    if (!(v >= lo && v <= hi)) {
        if (v < lo && v > 0.0) return lo;
        if (v > hi) return hi;
        return fallback;
    }
    return v;
}

static void normalize_config(PixySparkConfig *cfg) {
    if (cfg->fps < 10) cfg->fps = 10;
    if (cfg->fps > 120) cfg->fps = 120;
    cfg->intensity = clamp_knob(cfg->intensity, 0.2, 3.0, 1.0);
    cfg->scale = clamp_knob(cfg->scale, 0.4, 3.0, 1.0);
    cfg->speed = clamp_knob(cfg->speed, 0.25, 3.0, 1.0);
}

void pixy_spark_config_defaults(PixySparkConfig *cfg) {
    if (!cfg) return;
    cfg->enabled = true;
    cfg->fps = 60;
    cfg->intensity = 1.0;
    cfg->scale = 1.0;
    cfg->speed = 1.0;
    cfg->cadence = true;
    cfg->dampen = true;
    cfg->term_palette = false;
    cfg->has_accent = false;
    cfg->accent_r = 0;
    cfg->accent_g = 0;
    cfg->accent_b = 0;
    for (int i = 0; i < SPARK_EFFECT_COUNT; i++) {
        cfg->effects[i] = EFFECT_META[i].by_default;
    }
}

void pixy_spark_set_all(PixySparkConfig *cfg, bool on) {
    if (!cfg) return;
    for (int i = 0; i < SPARK_EFFECT_COUNT; i++) {
        cfg->effects[i] = on;
    }
}

bool pixy_spark_apply_preset(PixySparkConfig *cfg, const char *preset) {
    if (!cfg || !preset || !preset[0]) return false;
    if (strcmp(preset, "all") == 0) {
        pixy_spark_set_all(cfg, true);
        return true;
    }
    if (strcmp(preset, "none") == 0) {
        pixy_spark_set_all(cfg, false);
        return true;
    }
    if (strcmp(preset, "clean") == 0) {
        for (int i = 0; i < SPARK_EFFECT_COUNT; i++) cfg->effects[i] = EFFECT_META[i].by_default;
        cfg->intensity = 1.0;
        cfg->cadence = true;
        cfg->dampen = true;
        return true;
    }
    if (strcmp(preset, "minimal") == 0) {
        static const PixySparkEffect minimal_on[] = {
            SPARK_UNKNOWN_FLASH,  SPARK_MISSING_PATH,    SPARK_CLOBBER_WARN,  SPARK_UNCLOSED_MARK,
            SPARK_UNSET_VAR,      SPARK_SUDO_AURA,       SPARK_DANGER_PULSE,  SPARK_BRANCH_GUARD,
            SPARK_SECRET_SHIELD,  SPARK_CONTEXT_FRAME,   SPARK_JOBS_BADGE,    SPARK_DIRENV_PULSE,
            SPARK_LONG_DONE,      SPARK_EXIT_CUE,        SPARK_PANE_STATUS,   SPARK_PROGRESS_BAR,
            SPARK_SYNC_BROADCAST, SPARK_PASSWORD_SHIELD, SPARK_COPY_MODE,     SPARK_SEARCH_MODE,
            SPARK_VI_MODE,        SPARK_VI_OP,           SPARK_CAPTURE_PULSE, SPARK_SCROLL_EDGE,
            SPARK_SHARE_BADGE,    SPARK_RUNNING_PULSE,   SPARK_BELL_RIPPLE,   SPARK_VETO_FLASH,
            SPARK_CHAIN_STOPPED,  SPARK_JOB_NOTIFY,      SPARK_CONFIG_RELOAD, SPARK_RESIZE_EDGE,
            SPARK_TAB_SPARK,      SPARK_TREK_DANGER,     SPARK_TREK_DELETE,   SPARK_TREK_GIT,
            SPARK_TREK_CREATE,    SPARK_TREK_PREVIEW,
        };
        pixy_spark_set_all(cfg, false);
        for (size_t i = 0; i < sizeof(minimal_on) / sizeof(minimal_on[0]); i++) {
            cfg->effects[minimal_on[i]] = true;
        }
        cfg->intensity = 0.85;
        cfg->cadence = false;
        cfg->dampen = true;
        return true;
    }
    if (strcmp(preset, "vivid") == 0) {
        static const PixySparkEffect vivid_extra[] = {
            SPARK_EMBER,   SPARK_PRISM,     SPARK_PORTALS,    SPARK_LIGHTNING,   SPARK_NEON_SWEEP,
            SPARK_IMPLODE, SPARK_SUPERNOVA, SPARK_BLACKHOLE,  SPARK_MATERIALIZE, SPARK_SEISMIC,
            SPARK_ORBIT,   SPARK_SHOCKWAVE, SPARK_VALID_PING,
        };
        for (int i = 0; i < SPARK_EFFECT_COUNT; i++) cfg->effects[i] = EFFECT_META[i].by_default;
        for (size_t i = 0; i < sizeof(vivid_extra) / sizeof(vivid_extra[0]); i++) {
            cfg->effects[vivid_extra[i]] = true;
        }
        cfg->intensity = 1.25;
        cfg->cadence = true;
        cfg->dampen = true;
        return true;
    }
    return false;
}

static bool name_matches(const char *a, const char *b) {
    while (*a && *b) {
        char ca = (*a == '_') ? '-' : *a;
        char cb = (*b == '_') ? '-' : *b;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
        if (ca != cb) return false;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int pixy_spark_effect_by_name(const char *name) {
    if (!name || !*name) return -1;
    for (int i = 0; i < SPARK_EFFECT_COUNT; i++) {
        if (name_matches(name, EFFECT_META[i].name)) return i;
    }
    return -1;
}

const char *pixy_spark_effect_name(int index) {
    if (index < 0 || index >= SPARK_EFFECT_COUNT) return NULL;
    return EFFECT_META[index].name;
}

bool pixy_spark_effect_default(int index) {
    if (index < 0 || index >= SPARK_EFFECT_COUNT) return false;
    return EFFECT_META[index].by_default;
}

PixySparkState *pixy_spark_new(const PixySparkConfig *cfg) {
    PixySparkState *s = calloc(1, sizeof(PixySparkState));
    if (!s) return NULL;
    if (cfg) s->config = *cfg;
    else pixy_spark_config_defaults(&s->config);
    normalize_config(&s->config);
    return s;
}

void pixy_spark_free(PixySparkState *state) {
    free(state);
}

void pixy_spark_set_config(PixySparkState *state, const PixySparkConfig *cfg) {
    if (!state || !cfg) return;
    state->config = *cfg;
    normalize_config(&state->config);
}

void pixy_spark_register_custom(PixySparkState *state, const char *topic, const char *action,
                                int32_t duration_ms, int lua_ref) {
    if (!state || !action || !action[0] || state->custom_count >= MAX_CUSTOM_DEFS) return;
    CustomSparkDef *d = &state->custom[state->custom_count++];
    const char *t = (topic && topic[0]) ? topic : "edit";
    copy_str(d->topic, sizeof(d->topic), t, strlen(t));
    copy_str(d->action, sizeof(d->action), action, strlen(action));
    d->duration_ms = duration_ms > 40 ? duration_ms : 320;
    d->lua_ref = lua_ref;
}

/* ----------------------------------------------------- pane & pool helpers */

static PaneHistory *pane_hist(PixySparkState *s, const char *pane) {
    int empty = -1;
    for (int i = 0; i < MAX_PANES; i++) {
        if (s->panes[i].pane[0] && strcmp(s->panes[i].pane, pane) == 0) return &s->panes[i];
        if (empty < 0 && !s->panes[i].pane[0]) empty = i;
    }
    int slot = empty >= 0 ? empty : 0;
    memset(&s->panes[slot], 0, sizeof(PaneHistory));
    copy_str(s->panes[slot].pane, sizeof(s->panes[slot].pane), pane, strlen(pane));
    return &s->panes[slot];
}

static SparkSemanticPane *pane_sem(PixySparkState *s, const char *pane, uint16_t pane_w,
                                   uint16_t pane_h, int cursor_y, bool focused) {
    int empty = -1;
    for (int i = 0; i < MAX_PANES; i++) {
        if (s->semantic[i].pane[0] && strcmp(s->semantic[i].pane, pane) == 0) {
            if (pane_w > 0) s->semantic[i].pane_w = pane_w;
            if (pane_h > 0) s->semantic[i].pane_h = pane_h;
            s->semantic[i].cursor_y = cursor_y;
            s->semantic[i].focused = focused;
            return &s->semantic[i];
        }
        if (empty < 0 && !s->semantic[i].pane[0]) empty = i;
    }
    int slot = empty >= 0 ? empty : 0;
    memset(&s->semantic[slot], 0, sizeof(SparkSemanticPane));
    copy_str(s->semantic[slot].pane, sizeof(s->semantic[slot].pane), pane, strlen(pane));
    s->semantic[slot].pane_w = pane_w > 0 ? pane_w : 80;
    s->semantic[slot].pane_h = pane_h > 0 ? pane_h : 24;
    s->semantic[slot].cursor_y = cursor_y;
    s->semantic[slot].focused = focused;
    return &s->semantic[slot];
}

static SparkSemanticPane *find_pane_sem(PixySparkState *s, const char *pane) {
    for (int i = 0; i < MAX_PANES; i++) {
        if (s->semantic[i].pane[0] && strcmp(s->semantic[i].pane, pane) == 0) {
            return &s->semantic[i];
        }
    }
    return NULL;
}

static void clear_pane_cmd_semantic(PixySparkState *s, const char *pane) {
    SparkSemanticPane *sp = find_pane_sem(s, pane);
    if (!sp) return;
    sp->elevated_active = false;
    sp->danger_active = false;
    sp->unclosed_active = false;
    sp->secret_active = false;
    sp->branch_active = false;
    sp->vi_op = '\0';
}

static void clear_pane(PixySparkState *s, const char *pane) {
    for (int i = 0; i < MAX_INSTANCES; i++) {
        if (s->items[i].active && strcmp(s->items[i].pane, pane) == 0) {
            s->items[i].active = false;
        }
    }
    clear_pane_cmd_semantic(s, pane);
    SparkSemanticPane *sp = find_pane_sem(s, pane);
    if (sp) sp->trek_danger_active = false;
}

static SparkInstance *alloc_slot(PixySparkState *s, const char *pane, uint16_t pane_w,
                                 uint16_t pane_h, int64_t now_ms, int32_t duration_ms,
                                 uint32_t tag) {
    int slot = -1;
    int oldest = 0;
    int64_t oldest_ms = s->items[0].start_ms;
    for (int i = 0; i < MAX_INSTANCES; i++) {
        if (!s->items[i].active) {
            slot = i;
            break;
        }
        if (s->items[i].start_ms < oldest_ms) {
            oldest_ms = s->items[i].start_ms;
            oldest = i;
        }
    }
    if (slot < 0) slot = oldest;
    SparkInstance *inst = &s->items[slot];
    memset(inst, 0, sizeof(*inst));
    inst->active = true;
    copy_str(inst->pane, sizeof(inst->pane), pane, strlen(pane));
    inst->pane_w = pane_w;
    inst->pane_h = pane_h;
    inst->start_ms = now_ms;
    int32_t eff_dur = (int32_t)round((double)duration_ms / s->config.speed);
    if (eff_dur < 40) eff_dur = 40;
    inst->duration_ms = eff_dur;
    inst->scale = s->config.scale;
    inst->intensity = s->config.intensity;
    inst->seed = hash_u32(++s->seq ^ (uint32_t)now_ms ^ (tag << 8));
    return inst;
}

static SparkInstance *spawn_effect(PixySparkState *s, PixySparkEffect eff, const char *pane,
                                   uint16_t pane_w, uint16_t pane_h, int64_t now_ms,
                                   int32_t duration_ms) {
    if (!s->config.enabled || !s->config.effects[eff]) return NULL;
    SparkInstance *inst = alloc_slot(s, pane, pane_w, pane_h, now_ms, duration_ms, (uint32_t)eff);
    inst->effect = eff;
    return inst;
}

static void spawn_custom(PixySparkState *s, const char *topic, const char *action, const char *pane,
                         uint16_t pane_w, uint16_t pane_h, int64_t now_ms, int x0, int y0, int x1,
                         int y1, int dir, int word_len, int prefix, int status, uint64_t cmd_ms,
                         bool wrapped, const char *text, size_t tlen, const char *alt,
                         size_t alen) {
    if (!s->config.enabled || s->custom_count == 0) return;
    for (size_t i = 0; i < s->custom_count; i++) {
        const CustomSparkDef *d = &s->custom[i];
        bool topic_ok = (strcmp(d->topic, "*") == 0 || strcmp(d->topic, topic) == 0);
        bool act_ok = (strcmp(d->action, "*") == 0 || strcmp(d->action, action) == 0);
        if (!topic_ok || !act_ok) continue;
        SparkInstance *in =
            alloc_slot(s, pane, pane_w, pane_h, now_ms, d->duration_ms, (uint32_t)(1000u + i));
        in->is_custom = true;
        in->lua_ref = d->lua_ref;
        in->allow_alt_screen = (strcmp(topic, "edit") != 0 && strcmp(topic, "cmd") != 0);
        in->x0 = x0;
        in->y0 = y0;
        in->x1 = x1;
        in->y1 = y1;
        in->dir = dir;
        in->word_len = word_len;
        in->prefix = prefix;
        in->status = status;
        in->cmd_ms = cmd_ms;
        in->wrapped = wrapped;
        copy_str(in->text, sizeof(in->text), text, tlen);
        copy_str(in->alt, sizeof(in->alt), alt, alen);
    }
}

static const char *json_str_field(const PixyJson *obj, const char *key, size_t *len_out) {
    const PixyJson *v = pixy_json_get(obj, key);
    if (!v || pixy_json_kind(v) != PIXY_JSON_STRING) {
        if (len_out) *len_out = 0;
        return NULL;
    }
    return pixy_json_string(v, len_out);
}

static int json_int_field(const PixyJson *obj, const char *key, int fallback) {
    const PixyJson *v = pixy_json_get(obj, key);
    if (!v || pixy_json_kind(v) != PIXY_JSON_NUMBER) return fallback;
    return (int)pixy_json_number(v);
}

static int64_t json_i64_field(const PixyJson *obj, const char *key, int64_t fallback) {
    const PixyJson *v = pixy_json_get(obj, key);
    if (!v || pixy_json_kind(v) != PIXY_JSON_NUMBER) return fallback;
    return (int64_t)pixy_json_number(v);
}

static bool json_bool_field(const PixyJson *obj, const char *key, bool fallback) {
    const PixyJson *v = pixy_json_get(obj, key);
    if (!v || pixy_json_kind(v) != PIXY_JSON_BOOL) return fallback;
    return pixy_json_bool(v);
}

void pixy_spark_set_palette(PixySparkState *state, const PixyJson *req) {
    if (!state || !req) return;
    SparkTermPalette tp;
    memset(&tp, 0, sizeof(tp));
    size_t len = 0;
    const char *fg_s = json_str_field(req, "fg", &len);
    if (fg_s && parse_hex_color(fg_s, len, &tp.fg)) tp.has_fg = true;
    const char *bg_s = json_str_field(req, "bg", &len);
    if (bg_s && parse_hex_color(bg_s, len, &tp.bg)) tp.has_bg = true;

    const PixyJson *colors = pixy_json_get(req, "colors");
    if (colors && pixy_json_kind(colors) == PIXY_JSON_OBJECT) {
        size_t n = pixy_json_count(colors);
        for (size_t i = 0; i < n; i++) {
            size_t klen = 0, vlen = 0;
            const char *k = pixy_json_key(colors, i, &klen);
            const char *v = pixy_json_string(pixy_json_at(colors, i), &vlen);
            if (!k || klen == 0 || klen > 3 || !v) continue;
            int idx = 0;
            bool ok = true;
            for (size_t j = 0; j < klen; j++) {
                if (k[j] < '0' || k[j] > '9') {
                    ok = false;
                    break;
                }
                idx = idx * 10 + (k[j] - '0');
            }
            if (!ok || idx < 0 || idx > 255) continue;
            if (parse_hex_color(v, vlen, &tp.c[idx])) tp.has[idx] = true;
        }
    }
    tp.active = tp.has_fg || tp.has_bg || tp.has[1] || tp.has[4];
    tp.is_lule = tp.has[37] && (int)tp.c[37].r > (int)tp.c[37].g + 40 &&
                 (int)tp.c[37].r > (int)tp.c[37].b + 40;
    state->term_pal = tp;
}

static void spawn_clear_trail(PixySparkState *s, SparkSemanticPane *sp, const char *pane,
                              uint16_t pane_w, uint16_t pane_h, int64_t now_ms, int cx, int cy) {
    if (sp && sp->last_clear_ms != 0 && now_ms - sp->last_clear_ms >= 0 &&
        now_ms - sp->last_clear_ms < 180) {
        return;
    }
    if (sp) sp->last_clear_ms = now_ms;
    SparkInstance *in = spawn_effect(s, SPARK_CLEAR_TRAIL, pane, pane_w, pane_h, now_ms, 620);
    if (in) {
        in->x0 = cx;
        in->y0 = cy;
    }
}

/* --------------------------------------------------------- event ingestion */

void pixy_spark_ingest(PixySparkState *s, const PixyJson *req) {
    if (!s || !req || !s->config.enabled) return;

    size_t topic_len = 0;
    const char *topic_raw = json_str_field(req, "topic", &topic_len);
    if (!topic_raw || topic_len == 0) return;
    char topic[16];
    copy_str(topic, sizeof(topic), topic_raw, topic_len);

    size_t pane_len = 0;
    const char *pane_raw = json_str_field(req, "pane", &pane_len);
    char pane[33];
    copy_str(pane, sizeof(pane), pane_raw ? pane_raw : "default", pane_raw ? pane_len : 7);

    bool alt_screen = json_bool_field(req, "alt_screen", false);
    if (alt_screen && (strcmp(topic, "edit") == 0 || strcmp(topic, "cmd") == 0)) {
        clear_pane(s, pane);
        return;
    }

    int64_t now_ms = json_i64_field(req, "now_ms", 0);
    uint16_t pane_w = (uint16_t)json_int_field(req, "pane_w", 80);
    uint16_t pane_h = (uint16_t)json_int_field(req, "pane_h", 24);
    int cx = json_int_field(req, "cursor_x", 0);
    int cy = json_int_field(req, "cursor_y", 0);
    bool focused = json_bool_field(req, "focused", true);

    const PixyJson *data = pixy_json_get(req, "data");
    if (!data || pixy_json_kind(data) != PIXY_JSON_OBJECT) return;

    size_t act_len = 0;
    const char *action = json_str_field(data, "action", &act_len);
    if (!action || act_len == 0) return;

    if (strcmp(topic, "pane") == 0) {
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        if (strcmp(action, "focus") == 0) {
            sp->focused = true;
            if (sp->pane_status == 3) sp->pane_status = 0;
            SparkInstance *in =
                spawn_effect(s, SPARK_FOCUS_FRAME, pane, pane_w, pane_h, now_ms, 340);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
            }
            int sw = json_int_field(data, "screen_w", 0);
            int sh = json_int_field(data, "screen_h", 0);
            int pw = json_int_field(data, "prev_w", 0);
            int nw = json_int_field(data, "next_w", 0);
            if (sw > 0 && sh > 0 && pw > 0 && nw > 0) {
                int px = json_int_field(data, "prev_x", 0);
                int py = json_int_field(data, "prev_y", 0);
                int ph = json_int_field(data, "prev_h", 1);
                int nx = json_int_field(data, "next_x", 0);
                int ny = json_int_field(data, "next_y", 0);
                int nh = json_int_field(data, "next_h", 1);
                int hx0 = px + pw / 2, hy0 = py + ph / 2;
                int hx1 = nx + nw / 2, hy1 = ny + nh / 2;
                if (nx >= px + pw) {
                    int oy0 = py > ny ? py : ny;
                    int oy1 = (py + ph) < (ny + nh) ? (py + ph) : (ny + nh);
                    int my = (oy0 + oy1) / 2;
                    int dx = nx - 1;
                    hx0 = dx - 2;
                    hx1 = dx + 2;
                    hy0 = my;
                    hy1 = my;
                } else if (px >= nx + nw) {
                    int oy0 = py > ny ? py : ny;
                    int oy1 = (py + ph) < (ny + nh) ? (py + ph) : (ny + nh);
                    int my = (oy0 + oy1) / 2;
                    int dx = px - 1;
                    hx0 = dx + 2;
                    hx1 = dx - 2;
                    hy0 = my;
                    hy1 = my;
                } else if (ny >= py + ph) {
                    int ox0 = px > nx ? px : nx;
                    int ox1 = (px + pw) < (nx + nw) ? (px + pw) : (nx + nw);
                    int mx = (ox0 + ox1) / 2;
                    int dy = ny - 1;
                    hx0 = mx;
                    hx1 = mx;
                    hy0 = dy - 1;
                    hy1 = dy + 1;
                } else if (py >= ny + nh) {
                    int ox0 = px > nx ? px : nx;
                    int ox1 = (px + pw) < (nx + nw) ? (px + pw) : (nx + nw);
                    int mx = (ox0 + ox1) / 2;
                    int dy = py - 1;
                    hx0 = mx;
                    hx1 = mx;
                    hy0 = dy + 1;
                    hy1 = dy - 1;
                }
                SparkInstance *hop = spawn_effect(s, SPARK_FOCUS_HOP, "__screen__", (uint16_t)sw,
                                                  (uint16_t)sh, now_ms, 280);
                if (hop) {
                    hop->x0 = hx0;
                    hop->y0 = hy0;
                    hop->x1 = hx1;
                    hop->y1 = hy1;
                }
            }
        } else if (strcmp(action, "zoom") == 0) {
            bool active = json_bool_field(data, "active", false);
            sp->zoom_active = active;
            SparkInstance *in =
                spawn_effect(s, SPARK_ZOOM_BURST, pane, pane_w, pane_h, now_ms, 360);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = active ? 1 : 0;
            }
            SparkInstance *swave =
                spawn_effect(s, SPARK_ZOOM_SHOCKWAVE, pane, pane_w, pane_h, now_ms, 440);
            if (swave) {
                swave->x0 = cx;
                swave->y0 = cy;
                swave->status = active ? 1 : 0;
            }
        } else if (strcmp(action, "password") == 0) {
            sp->password_active = json_bool_field(data, "active", false);
        } else if (strcmp(action, "scrolled") == 0) {
            sp->scrolled_active = json_bool_field(data, "active", false);
        } else if (strcmp(action, "bell") == 0) {
            SparkInstance *in = spawn_effect(s, SPARK_BELL_RIPPLE, pane, pane_w, pane_h, now_ms,
                                             focused ? 420 : 1200);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->unfocused = !focused;
            }
        } else if (strcmp(action, "clear") == 0) {
            clear_pane(s, pane);
            spawn_clear_trail(s, sp, pane, pane_w, pane_h, now_ms, cx, cy);
        } else if (strcmp(action, "reset") == 0) {
            clear_pane(s, pane);
            sp->progress_state = 0;
            sp->running_active = false;
            spawn_clear_trail(s, sp, pane, pane_w, pane_h, now_ms, cx, cy);
        } else if (strcmp(action, "progress") == 0) {
            size_t sl = 0;
            const char *st = json_str_field(data, "state", &sl);
            int pct = json_int_field(data, "percent", json_int_field(data, "pct", 0));
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;
            sp->progress_pct = (uint8_t)pct;
            sp->progress_ms = now_ms;
            if (!st || strcmp(st, "clear") == 0 || strcmp(st, "inactive") == 0)
                sp->progress_state = 0;
            else if (strcmp(st, "error") == 0) sp->progress_state = 2;
            else if (strcmp(st, "indeterminate") == 0) sp->progress_state = 3;
            else if (strcmp(st, "paused") == 0) sp->progress_state = 4;
            else sp->progress_state = 1;
        } else if (strcmp(action, "status") == 0) {
            size_t sl = 0, nl = 0;
            const char *st = json_str_field(data, "status", &sl);
            const char *note = json_str_field(data, "note", &nl);
            sp->status_ms = now_ms;
            copy_str(sp->status_note, sizeof(sp->status_note), note, nl);
            if (!st || strcmp(st, "idle") == 0) sp->pane_status = 0;
            else if (strcmp(st, "blocked") == 0) sp->pane_status = 2;
            else if (strcmp(st, "done") == 0) sp->pane_status = 3;
            else sp->pane_status = 1;
        } else if (strcmp(action, "observers") == 0) {
            int cnt = json_int_field(data, "count", 0);
            sp->observers_count = cnt > 0 ? cnt : 0;
            sp->observers_blocked = json_bool_field(data, "blocked", false);
        } else if (strcmp(action, "running") == 0) {
            bool active = json_bool_field(data, "active", false);
            if (active) {
                sp->running_active = true;
                sp->running_ms = now_ms;
            } else {
                sp->running_active = false;
                if (sp->last_cmd_end_ms == 0 || now_ms - sp->last_cmd_end_ms > 250 ||
                    now_ms < sp->last_cmd_end_ms) {
                    int status = json_int_field(data, "status", 0);
                    SparkInstance *in;
                    if (status != 0 && (in = spawn_effect(s, SPARK_ERROR_GLITCH, pane, pane_w,
                                                          pane_h, now_ms, 360)) != NULL) {
                        in->x0 = cx;
                        in->y0 = cy;
                        in->status = status;
                    }
                    if ((status == 126 || status == 127 || status == 130 || status == 137 ||
                         status == 139 || status == 141) &&
                        (in = spawn_effect(s, SPARK_EXIT_CUE, pane, pane_w, pane_h, now_ms,
                                           1200)) != NULL) {
                        in->x0 = cx;
                        in->y0 = cy;
                        in->status = status;
                    }
                }
            }
        } else if (strcmp(action, "yank") == 0) {
            int bytes = json_int_field(data, "bytes", 0);
            SparkInstance *in =
                spawn_effect(s, SPARK_COPY_FLASH, pane, pane_w, pane_h, now_ms, 460);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->word_len = bytes;
            }
        } else if (strcmp(action, "capture") == 0) {
            sp->capture_active = json_bool_field(data, "active", false);
            sp->capture_ms = now_ms;
        } else if (strcmp(action, "split") == 0) {
            size_t al = 0;
            const char *axis = json_str_field(data, "axis", &al);
            SparkInstance *in =
                spawn_effect(s, SPARK_SPLIT_FLASH, pane, pane_w, pane_h, now_ms, 320);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = 1;
                in->prefix = (axis && axis[0] == 'v') ? 2 : 8;
            }
            int sw = json_int_field(data, "screen_w", 0);
            int sh = json_int_field(data, "screen_h", 0);
            int dlen = json_int_field(data, "div_len", 0);
            if (sw > 0 && sh > 0 && dlen > 0) {
                SparkInstance *zip = spawn_effect(s, SPARK_SPLIT_ZIP, "__screen__", (uint16_t)sw,
                                                  (uint16_t)sh, now_ms, 340);
                if (zip) {
                    zip->x0 = json_int_field(data, "div_x", 0);
                    zip->y0 = json_int_field(data, "div_y", 0);
                    zip->word_len = dlen;
                    zip->dir = (axis && axis[0] == 'v') ? 1 : 0;
                    zip->status = 0;
                }
                SparkInstance *smat = spawn_effect(s, SPARK_SPLIT_MATRIX, "__screen__",
                                                   (uint16_t)sw, (uint16_t)sh, now_ms, 520);
                if (smat) {
                    smat->x0 = json_int_field(data, "div_x", 0);
                    smat->y0 = json_int_field(data, "div_y", 0);
                    smat->word_len = dlen;
                    smat->dir = (axis && axis[0] == 'v') ? 1 : 0;
                    smat->status = 0;
                }
            }
        } else if (strcmp(action, "float_show") == 0 || strcmp(action, "float_hide") == 0) {
            bool is_hide = strcmp(action, "float_hide") == 0;
            if (!is_hide) {
                SparkInstance *in =
                    spawn_effect(s, SPARK_SPLIT_FLASH, pane, pane_w, pane_h, now_ms, 320);
                if (in) {
                    in->x0 = cx;
                    in->y0 = cy;
                    in->status = 2;
                    in->prefix = 0;
                }
            }
            int sw = json_int_field(data, "screen_w", 0);
            int sh = json_int_field(data, "screen_h", 0);
            int fw = json_int_field(data, "fw", 0);
            int fh = json_int_field(data, "fh", 0);
            if (sw > 0 && sh > 0 && fw > 1 && fh > 1) {
                int fx = json_int_field(data, "fx", 0);
                int fy = json_int_field(data, "fy", 0);
                SparkInstance *pop = spawn_effect(s, SPARK_FLOAT_POP, "__screen__", (uint16_t)sw,
                                                  (uint16_t)sh, now_ms, is_hide ? 480 : 460);
                if (pop) {
                    pop->x0 = fx;
                    pop->y0 = fy;
                    pop->x1 = fx + fw - 1;
                    pop->y1 = fy + fh - 1;
                    pop->status = is_hide ? 1 : 0;
                }
                SparkInstance *mat = spawn_effect(s, SPARK_FLOAT_MATRIX, "__screen__", (uint16_t)sw,
                                                  (uint16_t)sh, now_ms, is_hide ? 680 : 640);
                if (mat) {
                    mat->x0 = fx;
                    mat->y0 = fy;
                    mat->x1 = fx + fw - 1;
                    mat->y1 = fy + fh - 1;
                    mat->status = is_hide ? 1 : 0;
                }
            }
        } else if (strcmp(action, "resize") == 0) {
            size_t el = 0;
            const char *edge = json_str_field(data, "edge", &el);
            int mask = 15;
            if (edge) {
                if (strcmp(edge, "up") == 0) mask = 1;
                else if (strcmp(edge, "down") == 0) mask = 2;
                else if (strcmp(edge, "left") == 0) mask = 4;
                else if (strcmp(edge, "right") == 0) mask = 8;
            }
            SparkInstance *in =
                spawn_effect(s, SPARK_RESIZE_EDGE, pane, pane_w, pane_h, now_ms, 280);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->prefix = mask;
            }
            int sw = json_int_field(data, "screen_w", 0);
            int sh = json_int_field(data, "screen_h", 0);
            int dlen = json_int_field(data, "div_len", 0);
            if (sw > 0 && sh > 0 && dlen > 0) {
                size_t al = 0;
                const char *axis = json_str_field(data, "axis", &al);
                SparkInstance *zip = spawn_effect(s, SPARK_SPLIT_ZIP, "__screen__", (uint16_t)sw,
                                                  (uint16_t)sh, now_ms, 260);
                if (zip) {
                    zip->x0 = json_int_field(data, "div_x", 0);
                    zip->y0 = json_int_field(data, "div_y", 0);
                    zip->word_len = dlen;
                    zip->dir = (axis && axis[0] == 'v') ? 1 : 0;
                    zip->status = 1;
                }
            }
        } else if (strcmp(action, "prompt_jump") == 0) {
            int dir = json_int_field(data, "dir", -1);
            SparkInstance *in =
                spawn_effect(s, SPARK_PROMPT_JUMP, pane, pane_w, pane_h, now_ms, 300);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->dir = dir < 0 ? -1 : 1;
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(topic, "mux") == 0) {
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        if (strcmp(action, "sync") == 0) {
            sp->sync_active = json_bool_field(data, "active", false);
            sp->sync_ms = now_ms;
        } else if (strcmp(action, "tab") == 0) {
            size_t kl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            bool is_bell = kind && kl == 4 && memcmp(kind, "bell", 4) == 0;
            if (!is_bell) {
                SparkInstance *in =
                    spawn_effect(s, SPARK_TAB_SWEEP, pane, pane_w, pane_h, now_ms, 340);
                if (in) {
                    in->x0 = cx;
                    in->y0 = cy;
                    in->dir = json_int_field(data, "dir", 1);
                    in->prefix = json_int_field(data, "tab", 0);
                    in->word_len = json_int_field(data, "count", 0);
                }
            }
            int sw = json_int_field(data, "screen_w", 0);
            int sh = json_int_field(data, "screen_h", 0);
            int tw = json_int_field(data, "tab_w", 0);
            if (sw > 0 && sh > 0 && tw > 0) {
                SparkInstance *ts = spawn_effect(s, SPARK_TAB_SPARK, "__screen__", (uint16_t)sw,
                                                 (uint16_t)sh, now_ms, is_bell ? 880 : 460);
                if (ts) {
                    ts->x0 = json_int_field(data, "tab_x", 0);
                    ts->y0 = json_int_field(data, "tab_y", sh - 1);
                    ts->word_len = tw;
                    ts->dir = json_int_field(data, "dir", 1);
                    ts->prefix = json_int_field(data, "tab", 0);
                    copy_str(ts->text, sizeof(ts->text), kind ? kind : "switch", kind ? kl : 6);
                }
            }
        } else if (strcmp(action, "chip") == 0) {
            SparkInstance *in =
                spawn_effect(s, SPARK_CHIP_SLIDE, pane, pane_w, pane_h, now_ms, 320);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->dir = json_int_field(data, "dir", 1);
                in->prefix = json_int_field(data, "index", 0);
            }
            int sw = json_int_field(data, "screen_w", 0);
            int sh = json_int_field(data, "screen_h", 0);
            int fw = json_int_field(data, "fw", 0);
            int fh = json_int_field(data, "fh", 0);
            if (sw > 0 && sh > 0 && fw > 1 && fh > 1) {
                int fx = json_int_field(data, "fx", 0);
                int fy = json_int_field(data, "fy", 0);
                SparkInstance *cs = spawn_effect(s, SPARK_CHIP_SPARK, "__screen__", (uint16_t)sw,
                                                 (uint16_t)sh, now_ms, 320);
                if (cs) {
                    cs->x0 = fx;
                    cs->y0 = fy;
                    cs->x1 = fx + fw - 1;
                    cs->y1 = fy + fh - 1;
                    cs->dir = json_int_field(data, "dir", 1);
                    cs->prefix = json_int_field(data, "index", 0);
                }
            }
        } else if (strcmp(action, "bar_click") == 0) {
            int sw = json_int_field(data, "screen_w", 0);
            int sh = json_int_field(data, "screen_h", 0);
            if (sw > 0 && sh > 0) {
                SparkInstance *bc = spawn_effect(s, SPARK_BAR_CLICK, "__screen__", (uint16_t)sw,
                                                 (uint16_t)sh, now_ms, 300);
                if (bc) {
                    bc->x0 = json_int_field(data, "x", sw / 2);
                    bc->y0 = json_int_field(data, "y", sh - 1);
                }
            }
        } else if (strcmp(action, "html") == 0) {
            sp->html_active = json_bool_field(data, "active", false);
        } else if (strcmp(action, "config_reload") == 0) {
            bool ok = json_bool_field(data, "ok", true);
            SparkInstance *in =
                spawn_effect(s, SPARK_CONFIG_RELOAD, pane, pane_w, pane_h, now_ms, 460);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = ok ? 1 : 0;
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(topic, "mode") == 0) {
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        if (strcmp(action, "copy") == 0) {
            sp->copy_active = json_bool_field(data, "active", false);
            sp->copy_selecting = json_bool_field(data, "selecting", false);
        } else if (strcmp(action, "search") == 0) {
            sp->search_active = json_bool_field(data, "active", false);
            sp->search_matches = json_int_field(data, "matches", 0);
            sp->search_current = json_int_field(data, "current", 0);
        } else if (strcmp(action, "vi") == 0) {
            size_t ml = 0;
            const char *m = json_str_field(data, "mode", &ml);
            if (m && strcmp(m, "normal") == 0) sp->vi_mode = 1;
            else if (m && strcmp(m, "replace") == 0) sp->vi_mode = 2;
            else {
                sp->vi_mode = 0;
                sp->vi_op = '\0';
            }
        } else if (strcmp(action, "vi_op") == 0) {
            size_t ol = 0;
            const char *op = json_str_field(data, "op", &ol);
            sp->vi_op = (op && ol > 0) ? op[0] : '\0';
            sp->vi_op_x = cx;
            sp->vi_op_y = cy;
        } else if (strcmp(action, "lang") == 0) {
            size_t ll = 0;
            const char *lang = json_str_field(data, "lang", &ll);
            sp->lang_lua = (lang && strcmp(lang, "lua") == 0);
            SparkInstance *in =
                spawn_effect(s, SPARK_LANG_TOGGLE, pane, pane_w, pane_h, now_ms, 420);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                copy_str(in->text, sizeof(in->text), lang, ll);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(topic, "job") == 0) {
        if (strcmp(action, "finish") == 0) {
            int jid = json_int_field(data, "id", 1);
            int status = json_int_field(data, "status", 0);
            size_t tl = 0;
            const char *txt = json_str_field(data, "text", &tl);
            SparkInstance *in =
                spawn_effect(s, SPARK_JOB_NOTIFY, pane, pane_w, pane_h, now_ms, 1000);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->prefix = jid;
                in->status = status;
                copy_str(in->text, sizeof(in->text), txt, tl);
                copy_str(in->alt, sizeof(in->alt), "finish", 6);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, jid, 0,
                         status, 0, false, txt, tl, NULL, 0);
            return;
        }
        if (strcmp(action, "escalated") == 0) {
            size_t kl = 0, tl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            const char *txt = json_str_field(data, "text", &tl);
            SparkInstance *in =
                spawn_effect(s, SPARK_JOB_NOTIFY, pane, pane_w, pane_h, now_ms, 1300);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = 137;
                copy_str(in->text, sizeof(in->text), kind, kl);
                copy_str(in->alt, sizeof(in->alt), "escalated", 9);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         137, 0, false, txt, tl, kind, kl);
            return;
        }
        if (strcmp(action, "stash") == 0) {
            size_t kl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            bool is_fg = kind && strcmp(kind, "fg") == 0;
            SparkInstance *in = spawn_effect(s, SPARK_JOB_STASH, pane, pane_w, pane_h, now_ms, 480);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->dir = is_fg ? -1 : 1;
                copy_str(in->text, sizeof(in->text), kind, kl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy,
                         is_fg ? -1 : 1, 0, 0, 0, 0, false, kind, kl, NULL, 0);
            return;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(topic, "cmd") == 0) {
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        int fdx = json_int_field(data, "from_dx", 0);
        int fdy = json_int_field(data, "from_dy", 0);
        int fx = cx + fdx;
        int fy = cy + fdy;
        int wlen = json_int_field(data, "len", 0);

        if (strcmp(action, "unknown") == 0) {
            size_t wl = 0, sl = 0;
            const char *word = json_str_field(data, "word", &wl);
            const char *sug = json_str_field(data, "suggestion", &sl);
            SparkInstance *in =
                spawn_effect(s, SPARK_UNKNOWN_FLASH, pane, pane_w, pane_h, now_ms, 700);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), word, wl);
                copy_str(in->alt, sizeof(in->alt), sug, sl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, word, wl, sug, sl);
            return;
        }
        if (strcmp(action, "valid") == 0) {
            size_t wl = 0, kl = 0, el = 0;
            const char *word = json_str_field(data, "word", &wl);
            const char *kind = json_str_field(data, "kind", &kl);
            const char *expand = json_str_field(data, "expand", &el);
            SparkInstance *in =
                spawn_effect(s, SPARK_VALID_PING, pane, pane_w, pane_h, now_ms, 260);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), word, wl);
                copy_str(in->alt, sizeof(in->alt), kind, kl);
            }
            if (expand && el > 0 &&
                (in = spawn_effect(s, SPARK_MACRO_PEEK, pane, pane_w, pane_h, now_ms, 480)) !=
                    NULL) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), word, wl);
                copy_str(in->alt, sizeof(in->alt), expand, el);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, word, wl, expand && el > 0 ? expand : kind,
                         expand && el > 0 ? el : kl);
            return;
        }
        if (strcmp(action, "missing_path") == 0) {
            size_t pl = 0;
            const char *path = json_str_field(data, "path", &pl);
            SparkInstance *in =
                spawn_effect(s, SPARK_MISSING_PATH, pane, pane_w, pane_h, now_ms, 650);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), path, pl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, path, pl, NULL, 0);
            return;
        }
        if (strcmp(action, "clobber") == 0) {
            size_t pl = 0;
            const char *path = json_str_field(data, "path", &pl);
            SparkInstance *in =
                spawn_effect(s, SPARK_CLOBBER_WARN, pane, pane_w, pane_h, now_ms, 700);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), path, pl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, path, pl, NULL, 0);
            return;
        }
        if (strcmp(action, "glob_nomatch") == 0) {
            size_t pl = 0;
            const char *pat = json_str_field(data, "pattern", &pl);
            SparkInstance *in =
                spawn_effect(s, SPARK_GLOB_NOMATCH, pane, pane_w, pane_h, now_ms, 650);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), pat, pl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, pat, pl, NULL, 0);
            return;
        }
        if (strcmp(action, "coord") == 0) {
            size_t tl = 0;
            const char *txt = json_str_field(data, "text", &tl);
            SparkInstance *in =
                spawn_effect(s, SPARK_COORD_PING, pane, pane_w, pane_h, now_ms, 340);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), txt, tl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, txt, tl, NULL, 0);
            return;
        }
        if (strcmp(action, "unset_var") == 0) {
            size_t nl = 0;
            const char *name = json_str_field(data, "name", &nl);
            SparkInstance *in = spawn_effect(s, SPARK_UNSET_VAR, pane, pane_w, pane_h, now_ms, 600);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen;
                copy_str(in->text, sizeof(in->text), name, nl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, name, nl, NULL, 0);
            return;
        }
        if (strcmp(action, "operator") == 0) {
            size_t ol = 0;
            const char *op = json_str_field(data, "op", &ol);
            SparkInstance *in =
                spawn_effect(s, SPARK_OPERATOR_GLINT, pane, pane_w, pane_h, now_ms, 280);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->word_len = wlen > 0 ? wlen : (int)ol;
                copy_str(in->text, sizeof(in->text), op, ol);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         0, 0, false, op, ol, NULL, 0);
            return;
        }
        if (strcmp(action, "pair_match") == 0) {
            int ox = cx + json_int_field(data, "open_dx", -1);
            int oy = cy + json_int_field(data, "open_dy", 0);
            int px = cx + json_int_field(data, "close_dx", 0);
            int py = cy + json_int_field(data, "close_dy", 0);
            size_t kl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            SparkInstance *in =
                spawn_effect(s, SPARK_PAIR_GLIMMER, pane, pane_w, pane_h, now_ms, 340);
            if (in) {
                in->x0 = ox;
                in->y0 = oy;
                in->x1 = px;
                in->y1 = py;
                in->wrapped = (oy != py);
                copy_str(in->text, sizeof(in->text), kind, kl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, ox, oy, px, py, 0, 1, 0, 0,
                         0, oy != py, kind, kl, NULL, 0);
            return;
        }
        if (strcmp(action, "chain_stopped") == 0) {
            size_t fl = 0;
            const char *from = json_str_field(data, "from", &fl);
            SparkInstance *in =
                spawn_effect(s, SPARK_CHAIN_STOPPED, pane, pane_w, pane_h, now_ms, 950);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                copy_str(in->text, sizeof(in->text), from, fl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, from, fl, NULL, 0);
            return;
        }
        if (strcmp(action, "veto") == 0) {
            size_t kl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            SparkInstance *in =
                spawn_effect(s, SPARK_VETO_FLASH, pane, pane_w, pane_h, now_ms, 700);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                copy_str(in->text, sizeof(in->text), kind, kl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, kind, kl, NULL, 0);
            return;
        }
        if (strcmp(action, "hist_expand") == 0) {
            bool ok = json_bool_field(data, "ok", true);
            SparkInstance *in =
                spawn_effect(s, SPARK_VETO_FLASH, pane, pane_w, pane_h, now_ms, ok ? 380 : 700);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                copy_str(in->text, sizeof(in->text), ok ? "hist_ok" : "hist_err", ok ? 7 : 8);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         ok ? 0 : 1, 0, false, NULL, 0, NULL, 0);
            return;
        }
        if (strcmp(action, "elevated") == 0) {
            bool active = json_bool_field(data, "active", false);
            sp->elevated_active = active;
            if (active) {
                size_t wl = 0;
                const char *word = json_str_field(data, "word", &wl);
                sp->elev_x0 = fx;
                sp->elev_y0 = fy;
                sp->elev_len = wlen > 0 ? wlen : 4;
                sp->elev_ms = now_ms;
                copy_str(sp->elev_word, sizeof(sp->elev_word), word, wl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         active ? 1 : 0, 0, false, sp->elev_word, strlen(sp->elev_word), NULL, 0);
            return;
        }
        if (strcmp(action, "danger") == 0) {
            bool active = json_bool_field(data, "active", false);
            sp->danger_active = active;
            if (active) {
                size_t kl = 0, svl = 0, tl = 0;
                const char *kind = json_str_field(data, "kind", &kl);
                const char *sev = json_str_field(data, "severity", &svl);
                const char *txt = json_str_field(data, "text", &tl);
                sp->danger_x0 = fx;
                sp->danger_y0 = fy;
                sp->danger_len = wlen > 0 ? wlen : 4;
                sp->danger_ms = now_ms;
                copy_str(sp->danger_kind, sizeof(sp->danger_kind), kind, kl);
                copy_str(sp->danger_sev, sizeof(sp->danger_sev), sev, svl);
                copy_str(sp->danger_text, sizeof(sp->danger_text), txt, tl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0,
                         active ? 1 : 0, 0, false, sp->danger_text, strlen(sp->danger_text),
                         sp->danger_kind, strlen(sp->danger_kind));
            return;
        }
        if (strcmp(action, "unclosed") == 0) {
            bool active = json_bool_field(data, "active", false);
            sp->unclosed_active = active;
            if (active) {
                size_t kl = 0;
                const char *kind = json_str_field(data, "kind", &kl);
                sp->unclosed_x0 = fx;
                sp->unclosed_y0 = fy;
                copy_str(sp->unclosed_kind, sizeof(sp->unclosed_kind), kind, kl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, 1, 0,
                         active ? 1 : 0, 0, false, sp->unclosed_kind, strlen(sp->unclosed_kind),
                         NULL, 0);
            return;
        }
        if (strcmp(action, "secret") == 0) {
            sp->secret_active = json_bool_field(data, "active", false);
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         sp->secret_active ? 1 : 0, 0, false, NULL, 0, NULL, 0);
            return;
        }
        if (strcmp(action, "branch_guard") == 0) {
            bool active = json_bool_field(data, "active", false);
            sp->branch_active = active;
            if (active) {
                size_t bl = 0, cl = 0;
                const char *branch = json_str_field(data, "branch", &bl);
                const char *cmd = json_str_field(data, "cmd", &cl);
                copy_str(sp->branch_name, sizeof(sp->branch_name), branch, bl);
                copy_str(sp->branch_cmd, sizeof(sp->branch_cmd), cmd, cl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         active ? 1 : 0, 0, false, sp->branch_name, strlen(sp->branch_name),
                         sp->branch_cmd, strlen(sp->branch_cmd));
            return;
        }
        if (strcmp(action, "trash") == 0) {
            size_t ml = 0;
            const char *mode = json_str_field(data, "mode", &ml);
            int count = json_int_field(data, "count", 1);
            bool destroy = mode && strcmp(mode, "destroy") == 0;
            SparkInstance *in =
                spawn_effect(s, SPARK_TRASH_WHOOSH, pane, pane_w, pane_h, now_ms, 520);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = destroy ? 1 : 0;
                in->word_len = count > 0 ? count : 1;
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, count,
                         0, destroy ? 1 : 0, 0, false, mode, ml, NULL, 0);
            return;
        }
        if (strcmp(action, "make") == 0) {
            size_t pl = 0;
            const char *phase = json_str_field(data, "phase", &pl);
            bool ok = json_bool_field(data, "ok", true);
            int st = (phase && strcmp(phase, "start") == 0) ? 2 : (ok ? 1 : 0);
            SparkInstance *in = spawn_effect(s, SPARK_MAKE_FORGE, pane, pane_w, pane_h, now_ms,
                                             st == 2 ? 380 : 620);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = st;
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         st, 0, false, phase, pl, NULL, 0);
            return;
        }
        if (strcmp(action, "rewrite") == 0) {
            SparkInstance *in =
                spawn_effect(s, SPARK_REWRITE_WINK, pane, pane_w, pane_h, now_ms, 360);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, NULL, 0, NULL, 0);
            return;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0, 0,
                     0, false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(topic, "env") == 0) {
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        if (strcmp(action, "context") == 0) {
            sp->env_root = json_bool_field(data, "root", false);
            sp->env_ssh = json_bool_field(data, "ssh", false);
            sp->env_prod = json_bool_field(data, "prod", false);
            sp->env_nix = json_bool_field(data, "nix", false);
            size_t ll = 0;
            const char *lbl = json_str_field(data, "label", &ll);
            copy_str(sp->env_label, sizeof(sp->env_label), lbl, ll);
            sp->env_active = sp->env_root || sp->env_ssh || sp->env_prod || sp->env_nix;
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, sp->env_label, strlen(sp->env_label), NULL, 0);
            return;
        }
        if (strcmp(action, "direnv") == 0) {
            size_t sl = 0, dl = 0;
            const char *st = json_str_field(data, "state", &sl);
            const char *dir = json_str_field(data, "dir", &dl);
            SparkInstance *in =
                spawn_effect(s, SPARK_DIRENV_PULSE, pane, pane_w, pane_h, now_ms, 650);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                copy_str(in->text, sizeof(in->text), st, sl);
                copy_str(in->alt, sizeof(in->alt), dir, dl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, st, sl, dir, dl);
            return;
        }
        if (strcmp(action, "jobs") == 0) {
            int running = json_int_field(data, "running", 0);
            int stopped = json_int_field(data, "stopped", 0);
            sp->jobs_running = running > 0 ? (uint32_t)running : 0;
            sp->jobs_stopped = stopped > 0 ? (uint32_t)stopped : 0;
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, running,
                         stopped, 0, 0, false, NULL, 0, NULL, 0);
            return;
        }
        if (strcmp(action, "cd") == 0) {
            bool is_git = json_bool_field(data, "git", false);
            size_t dl = 0;
            const char *dir = json_str_field(data, "dir", &dl);
            SparkInstance *in = spawn_effect(s, SPARK_CD_SWEEP, pane, pane_w, pane_h, now_ms, 300);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = is_git ? 1 : 0;
                copy_str(in->text, sizeof(in->text), dir, dl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         is_git ? 1 : 0, 0, false, dir, dl, NULL, 0);
            return;
        }
        if (strcmp(action, "secret_access") == 0) {
            bool ok = json_bool_field(data, "ok", true);
            size_t sl = 0, hl = 0;
            const char *store = json_str_field(data, "store", &sl);
            const char *how = json_str_field(data, "how", &hl);
            SparkInstance *in =
                spawn_effect(s, SPARK_SECRET_PULSE, pane, pane_w, pane_h, now_ms, 550);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = ok ? 1 : 0;
                copy_str(in->text, sizeof(in->text), store, sl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         ok ? 1 : 0, 0, false, store, sl, how, hl);
            return;
        }
        if (strcmp(action, "sync") == 0) {
            size_t kl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            SparkInstance *in =
                spawn_effect(s, SPARK_SYNC_PULSE, pane, pane_w, pane_h, now_ms, 460);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                copy_str(in->text, sizeof(in->text), kind, kl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, kind, kl, NULL, 0);
            return;
        }
        if (strcmp(action, "scratch") == 0) {
            size_t kl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            bool is_kill = kind && strcmp(kind, "kill") == 0;
            SparkInstance *in =
                spawn_effect(s, SPARK_SCRATCH_PORTAL, pane, pane_w, pane_h, now_ms, 540);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = is_kill ? 1 : 0;
                copy_str(in->text, sizeof(in->text), kind, kl);
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         is_kill ? 1 : 0, 0, false, kind, kl, NULL, 0);
            return;
        }
        if (strcmp(action, "mark") == 0) {
            size_t kl = 0;
            const char *kind = json_str_field(data, "kind", &kl);
            int st = 1;
            if (kind && strcmp(kind, "unset") == 0) st = 0;
            else if (kind && strcmp(kind, "keep") == 0) st = 2;
            SparkInstance *in = spawn_effect(s, SPARK_MARK_PIN, pane, pane_w, pane_h, now_ms, 400);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = st;
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         st, 0, false, kind, kl, NULL, 0);
            return;
        }
        if (strcmp(action, "nav") == 0) {
            SparkInstance *in = spawn_effect(s, SPARK_NAV_WARP, pane, pane_w, pane_h, now_ms, 420);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, NULL, 0, NULL, 0);
            return;
        }
        if (strcmp(action, "ssh") == 0) {
            bool sec = json_bool_field(data, "secrets", true);
            SparkInstance *in =
                spawn_effect(s, SPARK_SSH_TUNNEL, pane, pane_w, pane_h, now_ms, 580);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->status = sec ? 1 : 0;
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                         sec ? 1 : 0, 0, false, NULL, 0, NULL, 0);
            return;
        }
        if (strcmp(action, "idle") == 0) {
            SparkInstance *in =
                spawn_effect(s, SPARK_IDLE_DRIFT, pane, pane_w, pane_h, now_ms, 1800);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
            }
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0,
                         0, false, NULL, 0, NULL, 0);
            return;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(topic, "trek") == 0) {
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        int ey = json_int_field(data, "y", cy);
        int ex = json_int_field(data, "x", cx);
        int fy = json_int_field(data, "from_y", ey);
        size_t tl = 0, kl = 0;
        const char *txt = json_str_field(data, "text", &tl);
        const char *kind = json_str_field(data, "kind", &kl);

        if (strcmp(action, "exit") == 0) {
            sp->trek_danger_active = false;
            clear_pane(s, pane);
            return;
        }
        if (strcmp(action, "danger") == 0) {
            bool active = json_bool_field(data, "active", false);
            sp->trek_danger_active = active;
            sp->trek_danger_ms = now_ms;
            copy_str(sp->trek_danger_kind, sizeof(sp->trek_danger_kind), kind ? kind : "delete",
                     kind ? kl : 6);
            spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, ex, ey, ex, fy, 0, 0, 0,
                         active ? 1 : 0, 0, false, txt, tl, kind, kl);
            return;
        }
        SparkInstance *in = NULL;
        if (strcmp(action, "move") == 0) {
            bool dampened = s->config.dampen && sp->last_trek_move_ms != 0 &&
                            now_ms - sp->last_trek_move_ms >= 0 &&
                            now_ms - sp->last_trek_move_ms < 55;
            sp->last_trek_move_ms = now_ms;
            if (!dampened) {
                in = spawn_effect(s, SPARK_TREK_GLIDE, pane, pane_w, pane_h, now_ms, 180);
                if (in) {
                    in->x0 = ex > 0 ? ex : 4;
                    in->y0 = ey;
                    in->y1 = fy;
                    in->status = json_bool_field(data, "is_dir", false) ? 1 : 0;
                    copy_str(in->text, sizeof(in->text), kind, kl);
                }
            }
        } else if (strcmp(action, "cd") == 0) {
            size_t dl = 0;
            const char *dstr = json_str_field(data, "dir", &dl);
            int dir = (dstr && strcmp(dstr, "out") == 0) ? -1 : 1;
            in = spawn_effect(s, SPARK_TREK_WARP, pane, pane_w, pane_h, now_ms, 360);
            if (in) {
                in->x0 = ex > 0 ? ex : 5;
                in->y0 = ey;
                in->dir = dir;
            }
        } else if (strcmp(action, "fold") == 0) {
            bool open = json_bool_field(data, "open", true);
            bool all = json_bool_field(data, "all", false);
            in = spawn_effect(s, SPARK_TREK_FOLD, pane, pane_w, pane_h, now_ms, 320);
            if (in) {
                in->x0 = ex > 0 ? ex : 5;
                in->y0 = ey;
                in->dir = open ? 1 : -1;
                in->wrapped = all;
            }
        } else if (strcmp(action, "tab") == 0) {
            in = spawn_effect(s, SPARK_TREK_TAB, pane, pane_w, pane_h, now_ms, 300);
            if (in) {
                in->x0 = 1;
                in->y0 = ey;
                in->y1 = fy;
            }
        } else if (strcmp(action, "preview_follow") == 0) {
            in = spawn_effect(s, SPARK_TREK_PREVIEW, pane, pane_w, pane_h, now_ms, 340);
            if (in) {
                in->x0 = pane_w > 0 ? (int)pane_w - 1 : 0;
                in->y0 = ey;
                in->dir = 1;
                copy_str(in->text, sizeof(in->text), kind, kl);
            }
        } else if (strcmp(action, "toggle") == 0) {
            size_t wl = 0;
            const char *what = json_str_field(data, "what", &wl);
            bool on = json_bool_field(data, "on", true);
            if (what && strcmp(what, "preview") == 0) {
                in = spawn_effect(s, SPARK_TREK_PREVIEW, pane, pane_w, pane_h, now_ms, 380);
                if (in) {
                    in->x0 = pane_w > 0 ? (int)pane_w - 1 : 0;
                    in->y0 = ey;
                    in->dir = on ? 1 : -1;
                    copy_str(in->text, sizeof(in->text), kind, kl);
                }
            } else {
                in = spawn_effect(s, SPARK_TREK_MODE, pane, pane_w, pane_h, now_ms, 320);
                if (in) {
                    in->x0 = ex;
                    in->y0 = ey;
                    in->status = (what && strcmp(what, "hidden") == 0) ? 1 : 0;
                }
            }
        } else if (strcmp(action, "create") == 0) {
            in = spawn_effect(s, SPARK_TREK_CREATE, pane, pane_w, pane_h, now_ms, 460);
            if (in) {
                in->x0 = ex > 0 ? ex : 6;
                in->y0 = ey;
                in->status = (kind && strcmp(kind, "dir") == 0) ? 1 : 0;
            }
        } else if (strcmp(action, "rename") == 0) {
            in = spawn_effect(s, SPARK_TREK_RENAME, pane, pane_w, pane_h, now_ms, 380);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
            }
        } else if (strcmp(action, "yank") == 0) {
            in = spawn_effect(s, SPARK_TREK_YANK, pane, pane_w, pane_h, now_ms, 340);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
            }
        } else if (strcmp(action, "delete") == 0 || strcmp(action, "discard") == 0) {
            sp->trek_danger_active = false;
            in = spawn_effect(s, SPARK_TREK_DELETE, pane, pane_w, pane_h, now_ms, 520);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
                in->status = strcmp(action, "discard") == 0 ? 1 : 0;
            }
        } else if (strcmp(action, "stage") == 0) {
            bool staged = json_bool_field(data, "staged", true);
            in = spawn_effect(s, SPARK_TREK_GIT, pane, pane_w, pane_h, now_ms, 340);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
                in->status = staged ? 1 : 0;
            }
        } else if (strcmp(action, "commit") == 0) {
            bool ok = json_bool_field(data, "ok", true);
            in = spawn_effect(s, SPARK_TREK_GIT, pane, pane_w, pane_h, now_ms, ok ? 560 : 340);
            if (in) {
                in->x0 = ex > 0 ? ex : 8;
                in->y0 = ey;
                in->status = ok ? 2 : 3;
            }
        } else if (strcmp(action, "refresh") == 0) {
            in = spawn_effect(s, SPARK_TREK_SCAN, pane, pane_w, pane_h, now_ms, 360);
            if (in) {
                in->x0 = 4;
                in->y0 = 1;
            }
        } else if (strcmp(action, "boundary") == 0) {
            size_t el = 0;
            const char *edge = json_str_field(data, "edge", &el);
            in = spawn_effect(s, SPARK_TREK_BOUNCE, pane, pane_w, pane_h, now_ms, 260);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
                in->dir = (edge && strcmp(edge, "bottom") == 0) ? 1 : -1;
            }
        } else if (strcmp(action, "open") == 0 || strcmp(action, "error") == 0) {
            in = spawn_effect(s, SPARK_TREK_MODE, pane, pane_w, pane_h, now_ms, 360);
            if (in) {
                in->x0 = ex > 0 ? ex : 8;
                in->y0 = ey;
                in->status = strcmp(action, "error") == 0 ? 3 : 2;
            }
        } else if (strcmp(action, "enter") == 0) {
            in = spawn_effect(s, SPARK_TREK_BOOT, pane, pane_w, pane_h, now_ms, 520);
            if (in) {
                in->x0 = 0;
                in->y0 = 0;
            }
        } else if (strcmp(action, "dialog") == 0) {
            bool open = json_bool_field(data, "open", true);
            int dw = json_int_field(data, "w", 0);
            int dh = json_int_field(data, "h", 0);
            in = spawn_effect(s, SPARK_TREK_DIALOG, pane, pane_w, pane_h, now_ms, 380);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
                in->x1 = dw > 1 ? ex + dw - 1 : (pane_w > 4 ? (int)pane_w - 3 : ex + 4);
                in->y1 = dh > 1 ? ey + dh - 1 : (pane_h > 4 ? (int)pane_h - 3 : ey + 4);
                in->dir = open ? 1 : -1;
                copy_str(in->text, sizeof(in->text), kind, kl);
            }
        } else if (strcmp(action, "type") == 0) {
            in = spawn_effect(s, SPARK_TREK_TYPE, pane, pane_w, pane_h, now_ms, 220);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
            }
        } else if (strcmp(action, "click") == 0) {
            in = spawn_effect(s, SPARK_TREK_CLICK, pane, pane_w, pane_h, now_ms, 300);
            if (in) {
                in->x0 = ex;
                in->y0 = ey;
            }
        } else if (strcmp(action, "scroll") == 0) {
            size_t dl = 0;
            const char *dstr = json_str_field(data, "dir", &dl);
            in = spawn_effect(s, SPARK_TREK_SCROLL, pane, pane_w, pane_h, now_ms, 240);
            if (in) {
                in->x0 = pane_w > 0 ? (int)pane_w - 1 : 0;
                in->y0 = ey;
                in->dir = (dstr && strcmp(dstr, "up") == 0) ? -1 : 1;
            }
        } else if (strcmp(action, "commit_pick") == 0) {
            in = spawn_effect(s, SPARK_TREK_GRAPH, pane, pane_w, pane_h, now_ms, 420);
            if (in) {
                in->x0 = ex > 0 ? ex : 6;
                in->y0 = ey;
            }
        }
        if (in) in->allow_alt_screen = true;
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, ex, ey, ex, fy, 0, 0, 0, 0, 0,
                     false, txt, tl, kind, kl);
        return;
    }

    if (strcmp(topic, "user") == 0) {
        size_t tl = 0;
        const char *txt = json_str_field(data, "text", &tl);
        SparkInstance *in = spawn_effect(s, SPARK_USER_SPARK, pane, pane_w, pane_h, now_ms, 500);
        if (in) {
            in->x0 = cx;
            in->y0 = cy;
            copy_str(in->text, sizeof(in->text), txt, tl);
            copy_str(in->alt, sizeof(in->alt), action, act_len);
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, txt, tl, action, act_len);
        return;
    }

    if (strcmp(topic, "edit") != 0) {
        size_t tl = 0;
        const char *txt = json_str_field(data, "text", &tl);
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, txt, tl, NULL, 0);
        return;
    }

    PaneHistory *ph = pane_hist(s, pane);
    SparkSemanticPane *edit_sp = find_pane_sem(s, pane);
    if (edit_sp) {
        edit_sp->cursor_y = cy;
        if (pane_w > 0) edit_sp->pane_w = pane_w;
        if (pane_h > 0) edit_sp->pane_h = pane_h;
    }
    if (edit_sp && edit_sp->password_active &&
        (strcmp(action, "type") == 0 || strcmp(action, "space") == 0 ||
         strcmp(action, "backspace") == 0 || strcmp(action, "delete") == 0)) {
        return;
    }

    if (strcmp(action, "copy") == 0) {
        SparkInstance *in = spawn_effect(s, SPARK_COPY_FLASH, pane, pane_w, pane_h, now_ms, 420);
        if (in) {
            in->x0 = cx;
            in->y0 = cy;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }
    if (strcmp(action, "focus_wake") == 0) {
        int fy = cy + json_int_field(data, "from_dy", 0);
        int left_w = json_int_field(data, "left_w", 16);
        int right_w = json_int_field(data, "right_w", 0);
        SparkInstance *in = spawn_effect(s, SPARK_FOCUS_WAKE, pane, pane_w, pane_h, now_ms, 400);
        if (in) {
            in->x0 = 0;
            in->y0 = fy;
            in->word_len = left_w;
            in->prefix = right_w;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, 0, fy, cx, cy, 0, left_w,
                     right_w, 0, 0, false, NULL, 0, NULL, 0);
        return;
    }
    if (strcmp(action, "paste_rejected") == 0) {
        SparkInstance *in = spawn_effect(s, SPARK_VETO_FLASH, pane, pane_w, pane_h, now_ms, 700);
        if (in) {
            in->x0 = cx;
            in->y0 = cy;
            copy_str(in->text, sizeof(in->text), "paste_rejected", 14);
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 1, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }
    if (strcmp(action, "abbr") == 0 || strcmp(action, "glob_expand") == 0 ||
        strcmp(action, "hint_accept") == 0 || strcmp(action, "repair_accept") == 0 ||
        strcmp(action, "recall_arg") == 0 || strcmp(action, "undo") == 0 ||
        strcmp(action, "case_word") == 0 || strcmp(action, "search_accept") == 0) {
        int fx = cx + json_int_field(data, "from_dx", -4);
        int fy = cy + json_int_field(data, "from_dy", 0);
        int wlen = json_int_field(data, "len", 4);
        size_t tl = 0;
        const char *txt = json_str_field(data, "text", &tl);
        PixySparkEffect eff = SPARK_ABBR_SWEEP;
        int32_t dur = 340;
        if (strcmp(action, "glob_expand") == 0) eff = SPARK_GLOB_EXPAND;
        else if (strcmp(action, "hint_accept") == 0) eff = SPARK_HINT_GLIDE;
        else if (strcmp(action, "repair_accept") == 0) eff = SPARK_REPAIR_FLASH;
        else if (strcmp(action, "recall_arg") == 0) eff = SPARK_RECALL_ARG;
        else if (strcmp(action, "undo") == 0) eff = SPARK_UNDO_WAVE;
        else if (strcmp(action, "case_word") == 0) {
            eff = SPARK_CASE_FLIP;
            dur = 300;
        } else if (strcmp(action, "search_accept") == 0) {
            eff = SPARK_SEARCH_ACCEPT;
            dur = 360;
        }
        SparkInstance *in = spawn_effect(s, eff, pane, pane_w, pane_h, now_ms, dur);
        if (in) {
            in->x0 = fx;
            in->y0 = fy;
            in->word_len = wlen;
            copy_str(in->text, sizeof(in->text), txt, tl);
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, wlen, 0, 0,
                     0, false, txt, tl, NULL, 0);
        return;
    }

    double dampen_mult = 1.0;
    if (strcmp(action, ph->last_edit_action) == 0 && now_ms - ph->last_edit_ms >= 0 &&
        now_ms - ph->last_edit_ms <= 115) {
        ph->repeat_count++;
    } else {
        ph->repeat_count = 0;
        copy_str(ph->last_edit_action, sizeof(ph->last_edit_action), action, act_len);
    }
    ph->last_edit_ms = now_ms;
    if (s->config.dampen && ph->repeat_count >= 3) {
        dampen_mult = 0.42 + 0.58 / (1.0 + (double)(ph->repeat_count - 2) * 0.55);
    }

    if (strcmp(action, "finder") == 0) {
        size_t sl = 0;
        const char *st = json_str_field(data, "state", &sl);
        bool open = st && strcmp(st, "open") == 0;
        SparkInstance *in =
            spawn_effect(s, SPARK_FINDER_LENS, pane, pane_w, pane_h, now_ms, open ? 380 : 280);
        if (in) {
            in->x0 = cx;
            in->y0 = cy;
            in->status = open ? 1 : 0;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                     open ? 1 : 0, 0, false, st, sl, NULL, 0);
        return;
    }
    if (strcmp(action, "menu") == 0) {
        size_t sl = 0;
        const char *st = json_str_field(data, "state", &sl);
        bool open = st && strcmp(st, "open") == 0;
        SparkInstance *in =
            spawn_effect(s, SPARK_MENU_FAN, pane, pane_w, pane_h, now_ms, open ? 320 : 240);
        if (in) {
            in->x0 = cx;
            in->y0 = cy;
            in->status = open ? 1 : 0;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                     open ? 1 : 0, 0, false, st, sl, NULL, 0);
        return;
    }

    if (strcmp(action, "clear") == 0) {
        clear_pane(s, pane);
        ph->type_count = 0;
        ph->bs_streak = 0;
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        spawn_clear_trail(s, sp, pane, pane_w, pane_h, now_ms, cx, cy);
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(action, "accept") == 0) {
        int line_len = json_int_field(data, "line_len", 8);
        clear_pane_cmd_semantic(s, pane);
        ph->type_count = 0;
        ph->bs_streak = 0;
        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_LAUNCH_FLARE, pane, pane_w, pane_h, now_ms, 340)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->word_len = line_len;
        }
        if ((in = spawn_effect(s, SPARK_SHOCKWAVE, pane, pane_w, pane_h, now_ms, 360)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->word_len = line_len;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, line_len, 0,
                     0, 0, false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(action, "interrupt") == 0) {
        clear_pane(s, pane);
        ph->type_count = 0;
        ph->bs_streak = 0;
        SparkInstance *in = spawn_effect(s, SPARK_ABORT_CRACKLE, pane, pane_w, pane_h, now_ms, 340);
        if (in) {
            in->x0 = cx;
            in->y0 = cy;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 130,
                     0, false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(action, "command_end") == 0) {
        int status = json_int_field(data, "status", 0);
        uint64_t cmd_ms = (uint64_t)json_i64_field(data, "duration_ms", 0);
        SparkSemanticPane *sp = pane_sem(s, pane, pane_w, pane_h, cy, focused);
        sp->last_cmd_end_ms = now_ms;
        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_EXIT_BURST, pane, pane_w, pane_h, now_ms, 400)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->status = status;
            in->cmd_ms = cmd_ms;
        }
        if (status != 0 &&
            (in = spawn_effect(s, SPARK_ERROR_GLITCH, pane, pane_w, pane_h, now_ms, 360)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->status = status;
            in->cmd_ms = cmd_ms;
        }
        if (cmd_ms >= 5000 && (in = spawn_effect(s, SPARK_LONG_DONE, pane, pane_w, pane_h, now_ms,
                                                 focused ? 1100 : 2600)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->status = status;
            in->cmd_ms = cmd_ms;
            in->unfocused = !focused;
        }
        if ((status == 126 || status == 127 || status == 130 || status == 137 || status == 139 ||
             status == 141) &&
            (in = spawn_effect(s, SPARK_EXIT_CUE, pane, pane_w, pane_h, now_ms, 1200)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->status = status;
            in->cmd_ms = cmd_ms;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0,
                     status, cmd_ms, false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(action, "type") == 0) {
        size_t ch_len = 0;
        const char *ch = json_str_field(data, "ch", &ch_len);
        int tx = cx > 0 ? cx - 1 : cx;

        if (ph->type_count > 0 && now_ms - ph->type_ms[ph->type_count - 1] > RELAY_WINDOW_MS) {
            ph->type_count = 0;
        }
        if (ph->type_count < 4) {
            ph->type_ms[ph->type_count] = now_ms;
            ph->type_x[ph->type_count] = tx;
            ph->type_y[ph->type_count] = cy;
            ph->type_count++;
        } else {
            memmove(&ph->type_ms[0], &ph->type_ms[1], 3 * sizeof(int64_t));
            memmove(&ph->type_x[0], &ph->type_x[1], 3 * sizeof(int));
            memmove(&ph->type_y[0], &ph->type_y[1], 3 * sizeof(int));
            ph->type_ms[3] = now_ms;
            ph->type_x[3] = tx;
            ph->type_y[3] = cy;
        }
        ph->bs_streak = 0;
        if (ph->last_type_ms > 0) {
            int64_t dt = now_ms - ph->last_type_ms;
            if (dt > 0) {
                ph->cadence_heat -= (double)dt / 900.0;
                if (ph->cadence_heat < 0.0) ph->cadence_heat = 0.0;
                if (dt <= 220) {
                    ph->cadence_heat += (1.0 - (double)dt / 220.0) * 0.24;
                    if (ph->cadence_heat > 1.0) ph->cadence_heat = 1.0;
                }
            }
        }
        ph->last_type_ms = now_ms;
        double heat = s->config.cadence ? ph->cadence_heat : 0.0;

        static const PixySparkEffect type_effs[7] = {
            SPARK_SCOPE, SPARK_EMBER,      SPARK_FOUNTAIN, SPARK_FIREFLIES,
            SPARK_PRISM, SPARK_TYPEWRITER, SPARK_PLASMA,
        };
        static const int32_t type_durs[7] = {280, 360, 380, 440, 360, 260, 320};
        for (int i = 0; i < 7; i++) {
            SparkInstance *in =
                spawn_effect(s, type_effs[i], pane, pane_w, pane_h, now_ms, type_durs[i]);
            if (in) {
                in->x0 = tx;
                in->y0 = cy;
                in->heat = heat;
                in->intensity *= dampen_mult;
                in->scale *= (0.85 + 0.15 * dampen_mult);
                copy_str(in->text, sizeof(in->text), ch, ch_len);
            }
        }
        if (ph->type_count >= 3) {
            SparkInstance *in = spawn_effect(s, SPARK_RELAY, pane, pane_w, pane_h, now_ms, 280);
            if (in) {
                in->x0 = tx;
                in->y0 = cy;
                in->heat = heat;
                in->intensity *= dampen_mult;
                in->relay_n = ph->type_count;
                for (int k = 0; k < ph->type_count; k++) {
                    in->relay_x[k] = ph->type_x[k];
                    in->relay_y[k] = ph->type_y[k];
                }
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, tx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, ch, ch_len, NULL, 0);
        return;
    }

    if (strcmp(action, "space") == 0) {
        int word_len = json_int_field(data, "word_len", 0);
        ph->bs_streak = 0;
        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_RIPPLES, pane, pane_w, pane_h, now_ms, 400)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
        }
        if (word_len >= 4 &&
            (in = spawn_effect(s, SPARK_SEISMIC, pane, pane_w, pane_h, now_ms, 540)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->word_len = word_len;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, word_len, 0,
                     0, 0, false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(action, "move") == 0) {
        int fdx = json_int_field(data, "from_dx", -1);
        int fdy = json_int_field(data, "from_dy", 0);
        int dir = json_int_field(data, "dir", fdx < 0 ? 1 : -1);
        int fx = cx + fdx;
        int fy = cy + fdy;
        int ndir = dir >= 0 ? 1 : -1;
        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_CHEVRON, pane, pane_w, pane_h, now_ms, 220)) != NULL) {
            in->x0 = fx;
            in->y0 = fy;
            in->x1 = cx;
            in->y1 = cy;
            in->dir = ndir;
            in->intensity *= dampen_mult;
        }
        if ((in = spawn_effect(s, SPARK_AFTERIMAGE, pane, pane_w, pane_h, now_ms, 240)) != NULL) {
            in->x0 = fx;
            in->y0 = fy;
            in->x1 = cx;
            in->y1 = cy;
            in->dir = ndir;
            in->intensity *= dampen_mult;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, ndir, 0, 0, 0,
                     0, false, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(action, "jump") == 0) {
        int fdx = json_int_field(data, "from_dx", -8);
        int fdy = json_int_field(data, "from_dy", 0);
        bool wrapped = json_bool_field(data, "wrapped", fdy != 0);
        int fx = cx + fdx;
        int fy = cy + fdy;
        SparkInstance *in;
        if (!wrapped) {
            static const PixySparkEffect row_effs[3] = {SPARK_COMET, SPARK_SHADOW, SPARK_GRAPPLE};
            static const int32_t row_durs[3] = {360, 380, 340};
            for (int i = 0; i < 3; i++) {
                if ((in = spawn_effect(s, row_effs[i], pane, pane_w, pane_h, now_ms,
                                       row_durs[i])) != NULL) {
                    in->x0 = fx;
                    in->y0 = fy;
                    in->x1 = cx;
                    in->y1 = cy;
                }
            }
        }
        static const PixySparkEffect any_effs[5] = {SPARK_PORTALS, SPARK_LIGHTCYCLE,
                                                    SPARK_LIGHTNING, SPARK_WARP, SPARK_LASER};
        static const int32_t any_durs[5] = {440, 420, 340, 400, 320};
        for (int i = 0; i < 5; i++) {
            if ((in = spawn_effect(s, any_effs[i], pane, pane_w, pane_h, now_ms, any_durs[i])) !=
                NULL) {
                in->x0 = fx;
                in->y0 = fy;
                in->x1 = cx;
                in->y1 = cy;
                in->wrapped = wrapped;
            }
        }
        if (wrapped &&
            (in = spawn_effect(s, SPARK_COMIC_PANELS, pane, pane_w, pane_h, now_ms, 440)) != NULL) {
            in->x0 = fx;
            in->y0 = fy;
            in->x1 = cx;
            in->y1 = cy;
            in->wrapped = true;
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, 0, 0, 0, 0,
                     wrapped, NULL, 0, NULL, 0);
        return;
    }

    if (strcmp(action, "complete") == 0) {
        int fdx = json_int_field(data, "from_dx", -4);
        int fdy = json_int_field(data, "from_dy", 0);
        size_t tlen = 0;
        const char *text = json_str_field(data, "text", &tlen);
        int fx = cx + fdx;
        int fy = cy + fdy;
        static const PixySparkEffect comp_effs[7] = {
            SPARK_OVERPRINT, SPARK_HARD_DROP,    SPARK_FLIPBOARD,  SPARK_ZIPPER,
            SPARK_INKBRUSH,  SPARK_TERRAIN_SCAN, SPARK_NEON_SWEEP,
        };
        static const int32_t comp_durs[7] = {360, 440, 460, 400, 380, 440, 400};
        for (int i = 0; i < 7; i++) {
            SparkInstance *in =
                spawn_effect(s, comp_effs[i], pane, pane_w, pane_h, now_ms, comp_durs[i]);
            if (in) {
                in->x0 = fx;
                in->y0 = fy;
                in->x1 = cx;
                in->y1 = cy;
                copy_str(in->text, sizeof(in->text), text, tlen);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, fx, fy, cx, cy, 0, 0, 0, 0, 0,
                     false, text, tlen, NULL, 0);
        return;
    }

    if (strcmp(action, "backspace") == 0) {
        size_t ch_len = 0;
        const char *ch = json_str_field(data, "ch", &ch_len);
        if (now_ms - ph->last_bs_ms <= CHOMP_WINDOW_MS) ph->bs_streak++;
        else ph->bs_streak = 1;
        ph->last_bs_ms = now_ms;

        static const PixySparkEffect bs_effs[3] = {SPARK_VORTEX, SPARK_IMPLODE, SPARK_VAPORIZE};
        static const int32_t bs_durs[3] = {320, 300, 380};
        for (int i = 0; i < 3; i++) {
            SparkInstance *in =
                spawn_effect(s, bs_effs[i], pane, pane_w, pane_h, now_ms, bs_durs[i]);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->intensity *= dampen_mult;
                in->scale *= (0.85 + 0.15 * dampen_mult);
                copy_str(in->text, sizeof(in->text), ch, ch_len);
            }
        }
        if (ph->bs_streak >= 2) {
            SparkInstance *in = spawn_effect(s, SPARK_CHOMP, pane, pane_w, pane_h, now_ms, 280);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->word_len = ph->bs_streak;
                in->intensity *= dampen_mult;
                copy_str(in->text, sizeof(in->text), ch, ch_len);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0,
                     ph->bs_streak, 0, 0, 0, false, ch, ch_len, NULL, 0);
        return;
    }

    if (strcmp(action, "delete") == 0) {
        size_t ch_len = 0;
        const char *ch = json_str_field(data, "ch", &ch_len);
        static const PixySparkEffect del_effs[3] = {SPARK_SHATTER, SPARK_SUPERNOVA, SPARK_GLITCH};
        static const int32_t del_durs[3] = {360, 440, 320};
        for (int i = 0; i < 3; i++) {
            SparkInstance *in =
                spawn_effect(s, del_effs[i], pane, pane_w, pane_h, now_ms, del_durs[i]);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->intensity *= dampen_mult;
                in->scale *= (0.85 + 0.15 * dampen_mult);
                copy_str(in->text, sizeof(in->text), ch, ch_len);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, ch, ch_len, NULL, 0);
        return;
    }

    if (strcmp(action, "cut") == 0) {
        int fdx = json_int_field(data, "from_dx", 4);
        int fdy = json_int_field(data, "from_dy", 0);
        size_t tlen = 0;
        const char *text = json_str_field(data, "text", &tlen);
        int end_x = cx + fdx;
        int end_y = cy + fdy;
        static const PixySparkEffect cut_effs[5] = {SPARK_SLASH, SPARK_SWALLOW, SPARK_GRAVITY_WELL,
                                                    SPARK_ROLLUP, SPARK_BLACKHOLE};
        static const int32_t cut_durs[5] = {400, 460, 460, 440, 480};
        for (int i = 0; i < 5; i++) {
            SparkInstance *in =
                spawn_effect(s, cut_effs[i], pane, pane_w, pane_h, now_ms, cut_durs[i]);
            if (in) {
                in->x0 = cx;
                in->y0 = cy;
                in->x1 = end_x;
                in->y1 = end_y;
                copy_str(in->text, sizeof(in->text), text, tlen);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, cx, cy, end_x, end_y, 0, 0, 0,
                     0, 0, false, text, tlen, NULL, 0);
        return;
    }

    if (strcmp(action, "yank") == 0) {
        int fdx = json_int_field(data, "from_dx", -4);
        int fdy = json_int_field(data, "from_dy", 0);
        size_t tlen = 0;
        const char *text = json_str_field(data, "text", &tlen);
        int start_x = cx + fdx;
        int start_y = cy + fdy;
        static const PixySparkEffect yank_effs[5] = {
            SPARK_REJOIN, SPARK_RELEASE, SPARK_GRAVITY_RETURN, SPARK_UNROLL, SPARK_MATERIALIZE};
        static const int32_t yank_durs[5] = {400, 460, 460, 440, 420};
        for (int i = 0; i < 5; i++) {
            SparkInstance *in =
                spawn_effect(s, yank_effs[i], pane, pane_w, pane_h, now_ms, yank_durs[i]);
            if (in) {
                in->x0 = start_x;
                in->y0 = start_y;
                in->x1 = cx;
                in->y1 = cy;
                copy_str(in->text, sizeof(in->text), text, tlen);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, start_x, start_y, cx, cy, 0, 0,
                     0, 0, 0, false, text, tlen, NULL, 0);
        return;
    }

    if (strcmp(action, "history") == 0) {
        int dir = json_int_field(data, "dir", -1);
        int prefix = json_int_field(data, "prefix", 0);
        int sdx = json_int_field(data, "start_dx", -8);
        int sdy = json_int_field(data, "start_dy", 0);
        size_t nlen = 0, olen = 0;
        const char *new_t = json_str_field(data, "new", &nlen);
        const char *old_t = json_str_field(data, "old", &olen);
        int sx = cx + sdx;
        int sy = cy + sdy;
        int ndir = dir >= 0 ? 1 : -1;
        static const PixySparkEffect hist_effs[6] = {SPARK_TAPE_SEEK,    SPARK_ETCHING,
                                                     SPARK_HARD_CUT,     SPARK_PAGES,
                                                     SPARK_DITHER_DRIFT, SPARK_TIMEWARP};
        static const int32_t hist_durs[6] = {360, 400, 360, 440, 400, 420};
        for (int i = 0; i < 6; i++) {
            SparkInstance *in =
                spawn_effect(s, hist_effs[i], pane, pane_w, pane_h, now_ms, hist_durs[i]);
            if (in) {
                in->x0 = sx;
                in->y0 = sy;
                in->x1 = cx;
                in->y1 = cy;
                in->dir = ndir;
                in->prefix = prefix;
                copy_str(in->text, sizeof(in->text), new_t, nlen);
                copy_str(in->alt, sizeof(in->alt), old_t, olen);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, sx, sy, cx, cy, ndir, 0,
                     prefix, 0, 0, false, new_t, nlen, old_t, olen);
        return;
    }

    if (strcmp(action, "transpose") == 0) {
        size_t alen = 0, blen = 0;
        const char *a = json_str_field(data, "a", &alen);
        const char *b = json_str_field(data, "b", &blen);
        int tx = cx >= 2 ? cx - 2 : 0;
        static const PixySparkEffect tr_effs[3] = {SPARK_CUBE_TURN, SPARK_CROSSING, SPARK_ORBIT};
        static const int32_t tr_durs[3] = {360, 360, 400};
        for (int i = 0; i < 3; i++) {
            SparkInstance *in =
                spawn_effect(s, tr_effs[i], pane, pane_w, pane_h, now_ms, tr_durs[i]);
            if (in) {
                in->x0 = tx;
                in->y0 = cy;
                copy_str(in->text, sizeof(in->text), a, alen);
                copy_str(in->alt, sizeof(in->alt), b, blen);
            }
        }
        spawn_custom(s, topic, action, pane, pane_w, pane_h, now_ms, tx, cy, cx, cy, 0, 0, 0, 0, 0,
                     false, a, alen, b, blen);
    }
}

/* ----------------------------------------------------- 37 core renderers */

static void draw_scope(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t * t;
    double cx = (double)in->x0 * 2.0 + 1.0;
    double phase = (double)(in->seed & 63u) * 0.2 + t * 8.5;
    double amp = ((1.0 - t) * 3.0 + 0.6) * fmin(in->scale, 1.15);
    int half = (int)round(8.0 * in->scale);
    if (half > 24) half = 24;
    SparkRgb green = spark_rgb_lerp(spark_rgb(135, 255, 175), spark_rgb(35, 200, 105), t);
    for (int dx = -half; dx <= half; dx++) {
        double env = exp(-((double)dx * (double)dx) / (24.0 * in->scale * in->scale));
        double wave = fabs(sin((double)dx * 0.72 + phase)) * amp * env;
        double off = fmin(5.0, 1.0 + wave);
        uint8_t a = spark_alpha(fade * (0.4 + 0.6 * env));
        spark_dot_sym(cv, cx + (double)dx, in->y0, off, green, a, in->intensity);
        if (wave > 1.3) {
            spark_dot_sym(cv, cx + (double)dx, in->y0, off - 1.0, spark_rgb(75, 230, 130),
                          spark_alpha(fade * 0.55), 1.0);
        }
    }
}

static void draw_ember(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    SparkRgb hot = spark_rgb_lerp(spark_rgb(255, 245, 180), spark_rgb(240, 95, 25), t);
    char ch[8];
    if (spark_utf8_at(in->text, 0, ch) > 0 && t < 0.78) {
        spark_glyph(cv, in->x0, in->y0, ch, hot, spark_alpha(1.0 - t * 1.1));
    }
    double bx = (double)in->x0 * 2.0 + 1.0;
    int n = spark_count(7, in->intensity, 4, 16);
    for (int i = 0; i < n; i++) {
        double drift = (spark_rand01(in->seed, (uint32_t)i) - 0.5) * 7.5 * in->scale;
        double spd =
            (1.6 + spark_rand01(in->seed, (uint32_t)(i + 10)) * 2.2) * fmin(in->scale, 1.15);
        double px = bx + drift * t + sin(t * 9.0 + (double)i) * 0.9;
        SparkRgb sc = spark_rgb_lerp(spark_rgb(255, 215, 95), spark_rgb(195, 55, 15), t);
        spark_dot_sym(cv, px, in->y0, fmin(5.0, 1.0 + spd * t), sc, spark_alpha((1.0 - t) * 0.95),
                      in->intensity);
    }
}

static void draw_fountain(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    static const SparkRgb pal[4] = {
        {80, 235, 255},
        {255, 110, 220},
        {255, 215, 75},
        {110, 250, 150},
    };
    double bx = (double)in->x0 * 2.0 + 1.0;
    double fade = 1.0 - t * t;
    int n = spark_count(10, in->intensity, 6, 20);
    for (int i = 0; i < n; i++) {
        double angle = PIXY_PI * (0.18 + 0.64 * ((double)i / (double)(n - 1)));
        double spd = (6.0 + spark_rand01(in->seed, (uint32_t)i) * 4.5) * in->scale;
        double vx = cos(angle) * spd;
        double vy = sin(angle) * spd;
        double px = bx + vx * t;
        double off = fabs(vy * t - 6.0 * in->scale * t * t) + 1.0;
        spark_dot_sym(cv, px, in->y0, off, pal[i & 3], spark_alpha(fade), in->intensity);
        if (t > 0.08) {
            double pt = t - 0.06;
            double poff = fabs(vy * pt - 6.0 * in->scale * pt * pt) + 1.0;
            spark_dot_sym(cv, bx + vx * pt, in->y0, poff, pal[i & 3], spark_alpha(fade * 0.6), 1.0);
        }
    }
}

static void draw_relay(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    if (in->relay_n < 2) return;
    double fade = 1.0 - t;
    SparkRgb bolt = spark_rgb_lerp(spark_rgb(165, 235, 255), spark_rgb(60, 135, 255), t);
    for (int i = 0; i < in->relay_n - 1; i++) {
        double x0 = (double)in->relay_x[i] * 2.0 + 1.0;
        double x1 = (double)in->relay_x[i + 1] * 2.0 + 1.0;
        double arch = 2.8 * in->scale * (1.0 - t * 0.45);
        for (int s = 0; s <= 14; s++) {
            double u = (double)s / 14.0;
            double px = x0 + (x1 - x0) * u;
            double off = 1.0 + sin(u * PIXY_PI) * arch;
            double pulse = exp(-pow((u - t) * 4.5, 2.0));
            SparkRgb c = spark_rgb_lerp(bolt, spark_rgb(245, 253, 255), pulse);
            spark_dot_sym(cv, px, in->relay_y[i], off, c, spark_alpha(fade * (0.45 + 0.55 * pulse)),
                          in->intensity);
        }
    }
}

static void draw_chevron(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t;
    SparkRgb c = spark_rgb_lerp(spark_rgb(185, 240, 255), spark_rgb(95, 160, 220), t);
    const char *arrow = in->dir > 0 ? "\xE2\x80\xBA" : "\xE2\x80\xB9";
    spark_glyph(cv, in->x0, in->y0, arrow, c, spark_alpha(fade * 0.95));
    double px = (double)in->x0 * 2.0 + (in->dir > 0 ? 1.5 : 0.5);
    double py = (double)in->y0 * 4.0 + 1.5;
    spark_dot(cv, px + (double)in->dir * t * 2.2 * in->scale, py - 1.0, c,
              spark_alpha(fade * 0.65));
    spark_dot(cv, px + (double)in->dir * t * 2.2 * in->scale, py + 1.0, c,
              spark_alpha(fade * 0.65));
}

static void draw_comet(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double span = fabs(x1 - x0);
    double arch = fmin(3.8, 1.6 + span * 0.09) * fmin(in->scale, 1.1);
    double head = spark_ease_out(t);
    double tail = spark_clamp01(head - 0.48);
    int samples = spark_count(22, in->intensity, 14, 42);
    for (int i = 0; i <= samples; i++) {
        double u = tail + (head - tail) * ((double)i / (double)samples);
        double px = x0 + (x1 - x0) * u;
        double off = fmin(5.0, 1.0 + sin(u * PIXY_PI) * arch);
        double rel = (double)i / (double)samples;
        SparkRgb c = spark_rgb_lerp(spark_rgb(75, 165, 255), spark_rgb(255, 252, 220), rel);
        uint8_t a = spark_alpha(rel * (1.0 - t * 0.72));
        spark_dot_sym(cv, px, in->y0, off, c, a, in->intensity);
        if (rel > 0.78)
            spark_dot_sym(cv, px, in->y0, fmin(5.0, off + 0.8), spark_rgb(255, 255, 245), a, 1.0);
    }
}

static void draw_shadow(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    double y = (double)in->y0 * 4.0 + 1.5;
    SparkRgb dark = spark_rgb(110, 100, 175);
    for (int x = lo; x <= hi; x++) {
        for (int d = 0; d < 4; d++) {
            double thresh = spark_rand01(in->seed, (uint32_t)(x * 7 + d));
            if (thresh > t) {
                double px = (double)x * 2.0 + (double)(d & 1);
                double py = y + ((double)(d >> 1) - 0.5) * 2.2 * in->scale;
                spark_dot(cv, px, py, dark, spark_alpha((1.0 - t) * 0.68));
            }
        }
    }
}

static void draw_grapple(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y = (double)in->y0 * 4.0 + 1.5;
    double start_u = t < 0.45 ? 0.0 : spark_ease_out((t - 0.45) / 0.55);
    double end_u = t < 0.35 ? spark_ease_out(t / 0.35) : 1.0;
    double sx = x0 + (x1 - x0) * start_u;
    double ex = x0 + (x1 - x0) * end_u;
    double sag = (t < 0.45) ? sin(t * 22.0) * 1.6 * in->scale * (1.0 - t) : 0.0;
    SparkRgb steel = spark_rgb(185, 205, 230);
    SparkRgb hook = spark_rgb(255, 215, 115);
    int steps = (int)fabs(ex - sx);
    if (steps < 4) steps = 4;
    if (steps > 110) steps = 110;
    for (int i = 0; i <= steps; i++) {
        double u = (double)i / (double)steps;
        double px = sx + (ex - sx) * u;
        double py = y + sin(u * PIXY_PI) * sag;
        spark_dot(cv, px, py, steel, spark_alpha((1.0 - t * 0.7) * 0.88));
    }
    spark_dot(cv, ex, y - 1.0, hook, spark_alpha(1.0 - t * 0.6));
    spark_dot(cv, ex, y + 1.0, hook, spark_alpha(1.0 - t * 0.6));
    spark_dot(cv, ex + (x1 >= x0 ? 1.0 : -1.0), y, hook, spark_alpha(1.0 - t * 0.5));
}

static void draw_portals(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double open = t < 0.25 ? spark_ease_out(t / 0.25) : 1.0 - spark_clamp01((t - 0.55) / 0.45);
    double rx = 2.6 * open * in->scale;
    double ry = 4.4 * open * in->scale;
    SparkRgb violet = spark_rgb_lerp(spark_rgb(230, 135, 255), spark_rgb(140, 65, 245), t);
    SparkRgb green = spark_rgb_lerp(spark_rgb(145, 255, 190), spark_rgb(40, 215, 130), t);
    double fx = (double)in->x0 * 2.0 + 1.0;
    double fy = (double)in->y0 * 4.0 + 1.5;
    double tx = (double)in->x1 * 2.0 + 1.0;
    double ty = (double)in->y1 * 4.0 + 1.5;
    uint8_t a = spark_alpha(open);
    spark_ring(cv, fx, fy, rx, ry, 22, violet, a);
    spark_ring(cv, tx, ty, rx, ry, 22, green, a);
    int pts = spark_count(5, in->intensity, 3, 10);
    for (int i = 0; i < pts; i++) {
        double ang = t * 10.0 + (double)i * (2.0 * PIXY_PI / (double)pts);
        spark_dot_glow(cv, fx + cos(ang) * rx * 0.65, fy + sin(ang) * ry * 0.65,
                       spark_rgb(250, 205, 255), a, in->intensity);
        spark_dot_glow(cv, tx + cos(-ang) * rx * 0.65, ty + sin(-ang) * ry * 0.65,
                       spark_rgb(215, 255, 230), a, in->intensity);
    }
}

static void draw_lightcycle(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double y0 = (double)in->y0 * 4.0 + 1.5;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y1 = (double)in->y1 * 4.0 + 1.5;
    int passes = (in->y0 == in->y1) ? 2 : 1;
    SparkRgb cyan = spark_rgb(45, 225, 255);
    SparkRgb head_c = spark_rgb(235, 255, 255);
    for (int pass = 0; pass < passes; pass++) {
        double dir_y = (pass == 0) ? -1.0 : 1.0;
        double mid_y = (in->y0 == in->y1) ? (y0 + dir_y * 4.5 * in->scale) : ((y0 + y1) * 0.5);
        double pts[4][2] = {{x0, y0}, {x0, mid_y}, {x1, mid_y}, {x1, y1}};
        double seg_len[3];
        double total = 0.0;
        for (int i = 0; i < 3; i++) {
            seg_len[i] = fabs(pts[i + 1][0] - pts[i][0]) + fabs(pts[i + 1][1] - pts[i][1]);
            if (seg_len[i] < 0.5) seg_len[i] = 0.5;
            total += seg_len[i];
        }
        double head_d = spark_ease_out(t) * total;
        double tail_d = spark_clamp01((t - 0.35) / 0.65) * total;
        int samples = 48;
        for (int s = 0; s <= samples; s++) {
            double d = tail_d + (head_d - tail_d) * ((double)s / (double)samples);
            double rem = d;
            double px = x1, py = y1;
            for (int i = 0; i < 3; i++) {
                if (rem <= seg_len[i] || i == 2) {
                    double u = spark_clamp01(rem / seg_len[i]);
                    px = pts[i][0] + (pts[i + 1][0] - pts[i][0]) * u;
                    py = pts[i][1] + (pts[i + 1][1] - pts[i][1]) * u;
                    break;
                }
                rem -= seg_len[i];
            }
            double rel = (double)s / (double)samples;
            spark_dot_glow(cv, px, py, spark_rgb_lerp(cyan, head_c, rel > 0.85 ? 1.0 : 0.0),
                           spark_alpha((1.0 - t * 0.55) * (0.35 + 0.65 * rel)), in->intensity);
        }
    }
}

static void draw_comic_panels(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t * t;
    double fx = (double)in->x0 * 2.0 + 1.0;
    double tx = (double)in->x1 * 2.0 + 1.0;
    double ty = (double)in->y1 * 4.0 + 1.5;
    SparkRgb ink = spark_rgb(255, 235, 110);
    SparkRgb star = spark_rgb(255, 120, 90);
    for (int i = -2; i <= 2; i++) {
        double ox = fx + (double)i * 2.2 * in->scale;
        spark_line_sym(cv, ox, 2.0, ox + 5.5 * in->scale * (1.0 - t * 0.3), 2.0, in->y0, ink,
                       spark_alpha(fade * 0.85));
    }
    double g = (4.0 + t * 2.0) * in->scale;
    spark_line(cv, tx - g, ty + g, tx + g, ty - g, spark_rgb(245, 245, 255),
               spark_alpha(fade * 0.92));
    spark_line(cv, tx - g, ty - g, tx + g, ty + g, spark_rgb(245, 245, 255),
               spark_alpha(fade * 0.65));
    spark_glyph(cv, in->x1, in->y1, t < 0.5 ? "\xE2\x9C\xA6" : "\xE2\x9C\xA7", star,
                spark_alpha(fade));
}

static void draw_overprint(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = spark_utf8_len(in->text);
    if (n == 0) n = (size_t)spark_iabs(in->x1 - in->x0);
    if (n > 48) n = 48;
    int off = (int)ceil((1.0 - spark_ease_out(t)) * 3.2 * in->scale);
    uint8_t a = spark_alpha(1.0 - t * 0.85);
    SparkRgb magenta = spark_rgb(255, 80, 210);
    SparkRgb cyan = spark_rgb(70, 235, 255);
    for (size_t i = 0; i < n; i++) {
        char ch[8];
        if (spark_utf8_at(in->text, i, ch) == 0) copy_str(ch, sizeof(ch), "*", 1);
        int x = in->x0 + (int)i;
        spark_glyph(cv, x - off, in->y0, ch, magenta, a);
        spark_glyph(cv, x + off, in->y0, ch, cyan, a);
    }
}

static void draw_hard_drop(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = spark_utf8_len(in->text);
    if (n == 0) n = (size_t)spark_iabs(in->x1 - in->x0);
    if (n > 40) n = 40;
    SparkRgb slot_c = spark_rgb(120, 145, 195);
    SparkRgb blk_c = spark_rgb(110, 225, 255);
    for (size_t i = 0; i < n; i++) {
        double stagger = (double)i * 0.04;
        double lt = spark_clamp01((t - stagger) / 0.55);
        int x = in->x0 + (int)i;
        if (lt < 1.0) {
            spark_glyph(cv, x, in->y0, "\xE2\x96\xA2", slot_c, spark_alpha((1.0 - lt) * 0.65));
            if (lt < 0.65) {
                spark_glyph(cv, x, in->y0 - 1, "\xE2\x96\x84", blk_c, spark_alpha(1.0 - lt * 0.35));
                spark_glyph(cv, x, in->y0 + 1, "\xE2\x96\x80", blk_c, spark_alpha(1.0 - lt * 0.35));
            } else {
                spark_glyph(cv, x, in->y0, "\xE2\x96\x88", blk_c, spark_alpha(1.0 - lt * 0.35));
            }
        } else {
            double flash = 1.0 - spark_clamp01((t - stagger - 0.55) / 0.35);
            if (flash > 0.05) {
                char ch[8];
                if (spark_utf8_at(in->text, i, ch) > 0) {
                    spark_glyph(cv, x, in->y0, ch, spark_rgb(235, 252, 255), spark_alpha(flash));
                }
            }
        }
    }
}

static void draw_flipboard(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    static const char FLAPS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-_.";
    size_t n = spark_utf8_len(in->text);
    if (n == 0) n = (size_t)spark_iabs(in->x1 - in->x0);
    if (n > 40) n = 40;
    for (size_t i = 0; i < n; i++) {
        double lock_t = 0.28 + ((double)i / (double)(n + 1)) * 0.55;
        int x = in->x0 + (int)i;
        if (t < lock_t) {
            uint32_t step = (uint32_t)(t * 36.0) + (uint32_t)i * 5u + (in->seed & 31u);
            char g[2] = {FLAPS[step % (sizeof(FLAPS) - 1)], '\0'};
            spark_glyph_bg(cv, x, in->y0, g, spark_rgb(245, 235, 190), spark_rgb(42, 46, 58), 90);
        } else {
            double fade = 1.0 - spark_clamp01((t - lock_t) / 0.25);
            char ch[8];
            if (fade > 0.05 && spark_utf8_at(in->text, i, ch) > 0) {
                spark_glyph(cv, x, in->y0, ch, spark_rgb(255, 245, 180), spark_alpha(fade));
            }
        }
    }
}

static void draw_zipper(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int span = spark_iabs(in->x1 - in->x0);
    if (span < 2) span = (int)spark_utf8_len(in->text);
    if (span < 2) span = 4;
    if (span > 48) span = 48;
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    double zip_pos = spark_ease_out(t) * (double)span;
    double fade = 1.0 - spark_clamp01((t - 0.65) / 0.35);
    SparkRgb teeth = spark_rgb(195, 210, 230);
    SparkRgb brass = spark_rgb(255, 210, 95);
    for (int i = 0; i < span; i++) {
        double gap =
            ((double)i <= zip_pos) ? 0.0 : fmin(3.5, ((double)i - zip_pos) * 0.95) * in->scale;
        double px = (double)(lo + i) * 2.0 + 1.0;
        double py = (double)in->y0 * 4.0 + 1.5;
        spark_dot(cv, px, py - gap, teeth, spark_alpha(fade * 0.9));
        spark_dot(cv, px + 1.0, py + gap, teeth, spark_alpha(fade * 0.9));
    }
    spark_glyph(cv, lo + (int)zip_pos, in->y0, "\xE2\x97\x86", brass, spark_alpha(fade));
}

static void draw_inkbrush(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int span = spark_iabs(in->x1 - in->x0);
    if (span < 2) span = (int)spark_utf8_len(in->text);
    if (span < 2) span = 4;
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    double x0 = (double)lo * 2.0;
    double x1 = (double)(lo + span) * 2.0;
    double head = spark_ease_out(t);
    double fade = 1.0 - t * 0.85;
    SparkRgb ink = spark_rgb_lerp(spark_rgb(125, 165, 255), spark_rgb(45, 70, 170), t);
    int steps = (int)ceil((x1 - x0) * head);
    if (steps > 120) steps = 120;
    for (int i = 0; i <= steps; i++) {
        double u = steps > 0 ? (double)i / (double)steps : 0.0;
        double px = x0 + (x1 - x0) * head * u;
        double py = (double)in->y0 * 4.0 + 1.5 + sin(u * PIXY_PI * 2.0) * 1.4 * in->scale;
        int thick = (u > 0.15 && u < 0.8) ? 2 : 1;
        for (int dy = -thick; dy <= thick; dy++) {
            spark_dot(cv, px, py + (double)dy * 0.8, ink, spark_alpha(fade * (0.4 + 0.6 * u)));
        }
    }
}

static void draw_terrain_scan(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = spark_utf8_len(in->text);
    if (n == 0) n = (size_t)spark_iabs(in->x1 - in->x0);
    if (n < 2) n = 4;
    if (n > 48) n = 48;
    double beam = spark_ease_out(t) * (double)n;
    int bx = in->x0 + (int)beam;
    double fade = 1.0 - t * 0.75;
    SparkRgb cyan = spark_rgb(60, 235, 255);
    SparkRgb amber = spark_rgb(255, 190, 65);
    spark_line_sym(cv, (double)bx * 2.0 + 1.0, 0.0, (double)bx * 2.0 + 1.0, 5.0 * in->scale, in->y0,
                   cyan, spark_alpha(fade));
    bool any_slash = false;
    for (size_t i = 0; i < n; i++) {
        char ch[8];
        if (spark_utf8_at(in->text, i, ch) > 0 && ch[0] == '/') {
            any_slash = true;
            if ((double)i <= beam) {
                spark_glyph(cv, in->x0 + (int)i, in->y0 - 1, "\xE2\x94\x82", amber,
                            spark_alpha(fade));
                spark_glyph(cv, in->x0 + (int)i, in->y0, "/", amber, spark_alpha(fade));
                spark_glyph(cv, in->x0 + (int)i, in->y0 + 1, "\xE2\x94\x82", amber,
                            spark_alpha(fade));
            }
        }
    }
    if (!any_slash && beam >= (double)n * 0.5) {
        int mid = in->x0 + (int)(n / 2);
        spark_glyph(cv, mid, in->y0 - 1, "\xE2\x94\x82", amber, spark_alpha(fade * 0.8));
        spark_glyph(cv, mid, in->y0 + 1, "\xE2\x94\x82", amber, spark_alpha(fade * 0.8));
    }
}

static void draw_vortex(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double shrink = (1.0 - spark_ease_out(t) * 0.85) * in->scale;
    SparkRgb c0 = spark_rgb(255, 220, 105);
    SparkRgb c1 = spark_rgb(235, 115, 35);
    int arms = spark_count(3, in->intensity, 3, 6);
    for (int arm = 0; arm < arms; arm++) {
        double base = (double)arm * (2.0 * PIXY_PI / (double)arms) + t * 8.5;
        for (int s = 0; s < 11; s++) {
            double u = (double)s / 10.0;
            double r = (0.8 + u * 5.6) * shrink;
            double a = base + u * 2.5;
            spark_dot_glow(cv, cx + cos(a) * r, cy + sin(a) * r * 0.9, spark_rgb_lerp(c0, c1, u),
                           spark_alpha((1.0 - t) * (1.0 - u * 0.35)), in->intensity);
        }
    }
}

static void draw_chomp(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 3.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double jaw = fabs(sin(t * PIXY_PI * 2.0)) * 0.72 + 0.08;
    double fade = 1.0 - spark_clamp01((t - 0.7) / 0.3);
    double r = 3.8 * in->scale;
    SparkRgb yellow = spark_rgb(255, 225, 55);
    spark_arc(cv, cx, cy, r, r, -PIXY_PI + jaw, PIXY_PI - jaw, 18, yellow, spark_alpha(fade));
    spark_line(cv, cx, cy, cx + cos(PIXY_PI - jaw) * r, cy + sin(PIXY_PI - jaw) * r, yellow,
               spark_alpha(fade));
    spark_line(cv, cx, cy, cx + cos(-PIXY_PI + jaw) * r, cy + sin(-PIXY_PI + jaw) * r, yellow,
               spark_alpha(fade));
}

static void draw_shatter(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double fade = 1.0 - t * t;
    SparkRgb rose0 = spark_rgb(255, 175, 205);
    SparkRgb rose1 = spark_rgb(225, 55, 110);
    int half_n = spark_count(7, in->intensity, 4, 14);
    for (int i = 0; i < half_n; i++) {
        double ang = (PIXY_PI * ((double)i + 0.5)) / (double)half_n;
        double spd_x = (4.5 + spark_rand01(in->seed, (uint32_t)(i + 20)) * 4.5) * in->scale;
        double spd_y = (2.2 + spark_rand01(in->seed, (uint32_t)(i + 20)) * 2.4);
        double px = cx + cos(ang) * spd_x * t;
        double off = fmin(5.0, sin(ang) * spd_y * t);
        SparkRgb c = spark_rgb_lerp(rose0, rose1, spark_rand01(in->seed, (uint32_t)(i + 40)));
        spark_dot_sym(cv, px, in->y0, off, c, spark_alpha(fade), in->intensity);
        spark_dot_sym(cv, px + cos(ang), in->y0, fmin(5.0, off + sin(ang) * 0.5), c,
                      spark_alpha(fade * 0.7), 1.0);
    }
}

static void draw_slash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + (int)spark_utf8_len(in->text);
    if (hi <= lo) hi = lo + 4;
    if (hi - lo > 40) hi = lo + 40;
    double blade = spark_ease_out(spark_clamp01(t / 0.45));
    SparkRgb steel = spark_rgb(255, 245, 245);
    SparkRgb crimson = spark_rgb(245, 65, 75);
    if (t < 0.5) {
        double x0 = (double)lo * 2.0 - 2.0;
        double x1 = x0 + ((double)(hi - lo) * 2.0 + 4.0) * blade;
        double cy = (double)in->y0 * 4.0 + 1.5;
        spark_line(cv, x0, cy - 3.5 * in->scale, x1, cy + 3.5 * in->scale, steel,
                   spark_alpha(1.0 - t * 1.6));
        spark_line(cv, x0, cy + 3.5 * in->scale, x1, cy - 3.5 * in->scale, steel,
                   spark_alpha((1.0 - t * 1.6) * 0.7));
    }
    double split = spark_ease_out(t) * 2.6 * in->scale;
    uint8_t a = spark_alpha(1.0 - t);
    for (int x = lo; x < hi; x++) {
        double px = (double)x * 2.0 + 1.0;
        spark_dot_sym(cv, px, in->y0, split, crimson, a, in->intensity);
    }
}

static void draw_swallow(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double px = (double)hi * 2.0 - spark_ease_in_out(t) * (double)(hi - lo) * 2.0;
    double snap = fabs(sin(t * PIXY_PI * 3.0)) * 3.2 * in->scale;
    double fade = 1.0 - spark_clamp01((t - 0.72) / 0.28);
    SparkRgb croc = spark_rgb(75, 215, 110);
    SparkRgb tooth = spark_rgb(245, 250, 235);
    spark_line_sym(cv, px + 6.0 * in->scale, 1.0, px - 2.0, snap, in->y0, croc, spark_alpha(fade));
    spark_dot_sym(cv, px + 4.0 * in->scale, in->y0, 2.0, spark_rgb(255, 225, 70), spark_alpha(fade),
                  1.0);
    spark_dot_sym(cv, px, in->y0, snap * 0.5, tooth, spark_alpha(fade), 1.0);
}

static void draw_gravity_well(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = spark_utf8_len(in->text);
    if (n == 0) n = (size_t)spark_iabs(in->x1 - in->x0);
    if (n < 2) n = 4;
    if (n > 24) n = 24;
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    SparkRgb well = spark_rgb(175, 95, 255);
    spark_ring(cv, cx, cy, 2.4 * in->scale * (1.0 - t * 0.5), 2.2 * (1.0 - t * 0.5), 16, well,
               spark_alpha(1.0 - t * 0.6));
    for (size_t i = 0; i < n; i++) {
        double r0 = (double)(i + 1) * 2.0 * in->scale;
        double r = r0 * (1.0 - spark_ease_out(t));
        double ang = t * 7.5 + (double)i * 0.55;
        SparkRgb c = spark_rgb_lerp(spark_rgb(235, 195, 255), well, t);
        spark_dot_sym(cv, cx + cos(ang) * r, in->y0, fmin(5.0, fabs(sin(ang)) * r * 0.45), c,
                      spark_alpha(1.0 - t * 0.9), in->intensity);
    }
}

static void draw_rollup(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double u = spark_ease_out(t);
    double bx = (double)hi * 2.0 - u * (double)(hi - lo) * 2.0;
    double by = (double)in->y0 * 4.0 + 1.5;
    double r = (1.5 + u * 3.0) * in->scale;
    double fade = 1.0 - spark_clamp01((t - 0.75) / 0.25);
    SparkRgb ball = spark_rgb(255, 185, 90);
    spark_ring(cv, bx, by, r, r, 18, ball, spark_alpha(fade));
    for (int k = 0; k < 4; k++) {
        double a = -t * 11.0 + (double)k * (PIXY_PI * 0.5);
        spark_dot(cv, bx + cos(a) * r * 0.6, by + sin(a) * r * 0.6, spark_rgb(255, 235, 175),
                  spark_alpha(fade));
    }
}

static void draw_rejoin(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + (int)spark_utf8_len(in->text);
    if (hi <= lo) hi = lo + 4;
    if (hi - lo > 40) hi = lo + 40;
    double split = (1.0 - spark_ease_out(t)) * 3.2 * in->scale;
    SparkRgb crimson = spark_rgb_lerp(spark_rgb(255, 85, 95), spark_rgb(255, 220, 210), t);
    uint8_t a = spark_alpha(1.0 - t * 0.75);
    for (int x = lo; x < hi; x++) {
        double px = (double)x * 2.0 + 1.0;
        double py = (double)in->y0 * 4.0 + 1.5;
        spark_dot_glow(cv, px - split * 0.35, py - split, crimson, a, in->intensity);
        spark_dot_glow(cv, px + 1.0 + split * 0.35, py + split, crimson, a, in->intensity);
    }
}

static void draw_release(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double px = (double)lo * 2.0 + spark_ease_out(t) * (double)(hi - lo) * 2.0;
    double open = sin(t * PIXY_PI) * 3.4 * in->scale;
    double fade = 1.0 - spark_clamp01((t - 0.72) / 0.28);
    SparkRgb croc = spark_rgb(95, 230, 145);
    spark_line_sym(cv, px - 5.0 * in->scale, 1.0, px + 2.0, open, in->y0, croc, spark_alpha(fade));
    spark_dot_sym(cv, px - 3.0 * in->scale, in->y0, 2.0, spark_rgb(255, 230, 90), spark_alpha(fade),
                  1.0);
}

static void draw_gravity_return(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = spark_utf8_len(in->text);
    if (n == 0) n = (size_t)spark_iabs(in->x1 - in->x0);
    if (n < 2) n = 4;
    if (n > 24) n = 24;
    double u = spark_ease_out(t);
    double ox = (double)in->x0 * 2.0 + 1.0;
    SparkRgb c = spark_rgb_lerp(spark_rgb(165, 110, 255), spark_rgb(230, 245, 255), u);
    for (size_t i = 0; i < n; i++) {
        double tx = (double)(in->x0 + (int)i) * 2.0 + 1.0;
        double ang = (1.0 - u) * 5.0 + (double)i * 0.4;
        double swirl = (1.0 - u) * 3.8 * in->scale;
        spark_dot_sym(cv, ox + (tx - ox) * u + cos(ang) * swirl, in->y0, fabs(sin(ang)) * swirl, c,
                      spark_alpha(1.0 - t * 0.8), in->intensity);
    }
}

static void draw_unroll(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double u = spark_ease_out(t);
    double bx = (double)lo * 2.0 + u * (double)(hi - lo) * 2.0;
    double by = (double)in->y0 * 4.0 + 1.5;
    double r = 4.0 * in->scale * (1.0 - u * 0.72);
    double fade = 1.0 - spark_clamp01((t - 0.75) / 0.25);
    SparkRgb ball = spark_rgb(120, 225, 255);
    spark_ring(cv, bx, by, r, r, 16, ball, spark_alpha(fade));
    for (int k = 0; k < 4; k++) {
        double a = t * 11.0 + (double)k * (PIXY_PI * 0.5);
        spark_dot(cv, bx + cos(a) * r * 0.6, by + sin(a) * r * 0.6, spark_rgb(230, 250, 255),
                  spark_alpha(fade));
    }
}

static void draw_ripples(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    SparkRgb aqua = spark_rgb(110, 235, 245);
    double u1 = spark_ease_out(t);
    double rx1 = (1.4 + u1 * 8.0) * in->scale;
    double ry1 = 1.0 + u1 * 4.0;
    spark_ring(cv, cx, cy, rx1, ry1, spark_count(26, in->intensity, 18, 44), aqua,
               spark_alpha((1.0 - t) * 0.92));
    if (t > 0.16) {
        double t2 = spark_clamp01((t - 0.16) / 0.84);
        double u2 = spark_ease_out(t2);
        double rx2 = (1.2 + u2 * 6.8) * in->scale;
        double ry2 = 0.8 + u2 * 3.5;
        spark_ring(cv, cx, cy, rx2, ry2, spark_count(20, in->intensity, 14, 36),
                   spark_rgb(180, 248, 255), spark_alpha((1.0 - t2) * 0.75));
    }
}

static void draw_seismic(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    SparkRgb ice = spark_rgb(150, 240, 255);
    SparkRgb core = spark_rgb(245, 252, 255);
    if (t < 0.35) {
        double u = spark_ease_out(t / 0.35);
        int half = spark_count(8, in->intensity, 5, 16);
        for (int i = 0; i < half; i++) {
            double a = (PIXY_PI * ((double)i + 0.5)) / (double)half;
            double rx = (9.5 * (1.0 - u) + 1.0) * in->scale;
            double ry = 4.2 * (1.0 - u) + 0.8;
            spark_dot_sym(cv, cx + cos(a) * rx, in->y0, fmin(5.0, sin(a) * ry), ice,
                          spark_alpha(0.35 + 0.65 * u), in->intensity);
        }
    } else if (t < 0.5) {
        for (int i = 0; i < 8; i++) {
            double a = (PIXY_PI * ((double)i + 0.5)) / 8.0;
            spark_dot_sym(cv, cx + cos(a) * 1.5 * in->scale, in->y0, sin(a) * 1.5, core, 100, 1.0);
        }
    } else {
        double u = spark_ease_out((t - 0.5) / 0.5);
        double rx = (1.5 + u * 14.0) * in->scale;
        double ry = 1.0 + u * 4.0;
        int half = spark_count(18, in->intensity, 12, 28);
        SparkRgb c = spark_rgb_lerp(core, ice, u);
        uint8_t a1 = spark_alpha((1.0 - u) * 0.95);
        uint8_t a2 = spark_alpha((1.0 - u) * 0.55);
        for (int i = 0; i < half; i++) {
            double a = (PIXY_PI * ((double)i + 0.5)) / (double)half;
            spark_dot_sym(cv, cx + cos(a) * rx, in->y0, fmin(5.0, sin(a) * ry), c, a1, 1.0);
            spark_dot_sym(cv, cx + cos(a) * rx * 0.72, in->y0, fmin(5.0, sin(a) * ry * 0.7), ice,
                          a2, 1.0);
        }
    }
}

static void draw_tape_seek(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int span = (int)spark_utf8_len(in->text);
    int alt_n = (int)spark_utf8_len(in->alt);
    if (alt_n > span) span = alt_n;
    if (span < 8) span = 12;
    if (span > 64) span = 64;
    double band_off = (in->dir < 0 ? (1.0 - t) : t) * 4.2;
    double fade = 1.0 - t * 0.85;
    SparkRgb track = spark_rgb(195, 220, 245);
    for (int i = 0; i < span; i++) {
        for (int sx = 0; sx < 2; sx++) {
            double r = spark_rand01(in->seed + (uint32_t)(t * 30.0), (uint32_t)(i * 3 + sx));
            if (r > 0.36) {
                double off = fmin(5.0, fabs(band_off + (r - 0.5) * 1.4));
                spark_dot_sym(cv, (double)(in->x0 + i) * 2.0 + (double)sx, in->y0, off, track,
                              spark_alpha(fade * 0.78), 1.0);
            }
        }
    }
}

static void draw_etching(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int total = (int)spark_utf8_len(in->text);
    if (total <= in->prefix) total = in->prefix + 6;
    if (total > 64) total = 64;
    SparkRgb mono = spark_rgb(225, 232, 240);
    for (int i = in->prefix; i < total; i++) {
        double rel = (double)(i - in->prefix) / (double)(total - in->prefix);
        double local = spark_clamp01((t - rel * 0.35) / 0.65);
        if (local <= 0.0 || local >= 1.0) continue;
        uint8_t a = spark_alpha(sin(local * PIXY_PI) * 0.85);
        for (int d = 0; d < 4; d++) {
            if (spark_rand01(in->seed, (uint32_t)(i * 11 + d)) > local * 0.6) {
                spark_dot(cv, (double)(in->x0 + i) * 2.0 + (double)(d & 1),
                          (double)in->y0 * 4.0 + (double)d, mono, a);
            }
        }
    }
}

static void draw_hard_cut(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int total = (int)spark_utf8_len(in->text);
    if (total < 4) total = 8;
    if (total > 48) total = 48;
    double fade = 1.0 - t;
    SparkRgb cobalt = spark_rgb(80, 145, 255);
    SparkRgb band_a = spark_rgb(75, 215, 255);
    SparkRgb band_b = spark_rgb(255, 115, 165);
    double sweep = spark_ease_out(t) * (double)total * 2.0;
    double x_lo = (double)in->x0 * 2.0;
    double x_hi = x_lo + (double)total * 2.0;
    double y = (double)in->y0 * 4.0;
    if (in->dir < 0) {
        spark_line(cv, x_lo, y - 1.0, x_lo + sweep, y - 1.0, band_a, spark_alpha(fade * 0.9));
        spark_line(cv, x_hi - sweep, y + 4.0, x_hi, y + 4.0, band_b, spark_alpha(fade * 0.9));
    } else {
        spark_line(cv, x_hi - sweep, y - 1.0, x_hi, y - 1.0, band_a, spark_alpha(fade * 0.9));
        spark_line(cv, x_lo, y + 4.0, x_lo + sweep, y + 4.0, band_b, spark_alpha(fade * 0.9));
    }
    if (t < 0.55) {
        for (int i = in->prefix; i < total; i++) {
            char ch[8];
            if (spark_utf8_at(in->text, (size_t)i, ch) > 0) {
                spark_glyph(cv, in->x0 + i, in->y0, ch, cobalt, spark_alpha(1.0 - t * 1.7));
            }
        }
    }
}

static void draw_pages(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    static const SparkRgb colors[3] = {{255, 200, 105}, {255, 130, 145}, {120, 210, 255}};
    int span = (int)spark_utf8_len(in->text);
    if (span < 6) span = 10;
    if (span > 40) span = 40;
    for (int p = 0; p < 3; p++) {
        double lt = spark_clamp01((t - (double)p * 0.12) / 0.72);
        if (lt <= 0.0 || lt >= 1.0) continue;
        double lift = spark_ease_out(lt) * 5.5 * in->scale;
        double fade = 1.0 - lt;
        for (int i = 0; i < span; i++) {
            double u = (double)i / (double)span;
            double curl = 1.0 + lift * (u * u);
            spark_dot_sym(cv, (double)(in->x0 + i) * 2.0 + 1.0, in->y0, curl, colors[p],
                          spark_alpha(fade * 0.9), 1.0);
        }
    }
}

static void draw_dither_drift(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    static const uint8_t bayer[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    int span = (int)spark_utf8_len(in->text);
    if (span < 6) span = 12;
    if (span > 48) span = 48;
    double drift = spark_ease_out(t) * 3.5;
    double fade = 1.0 - t;
    SparkRgb fg = spark_rgb(165, 225, 255);
    for (int i = 0; i < span; i++) {
        for (int dy = 0; dy < 2; dy++) {
            int bx = i & 3;
            int by = dy & 3;
            if ((double)bayer[by][bx] / 16.0 > t * 0.85) {
                spark_dot_sym(cv, (double)(in->x0 + i) * 2.0 + (double)(dy & 1), in->y0,
                              fmin(5.0, (double)dy + drift), fg, spark_alpha(fade * 0.8), 1.0);
            }
        }
    }
}

static void draw_cube_turn(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    char a_ch[8], b_ch[8];
    if (spark_utf8_at(in->text, 0, a_ch) == 0) copy_str(a_ch, sizeof(a_ch), "a", 1);
    if (spark_utf8_at(in->alt, 0, b_ch) == 0) copy_str(b_ch, sizeof(b_ch), "b", 1);
    double fade = 1.0 - t * 0.85;
    SparkRgb edge = spark_rgb(255, 245, 190);
    SparkRgb face = spark_rgb(145, 220, 255);
    if (t < 0.4) {
        spark_glyph(cv, in->x0, in->y0, a_ch, face, spark_alpha(fade));
        spark_glyph(cv, in->x0 + 1, in->y0, b_ch, face, spark_alpha(fade));
    } else if (t < 0.62) {
        spark_glyph(cv, in->x0, in->y0, "\xE2\x94\x82", edge, 100);
        spark_glyph(cv, in->x0 + 1, in->y0, "\xE2\x94\x82", edge, 100);
    } else {
        spark_glyph(cv, in->x0, in->y0, b_ch, edge, spark_alpha(fade));
        spark_glyph(cv, in->x0 + 1, in->y0, a_ch, edge, spark_alpha(fade));
    }
    double mx = (double)in->x0 * 2.0 + 2.0;
    double my = (double)in->y0 * 4.0 + 1.5;
    spark_line(cv, mx, my - 3.2 * in->scale, mx, my + 3.2 * in->scale, edge,
               spark_alpha(sin(t * PIXY_PI)));
}

static void draw_crossing(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_in_out(t);
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double x1 = (double)(in->x0 + 1) * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double fade = 1.0 - t * 0.7;
    SparkRgb top_c = spark_rgb(255, 150, 95);
    SparkRgb bot_c = spark_rgb(95, 225, 255);
    int tail = spark_count(6, in->intensity, 4, 12);
    for (int k = 0; k < tail; k++) {
        double tu = spark_clamp01(u - (double)k * 0.06);
        double a = fade * (1.0 - (double)k * (0.85 / (double)tail));
        double px1 = x0 + (x1 - x0) * tu;
        double py1 = cy - sin(tu * PIXY_PI) * 3.8 * in->scale;
        double px2 = x1 + (x0 - x1) * tu;
        double py2 = cy + sin(tu * PIXY_PI) * 3.8 * in->scale;
        spark_dot_glow(cv, px1, py1, top_c, spark_alpha(a), in->intensity);
        spark_dot_glow(cv, px2, py2, bot_c, spark_alpha(a), in->intensity);
    }
}

static void draw_instance(PixySparkCanvas *cv, const SparkInstance *in, double t,
                          PixyCustomSparkFn custom_fn, void *custom_ud) {
    if (in->is_custom) {
        if (!custom_fn) return;
        PixyCustomSparkEvent ev;
        ev.lua_ref = in->lua_ref;
        ev.x0 = in->x0;
        ev.y0 = in->y0;
        ev.x1 = in->x1;
        ev.y1 = in->y1;
        ev.dir = in->dir;
        ev.word_len = in->word_len;
        ev.prefix = in->prefix;
        ev.status = in->status;
        ev.cmd_ms = in->cmd_ms;
        ev.wrapped = in->wrapped;
        ev.seed = in->seed;
        ev.text = in->text;
        ev.alt = in->alt;
        custom_fn(custom_ud, cv, &ev, t);
        return;
    }
    if (spark_draw_extra(cv, in, t)) return;
    if (spark_draw_semantic(cv, in, t)) return;
    if (spark_draw_mux(cv, in, t)) return;
    if (spark_draw_trek(cv, in, t)) return;
    switch (in->effect) {
    case SPARK_SCOPE:
        draw_scope(cv, in, t);
        break;
    case SPARK_EMBER:
        draw_ember(cv, in, t);
        break;
    case SPARK_FOUNTAIN:
        draw_fountain(cv, in, t);
        break;
    case SPARK_RELAY:
        draw_relay(cv, in, t);
        break;
    case SPARK_CHEVRON:
        draw_chevron(cv, in, t);
        break;
    case SPARK_COMET:
        draw_comet(cv, in, t);
        break;
    case SPARK_SHADOW:
        draw_shadow(cv, in, t);
        break;
    case SPARK_GRAPPLE:
        draw_grapple(cv, in, t);
        break;
    case SPARK_PORTALS:
        draw_portals(cv, in, t);
        break;
    case SPARK_LIGHTCYCLE:
        draw_lightcycle(cv, in, t);
        break;
    case SPARK_COMIC_PANELS:
        draw_comic_panels(cv, in, t);
        break;
    case SPARK_OVERPRINT:
        draw_overprint(cv, in, t);
        break;
    case SPARK_HARD_DROP:
        draw_hard_drop(cv, in, t);
        break;
    case SPARK_FLIPBOARD:
        draw_flipboard(cv, in, t);
        break;
    case SPARK_ZIPPER:
        draw_zipper(cv, in, t);
        break;
    case SPARK_INKBRUSH:
        draw_inkbrush(cv, in, t);
        break;
    case SPARK_TERRAIN_SCAN:
        draw_terrain_scan(cv, in, t);
        break;
    case SPARK_VORTEX:
        draw_vortex(cv, in, t);
        break;
    case SPARK_CHOMP:
        draw_chomp(cv, in, t);
        break;
    case SPARK_SHATTER:
        draw_shatter(cv, in, t);
        break;
    case SPARK_SLASH:
        draw_slash(cv, in, t);
        break;
    case SPARK_SWALLOW:
        draw_swallow(cv, in, t);
        break;
    case SPARK_GRAVITY_WELL:
        draw_gravity_well(cv, in, t);
        break;
    case SPARK_ROLLUP:
        draw_rollup(cv, in, t);
        break;
    case SPARK_REJOIN:
        draw_rejoin(cv, in, t);
        break;
    case SPARK_RELEASE:
        draw_release(cv, in, t);
        break;
    case SPARK_GRAVITY_RETURN:
        draw_gravity_return(cv, in, t);
        break;
    case SPARK_UNROLL:
        draw_unroll(cv, in, t);
        break;
    case SPARK_RIPPLES:
        draw_ripples(cv, in, t);
        break;
    case SPARK_SEISMIC:
        draw_seismic(cv, in, t);
        break;
    case SPARK_TAPE_SEEK:
        draw_tape_seek(cv, in, t);
        break;
    case SPARK_ETCHING:
        draw_etching(cv, in, t);
        break;
    case SPARK_HARD_CUT:
        draw_hard_cut(cv, in, t);
        break;
    case SPARK_PAGES:
        draw_pages(cv, in, t);
        break;
    case SPARK_DITHER_DRIFT:
        draw_dither_drift(cv, in, t);
        break;
    case SPARK_CUBE_TURN:
        draw_cube_turn(cv, in, t);
        break;
    case SPARK_CROSSING:
        draw_crossing(cv, in, t);
        break;
    default:
        break;
    }
}

/* ----------------------------------------------------------- JSON emission */

bool pixy_spark_render_layers(PixySparkState *s, int64_t now_ms, PixyBuf *layers_json,
                              bool *active_out, uint32_t *next_frame_ms_out) {
    return pixy_spark_render_layers_ex(s, now_ms, layers_json, active_out, next_frame_ms_out, NULL,
                                       NULL);
}

bool pixy_spark_render_layers_ex(PixySparkState *s, int64_t now_ms, PixyBuf *layers_json,
                                 bool *active_out, uint32_t *next_frame_ms_out,
                                 PixyCustomSparkFn custom_fn, void *custom_ud) {
    if (active_out) *active_out = false;
    if (next_frame_ms_out) {
        uint16_t fps = (s && s->config.fps >= 10) ? s->config.fps : 60;
        *next_frame_ms_out = (uint32_t)(1000u / fps);
    }
    if (!pixy_buf_str(layers_json, "[")) return false;
    if (!s || !s->config.enabled) {
        return pixy_buf_str(layers_json, "]");
    }

    char panes[MAX_PANES][33];
    uint16_t pane_ws[MAX_PANES];
    uint16_t pane_hs[MAX_PANES];
    int pane_count = 0;
    bool any_anim = false;

    for (int i = 0; i < MAX_INSTANCES; i++) {
        SparkInstance *in = &s->items[i];
        if (!in->active) continue;
        int64_t age = now_ms - in->start_ms;
        if (age < 0) age = 0;
        if (age >= (int64_t)in->duration_ms) {
            in->active = false;
            continue;
        }
        any_anim = true;
        bool seen = false;
        for (int p = 0; p < pane_count; p++) {
            if (strcmp(panes[p], in->pane) == 0) {
                seen = true;
                break;
            }
        }
        if (!seen && pane_count < MAX_PANES) {
            copy_str(panes[pane_count], sizeof(panes[pane_count]), in->pane, strlen(in->pane));
            pane_ws[pane_count] = in->pane_w;
            pane_hs[pane_count] = in->pane_h;
            pane_count++;
        }
    }

    for (int i = 0; i < MAX_PANES; i++) {
        SparkSemanticPane *sp = &s->semantic[i];
        if (!spark_pane_has_semantic(&s->config, sp) && !spark_pane_has_trek(&s->config, sp))
            continue;
        bool seen = false;
        for (int p = 0; p < pane_count; p++) {
            if (strcmp(panes[p], sp->pane) == 0) {
                seen = true;
                break;
            }
        }
        if (!seen && pane_count < MAX_PANES) {
            copy_str(panes[pane_count], sizeof(panes[pane_count]), sp->pane, strlen(sp->pane));
            pane_ws[pane_count] = sp->pane_w;
            pane_hs[pane_count] = sp->pane_h;
            pane_count++;
        }
    }

    bool first_layer = true;
    uint32_t sleep_ms = 0;
    for (int p = 0; p < pane_count; p++) {
        bool is_screen = strcmp(panes[p], "__screen__") == 0;
        PixySparkCanvas cv;
        canvas_init(&cv, pane_ws[p], pane_hs[p]);
        if (s->config.has_accent) {
            cv.has_accent = true;
            cv.accent = spark_rgb(s->config.accent_r, s->config.accent_g, s->config.accent_b);
        }
        if (s->config.term_palette && s->term_pal.active) {
            cv.term_pal = &s->term_pal;
        }
        SparkSemanticPane *sp = is_screen ? NULL : find_pane_sem(s, panes[p]);
        bool layer_alt_screen = false;
        if (sp) {
            bool sem_anim = false;
            spark_draw_pane_semantic(&cv, &s->config, sp, now_ms, &sem_anim, &sleep_ms);
            if (spark_draw_pane_trek(&cv, &s->config, sp, now_ms, &sem_anim)) {
                layer_alt_screen = true;
            }
            if (sem_anim) any_anim = true;
        }
        for (int i = 0; i < MAX_INSTANCES; i++) {
            SparkInstance *in = &s->items[i];
            if (!in->active || strcmp(in->pane, panes[p]) != 0) continue;
            if (in->allow_alt_screen) layer_alt_screen = true;
            double age = (double)(now_ms - in->start_ms);
            if (age < 0.0) age = 0.0;
            double t = spark_clamp01(age / (double)in->duration_ms);
            bool pane_wide =
                is_screen || in->allow_alt_screen ||
                (!in->is_custom &&
                 (in->effect == SPARK_FOCUS_FRAME || in->effect == SPARK_LONG_DONE ||
                  in->effect == SPARK_DIRENV_PULSE || in->effect == SPARK_EXIT_CUE ||
                  in->effect == SPARK_TAB_SWEEP || in->effect == SPARK_CHIP_SLIDE ||
                  in->effect == SPARK_ZOOM_BURST || in->effect == SPARK_ZOOM_SHOCKWAVE ||
                  in->effect == SPARK_BELL_RIPPLE || in->effect == SPARK_COPY_FLASH ||
                  in->effect == SPARK_LANG_TOGGLE || in->effect == SPARK_CHAIN_STOPPED ||
                  in->effect == SPARK_JOB_NOTIFY || in->effect == SPARK_CD_SWEEP ||
                  in->effect == SPARK_VETO_FLASH || in->effect == SPARK_SECRET_PULSE ||
                  in->effect == SPARK_SYNC_PULSE || in->effect == SPARK_SPLIT_FLASH ||
                  in->effect == SPARK_RESIZE_EDGE || in->effect == SPARK_PROMPT_JUMP ||
                  in->effect == SPARK_CONFIG_RELOAD || in->effect == SPARK_CLEAR_TRAIL ||
                  in->effect == SPARK_TRASH_WHOOSH || in->effect == SPARK_JOB_STASH ||
                  in->effect == SPARK_FINDER_LENS || in->effect == SPARK_SCRATCH_PORTAL ||
                  in->effect == SPARK_MAKE_FORGE || in->effect == SPARK_NAV_WARP ||
                  in->effect == SPARK_SSH_TUNNEL || in->effect == SPARK_IDLE_DRIFT ||
                  in->effect == SPARK_USER_SPARK));
            if (pane_wide) {
                cv.has_row_clip = false;
            } else {
                int lo_y = in->y0;
                int hi_y = in->y0;
                if (in->wrapped && in->y1 != in->y0) {
                    lo_y = in->y0 < in->y1 ? in->y0 : in->y1;
                    hi_y = in->y0 > in->y1 ? in->y0 : in->y1;
                }
                cv.has_row_clip = true;
                cv.clip_min_y = lo_y - 1;
                cv.clip_max_y = hi_y + 1;
            }
            cv.heat = in->heat;
            draw_instance(&cv, in, t, custom_fn, custom_ud);
            cv.heat = 0.0;
            cv.has_row_clip = false;
        }
        if (cv.count == 0 && !(cv.has_border && cv.border_alpha > 0)) continue;
        if (!first_layer && !pixy_buf_str(layers_json, ",")) return false;
        first_layer = false;
        if (is_screen) {
            if (!pixy_buf_str(layers_json, "{\"name\":\"spark\"")) return false;
        } else {
            if (!pixy_buf_str(layers_json, "{\"name\":\"spark\",\"pane\":")) return false;
            if (!pixy_buf_json_string(layers_json, panes[p], strlen(panes[p]))) return false;
            if (layer_alt_screen) {
                if (!pixy_buf_str(layers_json, ",\"alt_screen\":true")) return false;
            }
        }
        if (cv.has_border && cv.border_alpha > 0) {
            if (!pixy_buf_fmt(layers_json, ",\"border\":\"#%02x%02x%02x\",\"border_alpha\":%u",
                              (unsigned)cv.border.r, (unsigned)cv.border.g, (unsigned)cv.border.b,
                              (unsigned)cv.border_alpha))
                return false;
            if (cv.border_mode != PIXY_BORDER_SOLID) {
                const char *mname = "solid";
                switch (cv.border_mode) {
                case PIXY_BORDER_CHASE:
                    mname = "chase";
                    break;
                case PIXY_BORDER_PROGRESS:
                    mname = "progress";
                    break;
                case PIXY_BORDER_SWEEP:
                    mname = "sweep";
                    break;
                case PIXY_BORDER_EDGE:
                    mname = "edge";
                    break;
                default:
                    break;
                }
                if (!pixy_buf_fmt(layers_json,
                                  ",\"border_mode\":\"%s\",\"border_pos\":%u,\"border_span\":%u,"
                                  "\"border_dir\":%d",
                                  mname, (unsigned)cv.border_pos, (unsigned)cv.border_span,
                                  (int)cv.border_dir))
                    return false;
            }
        }
        if (!pixy_buf_str(layers_json, ",\"cells\":[")) return false;
        bool first_cell = true;
        for (size_t c = 0; c < cv.count; c++) {
            const SparkCell *cell = &cv.cells[c];
            char glyph[8];
            bool emit_fg = true;
            if (cell->has_glyph) {
                copy_str(glyph, sizeof(glyph), cell->glyph, strlen(cell->glyph));
            } else if (cell->braille != 0) {
                encode_braille(cell->braille, glyph);
            } else if (cell->is_tint) {
                glyph[0] = '\0';
                emit_fg = cell->has_fg;
            } else {
                continue;
            }
            if (!first_cell && !pixy_buf_str(layers_json, ",")) return false;
            first_cell = false;
            if (!pixy_buf_fmt(layers_json, "[%u,%u,", (unsigned)cell->x, (unsigned)cell->y))
                return false;
            if (!pixy_buf_json_string(layers_json, glyph, strlen(glyph))) return false;
            if (emit_fg) {
                if (!pixy_buf_fmt(layers_json, ",\"#%02x%02x%02x\",%u", (unsigned)cell->fg.r,
                                  (unsigned)cell->fg.g, (unsigned)cell->fg.b,
                                  (unsigned)cell->alpha))
                    return false;
            } else {
                if (!pixy_buf_fmt(layers_json, ",\"\",%u", (unsigned)cell->alpha)) return false;
            }
            if (cell->has_bg) {
                if (!pixy_buf_fmt(layers_json, ",\"#%02x%02x%02x\"", (unsigned)cell->bg.r,
                                  (unsigned)cell->bg.g, (unsigned)cell->bg.b))
                    return false;
            }
            if (!pixy_buf_str(layers_json, "]")) return false;
        }
        if (!pixy_buf_str(layers_json, "]}")) return false;
    }

    if (active_out) *active_out = any_anim || (sleep_ms > 0);
    if (!any_anim && sleep_ms > 0 && next_frame_ms_out) {
        *next_frame_ms_out = sleep_ms;
    }
    return pixy_buf_str(layers_json, "]");
}
