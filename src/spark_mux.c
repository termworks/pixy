/* Multiplexer, pane-native, modal, and extended shell effects (real border + inline ±1-row). */
#include "spark_internal.h"

#include <string.h>

#define RUNNING_THRESHOLD_MS 2500

/* Draws a spinning Braille orbital comet in the pane's top-right corner. */
static void draw_corner_spinner(PixySparkCanvas *cv, int64_t elapsed_ms, SparkRgb col,
                                SparkRgb head_col, double speed, bool dual) {
    double cx = (double)cv->width * 2.0 - 5.0;
    if (cx < 4.0) cx = 4.0;
    double cy = 3.5;
    double rx = 2.6;
    double ry = 2.2;
    double base = (double)(elapsed_ms < 0 ? 0 : elapsed_ms) * speed;
    int tail = 10;
    for (int i = 0; i < tail; i++) {
        double frac = (double)i / (double)(tail - 1);
        double ang = base - frac * 2.2;
        double fade = 1.0 - frac * 0.82;
        SparkRgb c = spark_rgb_lerp(head_col, col, frac);
        spark_dot_glow(cv, cx + cos(ang) * rx, cy + sin(ang) * ry, c, spark_alpha(fade * 0.92),
                       1.0);
        if (dual) {
            double ang2 = ang + PIXY_PI;
            spark_dot(cv, cx + cos(ang2) * rx, cy + sin(ang2) * ry, col, spark_alpha(fade * 0.72));
        }
    }
}

/* Draws a directional Braille sparkle ribbon along row y. */
static void draw_row_sweep(PixySparkCanvas *cv, int y, double u, double fade, int dir, SparkRgb col,
                           SparkRgb hot, double scale, double intensity) {
    double wpx = (double)cv->width * 2.0;
    double head = (dir >= 0 ? u : (1.0 - u)) * wpx;
    int n = spark_count(16, intensity, 10, 26);
    for (int i = 0; i < n; i++) {
        double frac = (double)i / (double)(n - 1);
        double px = head - (double)(dir >= 0 ? 1 : -1) * frac * 20.0 * scale;
        if (px < 0.0 || px >= wpx) continue;
        double py = (double)y * 4.0 + 1.5 + sin(frac * PIXY_PI * 2.0) * 1.4;
        spark_dot_glow(cv, px, py, spark_rgb_lerp(hot, col, frac),
                       spark_alpha(fade * (1.0 - frac * 0.75) * 0.88), intensity);
    }
}

/* ----------------------------------------------------- timed mux/pane fx */

/* tab-sweep: directional cyan sparkle ribbon along top row on tab switch. */
static void draw_tab_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    draw_row_sweep(cv, 0, u, fade, in->dir >= 0 ? 1 : -1, spark_rgb(80, 215, 255),
                   spark_rgb(225, 250, 255), in->scale, in->intensity);
}

/* chip-slide: directional violet sparkle ribbon along top row on float chip switch. */
static void draw_chip_slide(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    draw_row_sweep(cv, 0, u, fade, in->dir >= 0 ? 1 : -1, spark_rgb(175, 165, 255),
                   spark_rgb(240, 232, 255), in->scale, in->intensity);
}

/* zoom-burst: symmetric ±1-row cursor ring on zoom/unzoom. */
static void draw_zoom_burst(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool active = in->status != 0;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double prog = active ? u : (1.0 - u);
    SparkRgb col = active ? spark_rgb(100, 230, 255) : spark_rgb(145, 175, 215);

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

/* bell-ripple: expanding golden concentric ripple rings at corner or cursor. */
static void draw_bell_ripple(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double pulse = in->unfocused ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 3.0))) : fade;
    double cx = in->unfocused ? ((double)cv->width * 2.0 - 6.0) : ((double)in->x0 * 2.0 + 1.0);
    double cy = in->unfocused ? 4.0 : ((double)in->y0 * 4.0 + 2.0);
    SparkRgb gold = spark_rgb(255, 200, 85);
    SparkRgb warm = spark_rgb(255, 240, 185);
    spark_ring(cv, cx, cy, (1.8 + u * 8.0) * in->scale, fmin(4.2, 1.0 + u * 3.4), 20, gold,
               spark_alpha(pulse * 0.90));
    if (t > 0.22) {
        double u2 = spark_ease_out((t - 0.22) / 0.78);
        spark_ring(cv, cx, cy, (1.2 + u2 * 5.2) * in->scale, fmin(3.2, 0.7 + u2 * 2.4), 16, warm,
                   spark_alpha(pulse * (1.0 - u2 * 0.5) * 0.78));
    }
}

/* copy-flash: emerald sparkle burst at cursor on yank/copy. */
static void draw_copy_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    SparkRgb c0 = spark_rgb(95, 235, 170);
    SparkRgb c1 = spark_rgb(225, 255, 240);
    int n = spark_count(10, in->intensity, 6, 18);
    for (int i = 0; i < n; i++) {
        double ang = (double)i / (double)n * PIXY_PI * 2.0;
        double d = (1.4 + u * 7.0) * in->scale;
        spark_dot_glow(cv, cx + cos(ang) * d, cy + sin(ang) * fmin(3.5, d * 0.45),
                       (i & 1) ? c1 : c0, spark_alpha(fade * 0.86), in->intensity);
    }
}

/* lang-toggle: directional sparkle sweep across prompt row on Shell <-> Lua switch. */
static void draw_lang_toggle(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool to_lua = strcmp(in->text, "lua") == 0;
    SparkRgb col = to_lua ? spark_rgb(160, 140, 255) : spark_rgb(80, 225, 200);
    SparkRgb hot = spark_rgb(235, 245, 255);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    draw_row_sweep(cv, in->y0, spark_ease_out(t), fade, to_lua ? 1 : -1, col, hot, in->scale,
                   in->intensity);
}

/* chain-stopped: pulsing amber double-bracket spark at cursor on chain halt. */
static void draw_chain_stopped(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - spark_clamp01((t - 0.40) / 0.60);
    double pulse = 0.55 + 0.45 * fabs(sin(t * PIXY_PI * 2.0));
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double off = (2.5 + spark_ease_out(t) * 4.5) * in->scale;
    SparkRgb amber = spark_rgb(255, 185, 70);
    uint8_t a = spark_alpha(fade * pulse * 0.88);
    spark_line(cv, cx - off, cy - 2.5, cx - off, cy + 2.5, amber, a);
    spark_line(cv, cx + off, cy - 2.5, cx + off, cy + 2.5, amber, a);
}

/* job-notify: starburst in top-right corner on background job finish or Ctrl-C escalation. */
static void draw_job_notify(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool escalated = strcmp(in->alt, "escalated") == 0;
    bool ok = !escalated && in->status == 0;
    SparkRgb col = escalated ? spark_rgb(255, 68, 78)
                             : (ok ? spark_rgb(70, 230, 160) : spark_rgb(255, 95, 100));
    SparkRgb hot = spark_rgb(245, 250, 255);
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.40) / 0.60);
    double pulse = escalated ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 4.0))) : fade;
    double cx = (double)cv->width * 2.0 - 6.0;
    if (cx < 4.0) cx = 4.0;
    double cy = 3.5;
    int n = spark_count(10, in->intensity, 6, 16);
    for (int i = 0; i < n; i++) {
        double ang = (double)i / (double)n * PIXY_PI * 2.0 + t * 2.0;
        double d = (1.5 + u * 6.5) * in->scale;
        spark_dot_glow(cv, cx + cos(ang) * d, cy + sin(ang) * fmin(3.5, d * 0.55),
                       (i & 1) ? hot : col, spark_alpha(pulse * 0.90), in->intensity);
    }
}

/* cd-sweep: directional sparkle breeze across prompt row on directory change. */
static void draw_cd_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    SparkRgb col = in->status != 0 ? spark_rgb(80, 225, 165) : spark_rgb(100, 200, 245);
    SparkRgb hot = spark_rgb(230, 252, 255);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    draw_row_sweep(cv, in->y0, spark_ease_out(t), fade, 1, col, hot, in->scale, in->intensity);
}

/* veto-flash: crisp amber/teal X-glint at cursor on hook veto, paste reject, or hist expand. */
static void draw_veto_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool ok = strcmp(in->text, "hist_ok") == 0;
    SparkRgb col = ok ? spark_rgb(95, 230, 210) : spark_rgb(255, 170, 75);
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.40) / 0.60);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double arm = (2.0 + u * 4.5) * in->scale;
    double vy = fmin(3.0, arm * 0.65);
    uint8_t a = spark_alpha(fade * 0.88);
    spark_line(cv, cx - arm, cy - vy, cx + arm, cy + vy, col, a);
    spark_line(cv, cx - arm, cy + vy, cx + arm, cy - vy, col, a);
}

/* secret-pulse: orbiting violet/crimson micro-ring at cursor on secret store access. */
static void draw_secret_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    SparkRgb col = in->status != 0 ? spark_rgb(180, 150, 255) : spark_rgb(255, 85, 95);
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    spark_ring(cv, cx, cy, (1.5 + u * 5.0) * in->scale, fmin(3.5, 1.0 + u * 2.5), 16, col,
               spark_alpha(fade * 0.85));
}

/* sync-pulse: twin converging cyan sparkle dots at top-right on remote sync. */
static void draw_sync_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double cx = (double)cv->width * 2.0 - 6.0;
    if (cx < 4.0) cx = 4.0;
    double cy = 3.0;
    double off = (1.0 - u) * 7.0 * in->scale + 1.0;
    SparkRgb cyan = spark_rgb(100, 220, 255);
    spark_dot_glow(cv, cx - off, cy, cyan, spark_alpha(fade * 0.85), in->intensity);
    spark_dot_glow(cv, cx + off, cy, cyan, spark_alpha(fade * 0.85), in->intensity);
}

/* split-flash: expanding 4-ray starburst at cursor when a split or float opens. */
static void draw_split_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    SparkRgb col = in->status == 2 ? spark_rgb(165, 175, 255) : spark_rgb(85, 225, 255);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double reach = (1.5 + u * 7.5) * in->scale;
    double vreach = fmin(3.8, 0.8 + u * 2.8);
    uint8_t a = spark_alpha(fade * 0.88);
    spark_line(cv, cx - reach, cy, cx + reach, cy, col, a);
    spark_line(cv, cx, cy - vreach, cx, cy + vreach, col, a);
}

/* resize-edge: directional cyan chevron pulse at cursor matching the resized edge. */
static void draw_resize_edge(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.25) / 0.75);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double d = (1.5 + u * 5.0) * in->scale;
    uint16_t mask = in->prefix > 0 ? (uint16_t)in->prefix : 15;
    SparkRgb col = spark_rgb(105, 235, 255);
    uint8_t a = spark_alpha(fade * 0.90);
    if (mask & 4) spark_dot_glow(cv, cx - d, cy, col, a, in->intensity);
    if (mask & 8) spark_dot_glow(cv, cx + d, cy, col, a, in->intensity);
    if (mask & 1) spark_dot_glow(cv, cx, cy - fmin(3.5, d * 0.6), col, a, in->intensity);
    if (mask & 2) spark_dot_glow(cv, cx, cy + fmin(3.5, d * 0.6), col, a, in->intensity);
}

/* prompt-jump: vertical chevron trail at cursor matching OSC 133 jump direction. */
static void draw_prompt_jump(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double sign = in->dir < 0 ? -1.0 : 1.0;
    SparkRgb col = spark_rgb(115, 225, 255);
    uint8_t a = spark_alpha(fade * 0.88);
    double tip = cy + sign * (1.2 + u * 3.2);
    spark_line(cv, cx - 3.0, tip - sign * 2.0, cx, tip, col, a);
    spark_line(cv, cx + 3.0, tip - sign * 2.0, cx, tip, col, a);
}

/* config-reload: emerald (ok) or crimson (error) sparkle sweep along top row. */
static void draw_config_reload(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool ok = in->status != 0;
    SparkRgb col = ok ? spark_rgb(75, 235, 165) : spark_rgb(255, 85, 95);
    SparkRgb hot = ok ? spark_rgb(225, 255, 240) : spark_rgb(255, 210, 175);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    draw_row_sweep(cv, 0, spark_ease_out(t), fade, 1, col, hot, in->scale, in->intensity);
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

/* ------------------------------------------- screen-space mux UI sparks */

/* tab-spark: 3-row statusbar spark animation (y0-1, y0, y0+1) with zero window border flash. */
static void draw_tab_spark(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int x0 = in->x0;
    int w = in->word_len;
    if (w < 2) w = 6;
    if (w > 48) w = 48;
    int x1 = x0 + w - 1;
    int y_bar = in->y0;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    double top_base = (double)(y_bar - 1) * 4.0 + 3.0;
    double bot_base = (double)(y_bar + 1) * 4.0 + 0.2;
    double left_px = (double)x0 * 2.0;
    double right_px = (double)(x0 + w) * 2.0;
    double mid_px = (left_px + right_px) * 0.5;
    bool prev_clip = cv->has_row_clip;
    int prev_min = cv->clip_min_y;
    int prev_max = cv->clip_max_y;
    cv->has_row_clip = true;
    cv->clip_min_y = y_bar - 1;
    cv->clip_max_y = y_bar + 1;

    bool is_new = strcmp(in->text, "new") == 0;
    bool is_close = strcmp(in->text, "close") == 0;
    bool is_move = strcmp(in->text, "move") == 0;
    bool is_bell = strcmp(in->text, "bell") == 0;

    if (is_bell) {
        double pulse = (0.35 + 0.65 * fabs(sin(t * PIXY_PI * 3.0))) * (1.0 - t * 0.45);
        SparkRgb c0 = spark_rgb(255, 200, 85);
        SparkRgb c1 = spark_rgb(255, 238, 170);
        SparkRgb bg = spark_rgb(64, 46, 14);
        uint8_t ta = spark_alpha(pulse * 0.55);
        for (int x = x0; x <= x1; x++) {
            spark_tint(cv, x, y_bar, true, c0, true, bg, ta);
        }
        int n = spark_count(w + 2, in->intensity, 5, 16);
        for (int i = 0; i < n; i++) {
            double frac = (double)i / (double)(n - 1);
            double px = left_px + frac * (right_px - left_px);
            double lift = 0.6 + 2.4 * fabs(sin(frac * PIXY_PI + t * 5.0));
            SparkRgb col = spark_rgb_lerp(c0, c1, fabs(sin(frac * PIXY_PI)));
            uint8_t a = spark_alpha(pulse * 0.90);
            spark_dot_glow(cv, px, top_base - lift, col, a, in->intensity);
            spark_dot_glow(cv, px, bot_base + lift, col, a, in->intensity);
        }
        cv->has_row_clip = prev_clip;
        cv->clip_min_y = prev_min;
        cv->clip_max_y = prev_max;
        return;
    }

    SparkRgb c0 = is_new     ? spark_rgb(75, 235, 165)
                  : is_close ? spark_rgb(255, 105, 125)
                  : is_move  ? spark_rgb(155, 155, 255)
                             : spark_rgb(80, 225, 255);
    SparkRgb c1 = is_new     ? spark_rgb(195, 255, 230)
                  : is_close ? spark_rgb(255, 195, 200)
                  : is_move  ? spark_rgb(110, 235, 255)
                             : spark_rgb(210, 248, 255);
    SparkRgb bg = is_new     ? spark_rgb(16, 56, 44)
                  : is_close ? spark_rgb(68, 20, 28)
                  : is_move  ? spark_rgb(32, 34, 74)
                             : spark_rgb(18, 52, 68);

    double sweep_dir = (in->dir < 0) ? -1.0 : 1.0;
    double head_x =
        (sweep_dir >= 0.0) ? ((double)x0 + u * (double)w) : ((double)(x0 + w) - u * (double)w);
    for (int x = x0; x <= x1; x++) {
        double dist = is_new || is_close ? fabs((double)x - ((double)x0 + (double)w * 0.5))
                                         : fabs((double)x - head_x);
        double radius = is_new || is_close ? (double)w * 0.75 + 2.0 : 4.5;
        if (dist < radius) {
            double local = (1.0 - dist / radius) * fade;
            spark_tint(cv, x, y_bar, true, spark_rgb_lerp(c0, c1, 1.0 - dist / radius), true, bg,
                       spark_alpha(local * 0.62));
        }
    }

    int count = spark_count(w + 16, in->intensity, 16, 44);
    for (int i = 0; i < count; i++) {
        double r0 = spark_rand01(in->seed, (uint32_t)(i * 3 + 1));
        double r1 = spark_rand01(in->seed, (uint32_t)(i * 3 + 2));
        double r2 = spark_rand01(in->seed, (uint32_t)(i * 3 + 3));
        double frac = (double)i / (double)(count - 1);
        double px = mid_px;
        double lift = 0.0;
        double local_a = fade;
        double twinkle = 0.55 + 0.45 * fabs(sin(t * 22.0 + r2 * 14.0));
        if (is_new) {
            double side = (i & 1) ? 1.0 : -1.0;
            double span = ((double)w * 1.45 + 8.0) * in->scale;
            px = mid_px + side * (0.5 + u * span * (0.25 + 0.75 * r0));
            lift = fmin(2.9, (0.3 + u * 2.6) * (0.45 + 0.55 * r1));
        } else if (is_close) {
            double side = (i & 1) ? 1.0 : -1.0;
            double span = ((double)w * 1.40 + 7.0) * in->scale;
            px = mid_px + side * ((1.0 - u) * span * (0.20 + 0.80 * r0));
            lift = fmin(2.9, (1.0 - u * 0.80) * (0.6 + 2.3 * r1));
        } else if (is_move) {
            double trail = (double)w * 2.2 + 8.0;
            double head_px = (sweep_dir >= 0.0) ? (left_px + u * trail) : (right_px - u * trail);
            px = head_px - sweep_dir * (frac * 12.0 * in->scale + r0 * 2.5);
            lift = fmin(2.9, (0.4 + (1.0 - frac) * 2.5) * (0.55 + 0.45 * r1));
            local_a = fade * (1.0 - frac * 0.55);
        } else {
            double span = right_px - left_px;
            double head_px =
                (sweep_dir >= 0.0) ? (left_px + u * (span + 5.0)) : (right_px - u * (span + 5.0));
            double jitter = (r0 - 0.5) * 4.5;
            px = head_px - sweep_dir * (frac * (span * 0.90 + 6.0)) + jitter;
            double wave = sin(spark_clamp01(1.0 - frac) * PIXY_PI);
            lift = fmin(2.9, (0.3 + u * 2.6 * (0.40 + 0.60 * wave)) * (0.55 + 0.45 * r1));
            local_a = fade * (0.45 + 0.55 * (1.0 - frac));
        }
        SparkRgb col = spark_rgb_lerp(c0, c1, r1 * (1.0 - t * 0.4));
        uint8_t a = spark_alpha(local_a * twinkle * 0.96);
        spark_dot_glow(cv, px, top_base - lift, col, a, in->intensity);
        spark_dot_glow(cv, px, bot_base + lift, col, a, in->intensity);
        if ((i & 3) == 0 && t < 0.75) {
            double drift = (r2 - 0.5) * 3.0 * u;
            spark_dot(cv, px + drift, top_base - fmin(2.9, lift + 0.9), c1,
                      spark_alpha(local_a * twinkle * 0.70));
            spark_dot(cv, px - drift, bot_base + fmin(2.9, lift + 0.9), c1,
                      spark_alpha(local_a * twinkle * 0.70));
        }
    }

    /* Crisp twinkling corner star glints on y_bar-1 and y_bar+1 at pop onset. */
    if (t < 0.42) {
        double gt = 1.0 - (t / 0.42);
        const char *star = (t < 0.18) ? "\xE2\x9C\xA6" : "\xE2\x9C\xA7";
        uint8_t ga = spark_alpha(gt * 0.92);
        int lx = x0 > 0 ? x0 - 1 : x0;
        int rx = x1 + 1 < (int)cv->width ? x1 + 1 : x1;
        spark_glyph(cv, lx, y_bar - 1, star, c1, ga);
        spark_glyph(cv, rx, y_bar - 1, star, c1, ga);
        spark_glyph(cv, lx, y_bar + 1, star, c1, ga);
        spark_glyph(cv, rx, y_bar + 1, star, c1, ga);
    }

    /* Flashy flank sparkle plumes on y_bar just outside the tab pill (never overwrites tab text).
     */
    double flank_out = u * 4.2 * in->scale;
    double bar_py = (double)y_bar * 4.0 + 1.5;
    for (int k = 0; k < 4; k++) {
        double kf = (double)k / 3.0;
        double dpx = 0.6 + flank_out * (0.35 + 0.65 * kf);
        double dy = ((k & 1) ? 1.2 : -1.2) * (0.4 + 0.6 * kf);
        uint8_t fa = spark_alpha(fade * (1.0 - kf * 0.45) * 0.94);
        SparkRgb fc = spark_rgb_lerp(c1, c0, kf);
        if (x0 > 0) {
            spark_dot_glow(cv, (double)x0 * 2.0 - dpx, bar_py + dy, fc, fa, in->intensity);
        }
        if (x1 + 1 < (int)cv->width) {
            spark_dot_glow(cv, (double)(x1 + 1) * 2.0 + dpx, bar_py + dy, fc, fa, in->intensity);
        }
    }
    cv->has_row_clip = prev_clip;
    cv->clip_min_y = prev_min;
    cv->clip_max_y = prev_max;
}

/* split-zip: zips luminous Braille sparks along the newly created or resized split divider. */
static void draw_split_zip(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool horiz = in->dir != 0;
    bool is_resize = in->status != 0;
    int len = in->word_len;
    if (len < 2) return;
    if (len > 240) len = 240;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    SparkRgb c0 = is_resize ? spark_rgb(105, 230, 255) : spark_rgb(80, 225, 255);
    SparkRgb c1 = spark_rgb(215, 250, 255);

    if (horiz) {
        double y_px = (double)in->y0 * 4.0 + 1.5;
        double mid = ((double)in->x0 + (double)len * 0.5) * 2.0;
        double reach = (double)len * u;
        int steps = spark_count(18, in->intensity, 10, 42);
        for (int i = 0; i <= steps; i++) {
            double frac = (double)i / (double)steps;
            double off = frac * reach;
            double edge_boost = 1.0 - fabs(frac - 0.88) * 3.0;
            double a = fade * (0.35 + 0.65 * spark_clamp01(edge_boost));
            SparkRgb col = spark_rgb_lerp(c0, c1, spark_clamp01(edge_boost));
            double j = (spark_rand01(in->seed, (uint32_t)(i + 1)) - 0.5) * (is_resize ? 1.2 : 2.2);
            spark_dot_glow(cv, mid + off, y_px + j, col, spark_alpha(a), in->intensity);
            spark_dot_glow(cv, mid - off, y_px - j, col, spark_alpha(a), in->intensity);
        }
    } else {
        double x_px = (double)in->x0 * 2.0 + 1.0;
        double mid = ((double)in->y0 + (double)len * 0.5) * 4.0;
        double reach = (double)len * 2.0 * u;
        int steps = spark_count(18, in->intensity, 10, 42);
        for (int i = 0; i <= steps; i++) {
            double frac = (double)i / (double)steps;
            double off = frac * reach;
            double edge_boost = 1.0 - fabs(frac - 0.88) * 3.0;
            double a = fade * (0.35 + 0.65 * spark_clamp01(edge_boost));
            SparkRgb col = spark_rgb_lerp(c0, c1, spark_clamp01(edge_boost));
            double j = (spark_rand01(in->seed, (uint32_t)(i + 1)) - 0.5) * (is_resize ? 1.2 : 2.2);
            spark_dot_glow(cv, x_px + j, mid + off, col, spark_alpha(a), in->intensity);
            spark_dot_glow(cv, x_px - j, mid - off, col, spark_alpha(a), in->intensity);
        }
    }
}

/* focus-hop: crisp spark comet hopping across the shared split divider into the new pane. */
static void draw_focus_hop(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double y0 = (double)in->y0 * 4.0 + 1.5;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y1 = (double)in->y1 * 4.0 + 1.5;
    double dx = x1 - x0;
    double dy = y1 - y0;
    double dist = sqrt(dx * dx + dy * dy);
    if (dist < 0.5) return;
    double nx = -dy / dist;
    double ny = dx / dist;
    SparkRgb c0 = spark_rgb(85, 225, 255);
    SparkRgb c1 = spark_rgb(225, 252, 255);

    int tail = spark_count(8, in->intensity, 5, 16);
    for (int k = 0; k < tail; k++) {
        double tu = spark_clamp01(u - (double)k * 0.055);
        double arch = sin(tu * PIXY_PI) * 2.0 * in->scale;
        double px = x0 + dx * tu + nx * arch;
        double py = y0 + dy * tu + ny * arch;
        double kfrac = 1.0 - (double)k / (double)tail;
        SparkRgb col = spark_rgb_lerp(c0, c1, kfrac);
        spark_dot_glow(cv, px, py, col, spark_alpha(fade * kfrac * 0.94), in->intensity);
        if (k == 0) {
            spark_dot(cv, px - nx * 1.4, py - ny * 1.4, c0, spark_alpha(fade * 0.60));
            spark_dot(cv, px + nx * 1.4, py + ny * 1.4, c0, spark_alpha(fade * 0.60));
        }
    }
}

/* float-pop: flashy corner starbursts + perimeter stardust on float show (0) and hide (1). */
static void draw_float_pop(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool is_hide = in->status != 0;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.25) / 0.75);
    SparkRgb c0 = is_hide ? spark_rgb(255, 115, 150) : spark_rgb(165, 135, 255);
    SparkRgb c1 = is_hide ? spark_rgb(255, 210, 120) : spark_rgb(95, 235, 255);
    SparkRgb c2 = spark_rgb(235, 252, 255);
    int corners[4][4] = {
        {in->x0, in->y0, -1, -1},
        {in->x1, in->y0, 1, -1},
        {in->x0, in->y1, -1, 1},
        {in->x1, in->y1, 1, 1},
    };

    /* 1. Multi-ray starbursts + twinkling stardust at all 4 corners. */
    int rays = spark_count(12, in->intensity, 8, 20);
    for (int k = 0; k < 4; k++) {
        double cx = (double)corners[k][0] * 2.0 + 1.0;
        double cy = (double)corners[k][1] * 4.0 + 1.5;
        double sx = (double)corners[k][2];
        double sy = (double)corners[k][3];
        double base_ang = atan2(sy, sx);
        for (int i = 0; i < rays; i++) {
            double r0 = spark_rand01(in->seed, (uint32_t)(k * 31 + i * 3 + 1));
            double r1 = spark_rand01(in->seed, (uint32_t)(k * 31 + i * 3 + 2));
            double spread = ((double)i / (double)(rays - 1) - 0.5) * 2.2 + (r0 - 0.5) * 0.25;
            double ang = base_ang + spread;
            double max_r = (3.2 + 8.5 * r1) * in->scale;
            double dist = is_hide ? (max_r * (1.0 - u * 0.85)) : (0.6 + max_r * u);
            double px = cx + cos(ang) * dist;
            double py = cy + sin(ang) * dist * 1.15;
            double tw = 0.55 + 0.45 * fabs(sin(t * 24.0 + r0 * 16.0));
            SparkRgb col = (i % 3 == 0) ? c2 : spark_rgb_lerp(c0, c1, r1);
            uint8_t a = spark_alpha(fade * tw * 0.96);
            spark_dot_glow(cv, px, py, col, a, in->intensity);
            if ((i & 1) == 0) {
                double trail_d = dist * (is_hide ? 1.25 : 0.65);
                spark_dot(cv, cx + cos(ang) * trail_d, cy + sin(ang) * trail_d * 1.15, c0,
                          spark_alpha(fade * tw * 0.62));
            }
        }
        /* Crisp twinkling star glyphs right outside each corner. */
        if (t < 0.48) {
            double gt = 1.0 - (t / 0.48);
            const char *star = (t < 0.20) ? "\xE2\x9C\xA6" : "\xE2\x9C\xA7";
            int gx = corners[k][0] + corners[k][2];
            int gy = corners[k][1] + corners[k][3];
            spark_glyph(cv, gx, gy, star, c2, spark_alpha(gt * 0.95));
        }
    }

    /* 2. Perimeter sparkle streams racing along all 4 outer edges. */
    int fw = in->x1 - in->x0;
    int fh = in->y1 - in->y0;
    if (fw < 2 || fh < 2) return;
    double top_y = (double)in->y0 * 4.0 + 0.4;
    double bot_y = (double)in->y1 * 4.0 + 3.4;
    double left_x = (double)in->x0 * 2.0 + 0.2;
    double right_x = (double)in->x1 * 2.0 + 1.8;

    int h_steps = spark_count(fw / 2 + 8, in->intensity, 10, 32);
    for (int i = 0; i < h_steps; i++) {
        double frac = (double)i / (double)(h_steps - 1);
        double r0 = spark_rand01(in->seed, (uint32_t)(200 + i * 2));
        double r1 = spark_rand01(in->seed, (uint32_t)(201 + i * 2));
        double tw = 0.45 + 0.55 * fabs(sin(t * 26.0 + r0 * 18.0));
        double prog = is_hide ? (1.0 - u) : u;
        double reach = ((double)fw * 1.05) * prog;
        double px_l = left_x + frac * reach;
        double px_r = right_x - frac * reach;
        double out = (0.5 + 3.2 * r1) * (is_hide ? (0.4 + u * 0.8) : (0.3 + u * 0.9)) * in->scale;
        SparkRgb col = spark_rgb_lerp(c0, c1, frac);
        uint8_t a = spark_alpha(fade * tw * (0.45 + 0.55 * (1.0 - frac * 0.5)));
        spark_dot_glow(cv, px_l, top_y - out, col, a, in->intensity);
        spark_dot_glow(cv, px_r, top_y - out * 0.85, c2, spark_alpha((double)a * 0.0085), 1.0);
        spark_dot_glow(cv, px_l, bot_y + out, col, a, in->intensity);
        spark_dot_glow(cv, px_r, bot_y + out * 0.85, c2, spark_alpha((double)a * 0.0085), 1.0);
        if (is_hide && (i & 3) == 0 && t < 0.65) {
            double mid_x = left_x + frac * (double)fw * 2.0;
            spark_dot(cv, mid_x, top_y + u * 4.0 * r1, c1, spark_alpha(fade * tw * 0.72));
            spark_dot(cv, mid_x, bot_y - u * 4.0 * r1, c1, spark_alpha(fade * tw * 0.72));
        }
    }

    int v_steps = spark_count(fh + 6, in->intensity, 8, 24);
    for (int i = 0; i < v_steps; i++) {
        double frac = (double)i / (double)(v_steps - 1);
        double r0 = spark_rand01(in->seed, (uint32_t)(400 + i * 2));
        double r1 = spark_rand01(in->seed, (uint32_t)(401 + i * 2));
        double tw = 0.45 + 0.55 * fabs(sin(t * 26.0 + r0 * 18.0));
        double prog = is_hide ? (1.0 - u) : u;
        double reach = ((double)fh * 2.1) * prog;
        double py_t = top_y + frac * reach;
        double py_b = bot_y - frac * reach;
        double out = (0.5 + 2.8 * r1) * (0.35 + u * 0.85) * in->scale;
        SparkRgb col = spark_rgb_lerp(c1, c0, frac);
        uint8_t a = spark_alpha(fade * tw * (0.45 + 0.55 * (1.0 - frac * 0.5)));
        spark_dot_glow(cv, left_x - out, py_t, col, a, in->intensity);
        spark_dot_glow(cv, left_x - out * 0.8, py_b, c2, spark_alpha((double)a * 0.0085), 1.0);
        spark_dot_glow(cv, right_x + out, py_t, col, a, in->intensity);
        spark_dot_glow(cv, right_x + out * 0.8, py_b, c2, spark_alpha((double)a * 0.0085), 1.0);
    }

    /* Extra twinkling star glyphs along edges during hide dissolve. */
    if (is_hide && t > 0.08 && t < 0.72) {
        double gt = sin(((t - 0.08) / 0.64) * PIXY_PI);
        const char *gset[3] = {"\xE2\x9C\xA6", "\xE2\x9C\xA7", "\xC2\xB7"};
        for (int s = 0; s < 8; s++) {
            double rx = spark_rand01(in->seed, (uint32_t)(600 + s));
            double ry = spark_rand01(in->seed, (uint32_t)(620 + s));
            int gx = (s < 4) ? (in->x0 + (int)(rx * (double)fw)) : ((s & 1) ? in->x0 : in->x1);
            int gy = (s < 4) ? ((s & 1) ? in->y0 : in->y1) : (in->y0 + (int)(ry * (double)fh));
            spark_glyph(cv, gx, gy, gset[s % 3], (s & 1) ? c1 : c2, spark_alpha(gt * 0.88));
        }
    }
}

/* Shared single-cell half-width Katakana + hex Matrix glyph picker. */
const char *spark_matrix_glyph(uint32_t seed) {
    static const char *const GLYPHS[] = {"\xEF\xBD\xB1",
                                         "\xEF\xBD\xB2",
                                         "\xEF\xBD\xB3",
                                         "\xEF\xBD\xB4",
                                         "\xEF\xBD\xB5",
                                         "\xEF\xBD\xB6",
                                         "\xEF\xBD\xB7",
                                         "\xEF\xBD\xB8",
                                         "\xEF\xBD\xB9",
                                         "\xEF\xBD\xBA",
                                         "\xEF\xBD\xBB",
                                         "\xEF\xBD\xBC",
                                         "\xEF\xBD\xBD",
                                         "\xEF\xBD\xBE",
                                         "\xEF\xBD\xBF",
                                         "\xEF\xBE\x80",
                                         "\xEF\xBE\x81",
                                         "\xEF\xBE\x82",
                                         "\xEF\xBE\x83",
                                         "\xEF\xBE\x84",
                                         "\xEF\xBE\x85",
                                         "\xEF\xBE\x86",
                                         "\xEF\xBE\x87",
                                         "\xEF\xBE\x88",
                                         "\xEF\xBE\x89",
                                         "\xEF\xBE\x8A",
                                         "\xEF\xBE\x8B",
                                         "\xEF\xBE\x8C",
                                         "\xEF\xBE\x8D",
                                         "\xEF\xBE\x8E",
                                         "\xEF\xBE\x8F",
                                         "\xEF\xBE\x90",
                                         "\xEF\xBE\x91",
                                         "\xEF\xBE\x92",
                                         "\xEF\xBE\x93",
                                         "\xEF\xBE\x94",
                                         "\xEF\xBE\x95",
                                         "\xEF\xBE\x96",
                                         "\xEF\xBE\x97",
                                         "\xEF\xBE\x98",
                                         "\xEF\xBE\x99",
                                         "\xEF\xBE\x9A",
                                         "\xEF\xBE\x9B",
                                         "\xEF\xBE\x9C",
                                         "\xEF\xBE\x9D",
                                         "0",
                                         "1",
                                         "2",
                                         "3",
                                         "4",
                                         "5",
                                         "6",
                                         "7",
                                         "8",
                                         "9",
                                         "A",
                                         "C",
                                         "E",
                                         "F",
                                         ":",
                                         "+",
                                         "*",
                                         "."};
    size_t count = sizeof(GLYPHS) / sizeof(GLYPHS[0]);
    return GLYPHS[seed % (uint32_t)count];
}

/* float-matrix: full-rect cmatrix digital rain materialize on show (0) and rain-off on hide (1). */
static void draw_float_matrix(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool is_hide = in->status != 0;
    int x0 = in->x0;
    int y0 = in->y0;
    int x1 = in->x1;
    int y1 = in->y1;
    int fw = x1 - x0 + 1;
    int fh = y1 - y0 + 1;
    if (fw < 2 || fh < 2) return;

    int stride = 1;
    if (fw > 54) stride = (fw + 53) / 54;
    int trail = fh < 10 ? fh : (fh / 2 + 4);
    if (trail > 15) trail = 15;

    SparkRgb head_col = is_hide ? spark_rgb(225, 255, 232) : spark_rgb(240, 255, 245);
    SparkRgb mid_col = is_hide ? spark_rgb(55, 245, 118) : spark_rgb(65, 255, 138);
    SparkRgb tail_col = is_hide ? spark_rgb(14, 115, 52) : spark_rgb(18, 135, 68);
    SparkRgb veil_bg = is_hide ? spark_rgb(6, 22, 12) : spark_rgb(8, 28, 16);
    uint32_t tick = (uint32_t)(t * 28.0);

    for (int col_i = 0; col_i < fw; col_i += stride) {
        int gx = x0 + col_i;
        double r_spd = spark_rand01(in->seed, (uint32_t)(col_i * 7 + 1));
        double r_lag = spark_rand01(in->seed, (uint32_t)(col_i * 7 + 2));
        double r_len = spark_rand01(in->seed, (uint32_t)(col_i * 7 + 3));
        int col_trail = (int)((double)trail * (0.55 + 0.55 * r_len));
        if (col_trail < 3) col_trail = 3;

        if (!is_hide) {
            /* Appear: rain plunges from y0 -> y1, then dissolves top-down revealing the float. */
            double delay = r_lag * 0.24;
            double lt = spark_clamp01((t - delay) / (1.0 - delay));
            if (lt <= 0.0) continue;
            double speed = 0.85 + r_spd * 0.55;
            double head_f = (double)y0 + spark_ease_out(spark_clamp01(lt * speed)) *
                                             (double)(fh + col_trail / 2);
            int head_y = (int)floor(head_f);
            double col_fade = 1.0 - spark_clamp01((t - 0.52) / 0.48);

            for (int k = 0; k < col_trail; k++) {
                int gy = head_y - k;
                if (gy < y0 || gy > y1) continue;
                double frac = (double)k / (double)col_trail;
                double a_f = (1.0 - frac * 0.86) * col_fade;
                if (a_f <= 0.04) continue;
                uint32_t gseed = in->seed ^ ((uint32_t)gx * 2654435761u) ^ ((uint32_t)gy * 40503u) ^
                                 ((tick + (uint32_t)k) * 17u);
                const char *glyph = spark_matrix_glyph(gseed);
                SparkRgb fg = (k == 0)
                                  ? head_col
                                  : spark_rgb_lerp(mid_col, tail_col, spark_clamp01(frac * 1.15));
                uint8_t alpha = spark_alpha(a_f * (k == 0 ? 0.98 : 0.88));
                if (k <= 2 && t < 0.62) {
                    spark_glyph_bg(cv, gx, gy, glyph, fg, veil_bg, alpha);
                } else {
                    spark_glyph(cv, gx, gy, glyph, fg, alpha);
                }
            }
            if (head_y >= y0 && head_y <= y1 && col_fade > 0.15) {
                spark_dot_glow(cv, (double)gx * 2.0 + 1.0, (double)head_y * 4.0 + 3.0, head_col,
                               spark_alpha(col_fade * 0.72), in->intensity);
            }
        } else {
            /* Disappear: vacated rect erupts into rain and accelerates downward until gone. */
            double accel = t * t * (0.65 + r_spd * 0.85);
            double shift = accel * (double)(fh + col_trail + 4) + r_lag * 3.0 * t;
            double cut_top = (double)y0 + spark_clamp01((t - 0.06) / 0.82) * (double)(fh + 2);
            double global_fade = 1.0 - spark_clamp01((t - 0.48) / 0.52);

            int row_step = (fh > 28 && stride == 1) ? 2 : 1;
            for (int ry = 0; ry < fh; ry += row_step) {
                double py_f = (double)y0 + (double)ry + shift;
                int gy = (int)floor(py_f);
                if (gy < (int)floor(cut_top) || gy > y1 + 3) continue;
                double rel = (double)(gy - y0) / (double)(fh > 0 ? fh : 1);
                double edge_fade = (gy > y1) ? (1.0 - (double)(gy - y1) / 4.0) : 1.0;
                double wave = 0.55 + 0.45 * fabs(sin(rel * PIXY_PI * 2.5 + t * 9.0 + r_lag * 6.0));
                double a_f = global_fade * edge_fade * wave;
                if (a_f <= 0.05) continue;

                bool is_lead = (gy == (int)floor(cut_top) + 1) ||
                               ((ry + (int)(tick / 2)) % (col_trail > 4 ? col_trail : 5) == 0);
                uint32_t gseed = in->seed ^ ((uint32_t)gx * 2246822519u) ^
                                 ((uint32_t)gy * 3266489917u) ^ (tick * 29u);
                const char *glyph = spark_matrix_glyph(gseed);
                SparkRgb fg = is_lead ? head_col
                                      : spark_rgb_lerp(mid_col, tail_col,
                                                       spark_clamp01(t * 0.85 + rel * 0.35));
                uint8_t alpha = spark_alpha(a_f * (is_lead ? 0.96 : 0.82));
                if (t < 0.38 && gy <= y1) {
                    spark_glyph_bg(cv, gx, gy, glyph, fg, veil_bg, alpha);
                } else {
                    spark_glyph(cv, gx, gy, glyph, fg, alpha);
                }
            }
            /* Falling Braille raindrop tail drifting past the vacated bottom edge. */
            if (t > 0.25 && global_fade > 0.08) {
                double drop_y = (double)y1 * 4.0 + (t - 0.25) * (10.0 + r_spd * 12.0);
                spark_dot_glow(cv, (double)gx * 2.0 + 1.0, drop_y, mid_col,
                               spark_alpha(global_fade * 0.78), in->intensity);
            }
        }
    }

    /* Crisp horizontal scanline shimmer along top & bottom edges of the float rect. */
    double edge_fade = 1.0 - spark_clamp01((t - 0.22) / 0.58);
    if (edge_fade > 0.04) {
        double u = spark_ease_out(t);
        double mid_px = ((double)x0 + (double)fw * 0.5) * 2.0;
        double half = (double)fw * (is_hide ? (1.0 - u * 0.85) : u);
        uint8_t ea = spark_alpha(edge_fade * 0.82);
        spark_line(cv, mid_px - half, (double)y0 * 4.0 + 0.5, mid_px + half, (double)y0 * 4.0 + 0.5,
                   mid_col, ea);
        spark_line(cv, mid_px - half, (double)y1 * 4.0 + 3.2, mid_px + half, (double)y1 * 4.0 + 3.2,
                   head_col, ea);
    }
}

/* split-matrix: matrix digital rain droplets cascading along a newly created split seam. */
static void draw_split_matrix(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool horiz = in->dir != 0;
    int len = in->word_len;
    if (len < 2) return;
    if (len > 240) len = 240;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    SparkRgb head = spark_rgb(235, 255, 240);
    SparkRgb mid = spark_rgb(65, 245, 145);
    SparkRgb tail = spark_rgb(20, 130, 80);
    uint32_t tick = (uint32_t)(t * 26.0);

    if (horiz) {
        int step = len > 40 ? len / 28 : 2;
        if (step < 1) step = 1;
        for (int i = 0; i < len; i += step) {
            int gx = in->x0 + i;
            double r = spark_rand01(in->seed, (uint32_t)(i * 5 + 1));
            int drop = (int)floor(u * (3.0 + r * 5.0));
            for (int k = 0; k <= 3; k++) {
                int gy = in->y0 + drop - k;
                if (gy < in->y0) continue;
                double kf = (double)k / 3.0;
                const char *g = spark_matrix_glyph(in->seed ^ (uint32_t)(gx * 31 + gy * 13) ^ tick);
                SparkRgb col = k == 0 ? head : spark_rgb_lerp(mid, tail, kf);
                spark_glyph(cv, gx, gy, g, col, spark_alpha(fade * (1.0 - kf * 0.72) * 0.90));
            }
        }
    } else {
        int count = len > 32 ? 24 : len;
        for (int i = 0; i < count; i++) {
            double frac = (double)i / (double)(count > 1 ? count - 1 : 1);
            int gy = in->y0 + (int)(frac * (double)(len - 1));
            double r = spark_rand01(in->seed, (uint32_t)(i * 7 + 3));
            double wave = fabs(frac - u);
            if (wave > 0.45) continue;
            double local = (1.0 - wave / 0.45) * fade;
            const char *g = spark_matrix_glyph(in->seed ^ (uint32_t)(gy * 97 + i * 19) ^ tick);
            SparkRgb col = wave < 0.09 ? head : spark_rgb_lerp(mid, tail, wave / 0.45);
            spark_glyph(cv, in->x0, gy, g, col, spark_alpha(local * (0.7 + 0.3 * r)));
        }
    }
}

/* zoom-shockwave: expanding concentric cyan-violet shockwave + corner matrix glints on zoom. */
static void draw_zoom_shockwave(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool active = in->status != 0;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.32) / 0.68);
    double prog = active ? u : (1.0 - u);
    double cx = (double)cv->width;
    double cy = (double)cv->height * 2.0;
    double max_rx = (double)cv->width * 0.88;
    double max_ry = (double)cv->height * 1.75;

    SparkRgb c0 = active ? spark_rgb(80, 235, 255) : spark_rgb(180, 140, 255);
    SparkRgb c1 = active ? spark_rgb(175, 130, 255) : spark_rgb(110, 210, 245);
    SparkRgb hot = spark_rgb(240, 252, 255);

    double rx1 = 2.0 + prog * max_rx;
    double ry1 = 1.5 + prog * max_ry;
    spark_ring(cv, cx, cy, rx1, ry1, spark_count(36, in->intensity, 24, 56), c0,
               spark_alpha(fade * 0.88));
    if (prog > 0.15) {
        double p2 = spark_clamp01((prog - 0.15) / 0.85);
        spark_ring(cv, cx, cy, 1.5 + p2 * max_rx * 0.72, 1.0 + p2 * max_ry * 0.72, 28, c1,
                   spark_alpha(fade * 0.65));
    }

    int w = (int)cv->width;
    int h = (int)cv->height;
    if (w >= 6 && h >= 4 && t < 0.72) {
        uint32_t tick = (uint32_t)(t * 24.0);
        int corners[4][2] = {{1, 0}, {w - 2, 0}, {1, h - 1}, {w - 2, h - 1}};
        for (int k = 0; k < 4; k++) {
            const char *g = spark_matrix_glyph(in->seed + (uint32_t)(k * 13) + tick);
            spark_glyph(cv, corners[k][0], corners[k][1], g, (k & 1) ? hot : c0,
                        spark_alpha((1.0 - t / 0.72) * 0.92));
        }
    }
}

/* chip-spark: directional Braille glimmer along a float's top title/chip bar on chip switch. */
static void draw_chip_spark(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int x0 = in->x0;
    int x1 = in->x1;
    if (x1 <= x0 + 1) return;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    double span = (double)(x1 - x0) * 2.0;
    double dir = in->dir >= 0 ? 1.0 : -1.0;
    double head_px = (dir >= 0.0) ? ((double)x0 * 2.0 + u * span) : ((double)x1 * 2.0 - u * span);
    double top_y = (double)in->y0 * 4.0 + 0.5;
    SparkRgb c0 = spark_rgb(175, 145, 255);
    SparkRgb c1 = spark_rgb(125, 235, 255);

    int n = spark_count(12, in->intensity, 7, 22);
    for (int i = 0; i < n; i++) {
        double frac = (double)i / (double)(n - 1);
        double px = head_px - dir * frac * fmin(span * 0.55, 16.0 * in->scale);
        if (px < (double)x0 * 2.0 || px > (double)x1 * 2.0 + 1.0) continue;
        double lift = (0.4 + 2.4 * (1.0 - frac)) * spark_rand01(in->seed, (uint32_t)(i + 5));
        SparkRgb col = spark_rgb_lerp(c0, c1, 1.0 - frac);
        uint8_t a = spark_alpha(fade * (1.0 - frac * 0.65) * 0.92);
        spark_dot_glow(cv, px, top_y - lift, col, a, in->intensity);
        spark_dot(cv, px, top_y + 1.0, col, spark_alpha(fade * (1.0 - frac) * 0.55));
    }
}

/* bar-click: crisp symmetric spark ripple above and below a clicked status bar cell. */
static void draw_bar_click(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.25) / 0.75);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double top_base = (double)(in->y0 - 1) * 4.0 + 3.0;
    double bot_base = (double)(in->y0 + 1) * 4.0 + 0.2;
    SparkRgb c0 = spark_rgb(85, 225, 255);
    SparkRgb c1 = spark_rgb(220, 250, 255);
    bool prev_clip = cv->has_row_clip;
    int prev_min = cv->clip_min_y;
    int prev_max = cv->clip_max_y;
    cv->has_row_clip = true;
    cv->clip_min_y = in->y0 - 1;
    cv->clip_max_y = in->y0 + 1;

    int n = spark_count(8, in->intensity, 5, 14);
    double rx = (1.2 + u * 6.5) * in->scale;
    for (int i = 0; i < n; i++) {
        double frac = (double)i / (double)(n - 1);
        double side = (i & 1) ? 1.0 : -1.0;
        double dist = rx * (0.25 + 0.75 * frac);
        double lift = fmin(2.9, (0.4 + u * 2.5) * (1.0 - frac * 0.45));
        SparkRgb col = spark_rgb_lerp(c0, c1, 1.0 - frac);
        uint8_t a = spark_alpha(fade * 0.90);
        spark_dot_glow(cv, cx + side * dist, top_base - lift, col, a, in->intensity);
        spark_dot_glow(cv, cx + side * dist, bot_base + lift, col, a, in->intensity);
    }
    cv->has_row_clip = prev_clip;
    cv->clip_min_y = prev_min;
    cv->clip_max_y = prev_max;
}

/* focus-wake: symmetric ±1-row color1 sparkle sweep across left & right prompt pills on focus gain.
 */
static void draw_focus_wake(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.28) / 0.72);
    SparkRgb c0 = spark_rgb(65, 235, 225);
    SparkRgb c1 = spark_rgb(220, 252, 248);

    int lw = in->word_len;
    if (lw < 4) lw = 12;
    if (lw > (int)cv->width) lw = (int)cv->width;
    if (lw > 56) lw = 56;
    int ln = spark_count(lw / 2 + 8, in->intensity, 10, 28);
    double lhead = u * (double)lw * 2.0;
    for (int i = 0; i < ln; i++) {
        double frac = (double)i / (double)(ln - 1);
        double r0 = spark_rand01(in->seed, (uint32_t)(i * 3 + 1));
        double r1 = spark_rand01(in->seed, (uint32_t)(i * 3 + 2));
        double px = lhead - frac * fmin((double)lw * 1.4, 24.0 * in->scale) + (r0 - 0.5) * 2.4;
        if (px < 0.0 || px >= (double)lw * 2.0 + 2.0) continue;
        double tw = 0.50 + 0.50 * fabs(sin(t * 24.0 + r1 * 14.0));
        double off = fmin(4.2, (0.6 + u * 2.8) * (0.45 + 0.55 * r1));
        SparkRgb col = spark_rgb_lerp(c0, c1, (1.0 - frac) * 0.75);
        spark_dot_sym(cv, px, in->y0, off, col,
                      spark_alpha(fade * tw * (0.45 + 0.55 * (1.0 - frac))), in->intensity);
    }

    int rw = in->prefix;
    if (rw > (int)cv->width) rw = (int)cv->width;
    if (rw > 56) rw = 56;
    if (rw >= 3) {
        int rx0 = (int)cv->width - rw;
        if (rx0 < 0) rx0 = 0;
        double rstart = (double)cv->width * 2.0 - 1.0;
        double rhead = rstart - u * (double)rw * 2.0;
        int rn = spark_count(rw / 2 + 8, in->intensity, 10, 28);
        for (int i = 0; i < rn; i++) {
            double frac = (double)i / (double)(rn - 1);
            double r0 = spark_rand01(in->seed, (uint32_t)(100 + i * 3 + 1));
            double r1 = spark_rand01(in->seed, (uint32_t)(100 + i * 3 + 2));
            double px = rhead + frac * fmin((double)rw * 1.4, 24.0 * in->scale) + (r0 - 0.5) * 2.4;
            if (px < (double)rx0 * 2.0 - 2.0 || px >= (double)cv->width * 2.0) continue;
            double tw = 0.50 + 0.50 * fabs(sin(t * 24.0 + r1 * 14.0));
            double off = fmin(4.2, (0.6 + u * 2.8) * (0.45 + 0.55 * r1));
            SparkRgb col = spark_rgb_lerp(c0, c1, (1.0 - frac) * 0.75);
            spark_dot_sym(cv, px, in->y0, off, col,
                          spark_alpha(fade * tw * (0.45 + 0.55 * (1.0 - frac))), in->intensity);
        }
    }
}

/* clear-trail: full-pane sweeping sparkle curtain with twinkling stardust wake on clear/Ctrl+L. */
static void draw_clear_trail(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double wpx = (double)cv->width * 2.0;
    double hpx = (double)cv->height * 4.0;
    if (wpx < 4.0 || hpx < 4.0) return;

    bool sweep_up = in->y0 >= 2;
    double y_start = sweep_up ? fmin(hpx - 1.0, (double)in->y0 * 4.0 + 2.0) : 0.0;
    double y_end = sweep_up ? 0.0 : hpx - 1.0;
    double span_y = y_end - y_start;
    if (fabs(span_y) < 4.0) {
        y_start = hpx - 1.0;
        y_end = 0.0;
        span_y = y_end - y_start;
        sweep_up = true;
    }

    double wave_u = spark_ease_out(spark_clamp01(t / 0.68));
    double wave_fade = 1.0 - spark_clamp01((t - 0.52) / 0.30);
    double all_fade = 1.0 - spark_clamp01((t - 0.65) / 0.35);
    SparkRgb c_hot = spark_rgb(230, 252, 255);
    SparkRgb c_mid = spark_rgb(75, 225, 255);
    SparkRgb c_tail = spark_rgb(165, 130, 255);

    if (wave_fade > 0.02) {
        int wn = spark_count((int)cv->width / 2, in->intensity, 18, 44);
        double bow_dir = sweep_up ? -1.0 : 1.0;
        for (int i = 0; i < wn; i++) {
            double xf = (double)i / (double)(wn - 1);
            double r = spark_rand01(in->seed, (uint32_t)(i * 2 + 1));
            double px = xf * (wpx - 1.0);
            double bow = sin(xf * PIXY_PI) * 5.0 * bow_dir * (1.0 - wave_u * 0.55);
            double py = y_start + span_y * wave_u + bow + (r - 0.5) * 2.2;
            SparkRgb col = spark_rgb_lerp(c_mid, c_hot, 0.55 + 0.45 * sin(xf * PIXY_PI));
            spark_dot_glow(cv, px, py, col, spark_alpha(wave_fade * (0.65 + 0.35 * r)),
                           in->intensity);
        }
    }

    int dn = spark_count(88, in->intensity, 48, 128);
    for (int i = 0; i < dn; i++) {
        double rx = spark_rand01(in->seed, (uint32_t)(200 + i * 5 + 0));
        double ry = spark_rand01(in->seed, (uint32_t)(200 + i * 5 + 1));
        double rfreq = spark_rand01(in->seed, (uint32_t)(200 + i * 5 + 2));
        double rdx = spark_rand01(in->seed, (uint32_t)(200 + i * 5 + 3)) - 0.5;
        double rdy = spark_rand01(in->seed, (uint32_t)(200 + i * 5 + 4));
        double passed = wave_u - ry;
        if (passed < 0.0) continue;
        double age = spark_clamp01(passed / 0.58 + spark_clamp01((t - 0.58) / 0.42) * 0.85);
        if (age >= 1.0) continue;
        double life = (1.0 - age) * all_fade;
        double tw = 0.28 + 0.72 * fabs(sin(t * (18.0 + rfreq * 18.0) + ry * 31.0));
        double px = rx * (wpx - 2.0) + 1.0 + rdx * age * 6.0 * in->scale;
        double drift = (sweep_up ? 1.0 : -1.0) * (1.5 + rdy * 5.5) * age * in->scale;
        double py = y_start + span_y * ry + drift;
        SparkRgb col = age < 0.40 ? spark_rgb_lerp(c_hot, c_mid, age / 0.40)
                                  : spark_rgb_lerp(c_mid, c_tail, (age - 0.40) / 0.60);
        uint8_t a = spark_alpha(life * tw * 0.92);
        spark_dot_glow(cv, px, py, col, a, in->intensity);
        if (age < 0.24 && rfreq > 0.78) {
            uint8_t ga = spark_alpha(life * tw * 0.58);
            spark_dot(cv, px - 1.0, py, c_hot, ga);
            spark_dot(cv, px + 1.0, py, c_hot, ga);
            spark_dot(cv, px, py - 1.0, c_hot, ga);
            spark_dot(cv, px, py + 1.0, c_hot, ga);
        }
    }
}

/* trash-whoosh: vacuum spiral into bottom-right for /tmp trash, crimson crumble for hard delete. */
static void draw_trash_whoosh(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_in_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.42) / 0.58);
    double sx = (double)in->x0 * 2.0 + 1.0;
    double sy = (double)in->y0 * 4.0 + 2.0;

    if (in->status == 1) {
        SparkRgb c0 = spark_rgb(255, 110, 85);
        SparkRgb c1 = spark_rgb(255, 200, 95);
        int n = spark_count(28, in->intensity, 16, 48);
        for (int i = 0; i < n; i++) {
            double ang = spark_rand01(in->seed, (uint32_t)(i * 3 + 0)) * PIXY_PI * 2.0;
            double spd = (5.0 + spark_rand01(in->seed, (uint32_t)(i * 3 + 1)) * 16.0) * in->scale;
            double grav = (8.0 + spark_rand01(in->seed, (uint32_t)(i * 3 + 2)) * 10.0) * t * t;
            double px = sx + cos(ang) * spd * u;
            double py = sy + sin(ang) * spd * 0.65 * u + grav;
            SparkRgb col = spark_rgb_lerp(c1, c0, spark_clamp01(t * 1.4));
            spark_dot_glow(cv, px, py, col, spark_alpha(fade * 0.90), in->intensity);
        }
        return;
    }

    double tx = (double)cv->width * 2.0 - 3.0;
    double ty = (double)cv->height * 4.0 - 3.0;
    double mx = (sx + tx) * 0.5 + 8.0;
    double my = fmin(sy, ty) - 8.0;
    SparkRgb c0 = spark_rgb(80, 225, 240);
    SparkRgb c1 = spark_rgb(255, 205, 110);
    int n = spark_count(24, in->intensity, 14, 42);
    for (int i = 0; i < n; i++) {
        double lag = spark_rand01(in->seed, (uint32_t)(i * 3 + 0)) * 0.32;
        double p = spark_clamp01((u - lag) / (1.0 - lag));
        if (p <= 0.0 || p >= 1.0) continue;
        double inv = 1.0 - p;
        double jitter = (spark_rand01(in->seed, (uint32_t)(i * 3 + 1)) - 0.5) * 6.0 * inv;
        double px = inv * inv * sx + 2.0 * inv * p * mx + p * p * tx + jitter;
        double py = inv * inv * sy + 2.0 * inv * p * my + p * p * ty + jitter * 0.6;
        SparkRgb col = spark_rgb_lerp(c0, c1, p);
        spark_dot_glow(cv, px, py, col, spark_alpha(fade * (0.45 + 0.55 * sin(p * PIXY_PI))),
                       in->intensity);
    }
    if (t > 0.62) {
        double rt = (t - 0.62) / 0.38;
        spark_ring(cv, tx, ty, 1.5 + rt * 5.0, 1.0 + rt * 3.2, 16, c1,
                   spark_alpha((1.0 - rt) * 0.85));
    }
}

/* job-stash: luminous comet arc between cursor and top-right jobs corner on suspend/bg/fg. */
static void draw_job_stash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_in_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.48) / 0.52);
    bool to_fg = in->dir < 0;
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double jx = (double)cv->width * 2.0 - 4.0;
    double jy = 2.0;
    double x0 = to_fg ? jx : cx;
    double y0 = to_fg ? jy : cy;
    double x1 = to_fg ? cx : jx;
    double y1 = to_fg ? cy : jy;
    double mx = (x0 + x1) * 0.5 + (to_fg ? -8.0 : 8.0);
    double my = fmin(y0, y1) - 6.0;

    SparkRgb c0 = to_fg ? spark_rgb(95, 240, 175) : spark_rgb(255, 200, 90);
    SparkRgb c1 = spark_rgb(235, 250, 255);
    int steps = spark_count(18, in->intensity, 12, 30);
    for (int i = 0; i < steps; i++) {
        double frac = (double)i / (double)(steps - 1);
        double p = u - frac * 0.32;
        if (p < 0.0 || p > 1.0) continue;
        double inv = 1.0 - p;
        double px = inv * inv * x0 + 2.0 * inv * p * mx + p * p * x1;
        double py = inv * inv * y0 + 2.0 * inv * p * my + p * p * y1;
        SparkRgb col = spark_rgb_lerp(c0, c1, 1.0 - frac);
        spark_dot_glow(cv, px, py, col, spark_alpha(fade * (1.0 - frac * 0.85)), in->intensity);
    }
    if (t > 0.65) {
        double rt = (t - 0.65) / 0.35;
        spark_ring(cv, x1, y1, 1.5 + rt * 5.5, 1.0 + rt * 3.5, 18, c0,
                   spark_alpha((1.0 - rt) * 0.88));
    }
}

/* finder-lens: horizontal radar bracket sweep when Ctrl+R history finder opens or cancels. */
static void draw_finder_lens(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    bool open = in->status == 1;
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double reach = (open ? u : (1.0 - u)) * fmin((double)cv->width * 0.85, 36.0 * in->scale);
    SparkRgb c0 = open ? spark_rgb(80, 225, 255) : spark_rgb(150, 175, 210);
    SparkRgb c1 = spark_rgb(225, 250, 255);

    for (int side = -1; side <= 1; side += 2) {
        double bx = cx + (double)side * reach;
        spark_line(cv, bx, cy - 3.5, bx, cy + 3.5, c1, spark_alpha(fade * 0.90));
        spark_line(cv, bx, cy - 3.5, bx - (double)side * 2.5, cy - 3.5, c0,
                   spark_alpha(fade * 0.75));
        spark_line(cv, bx, cy + 3.5, bx - (double)side * 2.5, cy + 3.5, c0,
                   spark_alpha(fade * 0.75));
    }
}

/* menu-fan: crisp sparkle fan radiating beneath the cursor on completion menu open/cancel. */
static void draw_menu_fan(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.25) / 0.75);
    bool open = in->status == 1;
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    SparkRgb c0 = open ? spark_rgb(100, 235, 210) : spark_rgb(165, 185, 210);
    SparkRgb c1 = spark_rgb(230, 255, 245);
    int rays = spark_count(7, in->intensity, 5, 11);
    for (int i = 0; i < rays; i++) {
        double f = (double)i / (double)(rays - 1) - 0.5;
        double ang = PIXY_PI * 0.5 + f * 1.45;
        double dist = (open ? (1.2 + u * 6.8) : (6.5 * (1.0 - u))) * in->scale;
        double px = cx + cos(ang) * dist * 1.6;
        double py = cy + sin(ang) * fmin(3.5, dist * 0.55);
        SparkRgb col = spark_rgb_lerp(c0, c1, 1.0 - fabs(f) * 1.5);
        spark_dot_glow(cv, px, py, col, spark_alpha(fade * 0.90), in->intensity);
    }
}

/* scratch-portal: orbiting violet/cyan portal ring on scratch enter or implosion on kill. */
static void draw_scratch_portal(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.45) / 0.55);
    bool is_kill = in->status == 1;
    double cx = (double)cv->width;
    double cy = (double)cv->height * 2.0;
    double rx = (is_kill ? (1.0 - u) : (0.2 + u * 0.8)) * fmin((double)cv->width * 0.55, 24.0);
    double ry = rx * 0.58;
    SparkRgb c0 = is_kill ? spark_rgb(255, 95, 130) : spark_rgb(175, 125, 255);
    SparkRgb c1 = is_kill ? spark_rgb(255, 190, 120) : spark_rgb(80, 230, 255);

    spark_ring(cv, cx, cy, rx, ry, 28, c0, spark_alpha(fade * 0.85));
    int n = spark_count(18, in->intensity, 10, 28);
    for (int i = 0; i < n; i++) {
        double a = (double)i / (double)n * PIXY_PI * 2.0 + t * (is_kill ? -7.0 : 6.0);
        double px = cx + cos(a) * rx * (0.88 + 0.24 * sin(a * 3.0));
        double py = cy + sin(a) * ry * (0.88 + 0.24 * cos(a * 3.0));
        spark_dot_glow(cv, px, py, spark_rgb_lerp(c0, c1, (double)(i & 1)), spark_alpha(fade * 0.9),
                       in->intensity);
    }
}

/* mark-pin: crisp golden star-pin drop on mark set/keep, soft upward puff on unmark. */
static void draw_mark_pin(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    SparkRgb c0 = in->status == 2 ? spark_rgb(95, 235, 200) : spark_rgb(255, 210, 90);
    SparkRgb c1 = spark_rgb(255, 248, 215);

    if (in->status == 0) {
        int n = spark_count(10, in->intensity, 6, 16);
        for (int i = 0; i < n; i++) {
            double r = spark_rand01(in->seed, (uint32_t)(i * 2 + 1)) - 0.5;
            double px = cx + r * (2.0 + u * 10.0);
            double py = cy - u * (1.5 + fabs(r) * 4.0);
            spark_dot_glow(cv, px, py, spark_rgb(200, 175, 125), spark_alpha(fade * 0.8),
                           in->intensity);
        }
        return;
    }

    double arm = (1.5 + u * 6.5) * in->scale;
    spark_line(cv, cx - arm, cy, cx + arm, cy, c0, spark_alpha(fade * 0.92));
    spark_line(cv, cx, cy - fmin(3.5, arm * 0.6), cx, cy + fmin(3.5, arm * 0.6), c1,
               spark_alpha(fade * 0.92));
    spark_ring(cv, cx, cy, 1.0 + u * 4.5, 0.7 + u * 2.6, 16, c0, spark_alpha(fade * 0.78));
}

/* make-forge: bottom-border forge ignition on start, rising emerald sparks on pass, red on fail. */
static void draw_make_forge(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.45) / 0.55);
    double wpx = (double)cv->width * 2.0;
    double bot_y = (double)cv->height * 4.0 - 2.0;

    if (in->status == 2) {
        SparkRgb col = spark_rgb(255, 185, 75);
        int n = spark_count(16, in->intensity, 10, 26);
        for (int i = 0; i < n; i++) {
            double xf = spark_rand01(in->seed, (uint32_t)(i * 2 + 1));
            double px = wpx * (0.5 + (xf - 0.5) * u);
            spark_dot_glow(cv, px, bot_y - u * 4.0 * xf, col, spark_alpha(fade * 0.85),
                           in->intensity);
        }
        return;
    }

    bool ok = in->status == 1;
    SparkRgb c0 = ok ? spark_rgb(80, 235, 145) : spark_rgb(255, 85, 85);
    SparkRgb c1 = ok ? spark_rgb(245, 250, 140) : spark_rgb(255, 195, 95);
    int n = spark_count(36, in->intensity, 20, 64);
    for (int i = 0; i < n; i++) {
        double rx = spark_rand01(in->seed, (uint32_t)(i * 4 + 0));
        double rv = spark_rand01(in->seed, (uint32_t)(i * 4 + 1));
        double rs = spark_rand01(in->seed, (uint32_t)(i * 4 + 2)) - 0.5;
        double rf = spark_rand01(in->seed, (uint32_t)(i * 4 + 3));
        double px = rx * (wpx - 2.0) + 1.0 + rs * u * 10.0;
        double lift = (6.0 + rv * 22.0) * u * in->scale;
        double py = bot_y - lift;
        double tw = 0.4 + 0.6 * fabs(sin(t * (16.0 + rf * 16.0) + rx * 20.0));
        spark_dot_glow(cv, px, py, spark_rgb_lerp(c0, c1, 1.0 - t * 0.7),
                       spark_alpha(fade * tw * 0.92), in->intensity);
    }
}

/* nav-warp: horizontal hyperspace warp streaks across the pane when jumping via nav/trek. */
static void draw_nav_warp(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.38) / 0.62);
    double wpx = (double)cv->width * 2.0;
    double hpx = (double)cv->height * 4.0;
    SparkRgb c0 = spark_rgb(75, 225, 255);
    SparkRgb c1 = spark_rgb(230, 252, 255);
    int lines = spark_count(16, in->intensity, 10, 26);
    for (int i = 0; i < lines; i++) {
        double ry = spark_rand01(in->seed, (uint32_t)(i * 3 + 0));
        double delay = spark_rand01(in->seed, (uint32_t)(i * 3 + 1)) * 0.25;
        double len = (10.0 + spark_rand01(in->seed, (uint32_t)(i * 3 + 2)) * 18.0) * in->scale;
        double p = spark_clamp01((u - delay) / (1.0 - delay));
        if (p <= 0.0) continue;
        double py = 2.0 + ry * fmax(2.0, hpx - 4.0);
        double head = p * (wpx + len);
        double tail = head - len * (1.0 - p * 0.4);
        spark_line(cv, fmax(0.0, tail), py, fmin(wpx - 1.0, head), py, c0,
                   spark_alpha(fade * 0.72));
        if (head < wpx) {
            spark_dot_glow(cv, head, py, c1, spark_alpha(fade * 0.95), in->intensity);
        }
    }
}

/* ssh-tunnel: electric cyan/violet border chase + chevron shimmer on authenticated SSH launch. */
static void draw_ssh_tunnel(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.42) / 0.58);
    double wpx = (double)cv->width * 2.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    SparkRgb c0 = spark_rgb(80, 235, 255);
    SparkRgb c1 = spark_rgb(185, 130, 255);

    int chev = spark_count(7, in->intensity, 4, 10);
    for (int i = 0; i < chev; i++) {
        double f = (double)i / (double)chev;
        double px = fmod(u * wpx + f * wpx * 0.65, wpx);
        SparkRgb col = spark_rgb_lerp(c0, c1, f);
        uint8_t a = spark_alpha(fade * (0.55 + 0.45 * sin((f + t) * PIXY_PI)));
        spark_line(cv, px - 2.2, cy - 2.0, px, cy, col, a);
        spark_line(cv, px - 2.2, cy + 2.0, px, cy, col, a);
    }
}

/* rewrite-wink: playful twin-glint shimmer across the prompt when pre-cmd rewrites a command. */
static void draw_rewrite_wink(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.30) / 0.70);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    SparkRgb c0 = spark_rgb(255, 220, 105);
    SparkRgb c1 = spark_rgb(110, 240, 255);

    for (int k = 0; k < 2; k++) {
        double ox = (k == 0 ? -1.0 : 1.0) * (2.5 + u * 8.0) * in->scale;
        double gx = cx + ox;
        double arm = (1.5 + sin(t * PIXY_PI) * 3.0);
        SparkRgb col = k == 0 ? c0 : c1;
        spark_line(cv, gx - arm, cy, gx + arm, cy, col, spark_alpha(fade * 0.92));
        spark_line(cv, gx, cy - fmin(2.8, arm * 0.7), gx, cy + fmin(2.8, arm * 0.7), col,
                   spark_alpha(fade * 0.92));
    }
}

/* idle-drift: gentle slow-drifting ambient fireflies when a pane reaches idle timeout. */
static void draw_idle_drift(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double env = sin(t * PIXY_PI);
    double wpx = (double)cv->width * 2.0;
    double hpx = (double)cv->height * 4.0;
    if (wpx < 4.0 || hpx < 4.0) return;

    SparkRgb c0 = spark_rgb(130, 220, 255);
    SparkRgb c1 = spark_rgb(255, 225, 145);
    int n = spark_count(14, in->intensity, 8, 22);
    for (int i = 0; i < n; i++) {
        double rx = spark_rand01(in->seed, (uint32_t)(i * 4 + 0));
        double ry = spark_rand01(in->seed, (uint32_t)(i * 4 + 1));
        double ph = spark_rand01(in->seed, (uint32_t)(i * 4 + 2)) * PIXY_PI * 2.0;
        double sp = 0.6 + spark_rand01(in->seed, (uint32_t)(i * 4 + 3)) * 0.8;
        double px = 2.0 + rx * (wpx - 4.0) + sin(t * 4.0 * sp + ph) * 6.0;
        double py = 2.0 + ry * (hpx - 4.0) - t * 8.0 * sp;
        double tw = 0.30 + 0.70 * (0.5 + 0.5 * sin(t * 9.0 * sp + ph));
        SparkRgb col = spark_rgb_lerp(c0, c1, (double)(i & 1));
        spark_dot_glow(cv, px, py, col, spark_alpha(env * tw * 0.58), in->intensity);
    }
}

/* user-spark: radiant starburst triggered by shell `emit` or Lua `oslo.on.emit`. */
static void draw_user_spark(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    SparkRgb c0 = spark_rgb(85, 230, 255);
    SparkRgb c1 = spark_rgb(255, 215, 110);
    if (strstr(in->text, "red")) {
        c0 = spark_rgb(255, 95, 95);
        c1 = spark_rgb(255, 195, 120);
    } else if (strstr(in->text, "green")) {
        c0 = spark_rgb(85, 240, 150);
        c1 = spark_rgb(210, 255, 180);
    } else if (strstr(in->text, "violet") || strstr(in->text, "purple")) {
        c0 = spark_rgb(185, 130, 255);
        c1 = spark_rgb(255, 175, 245);
    } else if (strstr(in->text, "gold") || strstr(in->text, "yellow")) {
        c0 = spark_rgb(255, 210, 85);
        c1 = spark_rgb(255, 245, 200);
    }

    spark_ring(cv, cx, cy, 1.5 + u * 10.0 * in->scale, 1.0 + u * 6.0 * in->scale, 22, c0,
               spark_alpha(fade * 0.80));
    int n = spark_count(18, in->intensity, 12, 32);
    for (int i = 0; i < n; i++) {
        double a =
            (double)i / (double)n * PIXY_PI * 2.0 + spark_rand01(in->seed, (uint32_t)i) * 0.25;
        double d = (2.0 + u * 14.0) * in->scale;
        double px = cx + cos(a) * d;
        double py = cy + sin(a) * d * 0.58;
        spark_dot_glow(cv, px, py, spark_rgb_lerp(c0, c1, (double)(i & 1)),
                       spark_alpha(fade * 0.92), in->intensity);
    }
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
    case SPARK_TAB_SPARK:
        draw_tab_spark(cv, in, t);
        return true;
    case SPARK_SPLIT_ZIP:
        draw_split_zip(cv, in, t);
        return true;
    case SPARK_FOCUS_HOP:
        draw_focus_hop(cv, in, t);
        return true;
    case SPARK_FLOAT_POP:
        draw_float_pop(cv, in, t);
        return true;
    case SPARK_FLOAT_MATRIX:
        draw_float_matrix(cv, in, t);
        return true;
    case SPARK_SPLIT_MATRIX:
        draw_split_matrix(cv, in, t);
        return true;
    case SPARK_ZOOM_SHOCKWAVE:
        draw_zoom_shockwave(cv, in, t);
        return true;
    case SPARK_CHIP_SPARK:
        draw_chip_spark(cv, in, t);
        return true;
    case SPARK_BAR_CLICK:
        draw_bar_click(cv, in, t);
        return true;
    case SPARK_FOCUS_WAKE:
        draw_focus_wake(cv, in, t);
        return true;
    case SPARK_CLEAR_TRAIL:
        draw_clear_trail(cv, in, t);
        return true;
    case SPARK_TRASH_WHOOSH:
        draw_trash_whoosh(cv, in, t);
        return true;
    case SPARK_JOB_STASH:
        draw_job_stash(cv, in, t);
        return true;
    case SPARK_FINDER_LENS:
        draw_finder_lens(cv, in, t);
        return true;
    case SPARK_MENU_FAN:
        draw_menu_fan(cv, in, t);
        return true;
    case SPARK_SCRATCH_PORTAL:
        draw_scratch_portal(cv, in, t);
        return true;
    case SPARK_MARK_PIN:
        draw_mark_pin(cv, in, t);
        return true;
    case SPARK_MAKE_FORGE:
        draw_make_forge(cv, in, t);
        return true;
    case SPARK_NAV_WARP:
        draw_nav_warp(cv, in, t);
        return true;
    case SPARK_SSH_TUNNEL:
        draw_ssh_tunnel(cv, in, t);
        return true;
    case SPARK_REWRITE_WINK:
        draw_rewrite_wink(cv, in, t);
        return true;
    case SPARK_IDLE_DRIFT:
        draw_idle_drift(cv, in, t);
        return true;
    case SPARK_USER_SPARK:
        draw_user_spark(cv, in, t);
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
    (void)border_set;
    if (!cv || !cfg || !sp) return false;
    bool drew = false;
    int badge_x = (int)cv->width - 2;
    if (badge_x < 0) badge_x = 0;
    double bcx = (double)badge_x * 2.0 + 1.0;
    if (bcx < 4.0) bcx = 4.0;
    double bcy = 3.0;

    /* 1. Sync input broadcast pulsing twin wave arcs at top-right. */
    if (sp->sync_active && cfg->effects[SPARK_SYNC_BROADCAST]) {
        double pulse = 0.55 + 0.45 * sin((double)(now_ms - sp->sync_ms) * 0.0055);
        SparkRgb col = spark_rgb(255, 115, 75);
        spark_ring(cv, bcx, bcy, 1.4 + pulse * 1.4, 1.1 + pulse * 1.0, 12, col,
                   spark_alpha(0.62 + 0.35 * pulse));
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 2. OSC 44400/7501 pane status (`working` spins, `blocked` pulses, `done` glints). */
    if (sp->pane_status != 0 && cfg->effects[SPARK_PANE_STATUS]) {
        if (sp->pane_status == 2) {
            double pulse = 0.50 + 0.50 * sin((double)(now_ms - sp->status_ms) * 0.0058);
            SparkRgb col = spark_rgb(255, 185, 65);
            spark_ring(cv, bcx, bcy, 1.5 + pulse * 1.3, 1.2 + pulse * 1.0, 12, col,
                       spark_alpha(0.58 + 0.40 * pulse));
            spark_glyph(cv, badge_x, 0, "\xE2\x97\x86", col, spark_alpha(0.65 + 0.35 * pulse));
            if (needs_anim_out) *needs_anim_out = true;
        } else if (sp->pane_status == 3) {
            spark_glyph(cv, badge_x, 0, "\xE2\x9C\xA6", spark_rgb(75, 230, 160), 82);
        } else {
            draw_corner_spinner(cv, now_ms - sp->status_ms, spark_rgb(95, 215, 255),
                                spark_rgb(235, 252, 255), 0.0065, true);
            if (needs_anim_out) *needs_anim_out = true;
        }
        drew = true;
    }

    /* 2b. Live pane capture recording beacon (breathing crimson dot + halo). */
    if (sp->capture_active && cfg->effects[SPARK_CAPTURE_PULSE]) {
        double pulse = 0.50 + 0.50 * sin((double)(now_ms - sp->capture_ms) * 0.0050);
        SparkRgb col = spark_rgb(255, 78, 92);
        spark_ring(cv, bcx, bcy, 1.2 + pulse * 1.4, 1.0 + pulse * 1.1, 10, col,
                   spark_alpha(0.55 + 0.38 * pulse));
        spark_dot_glow(cv, bcx, bcy, col, spark_alpha(0.70 + 0.30 * pulse), 1.0);
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 3. Password input shield orbiting dots at top-right. */
    if (sp->password_active && cfg->effects[SPARK_PASSWORD_SHIELD]) {
        SparkRgb col = spark_rgb(175, 155, 255);
        spark_ring(cv, bcx, bcy, 2.0, 1.6, 12, col, 72);
        drew = true;
    }

    /* 4. Copy mode / selection mode corner marker. */
    if (sp->copy_active && cfg->effects[SPARK_COPY_MODE]) {
        SparkRgb fg = sp->copy_selecting ? spark_rgb(125, 245, 255) : spark_rgb(95, 210, 240);
        spark_glyph(cv, badge_x, 0, "\xE2\x97\x87", fg, sp->copy_selecting ? 84 : 68);
        drew = true;
    }

    /* 5. Scrollback search mode amber corner glint. */
    if (sp->search_active && cfg->effects[SPARK_SEARCH_MODE]) {
        spark_ring(cv, bcx, bcy, 1.8, 1.5, 10, spark_rgb(255, 205, 95), 76);
        drew = true;
    }

    /* 6. Vi modal editing corner indicator + pending operator cursor tint. */
    if (sp->vi_mode != 0 && cfg->effects[SPARK_VI_MODE]) {
        bool rep = sp->vi_mode == 2;
        SparkRgb fg = rep ? spark_rgb(255, 110, 120) : spark_rgb(255, 200, 95);
        spark_dot_glow(cv, bcx, 2.0, fg, rep ? 82 : 68, 1.0);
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

    /* 7. Zoomed pane subtle corner cross. */
    if (sp->zoom_active && cfg->effects[SPARK_ZOOM_BURST]) {
        SparkRgb col = spark_rgb(110, 225, 255);
        spark_line(cv, bcx - 2.0, bcy, bcx + 2.0, bcy, col, 64);
        spark_line(cv, bcx, bcy - 1.5, bcx, bcy + 1.5, col, 64);
        drew = true;
    }

    /* 8. Lua prompt language subtle corner pip. */
    if (sp->lang_lua && cfg->effects[SPARK_LANG_TOGGLE]) {
        spark_dot_glow(cv, bcx, 2.0, spark_rgb(175, 160, 255), 64, 1.0);
        drew = true;
    }

    /* 9. Scrollback offset top-center upward chevron dots. */
    if (sp->scrolled_active && cfg->effects[SPARK_SCROLL_EDGE]) {
        double mid_x = (double)cv->width;
        SparkRgb col = spark_rgb(130, 195, 255);
        spark_line(cv, mid_x - 3.0, 2.5, mid_x, 0.5, col, 76);
        spark_line(cv, mid_x + 3.0, 2.5, mid_x, 0.5, col, 76);
        drew = true;
    }

    /* 10. Observer sharing / live HTML server corner wave arc. */
    if ((sp->observers_count > 0 || sp->html_active) && cfg->effects[SPARK_SHARE_BADGE]) {
        SparkRgb fg = sp->observers_blocked ? spark_rgb(255, 195, 95) : spark_rgb(105, 235, 175);
        spark_arc(cv, bcx, bcy, 2.2, 1.8, -PIXY_PI * 0.75, PIXY_PI * 0.25, 8, fg, 68);
        drew = true;
    }

    /* 11. OSC 9;4 progress: spinning orbital for indeterminate, top-right bar for pct. */
    if (sp->progress_state != 0 && cfg->effects[SPARK_PROGRESS_BAR]) {
        SparkRgb col = spark_rgb(85, 225, 255);
        if (sp->progress_state == 2) col = spark_rgb(255, 90, 95);
        else if (sp->progress_state == 4) col = spark_rgb(255, 195, 85);
        if (sp->progress_state == 3) {
            draw_corner_spinner(cv, now_ms - sp->progress_ms, col, spark_rgb(235, 252, 255), 0.0068,
                                true);
            if (needs_anim_out) *needs_anim_out = true;
        } else {
            double bar_w = fmin(20.0, fmax(6.0, (double)cv->width * 0.4));
            double x1 = (double)cv->width * 2.0 - 2.0;
            double x0 = x1 - bar_w;
            if (x0 < 0.0) x0 = 0.0;
            double fill = x0 + (x1 - x0) * spark_clamp01((double)sp->progress_pct / 100.0);
            spark_line(cv, x0, 1.5, x1, 1.5, col, 26);
            spark_line(cv, x0, 1.5, fill, 1.5, col, 84);
            spark_dot_glow(cv, fill, 1.5, spark_rgb(235, 252, 255), 92, 1.0);
        }
        drew = true;
    }

    /* 12. Long-running waiting command: spinning Braille orbital in top-right (after 2.5s). */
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
            draw_corner_spinner(cv, elapsed - RUNNING_THRESHOLD_MS, spark_rgb(90, 215, 235),
                                spark_rgb(235, 252, 255), 0.0055, false);
            drew = true;
            if (needs_anim_out) *needs_anim_out = true;
        }
    }

    return drew;
}
