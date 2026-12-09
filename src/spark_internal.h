/* Shared internal canvas, math, and instance types for spark effect modules. */
#ifndef PIXY_SPARK_INTERNAL_H
#define PIXY_SPARK_INTERNAL_H

#include "spark.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define PIXY_PI 3.14159265358979323846
#define MAX_INSTANCES 96
#define MAX_PANES 8
#define MAX_CANVAS_CELLS 4096
#define MAX_CUSTOM_DEFS 32

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} SparkRgb;

typedef struct {
    bool active;
    bool is_lule;
    bool has_fg;
    bool has_bg;
    SparkRgb fg;
    SparkRgb bg;
    bool has[256];
    SparkRgb c[256];
} SparkTermPalette;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t braille;
    bool has_glyph;
    bool is_tint;
    bool has_fg;
    char glyph[8];
    SparkRgb fg;
    uint8_t alpha;
    bool has_bg;
    SparkRgb bg;
} SparkCell;

struct PixySparkCanvas {
    uint16_t width;
    uint16_t height;
    bool has_row_clip;
    int clip_min_y;
    int clip_max_y;
    bool has_accent;
    SparkRgb accent;
    const SparkTermPalette *term_pal;
    double heat;
    bool has_border;
    SparkRgb border;
    uint8_t border_alpha;
    PixyBorderMode border_mode;
    uint16_t border_pos;
    uint16_t border_span;
    int8_t border_dir;
    SparkCell cells[MAX_CANVAS_CELLS];
    size_t count;
};

typedef struct {
    bool active;
    bool is_custom;
    int lua_ref;
    PixySparkEffect effect;
    char pane[33];
    uint16_t pane_w;
    uint16_t pane_h;
    int64_t start_ms;
    int32_t duration_ms;
    uint32_t seed;
    double scale;
    double intensity;
    double heat;
    int x0;
    int y0;
    int x1;
    int y1;
    int dir;
    int word_len;
    int prefix;
    int status;
    uint64_t cmd_ms;
    bool wrapped;
    bool unfocused;
    bool allow_alt_screen;
    int relay_n;
    int relay_x[4];
    int relay_y[4];
    char text[96];
    char alt[96];
} SparkInstance;

typedef struct {
    char pane[33];
    uint16_t pane_w;
    uint16_t pane_h;
    int cursor_y;
    bool focused;

    bool elevated_active;
    int elev_x0;
    int elev_y0;
    int elev_len;
    int64_t elev_ms;
    char elev_word[32];

    bool danger_active;
    int danger_x0;
    int danger_y0;
    int danger_len;
    int64_t danger_ms;
    char danger_kind[32];
    char danger_sev[16];
    char danger_text[48];

    bool unclosed_active;
    int unclosed_x0;
    int unclosed_y0;
    char unclosed_kind[4];

    bool secret_active;

    bool branch_active;
    char branch_name[32];
    char branch_cmd[32];

    bool env_active;
    bool env_root;
    bool env_ssh;
    bool env_prod;
    bool env_nix;
    char env_label[48];

    uint32_t jobs_running;
    uint32_t jobs_stopped;

    /* Native mux, pane, and shell modal HUD state. */
    uint8_t pane_status; /* 0=idle 1=working 2=blocked 3=done */
    int64_t status_ms;
    char status_note[32];

    uint8_t progress_state; /* 0=clear 1=in_progress 2=error 3=indeterminate 4=paused */
    uint8_t progress_pct;
    int64_t progress_ms;

    bool sync_active;
    int64_t sync_ms;

    bool password_active;
    bool zoom_active;

    bool copy_active;
    bool copy_selecting;

    bool search_active;
    int search_matches;
    int search_current;

    bool scrolled_active;

    int observers_count;
    bool observers_blocked;
    bool html_active;

    bool running_active;
    int64_t running_ms;

    uint8_t vi_mode; /* 0=insert 1=normal 2=replace */
    char vi_op;
    int vi_op_x;
    int vi_op_y;
    bool lang_lua;
    bool capture_active;
    int64_t capture_ms;
    int64_t last_clear_ms;
    int64_t last_cmd_end_ms;
    bool trek_danger_active;
    int64_t trek_danger_ms;
    char trek_danger_kind[16];
    int64_t last_trek_move_ms;
} SparkSemanticPane;

double spark_clamp01(double v);
double spark_ease_out(double t);
double spark_ease_in_out(double t);
SparkRgb spark_rgb(uint8_t r, uint8_t g, uint8_t b);
SparkRgb spark_rgb_lerp(SparkRgb a, SparkRgb b, double t);
SparkRgb spark_hsv(double h_deg, double s, double v);
double spark_rand01(uint32_t seed, uint32_t idx);
uint8_t spark_alpha(double v);
int spark_iabs(int v);
int spark_count(int base, double intensity, int min_v, int max_v);
size_t spark_utf8_at(const char *text, size_t idx, char out[8]);
size_t spark_utf8_len(const char *text);

void spark_dot(PixySparkCanvas *cv, double px, double py, SparkRgb color, uint8_t alpha);
void spark_dot_glow(PixySparkCanvas *cv, double px, double py, SparkRgb color, uint8_t alpha,
                    double intensity);
void spark_dot_sym(PixySparkCanvas *cv, double px, int y0, double offset, SparkRgb color,
                   uint8_t alpha, double intensity);
void spark_line(PixySparkCanvas *cv, double x0, double y0, double x1, double y1, SparkRgb color,
                uint8_t alpha);
void spark_line_sym(PixySparkCanvas *cv, double x0, double off0, double x1, double off1, int y0,
                    SparkRgb color, uint8_t alpha);
void spark_ring(PixySparkCanvas *cv, double cx, double cy, double rx, double ry, int samples,
                SparkRgb color, uint8_t alpha);
void spark_arc(PixySparkCanvas *cv, double cx, double cy, double rx, double ry, double a0,
               double a1, int samples, SparkRgb color, uint8_t alpha);
void spark_glyph(PixySparkCanvas *cv, int cx, int cy, const char *glyph, SparkRgb fg,
                 uint8_t alpha);
void spark_glyph_bg(PixySparkCanvas *cv, int cx, int cy, const char *glyph, SparkRgb fg,
                    SparkRgb bg, uint8_t alpha);
void spark_tint(PixySparkCanvas *cv, int cx, int cy, bool has_fg, SparkRgb fg, bool has_bg,
                SparkRgb bg, uint8_t alpha);
void spark_border(PixySparkCanvas *cv, SparkRgb color, uint8_t alpha);
void spark_border_ex(PixySparkCanvas *cv, SparkRgb color, uint8_t alpha, PixyBorderMode mode,
                     uint16_t pos, uint16_t span, int8_t dir);
const char *spark_matrix_glyph(uint32_t seed);

bool spark_draw_extra(PixySparkCanvas *cv, const SparkInstance *in, double t);
bool spark_draw_semantic(PixySparkCanvas *cv, const SparkInstance *in, double t);
bool spark_draw_mux(PixySparkCanvas *cv, const SparkInstance *in, double t);
bool spark_draw_trek(PixySparkCanvas *cv, const SparkInstance *in, double t);
bool spark_pane_has_semantic(const PixySparkConfig *cfg, const SparkSemanticPane *sp);
bool spark_pane_has_mux(const PixySparkConfig *cfg, const SparkSemanticPane *sp);
bool spark_pane_has_trek(const PixySparkConfig *cfg, const SparkSemanticPane *sp);
bool spark_draw_pane_semantic(PixySparkCanvas *cv, const PixySparkConfig *cfg,
                              const SparkSemanticPane *sp, int64_t now_ms, bool *needs_anim_out,
                              uint32_t *sleep_ms_out);
bool spark_draw_pane_mux(PixySparkCanvas *cv, const PixySparkConfig *cfg,
                         const SparkSemanticPane *sp, int64_t now_ms, bool *border_set,
                         bool *needs_anim_out, uint32_t *sleep_ms_out);
bool spark_draw_pane_trek(PixySparkCanvas *cv, const PixySparkConfig *cfg,
                          const SparkSemanticPane *sp, int64_t now_ms, bool *needs_anim_out);

#endif /* PIXY_SPARK_INTERNAL_H */
