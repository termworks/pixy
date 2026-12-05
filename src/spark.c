/* Sparse Braille and glyph animation engine for all 37 rsille spark effects. */
#include "spark.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PIXY_PI 3.14159265358979323846
#define MAX_INSTANCES 64
#define MAX_PANES 8
#define MAX_CANVAS_CELLS 512
#define RELAY_WINDOW_MS 380
#define CHOMP_WINDOW_MS 500

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} Rgb;

typedef struct {
    const char *name;
    bool by_default;
} EffectMeta;

static const EffectMeta EFFECT_META[SPARK_EFFECT_COUNT] = {
    /* Type (4) */
    {"scope", true},
    {"ember", false},
    {"fountain", false},
    {"relay", false},
    /* Move 1 char (1) */
    {"chevron", true},
    /* Jump (6) */
    {"comet", true},
    {"shadow", true},
    {"grapple", true},
    {"portals", false},
    {"lightcycle", false},
    {"comic-panels", false},
    /* Complete (6) */
    {"overprint", true},
    {"hard-drop", true},
    {"flipboard", false},
    {"zipper", false},
    {"inkbrush", false},
    {"terrain-scan", false},
    /* Backspace (2) */
    {"vortex", true},
    {"chomp", false},
    /* Forward delete (1) */
    {"shatter", true},
    /* Cut word (4) */
    {"slash", true},
    {"swallow", false},
    {"gravity-well", false},
    {"rollup", false},
    /* Yank / paste (4) */
    {"rejoin", true},
    {"release", false},
    {"gravity-return", false},
    {"unroll", false},
    /* Space (2) */
    {"ripples", true},
    {"seismic", false},
    /* History (5) */
    {"tape-seek", true},
    {"etching", true},
    {"hard-cut", true},
    {"pages", false},
    {"dither-drift", false},
    /* Transpose (2) */
    {"cube-turn", true},
    {"crossing", false},
};

typedef struct {
    char pane[33];
    int64_t type_ms[4];
    int type_x[4];
    int type_y[4];
    int type_count;
    int64_t last_bs_ms;
    int bs_streak;
} PaneHistory;

typedef struct {
    bool active;
    PixySparkEffect effect;
    char pane[33];
    uint16_t pane_w;
    uint16_t pane_h;
    int64_t start_ms;
    int32_t duration_ms;
    uint32_t seed;
    int x0;
    int y0;
    int x1;
    int y1;
    int dir;
    int word_len;
    int prefix;
    bool wrapped;
    int relay_n;
    int relay_x[4];
    int relay_y[4];
    char text[96];
    char alt[96];
} SparkInstance;

struct PixySparkState {
    PixySparkConfig config;
    SparkInstance items[MAX_INSTANCES];
    PaneHistory panes[MAX_PANES];
    uint32_t seq;
};

/* ---------------------------------------------------------------- helpers */

static double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static double ease_out(double t) {
    double u = 1.0 - clamp01(t);
    return 1.0 - u * u * u;
}

static double ease_in_out(double t) {
    t = clamp01(t);
    return t < 0.5 ? 4.0 * t * t * t : 1.0 - pow(-2.0 * t + 2.0, 3.0) / 2.0;
}

static Rgb rgb_make(uint8_t r, uint8_t g, uint8_t b) {
    Rgb c = {r, g, b};
    return c;
}

static Rgb rgb_lerp(Rgb a, Rgb b, double t) {
    t = clamp01(t);
    Rgb c;
    c.r = (uint8_t)(a.r + (b.r - a.r) * t + 0.5);
    c.g = (uint8_t)(a.g + (b.g - a.g) * t + 0.5);
    c.b = (uint8_t)(a.b + (b.b - a.b) * t + 0.5);
    return c;
}

static uint32_t hash_u32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static double rand01(uint32_t seed, uint32_t idx) {
    return (double)(hash_u32(seed ^ (idx * 2654435761u)) & 0xFFFFu) / 65535.0;
}

static uint8_t alpha_u8(double v) {
    if (v <= 0.0) return 0;
    if (v >= 1.0) return 100;
    return (uint8_t)(v * 100.0 + 0.5);
}

static int iabs_v(int v) {
    return v < 0 ? -v : v;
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

/* Extract the idx-th UTF-8 character from text into out (up to 4 bytes + NUL). */
static size_t utf8_char_at(const char *text, size_t idx, char out[8]) {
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

static size_t utf8_count(const char *text) {
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        if ((*p & 0xC0) != 0x80) n++;
        p++;
    }
    return n;
}

/* ----------------------------------------------------------- sparse canvas */

typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t braille;
    bool has_glyph;
    char glyph[8];
    Rgb fg;
    uint8_t alpha;
    bool has_bg;
    Rgb bg;
} CanvasCell;

typedef struct {
    uint16_t width;
    uint16_t height;
    CanvasCell cells[MAX_CANVAS_CELLS];
    size_t count;
} SparkCanvas;

static void canvas_init(SparkCanvas *cv, uint16_t w, uint16_t h) {
    cv->width = w;
    cv->height = h;
    cv->count = 0;
}

static CanvasCell *canvas_cell(SparkCanvas *cv, int cx, int cy) {
    if (cx < 0 || cy < 0 || cx >= (int)cv->width || cy >= (int)cv->height) return NULL;
    for (size_t i = 0; i < cv->count; i++) {
        if (cv->cells[i].x == (uint16_t)cx && cv->cells[i].y == (uint16_t)cy) return &cv->cells[i];
    }
    if (cv->count >= MAX_CANVAS_CELLS) return NULL;
    CanvasCell *c = &cv->cells[cv->count++];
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

static void braille_dot(SparkCanvas *cv, double px, double py, Rgb color, uint8_t alpha) {
    if (alpha == 0) return;
    int ix = (int)floor(px + 0.5);
    int iy = (int)floor(py + 0.5);
    int cx = ix >= 0 ? ix / 2 : (ix - 1) / 2;
    int cy = iy >= 0 ? iy / 4 : (iy - 3) / 4;
    CanvasCell *c = canvas_cell(cv, cx, cy);
    if (!c) return;
    int sx = ix - cx * 2;
    int sy = iy - cy * 4;
    c->braille |= braille_bit(sx, sy);
    if (!c->has_glyph && alpha >= c->alpha) {
        c->fg = color;
        c->alpha = alpha;
    }
}

static void braille_line(SparkCanvas *cv, double x0, double y0, double x1, double y1, Rgb color,
                         uint8_t alpha) {
    double dx = x1 - x0;
    double dy = y1 - y0;
    double dist = sqrt(dx * dx + dy * dy);
    int steps = (int)ceil(dist);
    if (steps < 1) steps = 1;
    if (steps > 160) steps = 160;
    for (int i = 0; i <= steps; i++) {
        double u = (double)i / (double)steps;
        braille_dot(cv, x0 + dx * u, y0 + dy * u, color, alpha);
    }
}

static void braille_ring(SparkCanvas *cv, double cx, double cy, double rx, double ry, int samples,
                         Rgb color, uint8_t alpha) {
    if (samples < 8) samples = 8;
    for (int i = 0; i < samples; i++) {
        double a = (2.0 * PIXY_PI * (double)i) / (double)samples;
        braille_dot(cv, cx + cos(a) * rx, cy + sin(a) * ry, color, alpha);
    }
}

static void braille_arc(SparkCanvas *cv, double cx, double cy, double rx, double ry, double a0,
                        double a1, int samples, Rgb color, uint8_t alpha) {
    if (samples < 4) samples = 4;
    for (int i = 0; i <= samples; i++) {
        double u = (double)i / (double)samples;
        double a = a0 + (a1 - a0) * u;
        braille_dot(cv, cx + cos(a) * rx, cy + sin(a) * ry, color, alpha);
    }
}

static void put_glyph(SparkCanvas *cv, int cx, int cy, const char *glyph, Rgb fg, uint8_t alpha) {
    if (alpha == 0 || !glyph || !glyph[0]) return;
    CanvasCell *c = canvas_cell(cv, cx, cy);
    if (!c) return;
    if (!c->has_glyph || alpha >= c->alpha) {
        c->has_glyph = true;
        copy_str(c->glyph, sizeof(c->glyph), glyph, strlen(glyph));
        c->fg = fg;
        c->alpha = alpha;
    }
}

static void put_glyph_bg(SparkCanvas *cv, int cx, int cy, const char *glyph, Rgb fg, Rgb bg,
                         uint8_t alpha) {
    if (alpha == 0 || !glyph || !glyph[0]) return;
    CanvasCell *c = canvas_cell(cv, cx, cy);
    if (!c) return;
    if (!c->has_glyph || alpha >= c->alpha) {
        c->has_glyph = true;
        copy_str(c->glyph, sizeof(c->glyph), glyph, strlen(glyph));
        c->fg = fg;
        c->alpha = alpha;
        c->has_bg = true;
        c->bg = bg;
    }
}

static void encode_braille(uint8_t mask, char out[4]) {
    out[0] = (char)0xE2;
    out[1] = (char)(0xA0 | ((mask >> 6) & 0x03));
    out[2] = (char)(0x80 | (mask & 0x3F));
    out[3] = '\0';
}

/* ------------------------------------------------------ config & registry */

void pixy_spark_config_defaults(PixySparkConfig *cfg) {
    if (!cfg) return;
    cfg->enabled = true;
    cfg->fps = 60;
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
    if (cfg) {
        s->config = *cfg;
    } else {
        pixy_spark_config_defaults(&s->config);
    }
    if (s->config.fps < 10) s->config.fps = 10;
    if (s->config.fps > 120) s->config.fps = 120;
    return s;
}

void pixy_spark_free(PixySparkState *state) {
    free(state);
}

void pixy_spark_set_config(PixySparkState *state, const PixySparkConfig *cfg) {
    if (!state || !cfg) return;
    state->config = *cfg;
    if (state->config.fps < 10) state->config.fps = 10;
    if (state->config.fps > 120) state->config.fps = 120;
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

static void clear_pane(PixySparkState *s, const char *pane) {
    for (int i = 0; i < MAX_INSTANCES; i++) {
        if (s->items[i].active && strcmp(s->items[i].pane, pane) == 0) {
            s->items[i].active = false;
        }
    }
}

static SparkInstance *spawn_effect(PixySparkState *s, PixySparkEffect eff, const char *pane,
                                   uint16_t pane_w, uint16_t pane_h, int64_t now_ms,
                                   int32_t duration_ms) {
    if (!s->config.enabled || !s->config.effects[eff]) return NULL;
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
    inst->effect = eff;
    copy_str(inst->pane, sizeof(inst->pane), pane, strlen(pane));
    inst->pane_w = pane_w;
    inst->pane_h = pane_h;
    inst->start_ms = now_ms;
    inst->duration_ms = duration_ms;
    inst->seed = hash_u32(++s->seq ^ (uint32_t)now_ms ^ ((uint32_t)eff << 8));
    return inst;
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

/* --------------------------------------------------------- event ingestion */

void pixy_spark_ingest(PixySparkState *s, const PixyJson *req) {
    if (!s || !req || !s->config.enabled) return;

    size_t topic_len = 0;
    const char *topic = json_str_field(req, "topic", &topic_len);
    if (!topic || topic_len != 4 || memcmp(topic, "edit", 4) != 0) return;

    size_t pane_len = 0;
    const char *pane_raw = json_str_field(req, "pane", &pane_len);
    char pane[33];
    copy_str(pane, sizeof(pane), pane_raw ? pane_raw : "default", pane_raw ? pane_len : 7);

    bool alt_screen = json_bool_field(req, "alt_screen", false);
    if (alt_screen) {
        clear_pane(s, pane);
        return;
    }

    int64_t now_ms = json_i64_field(req, "now_ms", 0);
    uint16_t pane_w = (uint16_t)json_int_field(req, "pane_w", 80);
    uint16_t pane_h = (uint16_t)json_int_field(req, "pane_h", 24);
    int cx = json_int_field(req, "cursor_x", 0);
    int cy = json_int_field(req, "cursor_y", 0);

    const PixyJson *data = pixy_json_get(req, "data");
    if (!data || pixy_json_kind(data) != PIXY_JSON_OBJECT) return;

    size_t act_len = 0;
    const char *action = json_str_field(data, "action", &act_len);
    if (!action || act_len == 0) return;

    PaneHistory *ph = pane_hist(s, pane);

    if (strcmp(action, "clear") == 0 || strcmp(action, "accept") == 0) {
        clear_pane(s, pane);
        ph->type_count = 0;
        ph->bs_streak = 0;
        return;
    }

    if (strcmp(action, "type") == 0) {
        size_t ch_len = 0;
        const char *ch = json_str_field(data, "ch", &ch_len);
        int tx = cx > 0 ? cx - 1 : cx;

        /* Record keystroke history for relay (3+ rapid keystrokes). */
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

        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_SCOPE, pane, pane_w, pane_h, now_ms, 260)) != NULL) {
            in->x0 = tx;
            in->y0 = cy;
        }
        if ((in = spawn_effect(s, SPARK_EMBER, pane, pane_w, pane_h, now_ms, 340)) != NULL) {
            in->x0 = tx;
            in->y0 = cy;
            copy_str(in->text, sizeof(in->text), ch, ch_len);
        }
        if ((in = spawn_effect(s, SPARK_FOUNTAIN, pane, pane_w, pane_h, now_ms, 360)) != NULL) {
            in->x0 = tx;
            in->y0 = cy;
        }
        if (ph->type_count >= 3 &&
            (in = spawn_effect(s, SPARK_RELAY, pane, pane_w, pane_h, now_ms, 280)) != NULL) {
            in->x0 = tx;
            in->y0 = cy;
            in->relay_n = ph->type_count;
            for (int k = 0; k < ph->type_count; k++) {
                in->relay_x[k] = ph->type_x[k];
                in->relay_y[k] = ph->type_y[k];
            }
        }
        return;
    }

    if (strcmp(action, "space") == 0) {
        int word_len = json_int_field(data, "word_len", 0);
        ph->bs_streak = 0;
        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_RIPPLES, pane, pane_w, pane_h, now_ms, 380)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
        }
        if (word_len >= 4 &&
            (in = spawn_effect(s, SPARK_SEISMIC, pane, pane_w, pane_h, now_ms, 520)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->word_len = word_len;
        }
        return;
    }

    if (strcmp(action, "move") == 0) {
        int fdx = json_int_field(data, "from_dx", -1);
        int fdy = json_int_field(data, "from_dy", 0);
        int dir = json_int_field(data, "dir", fdx < 0 ? 1 : -1);
        SparkInstance *in = spawn_effect(s, SPARK_CHEVRON, pane, pane_w, pane_h, now_ms, 200);
        if (in) {
            in->x0 = cx + fdx;
            in->y0 = cy + fdy;
            in->x1 = cx;
            in->y1 = cy;
            in->dir = dir >= 0 ? 1 : -1;
        }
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
            if ((in = spawn_effect(s, SPARK_COMET, pane, pane_w, pane_h, now_ms, 340)) != NULL) {
                in->x0 = fx;
                in->y0 = fy;
                in->x1 = cx;
                in->y1 = cy;
            }
            if ((in = spawn_effect(s, SPARK_SHADOW, pane, pane_w, pane_h, now_ms, 360)) != NULL) {
                in->x0 = fx;
                in->y0 = fy;
                in->x1 = cx;
                in->y1 = cy;
            }
            if ((in = spawn_effect(s, SPARK_GRAPPLE, pane, pane_w, pane_h, now_ms, 320)) != NULL) {
                in->x0 = fx;
                in->y0 = fy;
                in->x1 = cx;
                in->y1 = cy;
            }
        }
        if ((in = spawn_effect(s, SPARK_PORTALS, pane, pane_w, pane_h, now_ms, 420)) != NULL) {
            in->x0 = fx;
            in->y0 = fy;
            in->x1 = cx;
            in->y1 = cy;
            in->wrapped = wrapped;
        }
        if ((in = spawn_effect(s, SPARK_LIGHTCYCLE, pane, pane_w, pane_h, now_ms, 400)) != NULL) {
            in->x0 = fx;
            in->y0 = fy;
            in->x1 = cx;
            in->y1 = cy;
            in->wrapped = wrapped;
        }
        if (wrapped &&
            (in = spawn_effect(s, SPARK_COMIC_PANELS, pane, pane_w, pane_h, now_ms, 420)) != NULL) {
            in->x0 = fx;
            in->y0 = fy;
            in->x1 = cx;
            in->y1 = cy;
            in->wrapped = true;
        }
        return;
    }

    if (strcmp(action, "complete") == 0) {
        int fdx = json_int_field(data, "from_dx", -4);
        int fdy = json_int_field(data, "from_dy", 0);
        size_t tlen = 0;
        const char *text = json_str_field(data, "text", &tlen);
        int fx = cx + fdx;
        int fy = cy + fdy;
        static const PixySparkEffect comp_effs[6] = {
            SPARK_OVERPRINT, SPARK_HARD_DROP, SPARK_FLIPBOARD,
            SPARK_ZIPPER,    SPARK_INKBRUSH,  SPARK_TERRAIN_SCAN,
        };
        static const int32_t comp_durs[6] = {340, 420, 440, 380, 360, 420};
        for (int i = 0; i < 6; i++) {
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
        return;
    }

    if (strcmp(action, "backspace") == 0) {
        size_t ch_len = 0;
        const char *ch = json_str_field(data, "ch", &ch_len);
        if (now_ms - ph->last_bs_ms <= CHOMP_WINDOW_MS) ph->bs_streak++;
        else ph->bs_streak = 1;
        ph->last_bs_ms = now_ms;

        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_VORTEX, pane, pane_w, pane_h, now_ms, 300)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            copy_str(in->text, sizeof(in->text), ch, ch_len);
        }
        if (ph->bs_streak >= 2 &&
            (in = spawn_effect(s, SPARK_CHOMP, pane, pane_w, pane_h, now_ms, 260)) != NULL) {
            in->x0 = cx;
            in->y0 = cy;
            in->word_len = ph->bs_streak;
            copy_str(in->text, sizeof(in->text), ch, ch_len);
        }
        return;
    }

    if (strcmp(action, "delete") == 0) {
        size_t ch_len = 0;
        const char *ch = json_str_field(data, "ch", &ch_len);
        SparkInstance *in = spawn_effect(s, SPARK_SHATTER, pane, pane_w, pane_h, now_ms, 340);
        if (in) {
            in->x0 = cx;
            in->y0 = cy;
            copy_str(in->text, sizeof(in->text), ch, ch_len);
        }
        return;
    }

    if (strcmp(action, "cut") == 0) {
        int fdx = json_int_field(data, "from_dx", 4);
        int fdy = json_int_field(data, "from_dy", 0);
        size_t tlen = 0;
        const char *text = json_str_field(data, "text", &tlen);
        int end_x = cx + fdx;
        int end_y = cy + fdy;
        static const PixySparkEffect cut_effs[4] = {SPARK_SLASH, SPARK_SWALLOW, SPARK_GRAVITY_WELL,
                                                    SPARK_ROLLUP};
        static const int32_t cut_durs[4] = {380, 440, 440, 420};
        for (int i = 0; i < 4; i++) {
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
        return;
    }

    if (strcmp(action, "yank") == 0) {
        int fdx = json_int_field(data, "from_dx", -4);
        int fdy = json_int_field(data, "from_dy", 0);
        size_t tlen = 0;
        const char *text = json_str_field(data, "text", &tlen);
        int start_x = cx + fdx;
        int start_y = cy + fdy;
        static const PixySparkEffect yank_effs[4] = {SPARK_REJOIN, SPARK_RELEASE,
                                                     SPARK_GRAVITY_RETURN, SPARK_UNROLL};
        static const int32_t yank_durs[4] = {380, 440, 440, 420};
        for (int i = 0; i < 4; i++) {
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
        static const PixySparkEffect hist_effs[5] = {SPARK_TAPE_SEEK, SPARK_ETCHING, SPARK_HARD_CUT,
                                                     SPARK_PAGES, SPARK_DITHER_DRIFT};
        static const int32_t hist_durs[5] = {340, 380, 340, 420, 380};
        for (int i = 0; i < 5; i++) {
            SparkInstance *in =
                spawn_effect(s, hist_effs[i], pane, pane_w, pane_h, now_ms, hist_durs[i]);
            if (in) {
                in->x0 = sx;
                in->y0 = sy;
                in->x1 = cx;
                in->y1 = cy;
                in->dir = dir >= 0 ? 1 : -1;
                in->prefix = prefix;
                copy_str(in->text, sizeof(in->text), new_t, nlen);
                copy_str(in->alt, sizeof(in->alt), old_t, olen);
            }
        }
        return;
    }

    if (strcmp(action, "transpose") == 0) {
        size_t alen = 0, blen = 0;
        const char *a = json_str_field(data, "a", &alen);
        const char *b = json_str_field(data, "b", &blen);
        SparkInstance *in;
        if ((in = spawn_effect(s, SPARK_CUBE_TURN, pane, pane_w, pane_h, now_ms, 340)) != NULL) {
            in->x0 = cx >= 2 ? cx - 2 : 0;
            in->y0 = cy;
            copy_str(in->text, sizeof(in->text), a, alen);
            copy_str(in->alt, sizeof(in->alt), b, blen);
        }
        if ((in = spawn_effect(s, SPARK_CROSSING, pane, pane_w, pane_h, now_ms, 340)) != NULL) {
            in->x0 = cx >= 2 ? cx - 2 : 0;
            in->y0 = cy;
            copy_str(in->text, sizeof(in->text), a, alen);
            copy_str(in->alt, sizeof(in->alt), b, blen);
        }
    }
}

/* ----------------------------------------------------- 37 effect renderers */

/* 1. scope: green oscilloscope waveform peaks above the caret. */
static void draw_scope(SparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t * t;
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.0;
    double phase = (double)(in->seed & 63u) * 0.2 + t * 8.5;
    double amp = (1.0 - t) * 4.2 + 0.8;
    Rgb green = rgb_lerp(rgb_make(120, 255, 165), rgb_make(30, 190, 95), t);
    for (int dx = -8; dx <= 8; dx++) {
        double env = exp(-((double)dx * (double)dx) / 22.0);
        double wave = sin((double)dx * 0.72 + phase) * amp * env;
        double py = cy - 2.0 - fabs(wave);
        uint8_t a = alpha_u8(fade * (0.35 + 0.65 * env));
        braille_dot(cv, cx + (double)dx, py, green, a);
        if (fabs(wave) > 1.8) {
            braille_dot(cv, cx + (double)dx, py + 1.0, rgb_make(70, 225, 125),
                        alpha_u8(fade * 0.5));
        }
    }
}

/* 2. ember: glowing amber letter + rising hot sparks cooling with time. */
static void draw_ember(SparkCanvas *cv, const SparkInstance *in, double t) {
    Rgb hot = rgb_lerp(rgb_make(255, 240, 170), rgb_make(235, 95, 25), t);
    char ch[8];
    if (utf8_char_at(in->text, 0, ch) > 0 && t < 0.75) {
        put_glyph(cv, in->x0, in->y0, ch, hot, alpha_u8(1.0 - t * 1.15));
    }
    double bx = (double)in->x0 * 2.0 + 1.0;
    double by = (double)in->y0 * 4.0 + 1.0;
    for (int i = 0; i < 7; i++) {
        double drift = (rand01(in->seed, (uint32_t)i) - 0.5) * 6.0;
        double spd = 3.5 + rand01(in->seed, (uint32_t)(i + 10)) * 5.0;
        double px = bx + drift * t + sin(t * 9.0 + (double)i) * 0.8;
        double py = by - spd * t;
        Rgb sc = rgb_lerp(rgb_make(255, 210, 90), rgb_make(190, 55, 15), t);
        braille_dot(cv, px, py, sc, alpha_u8((1.0 - t) * 0.95));
    }
}

/* 3. fountain: multicolored jets fanning upward from the caret. */
static void draw_fountain(SparkCanvas *cv, const SparkInstance *in, double t) {
    static const Rgb pal[4] = {
        {80, 235, 255},
        {255, 110, 220},
        {255, 215, 75},
        {110, 250, 150},
    };
    double bx = (double)in->x0 * 2.0 + 1.0;
    double by = (double)in->y0 * 4.0 + 1.0;
    double fade = 1.0 - t * t;
    for (int i = 0; i < 10; i++) {
        double angle = -PIXY_PI * (0.2 + 0.6 * ((double)i / 9.0));
        double spd = 6.5 + rand01(in->seed, (uint32_t)i) * 5.5;
        double vx = cos(angle) * spd;
        double vy = sin(angle) * spd;
        double px = bx + vx * t;
        double py = by + vy * t + 9.5 * t * t;
        braille_dot(cv, px, py, pal[i & 3], alpha_u8(fade));
        if (t > 0.08) {
            double pt = t - 0.06;
            braille_dot(cv, bx + vx * pt, by + vy * pt + 9.5 * pt * pt, pal[i & 3],
                        alpha_u8(fade * 0.55));
        }
    }
}

/* 4. relay: electric blue pulse connecting 3+ rapid keystrokes. */
static void draw_relay(SparkCanvas *cv, const SparkInstance *in, double t) {
    if (in->relay_n < 2) return;
    double fade = 1.0 - t;
    Rgb bolt = rgb_lerp(rgb_make(160, 230, 255), rgb_make(55, 130, 255), t);
    for (int i = 0; i < in->relay_n - 1; i++) {
        double x0 = (double)in->relay_x[i] * 2.0 + 1.0;
        double y0 = (double)in->relay_y[i] * 4.0 + 2.0;
        double x1 = (double)in->relay_x[i + 1] * 2.0 + 1.0;
        double y1 = (double)in->relay_y[i + 1] * 4.0 + 2.0;
        double mx = (x0 + x1) * 0.5;
        double my = (y0 + y1) * 0.5 - 2.5 * (1.0 - t * 0.5);
        for (int s = 0; s <= 12; s++) {
            double u = (double)s / 12.0;
            double inv = 1.0 - u;
            double px = inv * inv * x0 + 2.0 * inv * u * mx + u * u * x1;
            double py = inv * inv * y0 + 2.0 * inv * u * my + u * u * y1;
            double pulse = exp(-pow((u - t) * 4.5, 2.0));
            Rgb c = rgb_lerp(bolt, rgb_make(240, 252, 255), pulse);
            braille_dot(cv, px, py, c, alpha_u8(fade * (0.45 + 0.55 * pulse)));
        }
    }
}

/* 5. chevron: crisp small arrow following the caret 1 step. */
static void draw_chevron(SparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t;
    Rgb c = rgb_lerp(rgb_make(180, 235, 255), rgb_make(90, 155, 215), t);
    const char *arrow = in->dir > 0 ? "\xE2\x80\xBA" : "\xE2\x80\xB9"; /* › or ‹ */
    put_glyph(cv, in->x0, in->y0, arrow, c, alpha_u8(fade * 0.95));
    double px = (double)in->x0 * 2.0 + (in->dir > 0 ? 1.5 : 0.5);
    double py = (double)in->y0 * 4.0 + 2.0;
    braille_dot(cv, px + (double)in->dir * t * 2.0, py - 1.0, c, alpha_u8(fade * 0.6));
    braille_dot(cv, px + (double)in->dir * t * 2.0, py + 1.0, c, alpha_u8(fade * 0.6));
}

/* 6. comet: bright arcing comet on the same row. */
static void draw_comet(SparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y0 = (double)in->y0 * 4.0 + 2.0;
    double span = fabs(x1 - x0);
    double arch = fmin(6.0, 1.8 + span * 0.14);
    double head = ease_out(t);
    double tail = clamp01(head - 0.45);
    for (int i = 0; i <= 22; i++) {
        double u = tail + (head - tail) * ((double)i / 22.0);
        double px = x0 + (x1 - x0) * u;
        double py = y0 - sin(u * PIXY_PI) * arch;
        double rel = (double)i / 22.0;
        Rgb c = rgb_lerp(rgb_make(75, 165, 255), rgb_make(255, 250, 215), rel);
        uint8_t a = alpha_u8(rel * (1.0 - t * 0.75));
        braille_dot(cv, px, py, c, a);
        if (rel > 0.8) braille_dot(cv, px, py - 1.0, rgb_make(255, 255, 240), a);
    }
}

/* 7. shadow: dark indigo dissolving trail across the jumped span. */
static void draw_shadow(SparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    double y = (double)in->y0 * 4.0 + 2.0;
    Rgb dark = rgb_make(105, 95, 165);
    for (int x = lo; x <= hi; x++) {
        for (int d = 0; d < 4; d++) {
            double thresh = rand01(in->seed, (uint32_t)(x * 7 + d));
            if (thresh > t) {
                double px = (double)x * 2.0 + (double)(d & 1);
                double py = y + ((double)(d >> 1) - 0.5) * 2.0;
                braille_dot(cv, px, py, dark, alpha_u8((1.0 - t) * 0.65));
            }
        }
    }
}

/* 8. grapple: metallic hook shooting across the row, snapping taut & retracting. */
static void draw_grapple(SparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y = (double)in->y0 * 4.0 + 1.0;
    double start_u = t < 0.45 ? 0.0 : ease_out((t - 0.45) / 0.55);
    double end_u = t < 0.35 ? ease_out(t / 0.35) : 1.0;
    double sx = x0 + (x1 - x0) * start_u;
    double ex = x0 + (x1 - x0) * end_u;
    double sag = (t < 0.45) ? sin(t * 22.0) * 1.4 * (1.0 - t) : 0.0;
    Rgb steel = rgb_make(180, 200, 225);
    Rgb hook = rgb_make(255, 215, 115);
    int steps = (int)fabs(ex - sx);
    if (steps < 4) steps = 4;
    if (steps > 96) steps = 96;
    for (int i = 0; i <= steps; i++) {
        double u = (double)i / (double)steps;
        double px = sx + (ex - sx) * u;
        double py = y + sin(u * PIXY_PI) * sag;
        braille_dot(cv, px, py, steel, alpha_u8((1.0 - t * 0.7) * 0.85));
    }
    braille_dot(cv, ex, y - 1.0, hook, alpha_u8(1.0 - t * 0.6));
    braille_dot(cv, ex, y + 1.0, hook, alpha_u8(1.0 - t * 0.6));
    braille_dot(cv, ex + (x1 >= x0 ? 1.0 : -1.0), y, hook, alpha_u8(1.0 - t * 0.5));
}

/* 9. portals: violet departure ring + emerald arrival ring (works across wrapped lines). */
static void draw_portals(SparkCanvas *cv, const SparkInstance *in, double t) {
    double open = t < 0.25 ? ease_out(t / 0.25) : 1.0 - clamp01((t - 0.55) / 0.45);
    double rx = 2.4 * open;
    double ry = 4.2 * open;
    Rgb violet = rgb_lerp(rgb_make(225, 130, 255), rgb_make(135, 65, 240), t);
    Rgb green = rgb_lerp(rgb_make(140, 255, 185), rgb_make(40, 210, 125), t);
    double fx = (double)in->x0 * 2.0 + 1.0;
    double fy = (double)in->y0 * 4.0 + 2.0;
    double tx = (double)in->x1 * 2.0 + 1.0;
    double ty = (double)in->y1 * 4.0 + 2.0;
    uint8_t a = alpha_u8(open);
    braille_ring(cv, fx, fy, rx, ry, 20, violet, a);
    braille_ring(cv, tx, ty, rx, ry, 20, green, a);
    /* Swirling portal sparks. */
    for (int i = 0; i < 4; i++) {
        double ang = t * 10.0 + (double)i * (PIXY_PI * 0.5);
        braille_dot(cv, fx + cos(ang) * rx * 0.65, fy + sin(ang) * ry * 0.65,
                    rgb_make(250, 200, 255), a);
        braille_dot(cv, tx + cos(-ang) * rx * 0.65, ty + sin(-ang) * ry * 0.65,
                    rgb_make(210, 255, 225), a);
    }
}

/* 10. lightcycle: bright dot turning 2 right angles leaving a receding cyan wall. */
static void draw_lightcycle(SparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double y0 = (double)in->y0 * 4.0 + 2.0;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y1 = (double)in->y1 * 4.0 + 2.0;
    double mid_y = (in->y0 == in->y1) ? (y0 - 4.0) : ((y0 + y1) * 0.5);
    /* 3 orthogonal segments: (x0,y0)->(x0,mid_y)->(x1,mid_y)->(x1,y1). */
    double pts[4][2] = {{x0, y0}, {x0, mid_y}, {x1, mid_y}, {x1, y1}};
    double seg_len[3];
    double total = 0.0;
    for (int i = 0; i < 3; i++) {
        seg_len[i] = fabs(pts[i + 1][0] - pts[i][0]) + fabs(pts[i + 1][1] - pts[i][1]);
        if (seg_len[i] < 0.5) seg_len[i] = 0.5;
        total += seg_len[i];
    }
    double head_d = ease_out(t) * total;
    double tail_d = clamp01((t - 0.35) / 0.65) * total;
    Rgb cyan = rgb_make(45, 225, 255);
    Rgb head_c = rgb_make(235, 255, 255);
    int samples = 48;
    for (int s = 0; s <= samples; s++) {
        double d = tail_d + (head_d - tail_d) * ((double)s / (double)samples);
        double rem = d;
        double px = x1, py = y1;
        for (int i = 0; i < 3; i++) {
            if (rem <= seg_len[i] || i == 2) {
                double u = clamp01(rem / seg_len[i]);
                px = pts[i][0] + (pts[i + 1][0] - pts[i][0]) * u;
                py = pts[i][1] + (pts[i + 1][1] - pts[i][1]) * u;
                break;
            }
            rem -= seg_len[i];
        }
        double rel = (double)s / (double)samples;
        braille_dot(cv, px, py, rgb_lerp(cyan, head_c, rel > 0.85 ? 1.0 : 0.0),
                    alpha_u8((1.0 - t * 0.55) * (0.35 + 0.65 * rel)));
    }
}

/* 11. comic-panels: wrapped jump speed lines at departure + diagonal gutter & star at arrival. */
static void draw_comic_panels(SparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t * t;
    double fx = (double)in->x0 * 2.0 + 1.0;
    double fy = (double)in->y0 * 4.0 + 2.0;
    double tx = (double)in->x1 * 2.0 + 1.0;
    double ty = (double)in->y1 * 4.0 + 2.0;
    Rgb ink = rgb_make(255, 235, 110);
    Rgb star = rgb_make(255, 120, 90);
    /* Speed lines radiating from departure. */
    for (int i = -2; i <= 2; i++) {
        double ox = fx + (double)i * 2.2;
        braille_line(cv, ox, fy - 2.0, ox + 5.0 * (1.0 - t * 0.3), fy - 2.0, ink,
                     alpha_u8(fade * 0.8));
    }
    /* Diagonal comic panel gutter near arrival. */
    double g = 4.0 + t * 2.0;
    braille_line(cv, tx - g, ty + g, tx + g, ty - g, rgb_make(245, 245, 255), alpha_u8(fade * 0.9));
    /* Impact star at arrival. */
    put_glyph(cv, in->x1, in->y1, t < 0.5 ? "\xE2\x9C\xA6" : "\xE2\x9C\xA7", star,
              alpha_u8(fade)); /* ✦ / ✧ */
}

/* 12. overprint: magenta & cyan letter impressions sliding into alignment. */
static void draw_overprint(SparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = utf8_count(in->text);
    if (n == 0) n = (size_t)iabs_v(in->x1 - in->x0);
    if (n > 48) n = 48;
    int off = (int)ceil((1.0 - ease_out(t)) * 3.0);
    uint8_t a = alpha_u8(1.0 - t * 0.85);
    Rgb magenta = rgb_make(255, 80, 210);
    Rgb cyan = rgb_make(70, 235, 255);
    for (size_t i = 0; i < n; i++) {
        char ch[8];
        if (utf8_char_at(in->text, i, ch) == 0) copy_str(ch, sizeof(ch), "*", 1);
        int x = in->x0 + (int)i;
        put_glyph(cv, x - off, in->y0, ch, magenta, a);
        put_glyph(cv, x + off, in->y0, ch, cyan, a);
    }
}

/* 13. hard-drop: staggered blocks dropping into outlined slots over added letters. */
static void draw_hard_drop(SparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = utf8_count(in->text);
    if (n == 0) n = (size_t)iabs_v(in->x1 - in->x0);
    if (n > 40) n = 40;
    Rgb slot_c = rgb_make(120, 145, 195);
    Rgb blk_c = rgb_make(110, 225, 255);
    for (size_t i = 0; i < n; i++) {
        double stagger = (double)i * 0.04;
        double lt = clamp01((t - stagger) / 0.55);
        int x = in->x0 + (int)i;
        if (lt < 1.0) {
            int drop_y = in->y0 - (int)round((1.0 - ease_out(lt)) * 3.0);
            put_glyph(cv, x, in->y0, "\xE2\x96\xA2", slot_c, alpha_u8((1.0 - lt) * 0.65)); /* ▢ */
            put_glyph(cv, x, drop_y, "\xE2\x96\x88", blk_c, alpha_u8(1.0 - lt * 0.35));    /* █ */
        } else {
            double flash = 1.0 - clamp01((t - stagger - 0.55) / 0.35);
            if (flash > 0.05) {
                char ch[8];
                if (utf8_char_at(in->text, i, ch) > 0) {
                    put_glyph(cv, x, in->y0, ch, rgb_make(235, 252, 255), alpha_u8(flash));
                }
            }
        }
    }
}

/* 14. flipboard: split-flap letters flipping in sequence before locking in. */
static void draw_flipboard(SparkCanvas *cv, const SparkInstance *in, double t) {
    static const char FLAPS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/-_.";
    size_t n = utf8_count(in->text);
    if (n == 0) n = (size_t)iabs_v(in->x1 - in->x0);
    if (n > 40) n = 40;
    for (size_t i = 0; i < n; i++) {
        double lock_t = 0.28 + ((double)i / (double)(n + 1)) * 0.55;
        int x = in->x0 + (int)i;
        if (t < lock_t) {
            uint32_t step = (uint32_t)(t * 36.0) + (uint32_t)i * 5u + (in->seed & 31u);
            char g[2] = {FLAPS[step % (sizeof(FLAPS) - 1)], '\0'};
            put_glyph_bg(cv, x, in->y0, g, rgb_make(245, 235, 190), rgb_make(42, 46, 58), 90);
        } else {
            double fade = 1.0 - clamp01((t - lock_t) / 0.25);
            char ch[8];
            if (fade > 0.05 && utf8_char_at(in->text, i, ch) > 0) {
                put_glyph(cv, x, in->y0, ch, rgb_make(255, 245, 180), alpha_u8(fade));
            }
        }
    }
}

/* 15. zipper: two rows of zipper teeth closing behind a brass slider. */
static void draw_zipper(SparkCanvas *cv, const SparkInstance *in, double t) {
    int span = iabs_v(in->x1 - in->x0);
    if (span < 2) span = (int)utf8_count(in->text);
    if (span < 2) span = 4;
    if (span > 48) span = 48;
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    double zip_pos = ease_out(t) * (double)span;
    double fade = 1.0 - clamp01((t - 0.65) / 0.35);
    Rgb teeth = rgb_make(195, 210, 230);
    Rgb brass = rgb_make(255, 210, 95);
    for (int i = 0; i < span; i++) {
        double gap = ((double)i <= zip_pos) ? 0.0 : fmin(3.0, ((double)i - zip_pos) * 0.9);
        double px = (double)(lo + i) * 2.0 + 1.0;
        double py = (double)in->y0 * 4.0 + 2.0;
        braille_dot(cv, px, py - gap, teeth, alpha_u8(fade * 0.9));
        braille_dot(cv, px + 1.0, py + gap, teeth, alpha_u8(fade * 0.9));
    }
    int slider_x = lo + (int)zip_pos;
    put_glyph(cv, slider_x, in->y0, "\xE2\x97\x86", brass, alpha_u8(fade)); /* ◆ */
}

/* 16. inkbrush: tapered calligraphy brushstroke sweeping across completed letters. */
static void draw_inkbrush(SparkCanvas *cv, const SparkInstance *in, double t) {
    int span = iabs_v(in->x1 - in->x0);
    if (span < 2) span = (int)utf8_count(in->text);
    if (span < 2) span = 4;
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    double x0 = (double)lo * 2.0;
    double x1 = (double)(lo + span) * 2.0;
    double head = ease_out(t);
    double fade = 1.0 - t * 0.85;
    Rgb ink = rgb_lerp(rgb_make(120, 160, 255), rgb_make(45, 70, 165), t);
    int steps = (int)ceil((x1 - x0) * head);
    if (steps > 120) steps = 120;
    for (int i = 0; i <= steps; i++) {
        double u = steps > 0 ? (double)i / (double)steps : 0.0;
        double px = x0 + (x1 - x0) * head * u;
        double py = (double)in->y0 * 4.0 + 2.0 + sin(u * PIXY_PI * 2.0) * 1.2;
        int thick = (u > 0.15 && u < 0.8) ? 2 : 1;
        for (int dy = -thick; dy <= thick; dy++) {
            braille_dot(cv, px, py + (double)dy * 0.8, ink, alpha_u8(fade * (0.4 + 0.6 * u)));
        }
    }
}

/* 17. terrain-scan: cyan radar sweep marking each '/' separator with an amber post. */
static void draw_terrain_scan(SparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = utf8_count(in->text);
    if (n == 0) n = (size_t)iabs_v(in->x1 - in->x0);
    if (n < 2) n = 4;
    if (n > 48) n = 48;
    double beam = ease_out(t) * (double)n;
    int bx = in->x0 + (int)beam;
    double fade = 1.0 - t * 0.75;
    Rgb cyan = rgb_make(60, 235, 255);
    Rgb amber = rgb_make(255, 190, 65);
    /* Vertical radar beam. */
    braille_line(cv, (double)bx * 2.0 + 1.0, (double)in->y0 * 4.0 - 4.0, (double)bx * 2.0 + 1.0,
                 (double)in->y0 * 4.0 + 7.0, cyan, alpha_u8(fade));
    /* Mark every '/' separator passed by the beam (plus fallback midpoint marker). */
    bool any_slash = false;
    for (size_t i = 0; i < n; i++) {
        char ch[8];
        if (utf8_char_at(in->text, i, ch) > 0 && ch[0] == '/') {
            any_slash = true;
            if ((double)i <= beam) {
                put_glyph(cv, in->x0 + (int)i, in->y0 - 1, "\xE2\x94\x82", amber,
                          alpha_u8(fade)); /* │ */
                put_glyph(cv, in->x0 + (int)i, in->y0, "/", amber, alpha_u8(fade));
            }
        }
    }
    if (!any_slash && beam >= (double)n * 0.5) {
        put_glyph(cv, in->x0 + (int)(n / 2), in->y0 - 1, "\xE2\x94\x82", amber,
                  alpha_u8(fade * 0.8));
    }
}

/* 18. vortex: amber spiral vortex curling inward around the caret. */
static void draw_vortex(SparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double shrink = 1.0 - ease_out(t) * 0.85;
    Rgb c0 = rgb_make(255, 215, 100);
    Rgb c1 = rgb_make(235, 115, 35);
    for (int arm = 0; arm < 3; arm++) {
        double base = (double)arm * (2.0 * PIXY_PI / 3.0) + t * 8.5;
        for (int s = 0; s < 10; s++) {
            double u = (double)s / 9.0;
            double r = (0.8 + u * 5.2) * shrink;
            double a = base + u * 2.4;
            braille_dot(cv, cx + cos(a) * r, cy + sin(a) * r * 0.9, rgb_lerp(c0, c1, u),
                        alpha_u8((1.0 - t) * (1.0 - u * 0.4)));
        }
    }
}

/* 19. chomp: yellow mouth biting left on repeated backspaces. */
static void draw_chomp(SparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 3.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double jaw = fabs(sin(t * PIXY_PI * 2.0)) * 0.72 + 0.08;
    double fade = 1.0 - clamp01((t - 0.7) / 0.3);
    Rgb yellow = rgb_make(255, 225, 55);
    /* Arc facing left (mouth centered at PI). */
    braille_arc(cv, cx, cy, 3.6, 3.6, -PIXY_PI + jaw, PIXY_PI - jaw, 18, yellow, alpha_u8(fade));
    braille_line(cv, cx, cy, cx + cos(PIXY_PI - jaw) * 3.6, cy + sin(PIXY_PI - jaw) * 3.6, yellow,
                 alpha_u8(fade));
    braille_line(cv, cx, cy, cx + cos(-PIXY_PI + jaw) * 3.6, cy + sin(-PIXY_PI + jaw) * 3.6, yellow,
                 alpha_u8(fade));
}

/* 20. shatter: rose glass shards scattering outward from the deleted cell. */
static void draw_shatter(SparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double fade = 1.0 - t * t;
    Rgb rose0 = rgb_make(255, 165, 200);
    Rgb rose1 = rgb_make(225, 55, 110);
    for (int i = 0; i < 12; i++) {
        double ang = (2.0 * PIXY_PI * (double)i) / 12.0 + rand01(in->seed, (uint32_t)i) * 0.4;
        double spd = 4.0 + rand01(in->seed, (uint32_t)(i + 20)) * 5.0;
        double px = cx + cos(ang) * spd * t;
        double py = cy + sin(ang) * spd * t + 4.5 * t * t;
        Rgb c = rgb_lerp(rose0, rose1, rand01(in->seed, (uint32_t)(i + 40)));
        braille_dot(cv, px, py, c, alpha_u8(fade));
        braille_dot(cv, px + cos(ang), py + sin(ang), c, alpha_u8(fade * 0.7));
    }
}

/* 21. slash: diagonal blade shearing cut letters into separating red halves. */
static void draw_slash(SparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + (int)utf8_count(in->text);
    if (hi <= lo) hi = lo + 4;
    if (hi - lo > 40) hi = lo + 40;
    double blade = ease_out(clamp01(t / 0.45));
    Rgb steel = rgb_make(255, 245, 245);
    Rgb crimson = rgb_make(245, 65, 75);
    if (t < 0.5) {
        double x0 = (double)lo * 2.0 - 2.0;
        double x1 = x0 + ((double)(hi - lo) * 2.0 + 4.0) * blade;
        braille_line(cv, x0, (double)in->y0 * 4.0 - 2.0, x1, (double)in->y0 * 4.0 + 5.0, steel,
                     alpha_u8(1.0 - t * 1.6));
    }
    double split = ease_out(t) * 2.4;
    uint8_t a = alpha_u8(1.0 - t);
    for (int x = lo; x < hi; x++) {
        double px = (double)x * 2.0 + 1.0;
        double py = (double)in->y0 * 4.0 + 2.0;
        braille_dot(cv, px - split * 0.4, py - split, crimson, a);
        braille_dot(cv, px + 1.0 + split * 0.4, py + split, crimson, a);
    }
}

/* 22. swallow: green crocodile lunging left/right across the cut span with snapping jaws. */
static void draw_swallow(SparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double px = (double)hi * 2.0 - ease_in_out(t) * (double)(hi - lo) * 2.0;
    double py = (double)in->y0 * 4.0 + 2.0;
    double snap = fabs(sin(t * PIXY_PI * 3.0)) * 3.0;
    double fade = 1.0 - clamp01((t - 0.72) / 0.28);
    Rgb croc = rgb_make(75, 215, 110);
    Rgb tooth = rgb_make(245, 250, 235);
    /* Upper & lower snout jaws. */
    braille_line(cv, px + 6.0, py - 1.0, px - 2.0, py - snap, croc, alpha_u8(fade));
    braille_line(cv, px + 6.0, py + 1.0, px - 2.0, py + snap, croc, alpha_u8(fade));
    braille_dot(cv, px + 4.0, py - 2.0, rgb_make(255, 225, 70), alpha_u8(fade)); /* eye */
    braille_dot(cv, px, py - snap * 0.5, tooth, alpha_u8(fade));
    braille_dot(cv, px, py + snap * 0.5, tooth, alpha_u8(fade));
}

/* 23. gravity-well: cut letters spiraling inward into a dark-violet singularity. */
static void draw_gravity_well(SparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = utf8_count(in->text);
    if (n == 0) n = (size_t)iabs_v(in->x1 - in->x0);
    if (n < 2) n = 4;
    if (n > 24) n = 24;
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    Rgb well = rgb_make(175, 95, 255);
    braille_ring(cv, cx, cy, 2.2 * (1.0 - t * 0.5), 2.2 * (1.0 - t * 0.5), 14, well,
                 alpha_u8(1.0 - t * 0.6));
    for (size_t i = 0; i < n; i++) {
        double r0 = (double)(i + 1) * 2.0;
        double r = r0 * (1.0 - ease_out(t));
        double ang = t * 7.5 + (double)i * 0.55;
        double px = cx + cos(ang) * r;
        double py = cy + sin(ang) * r * 0.75;
        Rgb c = rgb_lerp(rgb_make(235, 195, 255), well, t);
        braille_dot(cv, px, py, c, alpha_u8(1.0 - t * 0.9));
    }
}

/* 24. rollup: katamari ball rolling backward picking up cut letters as it grows. */
static void draw_rollup(SparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double u = ease_out(t);
    double bx = (double)hi * 2.0 - u * (double)(hi - lo) * 2.0;
    double by = (double)in->y0 * 4.0 + 2.0;
    double r = 1.4 + u * 2.8;
    double fade = 1.0 - clamp01((t - 0.75) / 0.25);
    Rgb ball = rgb_make(255, 185, 90);
    braille_ring(cv, bx, by, r, r, 18, ball, alpha_u8(fade));
    for (int k = 0; k < 4; k++) {
        double a = -t * 11.0 + (double)k * (PIXY_PI * 0.5);
        braille_dot(cv, bx + cos(a) * r * 0.6, by + sin(a) * r * 0.6, rgb_make(255, 235, 175),
                    alpha_u8(fade));
    }
}

/* 25. rejoin: red upper/lower halves sliding back together into place. */
static void draw_rejoin(SparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + (int)utf8_count(in->text);
    if (hi <= lo) hi = lo + 4;
    if (hi - lo > 40) hi = lo + 40;
    double split = (1.0 - ease_out(t)) * 3.0;
    Rgb crimson = rgb_lerp(rgb_make(255, 85, 95), rgb_make(255, 220, 210), t);
    uint8_t a = alpha_u8(1.0 - t * 0.75);
    for (int x = lo; x < hi; x++) {
        double px = (double)x * 2.0 + 1.0;
        double py = (double)in->y0 * 4.0 + 2.0;
        braille_dot(cv, px - split * 0.35, py - split, crimson, a);
        braille_dot(cv, px + 1.0 + split * 0.35, py + split, crimson, a);
    }
}

/* 26. release: crocodile sliding forward and releasing pasted letters. */
static void draw_release(SparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double px = (double)lo * 2.0 + ease_out(t) * (double)(hi - lo) * 2.0;
    double py = (double)in->y0 * 4.0 + 2.0;
    double open = sin(t * PIXY_PI) * 3.2;
    double fade = 1.0 - clamp01((t - 0.72) / 0.28);
    Rgb croc = rgb_make(95, 230, 145);
    braille_line(cv, px - 5.0, py - 1.0, px + 2.0, py - open, croc, alpha_u8(fade));
    braille_line(cv, px - 5.0, py + 1.0, px + 2.0, py + open, croc, alpha_u8(fade));
    braille_dot(cv, px - 3.0, py - 2.0, rgb_make(255, 230, 90), alpha_u8(fade));
}

/* 27. gravity-return: pasted letters spiraling outward into their target cells. */
static void draw_gravity_return(SparkCanvas *cv, const SparkInstance *in, double t) {
    size_t n = utf8_count(in->text);
    if (n == 0) n = (size_t)iabs_v(in->x1 - in->x0);
    if (n < 2) n = 4;
    if (n > 24) n = 24;
    double u = ease_out(t);
    double ox = (double)in->x0 * 2.0 + 1.0;
    double oy = (double)in->y0 * 4.0 + 2.0;
    Rgb c = rgb_lerp(rgb_make(165, 110, 255), rgb_make(230, 245, 255), u);
    for (size_t i = 0; i < n; i++) {
        double tx = (double)(in->x0 + (int)i) * 2.0 + 1.0;
        double ty = oy;
        double ang = (1.0 - u) * 5.0 + (double)i * 0.4;
        double swirl = (1.0 - u) * 3.5;
        double px = ox + (tx - ox) * u + cos(ang) * swirl;
        double py = oy + (ty - oy) * u + sin(ang) * swirl;
        braille_dot(cv, px, py, c, alpha_u8(1.0 - t * 0.8));
    }
}

/* 28. unroll: ball rolling forward across the span, shrinking as it lays letters down. */
static void draw_unroll(SparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 4;
    double u = ease_out(t);
    double bx = (double)lo * 2.0 + u * (double)(hi - lo) * 2.0;
    double by = (double)in->y0 * 4.0 + 2.0;
    double r = 3.8 * (1.0 - u * 0.72);
    double fade = 1.0 - clamp01((t - 0.75) / 0.25);
    Rgb ball = rgb_make(120, 225, 255);
    braille_ring(cv, bx, by, r, r, 16, ball, alpha_u8(fade));
    for (int k = 0; k < 4; k++) {
        double a = t * 11.0 + (double)k * (PIXY_PI * 0.5);
        braille_dot(cv, bx + cos(a) * r * 0.6, by + sin(a) * r * 0.6, rgb_make(230, 250, 255),
                    alpha_u8(fade));
    }
}

/* 29. ripples: two concentric Braille rings rippling outward from the caret. */
static void draw_ripples(SparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    Rgb aqua = rgb_make(110, 235, 245);
    double r1 = 1.0 + ease_out(t) * 7.5;
    braille_ring(cv, cx, cy, r1, r1 * 0.7, 24, aqua, alpha_u8((1.0 - t) * 0.9));
    if (t > 0.16) {
        double t2 = clamp01((t - 0.16) / 0.84);
        double r2 = 1.0 + ease_out(t2) * 6.5;
        braille_ring(cv, cx, cy, r2, r2 * 0.7, 20, rgb_make(175, 245, 255),
                     alpha_u8((1.0 - t2) * 0.7));
    }
}

/* 30. seismic: points gather inward, pause, then burst into an icy shockwave. */
static void draw_seismic(SparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    Rgb ice = rgb_make(150, 240, 255);
    Rgb core = rgb_make(245, 252, 255);
    if (t < 0.35) {
        /* Gather inward. */
        double u = ease_out(t / 0.35);
        for (int i = 0; i < 14; i++) {
            double a = (2.0 * PIXY_PI * (double)i) / 14.0 + (double)(in->seed & 7u) * 0.1;
            double r = 9.0 * (1.0 - u) + 1.0;
            braille_dot(cv, cx + cos(a) * r, cy + sin(a) * r * 0.7, ice, alpha_u8(0.35 + 0.65 * u));
        }
    } else if (t < 0.5) {
        /* Tension pause at core. */
        braille_ring(cv, cx, cy, 1.4, 1.4, 10, core, 100);
    } else {
        /* Icy shockwave burst. */
        double u = ease_out((t - 0.5) / 0.5);
        double r = 1.5 + u * 13.0;
        braille_ring(cv, cx, cy, r, r * 0.65, 34, rgb_lerp(core, ice, u),
                     alpha_u8((1.0 - u) * 0.95));
        braille_ring(cv, cx, cy, r * 0.72, r * 0.45, 24, ice, alpha_u8((1.0 - u) * 0.55));
    }
}

/* 31. tape-seek: videotape horizontal tracking band sweeping across the line. */
static void draw_tape_seek(SparkCanvas *cv, const SparkInstance *in, double t) {
    int span = (int)utf8_count(in->text);
    int alt_n = (int)utf8_count(in->alt);
    if (alt_n > span) span = alt_n;
    if (span < 8) span = 12;
    if (span > 64) span = 64;
    double band_y = (double)in->y0 * 4.0 + (in->dir < 0 ? (1.0 - t) : t) * 5.0 - 1.0;
    double fade = 1.0 - t * 0.85;
    Rgb track = rgb_make(195, 220, 245);
    for (int i = 0; i < span; i++) {
        for (int sx = 0; sx < 2; sx++) {
            double r = rand01(in->seed + (uint32_t)(t * 30.0), (uint32_t)(i * 3 + sx));
            if (r > 0.38) {
                braille_dot(cv, (double)(in->x0 + i) * 2.0 + (double)sx, band_y + (r - 0.5) * 1.6,
                            track, alpha_u8(fade * 0.75));
            }
        }
    }
}

/* 32. etching: common prefix still, monochrome dots reveal changed suffix. */
static void draw_etching(SparkCanvas *cv, const SparkInstance *in, double t) {
    int total = (int)utf8_count(in->text);
    if (total <= in->prefix) total = in->prefix + 6;
    if (total > 64) total = 64;
    Rgb mono = rgb_make(225, 232, 240);
    for (int i = in->prefix; i < total; i++) {
        double rel = (double)(i - in->prefix) / (double)(total - in->prefix);
        double local = clamp01((t - rel * 0.35) / 0.65);
        if (local <= 0.0 || local >= 1.0) continue;
        uint8_t a = alpha_u8(sin(local * PIXY_PI) * 0.85);
        for (int d = 0; d < 4; d++) {
            if (rand01(in->seed, (uint32_t)(i * 11 + d)) > local * 0.6) {
                braille_dot(cv, (double)(in->x0 + i) * 2.0 + (double)(d & 1),
                            (double)in->y0 * 4.0 + (double)d, mono, a);
            }
        }
    }
}

/* 33. hard-cut: cobalt letters + opposing color bands reversing with history dir. */
static void draw_hard_cut(SparkCanvas *cv, const SparkInstance *in, double t) {
    int total = (int)utf8_count(in->text);
    if (total < 4) total = 8;
    if (total > 48) total = 48;
    double fade = 1.0 - t;
    Rgb cobalt = rgb_make(80, 145, 255);
    Rgb band_a = rgb_make(75, 215, 255);
    Rgb band_b = rgb_make(255, 115, 165);
    double sweep = ease_out(t) * (double)total * 2.0;
    double x_lo = (double)in->x0 * 2.0;
    double x_hi = x_lo + (double)total * 2.0;
    double y = (double)in->y0 * 4.0;
    if (in->dir < 0) {
        braille_line(cv, x_lo, y - 1.0, x_lo + sweep, y - 1.0, band_a, alpha_u8(fade * 0.9));
        braille_line(cv, x_hi - sweep, y + 4.0, x_hi, y + 4.0, band_b, alpha_u8(fade * 0.9));
    } else {
        braille_line(cv, x_hi - sweep, y - 1.0, x_hi, y - 1.0, band_a, alpha_u8(fade * 0.9));
        braille_line(cv, x_lo, y + 4.0, x_lo + sweep, y + 4.0, band_b, alpha_u8(fade * 0.9));
    }
    if (t < 0.55) {
        for (int i = in->prefix; i < total; i++) {
            char ch[8];
            if (utf8_char_at(in->text, (size_t)i, ch) > 0) {
                put_glyph(cv, in->x0 + i, in->y0, ch, cobalt, alpha_u8(1.0 - t * 1.7));
            }
        }
    }
}

/* 34. pages: three colored page edges curling upward across the command line. */
static void draw_pages(SparkCanvas *cv, const SparkInstance *in, double t) {
    static const Rgb colors[3] = {{255, 200, 105}, {255, 130, 145}, {120, 210, 255}};
    int span = (int)utf8_count(in->text);
    if (span < 6) span = 10;
    if (span > 40) span = 40;
    for (int p = 0; p < 3; p++) {
        double lt = clamp01((t - (double)p * 0.12) / 0.72);
        if (lt <= 0.0 || lt >= 1.0) continue;
        double lift = ease_out(lt) * 6.0;
        double fade = 1.0 - lt;
        for (int i = 0; i < span; i++) {
            double u = (double)i / (double)span;
            double curl = lift * (u * u);
            braille_dot(cv, (double)(in->x0 + i) * 2.0 + 1.0, (double)in->y0 * 4.0 + 3.0 - curl,
                        colors[p], alpha_u8(fade * 0.9));
        }
    }
}

/* 35. dither-drift: ordered Bayer foreground dither sweeping in history direction. */
static void draw_dither_drift(SparkCanvas *cv, const SparkInstance *in, double t) {
    static const uint8_t bayer[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    int span = (int)utf8_count(in->text);
    if (span < 6) span = 12;
    if (span > 48) span = 48;
    double drift = (double)in->dir * ease_out(t) * 5.0;
    double fade = 1.0 - t;
    Rgb fg = rgb_make(165, 225, 255);
    for (int i = 0; i < span; i++) {
        for (int dy = 0; dy < 4; dy++) {
            int bx = i & 3;
            int by = dy & 3;
            if ((double)bayer[by][bx] / 16.0 > t * 0.85) {
                braille_dot(cv, (double)(in->x0 + i) * 2.0 + (double)(dy & 1),
                            (double)in->y0 * 4.0 + (double)dy + drift, fg, alpha_u8(fade * 0.8));
            }
        }
    }
}

/* 36. cube-turn: two transposed letters rotating past a bright central edge. */
static void draw_cube_turn(SparkCanvas *cv, const SparkInstance *in, double t) {
    char a_ch[8], b_ch[8];
    if (utf8_char_at(in->text, 0, a_ch) == 0) copy_str(a_ch, sizeof(a_ch), "a", 1);
    if (utf8_char_at(in->alt, 0, b_ch) == 0) copy_str(b_ch, sizeof(b_ch), "b", 1);
    double fade = 1.0 - t * 0.85;
    Rgb edge = rgb_make(255, 245, 190);
    Rgb face = rgb_make(145, 220, 255);
    if (t < 0.4) {
        put_glyph(cv, in->x0, in->y0, a_ch, face, alpha_u8(fade));
        put_glyph(cv, in->x0 + 1, in->y0, b_ch, face, alpha_u8(fade));
    } else if (t < 0.62) {
        put_glyph(cv, in->x0, in->y0, "\xE2\x94\x82", edge, 100);     /* │ */
        put_glyph(cv, in->x0 + 1, in->y0, "\xE2\x94\x82", edge, 100); /* │ */
    } else {
        put_glyph(cv, in->x0, in->y0, b_ch, edge, alpha_u8(fade));
        put_glyph(cv, in->x0 + 1, in->y0, a_ch, edge, alpha_u8(fade));
    }
    double mx = (double)in->x0 * 2.0 + 2.0;
    double my = (double)in->y0 * 4.0 + 2.0;
    braille_line(cv, mx, my - 3.0, mx, my + 3.0, edge, alpha_u8(sin(t * PIXY_PI)));
}

/* 37. crossing: two sparks trading places along opposing upper and lower arcs. */
static void draw_crossing(SparkCanvas *cv, const SparkInstance *in, double t) {
    double u = ease_in_out(t);
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double x1 = (double)(in->x0 + 1) * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double fade = 1.0 - t * 0.7;
    Rgb top_c = rgb_make(255, 150, 95);
    Rgb bot_c = rgb_make(95, 225, 255);
    for (int k = 0; k < 6; k++) {
        double tu = clamp01(u - (double)k * 0.06);
        double a = fade * (1.0 - (double)k * 0.14);
        double px1 = x0 + (x1 - x0) * tu;
        double py1 = cy - sin(tu * PIXY_PI) * 3.6;
        double px2 = x1 + (x0 - x1) * tu;
        double py2 = cy + sin(tu * PIXY_PI) * 3.6;
        braille_dot(cv, px1, py1, top_c, alpha_u8(a));
        braille_dot(cv, px2, py2, bot_c, alpha_u8(a));
    }
}

static void draw_instance(SparkCanvas *cv, const SparkInstance *in, double t) {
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
    case SPARK_EFFECT_COUNT:
        break;
    }
}

/* ----------------------------------------------------------- JSON emission */

bool pixy_spark_render_layers(PixySparkState *s, int64_t now_ms, PixyBuf *layers_json,
                              bool *active_out, uint32_t *next_frame_ms_out) {
    if (active_out) *active_out = false;
    if (next_frame_ms_out) {
        uint16_t fps = (s && s->config.fps >= 10) ? s->config.fps : 60;
        *next_frame_ms_out = (uint32_t)(1000u / fps);
    }
    if (!pixy_buf_str(layers_json, "[")) return false;
    if (!s || !s->config.enabled) {
        return pixy_buf_str(layers_json, "]");
    }

    /* Expire finished instances and collect unique active panes. */
    char panes[MAX_PANES][33];
    uint16_t pane_ws[MAX_PANES];
    uint16_t pane_hs[MAX_PANES];
    int pane_count = 0;

    for (int i = 0; i < MAX_INSTANCES; i++) {
        SparkInstance *in = &s->items[i];
        if (!in->active) continue;
        int64_t age = now_ms - in->start_ms;
        if (age < 0) age = 0;
        if (age >= (int64_t)in->duration_ms) {
            in->active = false;
            continue;
        }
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

    bool any_active = pane_count > 0;
    if (active_out) *active_out = any_active;

    bool first_layer = true;
    for (int p = 0; p < pane_count; p++) {
        SparkCanvas cv;
        canvas_init(&cv, pane_ws[p], pane_hs[p]);
        for (int i = 0; i < MAX_INSTANCES; i++) {
            SparkInstance *in = &s->items[i];
            if (!in->active || strcmp(in->pane, panes[p]) != 0) continue;
            double age = (double)(now_ms - in->start_ms);
            if (age < 0.0) age = 0.0;
            double t = clamp01(age / (double)in->duration_ms);
            draw_instance(&cv, in, t);
        }
        if (cv.count == 0) continue;
        if (!first_layer && !pixy_buf_str(layers_json, ",")) return false;
        first_layer = false;
        if (!pixy_buf_str(layers_json, "{\"name\":\"spark\",\"pane\":")) return false;
        if (!pixy_buf_json_string(layers_json, panes[p], strlen(panes[p]))) return false;
        if (!pixy_buf_str(layers_json, ",\"cells\":[")) return false;
        bool first_cell = true;
        for (size_t c = 0; c < cv.count; c++) {
            const CanvasCell *cell = &cv.cells[c];
            char glyph[8];
            if (cell->has_glyph) {
                copy_str(glyph, sizeof(glyph), cell->glyph, strlen(cell->glyph));
            } else if (cell->braille != 0) {
                encode_braille(cell->braille, glyph);
            } else {
                continue;
            }
            if (!first_cell && !pixy_buf_str(layers_json, ",")) return false;
            first_cell = false;
            if (!pixy_buf_fmt(layers_json, "[%u,%u,", (unsigned)cell->x, (unsigned)cell->y))
                return false;
            if (!pixy_buf_json_string(layers_json, glyph, strlen(glyph))) return false;
            if (!pixy_buf_fmt(layers_json, ",\"#%02x%02x%02x\",%u", (unsigned)cell->fg.r,
                              (unsigned)cell->fg.g, (unsigned)cell->fg.b, (unsigned)cell->alpha))
                return false;
            if (cell->has_bg) {
                if (!pixy_buf_fmt(layers_json, ",\"#%02x%02x%02x\"", (unsigned)cell->bg.r,
                                  (unsigned)cell->bg.g, (unsigned)cell->bg.b))
                    return false;
            }
            if (!pixy_buf_str(layers_json, "]")) return false;
        }
        if (!pixy_buf_str(layers_json, "]}")) return false;
    }

    return pixy_buf_str(layers_json, "]");
}
