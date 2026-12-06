/* Multiplexer, pane-native, modal, and extended shell effects (real border + inline ±1-row). */
#include "spark_internal.h"

#include <string.h>

#define RUNNING_THRESHOLD_MS 2500

/* ----------------------------------------------------- timed mux/pane fx */

/* tab-sweep: directional real outer border wave on tab switch (zero interior cells). */
static void draw_tab_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    uint16_t pos = (uint16_t)(u * 1000.0);
    int8_t dir = in->dir >= 0 ? 1 : -1;
    spark_border_ex(cv, spark_rgb(80, 215, 255), spark_alpha(fade * 0.88), PIXY_BORDER_SWEEP, pos,
                    360, dir);
}

/* chip-slide: directional violet outer border wave on float chip switch (zero interior cells). */
static void draw_chip_slide(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    uint16_t pos = (uint16_t)(u * 1000.0);
    int8_t dir = in->dir >= 0 ? 1 : -1;
    spark_border_ex(cv, spark_rgb(175, 165, 255), spark_alpha(fade * 0.88), PIXY_BORDER_SWEEP, pos,
                    360, dir);
}

/* zoom-burst: real outer border pulse + symmetric ±1-row cursor ring on zoom/unzoom. */
static void draw_zoom_burst(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool active = in->status != 0;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double prog = active ? u : (1.0 - u);
    SparkRgb col = active ? spark_rgb(100, 230, 255) : spark_rgb(145, 175, 215);
    spark_border(cv, col, spark_alpha(fade * 0.80));

    double cx = (double)in->x0 * 2.0 + 1.0;
    double rx = (1.4 + prog * 6.0) * in->scale;
    double ry = fmin(4.2, 0.8 + prog * 2.6);
    int half = spark_count(10, in->intensity, 6, 16);
    uint8_t a = spark_alpha(fade * 0.85);
    for (int i = 0; i < half; i++) {
        double ang = (PIXY_PI * ((double)i + 0.5)) / (double)half;
        spark_dot_sym(cv, cx + cos(ang) * rx, in->y0, sin(ang) * ry, col, a, in->intensity);
    }
}

/* bell-ripple: gold real outer border pulse (double-pulses on unfocused panes). */
static void draw_bell_ripple(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double pulse = in->unfocused ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 3.0))) : fade;
    spark_border(cv, spark_rgb(255, 200, 85), spark_alpha(pulse * (in->unfocused ? 0.94 : 0.75)));
}

/* copy-flash: brief emerald real outer border glint on yank/copy. */
static void draw_copy_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    (void)in;
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    spark_border(cv, spark_rgb(95, 235, 170), spark_alpha(fade * 0.72));
}

/* lang-toggle: directional real outer border sweep on Shell <-> Lua switch. */
static void draw_lang_toggle(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool to_lua = strcmp(in->text, "lua") == 0;
    SparkRgb col = to_lua ? spark_rgb(160, 140, 255) : spark_rgb(80, 225, 200);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    uint16_t pos = (uint16_t)(spark_ease_out(t) * 1000.0);
    spark_border_ex(cv, col, spark_alpha(fade * 0.84), PIXY_BORDER_SWEEP, pos, 420,
                    to_lua ? 1 : -1);
}

/* chain-stopped: amber real outer border double-pulse on resumable chain halt. */
static void draw_chain_stopped(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    (void)in;
    double fade = 1.0 - spark_clamp01((t - 0.40) / 0.60);
    double pulse = 0.55 + 0.45 * fabs(sin(t * PIXY_PI * 2.0));
    spark_border(cv, spark_rgb(255, 185, 70), spark_alpha(fade * pulse * 0.82));
}

/* job-notify: real outer border pulse on background job finish or Ctrl-C escalation. */
static void draw_job_notify(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool escalated = strcmp(in->alt, "escalated") == 0;
    bool ok = !escalated && in->status == 0;
    SparkRgb col = escalated ? spark_rgb(255, 68, 78)
                             : (ok ? spark_rgb(70, 230, 160) : spark_rgb(255, 95, 100));
    double fade = 1.0 - spark_clamp01((t - 0.40) / 0.60);
    double pulse = escalated ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 4.0))) : fade;
    spark_border(cv, col, spark_alpha(pulse * (escalated ? 0.95 : 0.76)));
}

/* cd-sweep: directional real outer border sweep on directory change (emerald in git repos). */
static void draw_cd_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    SparkRgb col = in->status != 0 ? spark_rgb(80, 225, 165) : spark_rgb(100, 200, 245);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    uint16_t pos = (uint16_t)(spark_ease_out(t) * 1000.0);
    spark_border_ex(cv, col, spark_alpha(fade * 0.64), PIXY_BORDER_SWEEP, pos, 380, 1);
}

/* veto-flash: amber/teal real outer border flash on hook veto, paste rejection, or hist expand. */
static void draw_veto_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool ok = strcmp(in->text, "hist_ok") == 0;
    SparkRgb col = ok ? spark_rgb(95, 230, 210) : spark_rgb(255, 170, 75);
    double fade = 1.0 - spark_clamp01((t - 0.40) / 0.60);
    spark_border(cv, col, spark_alpha(fade * 0.78));
}

/* secret-pulse: brief violet/crimson real outer border shimmer on secret store access. */
static void draw_secret_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    SparkRgb col = in->status != 0 ? spark_rgb(180, 150, 255) : spark_rgb(255, 85, 95);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    spark_border(cv, col, spark_alpha(fade * 0.75));
}

/* sync-pulse: quiet cyan real outer border glint when remote universal vars or macros sync in. */
static void draw_sync_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    (void)in;
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    spark_border(cv, spark_rgb(100, 220, 255), spark_alpha(fade * 0.55));
}

/* split-flash: highlights the new split divider edge or float border (zero interior cells). */
static void draw_split_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    SparkRgb col = in->status == 2 ? spark_rgb(165, 175, 255) : spark_rgb(85, 225, 255);
    if (in->prefix > 0) {
        spark_border_ex(cv, col, spark_alpha(fade * 0.90), PIXY_BORDER_EDGE, (uint16_t)in->prefix,
                        1000, 1);
    } else {
        spark_border(cv, col, spark_alpha(fade * 0.80));
    }
}

/* resize-edge: lights ONLY the active outer border edge being resized (zero interior cells). */
static void draw_resize_edge(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - spark_clamp01((t - 0.25) / 0.75);
    uint16_t mask = in->prefix > 0 ? (uint16_t)in->prefix : 15;
    spark_border_ex(cv, spark_rgb(105, 235, 255), spark_alpha(fade * 0.94), PIXY_BORDER_EDGE, mask,
                    1000, 1);
}

/* prompt-jump: vertical outer border sweep matching OSC 133 prompt jump direction. */
static void draw_prompt_jump(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    uint16_t pos = (uint16_t)(spark_ease_out(t) * 1000.0);
    int8_t dir = in->dir < 0 ? -2 : 2;
    spark_border_ex(cv, spark_rgb(115, 225, 255), spark_alpha(fade * 0.85), PIXY_BORDER_SWEEP, pos,
                    340, dir);
}

/* config-reload: emerald (ok) or crimson (error) outer border sweep on mux config reload. */
static void draw_config_reload(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool ok = in->status != 0;
    SparkRgb col = ok ? spark_rgb(75, 235, 165) : spark_rgb(255, 85, 95);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    uint16_t pos = (uint16_t)(spark_ease_out(t) * 1000.0);
    spark_border_ex(cv, col, spark_alpha(fade * 0.90), PIXY_BORDER_SWEEP, pos, 440, 1);
}

/* ------------------------------------------- inline symmetric ±1-row fx */

/* pair-glimmer: simultaneous symmetric ±1-row spark glimmer on BOTH matching pair cells. */
static void draw_pair_glimmer(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = sin(t * PIXY_PI);
    double u = spark_ease_out(t);
    SparkRgb fg = spark_rgb(130, 235, 255);
    SparkRgb bg = spark_rgb(26, 62, 82);
    SparkRgb sp = spark_rgb(255, 225, 130);
    uint8_t ta = spark_alpha(fade * 0.85);
    uint8_t sa = spark_alpha((1.0 - t) * 0.88);
    double off = fmin(3.8, 0.8 + u * 2.4);
    double spread = (0.6 + u * 1.8) * in->scale;

    int pts[2][2] = {{in->x0, in->y0}, {in->x1, in->y1}};
    for (int k = 0; k < 2; k++) {
        int px = pts[k][0];
        int py = pts[k][1];
        spark_tint(cv, px, py, true, fg, true, bg, ta);
        double cx = (double)px * 2.0 + 1.0;
        spark_dot_sym(cv, cx - spread, py, off, sp, sa, in->intensity);
        spark_dot_sym(cv, cx + spread, py, off, sp, sa, in->intensity);
    }
}

/* glob-nomatch: amber tint pulse + symmetric ±1-row sparks on dead unquoted glob. */
static void draw_glob_nomatch(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;
    double pulse = fabs(sin(t * PIXY_PI * 2.0)) * (1.0 - t * 0.4);
    SparkRgb fg = spark_rgb(255, 190, 85);
    SparkRgb bg = spark_rgb(92, 50, 14);
    uint8_t a = spark_alpha(pulse * 0.9);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
    if (t < 0.72) {
        double u = spark_ease_out(t / 0.72);
        double spread = (1.0 + u * 3.6) * in->scale;
        double off = fmin(4.2, 0.7 + u * 2.6);
        uint8_t sa = spark_alpha((1.0 - u) * 0.82);
        spark_dot_sym(cv, (double)in->x0 * 2.0 - spread, in->y0, off, fg, sa, in->intensity);
        spark_dot_sym(cv, (double)(in->x0 + len) * 2.0 + spread, in->y0, off, fg, sa,
                      in->intensity);
    }
}

/* Shared symmetric ±1-row horizontal span sweep helper for inline expansions. */
static void draw_span_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t, SparkRgb c0,
                            SparkRgb c1, SparkRgb bg) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 2) len = 4;
    if (len > 56) len = 56;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double head = (double)in->x0 + u * (double)len;
    for (int i = 0; i < len; i++) {
        double dist = fabs((double)(in->x0 + i) - head);
        if (dist < 4.5) {
            double local = (1.0 - dist / 4.5) * fade;
            SparkRgb col = spark_rgb_lerp(c0, c1, 1.0 - dist / 4.5);
            spark_tint(cv, in->x0 + i, in->y0, true, col, true, bg, spark_alpha(local * 0.78));
        }
    }
    int n = spark_count(6, in->intensity, 4, 12);
    for (int k = 0; k < n; k++) {
        double frac = (double)k / (double)n;
        double px = ((double)in->x0 + frac * (double)len * u) * 2.0 + 1.0;
        double off = fmin(4.2, 0.8 + (1.0 - frac) * 2.4 * u);
        SparkRgb col = spark_rgb_lerp(c0, c1, frac);
        spark_dot_sym(cv, px, in->y0, off, col, spark_alpha(fade * 0.82), in->intensity);
    }
}

static void draw_glob_expand(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(75, 215, 255), spark_rgb(195, 248, 255),
                    spark_rgb(18, 52, 68));
}

static void draw_coord_ping(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(80, 235, 190), spark_rgb(190, 255, 235),
                    spark_rgb(16, 56, 48));
}

static void draw_abbr_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(175, 130, 255), spark_rgb(110, 235, 255),
                    spark_rgb(44, 28, 72));
}

static void draw_hint_glide(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(95, 235, 195), spark_rgb(205, 255, 240),
                    spark_rgb(18, 56, 46));
}

static void draw_repair_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(255, 205, 90), spark_rgb(120, 240, 185),
                    spark_rgb(58, 44, 14));
}

/* unset-var: amber-violet double pulse + symmetric ±1-row sparks on unset `$VAR`. */
static void draw_unset_var(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;
    double pulse = fabs(sin(t * PIXY_PI * 2.0)) * (1.0 - t * 0.4);
    SparkRgb fg = spark_rgb(255, 180, 105);
    SparkRgb bg = spark_rgb(86, 44, 24);
    uint8_t a = spark_alpha(pulse * 0.88);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
    if (t < 0.70) {
        double u = spark_ease_out(t / 0.70);
        double spread = (0.9 + u * 3.4) * in->scale;
        double off = fmin(4.0, 0.7 + u * 2.5);
        uint8_t sa = spark_alpha((1.0 - u) * 0.80);
        spark_dot_sym(cv, (double)in->x0 * 2.0 - spread, in->y0, off, fg, sa, in->intensity);
        spark_dot_sym(cv, (double)(in->x0 + len) * 2.0 + spread, in->y0, off, fg, sa,
                      in->intensity);
    }
}

/* operator-glint: brief cyan-gold glint + symmetric ±1-row sparks on `|`, `&&`, `||`, `>`. */
static void draw_operator_glint(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : 1;
    if (len > 8) len = 8;
    double fade = sin(t * PIXY_PI);
    double u = spark_ease_out(t);
    bool is_redir = in->text[0] == '>' || in->text[0] == '<' || in->text[0] == '2';
    SparkRgb fg = is_redir ? spark_rgb(255, 210, 110) : spark_rgb(100, 235, 255);
    SparkRgb bg = is_redir ? spark_rgb(64, 46, 16) : spark_rgb(18, 56, 72);
    uint8_t a = spark_alpha(fade * 0.78);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
    double cx = ((double)in->x0 + (double)len * 0.5) * 2.0;
    double spread = (0.8 + u * 2.6) * in->scale;
    double off = fmin(3.8, 0.7 + u * 2.2);
    uint8_t sa = spark_alpha((1.0 - t) * 0.82);
    spark_dot_sym(cv, cx - spread, in->y0, off, fg, sa, in->intensity);
    spark_dot_sym(cv, cx + spread, in->y0, off, fg, sa, in->intensity);
}

static void draw_recall_arg(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(80, 235, 195), spark_rgb(185, 255, 235),
                    spark_rgb(16, 56, 48));
}

/* undo-wave: right-to-left indigo-cyan symmetric ±1-row rewind shimmer on vi `u`. */
static void draw_undo_wave(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 2) len = 4;
    if (len > 48) len = 48;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double head = (double)(in->x0 + len) - u * (double)len;
    SparkRgb c0 = spark_rgb(145, 160, 255);
    SparkRgb c1 = spark_rgb(110, 225, 255);
    SparkRgb bg = spark_rgb(32, 36, 76);
    for (int i = 0; i < len; i++) {
        double dist = fabs((double)(in->x0 + i) - head);
        if (dist < 4.5) {
            double local = (1.0 - dist / 4.5) * fade;
            spark_tint(cv, in->x0 + i, in->y0, true, spark_rgb_lerp(c0, c1, 1.0 - dist / 4.5), true,
                       bg, spark_alpha(local * 0.76));
        }
    }
    int n = spark_count(6, in->intensity, 4, 12);
    for (int k = 0; k < n; k++) {
        double frac = (double)k / (double)n;
        double px = ((double)(in->x0 + len) - frac * (double)len * u) * 2.0 + 1.0;
        double off = fmin(4.0, 0.8 + (1.0 - frac) * 2.2 * u);
        spark_dot_sym(cv, px, in->y0, off, spark_rgb_lerp(c0, c1, frac), spark_alpha(fade * 0.80),
                      in->intensity);
    }
}

static void draw_case_flip(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(255, 210, 105), spark_rgb(125, 235, 255),
                    spark_rgb(56, 44, 16));
}

static void draw_search_accept(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    draw_span_sweep(cv, in, t, spark_rgb(90, 235, 215), spark_rgb(205, 255, 245),
                    spark_rgb(16, 56, 56));
}

bool spark_draw_mux(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    switch (in->effect) {
    case SPARK_TAB_SWEEP:
        draw_tab_sweep(cv, in, t);
        return true;
    case SPARK_CHIP_SLIDE:
        draw_chip_slide(cv, in, t);
        return true;
    case SPARK_ZOOM_BURST:
        draw_zoom_burst(cv, in, t);
        return true;
    case SPARK_BELL_RIPPLE:
        draw_bell_ripple(cv, in, t);
        return true;
    case SPARK_COPY_FLASH:
        draw_copy_flash(cv, in, t);
        return true;
    case SPARK_LANG_TOGGLE:
        draw_lang_toggle(cv, in, t);
        return true;
    case SPARK_CHAIN_STOPPED:
        draw_chain_stopped(cv, in, t);
        return true;
    case SPARK_JOB_NOTIFY:
        draw_job_notify(cv, in, t);
        return true;
    case SPARK_CD_SWEEP:
        draw_cd_sweep(cv, in, t);
        return true;
    case SPARK_VETO_FLASH:
        draw_veto_flash(cv, in, t);
        return true;
    case SPARK_SECRET_PULSE:
        draw_secret_pulse(cv, in, t);
        return true;
    case SPARK_SYNC_PULSE:
        draw_sync_pulse(cv, in, t);
        return true;
    case SPARK_PAIR_GLIMMER:
        draw_pair_glimmer(cv, in, t);
        return true;
    case SPARK_GLOB_NOMATCH:
        draw_glob_nomatch(cv, in, t);
        return true;
    case SPARK_GLOB_EXPAND:
        draw_glob_expand(cv, in, t);
        return true;
    case SPARK_COORD_PING:
        draw_coord_ping(cv, in, t);
        return true;
    case SPARK_ABBR_SWEEP:
        draw_abbr_sweep(cv, in, t);
        return true;
    case SPARK_HINT_GLIDE:
        draw_hint_glide(cv, in, t);
        return true;
    case SPARK_REPAIR_FLASH:
        draw_repair_flash(cv, in, t);
        return true;
    case SPARK_SPLIT_FLASH:
        draw_split_flash(cv, in, t);
        return true;
    case SPARK_RESIZE_EDGE:
        draw_resize_edge(cv, in, t);
        return true;
    case SPARK_PROMPT_JUMP:
        draw_prompt_jump(cv, in, t);
        return true;
    case SPARK_CONFIG_RELOAD:
        draw_config_reload(cv, in, t);
        return true;
    case SPARK_UNSET_VAR:
        draw_unset_var(cv, in, t);
        return true;
    case SPARK_OPERATOR_GLINT:
        draw_operator_glint(cv, in, t);
        return true;
    case SPARK_RECALL_ARG:
        draw_recall_arg(cv, in, t);
        return true;
    case SPARK_UNDO_WAVE:
        draw_undo_wave(cv, in, t);
        return true;
    case SPARK_CASE_FLIP:
        draw_case_flip(cv, in, t);
        return true;
    case SPARK_SEARCH_ACCEPT:
        draw_search_accept(cv, in, t);
        return true;
    default:
        return false;
    }
}

/* ------------------------------------------- persistent border-only HUDs */

bool spark_pane_has_mux(const PixySparkConfig *cfg, const SparkSemanticPane *sp) {
    if (!cfg || !sp || !sp->pane[0]) return false;
    if (sp->sync_active && cfg->effects[SPARK_SYNC_BROADCAST]) return true;
    if (sp->pane_status != 0 && cfg->effects[SPARK_PANE_STATUS]) return true;
    if (sp->password_active && cfg->effects[SPARK_PASSWORD_SHIELD]) return true;
    if (sp->copy_active && cfg->effects[SPARK_COPY_MODE]) return true;
    if (sp->search_active && cfg->effects[SPARK_SEARCH_MODE]) return true;
    if (sp->vi_mode != 0 && cfg->effects[SPARK_VI_MODE]) return true;
    if (sp->vi_op != 0 && cfg->effects[SPARK_VI_OP]) return true;
    if (sp->capture_active && cfg->effects[SPARK_CAPTURE_PULSE]) return true;
    if (sp->progress_state != 0 && cfg->effects[SPARK_PROGRESS_BAR]) return true;
    if (sp->zoom_active && cfg->effects[SPARK_ZOOM_BURST]) return true;
    if (sp->lang_lua && cfg->effects[SPARK_LANG_TOGGLE]) return true;
    if (sp->scrolled_active && cfg->effects[SPARK_SCROLL_EDGE]) return true;
    if ((sp->observers_count > 0 || sp->html_active) && cfg->effects[SPARK_SHARE_BADGE])
        return true;
    if (sp->running_active && cfg->effects[SPARK_RUNNING_PULSE]) return true;
    return false;
}

bool spark_draw_pane_mux(PixySparkCanvas *cv, const PixySparkConfig *cfg,
                         const SparkSemanticPane *sp, int64_t now_ms, bool *border_set,
                         bool *needs_anim_out, uint32_t *sleep_ms_out) {
    if (!cv || !cfg || !sp) return false;
    bool drew = false;

    /* 1. Sync input broadcast hazard border pulse. */
    if (sp->sync_active && cfg->effects[SPARK_SYNC_BROADCAST]) {
        double pulse = 0.55 + 0.45 * sin((double)(now_ms - sp->sync_ms) * 0.0055);
        if (!*border_set) {
            spark_border(cv, spark_rgb(255, 115, 75), spark_alpha(0.62 + 0.35 * pulse));
            *border_set = true;
        }
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 2. OSC 1333/7501 pane status (`working`, `blocked`, `done`). */
    if (sp->pane_status != 0 && cfg->effects[SPARK_PANE_STATUS]) {
        if (sp->pane_status == 2) {
            double pulse = 0.50 + 0.50 * sin((double)(now_ms - sp->status_ms) * 0.0058);
            if (!*border_set) {
                spark_border(cv, spark_rgb(255, 185, 65), spark_alpha(0.58 + 0.40 * pulse));
                *border_set = true;
            }
            if (needs_anim_out) *needs_anim_out = true;
        } else if (sp->pane_status == 3) {
            if (!*border_set) {
                spark_border(cv, spark_rgb(75, 230, 160), 68);
                *border_set = true;
            }
        } else {
            int64_t dt = now_ms - sp->status_ms;
            if (dt < 0) dt = 0;
            uint16_t pos = (uint16_t)((dt / 3) % 1000);
            if (!*border_set) {
                spark_border_ex(cv, spark_rgb(95, 215, 255), 76, PIXY_BORDER_CHASE, pos, 240, 1);
                *border_set = true;
            }
            if (needs_anim_out) *needs_anim_out = true;
        }
        drew = true;
    }

    /* 2b. Live pane capture recording indicator (breathing crimson real outer border). */
    if (sp->capture_active && cfg->effects[SPARK_CAPTURE_PULSE]) {
        double pulse = 0.50 + 0.50 * sin((double)(now_ms - sp->capture_ms) * 0.0050);
        if (!*border_set) {
            spark_border(cv, spark_rgb(255, 78, 92), spark_alpha(0.55 + 0.38 * pulse));
            *border_set = true;
        }
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 3. Password input shield border tint (typing sparks also suppressed). */
    if (sp->password_active && cfg->effects[SPARK_PASSWORD_SHIELD]) {
        if (!*border_set) {
            spark_border(cv, spark_rgb(175, 155, 255), 64);
            *border_set = true;
        }
        drew = true;
    }

    /* 4. Copy mode / selection mode border tint. */
    if (sp->copy_active && cfg->effects[SPARK_COPY_MODE]) {
        SparkRgb fg = sp->copy_selecting ? spark_rgb(125, 245, 255) : spark_rgb(95, 210, 240);
        if (!*border_set) {
            spark_border(cv, fg, sp->copy_selecting ? 78 : 58);
            *border_set = true;
        }
        drew = true;
    }

    /* 5. Scrollback search mode border tint. */
    if (sp->search_active && cfg->effects[SPARK_SEARCH_MODE]) {
        if (!*border_set) {
            spark_border(cv, spark_rgb(255, 205, 95), 66);
            *border_set = true;
        }
        drew = true;
    }

    /* 6. Vi modal editing border tint (Normal / Replace) + pending operator cursor tint. */
    if (sp->vi_mode != 0 && cfg->effects[SPARK_VI_MODE]) {
        bool rep = sp->vi_mode == 2;
        SparkRgb fg = rep ? spark_rgb(255, 110, 120) : spark_rgb(255, 200, 95);
        if (!*border_set) {
            spark_border(cv, fg, rep ? 68 : 52);
            *border_set = true;
        }
        drew = true;
    }
    if (sp->vi_op != 0 && cfg->effects[SPARK_VI_OP]) {
        SparkRgb fg = sp->vi_op == 'd'
                          ? spark_rgb(255, 115, 100)
                          : (sp->vi_op == 'y' ? spark_rgb(95, 235, 185) : spark_rgb(255, 205, 95));
        SparkRgb bg = sp->vi_op == 'd'
                          ? spark_rgb(104, 24, 24)
                          : (sp->vi_op == 'y' ? spark_rgb(18, 64, 52) : spark_rgb(88, 56, 14));
        spark_tint(cv, sp->vi_op_x, sp->vi_op_y, true, fg, true, bg, 86);
        drew = true;
    }

    /* 7. Zoomed pane subtle border tint. */
    if (sp->zoom_active && cfg->effects[SPARK_ZOOM_BURST]) {
        if (!*border_set) {
            spark_border(cv, spark_rgb(110, 225, 255), 48);
            *border_set = true;
        }
        drew = true;
    }

    /* 8. Lua prompt language subtle border tint. */
    if (sp->lang_lua && cfg->effects[SPARK_LANG_TOGGLE]) {
        if (!*border_set) {
            spark_border(cv, spark_rgb(175, 160, 255), 48);
            *border_set = true;
        }
        drew = true;
    }

    /* 9. Scrollback offset top-edge-only real outer border tint. */
    if (sp->scrolled_active && cfg->effects[SPARK_SCROLL_EDGE]) {
        if (!*border_set) {
            spark_border_ex(cv, spark_rgb(130, 195, 255), 68, PIXY_BORDER_EDGE, 1, 1000, 1);
            *border_set = true;
        }
        drew = true;
    }

    /* 10. Observer sharing / live HTML server subtle border tint. */
    if ((sp->observers_count > 0 || sp->html_active) && cfg->effects[SPARK_SHARE_BADGE]) {
        if (!*border_set) {
            SparkRgb fg =
                sp->observers_blocked ? spark_rgb(255, 195, 95) : spark_rgb(105, 235, 175);
            spark_border(cv, fg, 48);
            *border_set = true;
        }
        drew = true;
    }

    /* 11. OSC 9;4 progress real outer border gauge (chase for indeterminate, fill for pct). */
    if (sp->progress_state != 0 && cfg->effects[SPARK_PROGRESS_BAR]) {
        SparkRgb col = spark_rgb(85, 225, 255);
        if (sp->progress_state == 2) col = spark_rgb(255, 90, 95);
        else if (sp->progress_state == 4) col = spark_rgb(255, 195, 85);
        if (!*border_set) {
            if (sp->progress_state == 3) {
                int64_t dt = now_ms - sp->progress_ms;
                if (dt < 0) dt = 0;
                uint16_t pos = (uint16_t)((dt / 3) % 1000);
                spark_border_ex(cv, col, 82, PIXY_BORDER_CHASE, pos, 260, 1);
                if (needs_anim_out) *needs_anim_out = true;
            } else {
                uint16_t pos = (uint16_t)(sp->progress_pct * 10u);
                spark_border_ex(cv, col, sp->progress_state == 2 ? 84 : 74, PIXY_BORDER_PROGRESS,
                                pos, 1000, 1);
            }
            *border_set = true;
        }
        drew = true;
    }

    /* 12. Quiet long-running command comet around real outer border (invisible first 2.5s). */
    if (sp->running_active && cfg->effects[SPARK_RUNNING_PULSE]) {
        int64_t elapsed = now_ms - sp->running_ms;
        if (elapsed < 0) elapsed = 0;
        if (elapsed < RUNNING_THRESHOLD_MS) {
            uint32_t wait_ms = (uint32_t)(RUNNING_THRESHOLD_MS - elapsed);
            if (wait_ms < 50) wait_ms = 50;
            if (sleep_ms_out && (*sleep_ms_out == 0 || wait_ms < *sleep_ms_out)) {
                *sleep_ms_out = wait_ms;
            }
        } else {
            uint16_t pos = (uint16_t)(((elapsed - RUNNING_THRESHOLD_MS) / 4) % 1000);
            if (!*border_set) {
                spark_border_ex(cv, spark_rgb(90, 215, 235), 68, PIXY_BORDER_CHASE, pos, 180, 1);
                *border_set = true;
            }
            drew = true;
            if (needs_anim_out) *needs_anim_out = true;
        }
    }

    return drew;
}
