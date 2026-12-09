/* Trek file-explorer spark effects and modal danger HUD. */
#include "spark_internal.h"

#include <string.h>

static SparkRgb trek_media_color(const char *kind) {
    if (!kind || !kind[0]) return spark_rgb(115, 200, 255);
    if (strcmp(kind, "video") == 0) return spark_rgb(210, 125, 255);
    if (strcmp(kind, "pdf") == 0) return spark_rgb(255, 190, 90);
    if (strcmp(kind, "image") == 0) return spark_rgb(90, 225, 240);
    if (strcmp(kind, "audio") == 0) return spark_rgb(95, 235, 155);
    if (strcmp(kind, "archive") == 0) return spark_rgb(255, 145, 90);
    if (strcmp(kind, "dir") == 0) return spark_rgb(130, 185, 255);
    return spark_rgb(115, 205, 255);
}

static void draw_trek_glide(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    SparkRgb col = in->status ? spark_rgb(140, 195, 255) : spark_rgb(120, 225, 215);
    int col_x = in->x0 > 0 ? in->x0 : 4;
    double px = (double)col_x * 2.0 + 0.5;
    double sy = (double)in->y1 * 4.0 + 2.0;
    double ey = (double)in->y0 * 4.0 + 2.0;
    double cur = sy + (ey - sy) * e;
    double tail = sy + (ey - sy) * spark_clamp01(e - 0.35);
    spark_line(cv, px, tail, px, cur, col, spark_alpha(0.75 * fade * in->intensity));
    spark_dot_glow(cv, px, cur, spark_rgb(240, 248, 255), spark_alpha(0.85 * fade), in->intensity);
    if (t < 0.65) {
        spark_tint(cv, col_x, in->y0, false, col, true, spark_rgb(45, 78, 105),
                   spark_alpha(0.32 * (1.0 - t / 0.65)));
    }
}

static void draw_trek_warp(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    bool inward = in->dir >= 0;
    SparkRgb col = inward ? spark_rgb(110, 225, 255) : spark_rgb(255, 195, 110);
    double cx = (double)(in->x0 > 4 ? in->x0 : 5) * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double span = (double)(cv->width > 12 ? cv->width - 6 : 8) * 1.4;
    double dist = inward ? (2.0 + span * e) : (span * (1.0 - e) + 2.0);
    int rays = spark_count(5, in->intensity, 3, 8);
    for (int i = 0; i < rays; i++) {
        double off = ((double)i - (double)(rays - 1) * 0.5) * 2.2;
        double x = cx + dist * (inward ? 1.0 : 0.65);
        double x_tail = x - (inward ? 5.0 : -5.0) * (1.0 - t * 0.4);
        spark_line(cv, x_tail, cy + off, x, cy + off * 0.6, col, spark_alpha(0.72 * fade));
    }
    int hx = (int)((double)cv->width * e);
    for (int dx = -2; dx <= 2; dx++) {
        int gx = hx + dx;
        if (gx >= 4 && gx < (int)cv->width) {
            spark_tint(cv, gx, 0, true, col, false, col, spark_alpha(0.65 * fade));
        }
    }
}

static void draw_trek_fold(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    bool open = in->dir >= 0;
    SparkRgb col = open ? spark_rgb(120, 235, 185) : spark_rgb(235, 180, 115);
    double cx = (double)(in->x0 > 0 ? in->x0 : 5) * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    if (in->wrapped) {
        int rows = (int)cv->height;
        double sweep = (double)rows * (1.0 - e);
        for (int i = 0; i < 6; i++) {
            double ry = sweep + (double)i * 1.4;
            if (ry >= 1.0 && ry < (double)rows) {
                spark_line(cv, 8.0, ry * 4.0 + 2.0, 20.0 * in->scale, ry * 4.0 + 2.0, col,
                           spark_alpha(0.58 * fade));
            }
        }
        return;
    }
    double r = open ? (1.0 + 10.0 * e * in->scale) : (10.0 * (1.0 - e) * in->scale + 1.0);
    spark_arc(cv, cx, cy, r, r * 0.42, -0.85, 0.85, 14, col, spark_alpha(0.82 * fade));
    if (open) {
        spark_dot_glow(cv, cx + r, cy, spark_rgb(230, 255, 240), spark_alpha(0.85 * fade),
                       in->intensity);
    }
}

static void draw_trek_tab(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    SparkRgb col = spark_rgb(135, 205, 255);
    SparkRgb hi = spark_rgb(245, 250, 255);
    double sy = (double)in->y1 * 4.0 + 2.0;
    double ey = (double)in->y0 * 4.0 + 2.0;
    double cur = sy + (ey - sy) * e;
    double tail = sy + (ey - sy) * spark_clamp01(e - 0.42);
    spark_line(cv, 2.0, tail, 2.0, cur, col, spark_alpha(0.85 * fade));
    spark_line(cv, 4.0, tail, 4.0, cur, col, spark_alpha(0.60 * fade));
    spark_dot_glow(cv, 3.0, cur, hi, spark_alpha(0.92 * fade), in->intensity);
    if (e > 0.55) {
        double p = (e - 0.55) / 0.45;
        spark_ring(cv, 3.0, ey, 2.0 + 3.5 * p, 2.0 + 3.5 * p, 12, col,
                   spark_alpha(0.70 * (1.0 - p)));
    }
}

static void draw_trek_preview(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    bool open = in->dir >= 0;
    SparkRgb col = trek_media_color(in->text);
    int rx = (int)cv->width - 1;
    if (rx < 0) rx = 0;
    double px = (double)rx * 2.0 + 0.5;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double max_h = (double)cv->height * 2.0;
    double half = open ? (2.0 + max_h * e) : (max_h * (1.0 - e) + 1.0);
    spark_line(cv, px, cy - half, px, cy + half, col, spark_alpha(0.85 * fade));
    spark_line(cv, px - 2.0, cy - half * 0.65, px - 2.0, cy + half * 0.65, col,
               spark_alpha(0.45 * fade));
    if (open) {
        double reach = 8.0 * (1.0 - e) * in->scale;
        spark_line(cv, px - 2.0 - reach, cy, px, cy, spark_rgb(245, 250, 255),
                   spark_alpha(0.88 * fade));
        spark_dot_glow(cv, px, cy, spark_rgb(255, 255, 255), spark_alpha(0.95 * fade),
                       in->intensity);
    }
}

static void draw_trek_create(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    SparkRgb col = in->status ? spark_rgb(105, 235, 190) : spark_rgb(95, 240, 145);
    SparkRgb bg = spark_rgb(20, 68, 42);
    double cx = (double)(in->x0 > 0 ? in->x0 : 6) * 2.0 + 2.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    int n = spark_count(12, in->intensity, 6, 20);
    for (int i = 0; i < n; i++) {
        double ang = (2.0 * PIXY_PI * (double)i) / (double)n + spark_rand01(in->seed, (uint32_t)i);
        double spd = (4.5 + 8.5 * spark_rand01(in->seed, (uint32_t)(i + 31))) * in->scale;
        double px = cx + cos(ang) * spd * e;
        double py = cy + sin(ang) * spd * 0.45 * e;
        spark_dot_glow(cv, px, py, col, spark_alpha(0.88 * fade), in->intensity);
    }
    int max_x = (int)cv->width - 1;
    for (int x = 4; x < max_x && x < 4 + (int)((double)(max_x - 4) * e); x++) {
        spark_tint(cv, x, in->y0, false, col, true, bg, spark_alpha(0.42 * fade));
    }
}

static void draw_trek_rename(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_in_out(t);
    double fade = 1.0 - t;
    SparkRgb col = spark_rgb(130, 215, 255);
    int start_x = 4;
    int end_x = (int)cv->width - 2;
    if (end_x <= start_x) return;
    int head = start_x + (int)((double)(end_x - start_x) * e);
    for (int dx = -4; dx <= 1; dx++) {
        int x = head + dx;
        if (x < start_x || x > end_x) continue;
        double w = 1.0 - fabs((double)dx) / 5.0;
        spark_tint(cv, x, in->y0, true, col, true, spark_rgb(28, 56, 78),
                   spark_alpha(0.68 * w * fade));
    }
    double px = (double)head * 2.0 + 1.0;
    double py = (double)in->y0 * 4.0 + 2.0;
    spark_dot_glow(cv, px, py - 2.0, col, spark_alpha(0.80 * fade), in->intensity);
    spark_dot_glow(cv, px, py + 2.0, col, spark_alpha(0.80 * fade), in->intensity);
}

static void draw_trek_yank(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    SparkRgb col = spark_rgb(115, 235, 255);
    int end_x = (int)cv->width - 2;
    for (int x = 4; x < end_x; x++) {
        spark_tint(cv, x, in->y0, true, col, true, spark_rgb(24, 62, 78), spark_alpha(0.45 * fade));
    }
    double cy = (double)in->y0 * 4.0 + 2.0;
    double left = 10.0 + (double)(end_x - 6) * e;
    spark_dot_glow(cv, left, cy - 1.5, spark_rgb(240, 252, 255), spark_alpha(0.90 * fade),
                   in->intensity);
    spark_dot_glow(cv, left - 4.0, cy + 1.5, col, spark_alpha(0.75 * fade), in->intensity);
}

static void draw_trek_delete(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    SparkRgb hot = in->status ? spark_rgb(255, 165, 70) : spark_rgb(255, 92, 96);
    SparkRgb ash = spark_rgb(165, 72, 82);
    double cy = (double)in->y0 * 4.0 + 2.0;
    int span = (int)cv->width - 6;
    if (span < 6) span = 6;
    int n = spark_count(22, in->intensity, 10, 36);
    for (int i = 0; i < n; i++) {
        double rx = spark_rand01(in->seed, (uint32_t)(i * 3 + 1));
        double vx = (spark_rand01(in->seed, (uint32_t)(i * 3 + 2)) - 0.5) * 14.0 * in->scale;
        double vy = (spark_rand01(in->seed, (uint32_t)(i * 3 + 3)) - 0.65) * 12.0 * in->scale;
        double px = (4.0 + rx * (double)span) * 2.0 + vx * e;
        double py = cy + vy * e + 3.5 * t * t;
        SparkRgb c = spark_rgb_lerp(hot, ash, t);
        spark_dot(cv, px, py, c, spark_alpha(0.90 * fade));
    }
    if (t < 0.45) {
        for (int x = 4; x < 4 + span && x < (int)cv->width; x++) {
            spark_tint(cv, x, in->y0, true, hot, true, spark_rgb(82, 22, 26),
                       spark_alpha(0.52 * (1.0 - t / 0.45)));
        }
    }
}

static void draw_trek_git(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    double cx = (double)(in->x0 > 4 ? in->x0 : 8) * 2.0 + 2.0;
    double cy = (double)in->y0 * 4.0 + 2.0;

    if (in->status == 2) {
        /* Commit succeeded: celebratory emerald-gold burst. */
        SparkRgb c0 = spark_rgb(95, 245, 160);
        SparkRgb c1 = spark_rgb(255, 220, 110);
        int n = spark_count(20, in->intensity, 10, 32);
        for (int i = 0; i < n; i++) {
            double ang = (2.0 * PIXY_PI * (double)i) / (double)n;
            double spd = (6.0 + 12.0 * spark_rand01(in->seed, (uint32_t)i)) * in->scale;
            double px = cx + cos(ang) * spd * e;
            double py = cy + sin(ang) * spd * 0.55 * e;
            SparkRgb c = (i & 1) ? c1 : c0;
            spark_dot_glow(cv, px, py, c, spark_alpha(0.92 * fade), in->intensity);
        }
        spark_ring(cv, cx, cy, 3.0 + 14.0 * e, 1.5 + 6.5 * e, 20, c0, spark_alpha(0.68 * fade));
        return;
    }

    if (in->status == 3) {
        /* Commit failed: quick crimson jitter shimmer on row. */
        SparkRgb err = spark_rgb(255, 95, 95);
        int shift = (int)round(sin(t * 28.0) * 2.0);
        for (int x = 4; x < (int)cv->width - 2; x++) {
            int tx = x + shift;
            if (tx >= 4 && tx < (int)cv->width - 1) {
                spark_tint(cv, tx, in->y0, true, err, true, spark_rgb(84, 24, 28),
                           spark_alpha(0.55 * fade));
            }
        }
        return;
    }

    /* Stage (1) lifts upward in green; unstage (0) drops downward in amber. */
    bool staged = (in->status == 1);
    SparkRgb col = staged ? spark_rgb(95, 240, 155) : spark_rgb(255, 190, 95);
    int n = spark_count(10, in->intensity, 5, 18);
    for (int i = 0; i < n; i++) {
        double off_x = spark_rand01(in->seed, (uint32_t)(i + 7)) * (double)(cv->width - 8) * 1.4;
        double dy = (staged ? -1.0 : 1.0) * (3.0 + 7.5 * e) * in->scale;
        spark_dot_glow(cv, 10.0 + off_x, cy + dy, col, spark_alpha(0.85 * fade), in->intensity);
    }
    spark_tint(cv, 4, in->y0, true, col, false, col, spark_alpha(0.75 * fade));
}

static void draw_trek_scan(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    (void)in;
    double e = spark_ease_in_out(t);
    double fade = 1.0 - t * 0.85;
    SparkRgb col = spark_rgb(115, 215, 255);
    int y = 1 + (int)((double)(cv->height > 2 ? cv->height - 2 : 1) * e);
    if (y >= (int)cv->height) y = (int)cv->height - 1;
    double py = (double)y * 4.0 + 1.0;
    spark_line(cv, 8.0, py, (double)(cv->width - 1) * 2.0, py, col, spark_alpha(0.65 * fade));
    for (int x = 4; x < (int)cv->width - 1; x++) {
        spark_tint(cv, x, y, false, col, true, spark_rgb(26, 54, 74), spark_alpha(0.28 * fade));
    }
}

static void draw_trek_bounce(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t;
    SparkRgb col = spark_rgb(255, 195, 115);
    int edge_y = in->dir <= 0 ? 1 : (int)cv->height - 1;
    if (edge_y < 0) edge_y = 0;
    double wave = sin(t * PIXY_PI * 2.0) * 2.0 * fade;
    double py = (double)edge_y * 4.0 + 2.0 + (in->dir <= 0 ? fabs(wave) : -fabs(wave));
    double cx = (double)cv->width;
    double half = (6.0 + 14.0 * spark_ease_out(t)) * in->scale;
    spark_line(cv, cx - half, py, cx + half, py, col, spark_alpha(0.80 * fade));
}

static void draw_trek_mode(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double e = spark_ease_out(t);
    double fade = 1.0 - t;
    if (in->status == 3) {
        /* Error pulse on bottom row / header corners. */
        SparkRgb err = spark_rgb(255, 92, 96);
        int y = (int)cv->height - 1;
        if (y < 0) y = 0;
        for (int x = 4; x < (int)cv->width - 1; x++) {
            spark_tint(cv, x, y, true, err, true, spark_rgb(86, 22, 26), spark_alpha(0.55 * fade));
        }
        return;
    }
    if (in->status == 2) {
        /* Launch flare when opening a file in $EDITOR. */
        SparkRgb col = spark_rgb(130, 225, 255);
        double cx = (double)(in->x0 > 4 ? in->x0 : 8) * 2.0;
        double cy = (double)in->y0 * 4.0 + 2.0;
        spark_ring(cv, cx, cy, 2.0 + 12.0 * e, 1.5 + 5.0 * e, 16, col, spark_alpha(0.80 * fade));
        return;
    }
    /* Tree/Explore or Hidden toggle: header sweep shimmer. */
    SparkRgb col = in->status == 1 ? spark_rgb(195, 155, 255) : spark_rgb(115, 225, 210);
    int head = 4 + (int)((double)(cv->width > 6 ? cv->width - 5 : 2) * e);
    for (int dx = -3; dx <= 1; dx++) {
        int x = head + dx;
        if (x >= 4 && x < (int)cv->width) {
            spark_tint(cv, x, 0, true, col, true, spark_rgb(38, 48, 72), spark_alpha(0.65 * fade));
        }
    }
}

bool spark_draw_trek(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    switch (in->effect) {
    case SPARK_TREK_GLIDE:
        draw_trek_glide(cv, in, t);
        return true;
    case SPARK_TREK_WARP:
        draw_trek_warp(cv, in, t);
        return true;
    case SPARK_TREK_FOLD:
        draw_trek_fold(cv, in, t);
        return true;
    case SPARK_TREK_TAB:
        draw_trek_tab(cv, in, t);
        return true;
    case SPARK_TREK_PREVIEW:
        draw_trek_preview(cv, in, t);
        return true;
    case SPARK_TREK_CREATE:
        draw_trek_create(cv, in, t);
        return true;
    case SPARK_TREK_RENAME:
        draw_trek_rename(cv, in, t);
        return true;
    case SPARK_TREK_YANK:
        draw_trek_yank(cv, in, t);
        return true;
    case SPARK_TREK_DELETE:
        draw_trek_delete(cv, in, t);
        return true;
    case SPARK_TREK_GIT:
        draw_trek_git(cv, in, t);
        return true;
    case SPARK_TREK_SCAN:
        draw_trek_scan(cv, in, t);
        return true;
    case SPARK_TREK_BOUNCE:
        draw_trek_bounce(cv, in, t);
        return true;
    case SPARK_TREK_MODE:
        draw_trek_mode(cv, in, t);
        return true;
    default:
        return false;
    }
}

bool spark_pane_has_trek(const PixySparkConfig *cfg, const SparkSemanticPane *sp) {
    if (!cfg || !sp) return false;
    return sp->trek_danger_active && cfg->effects[SPARK_TREK_DANGER];
}

bool spark_draw_pane_trek(PixySparkCanvas *cv, const PixySparkConfig *cfg,
                          const SparkSemanticPane *sp, int64_t now_ms, bool *needs_anim_out) {
    if (!spark_pane_has_trek(cfg, sp)) return false;
    double phase = (double)(now_ms - sp->trek_danger_ms) * 0.0055;
    double pulse = 0.55 + 0.45 * sin(phase);
    SparkRgb fg = strcmp(sp->trek_danger_kind, "discard") == 0 ? spark_rgb(255, 160, 72)
                                                               : spark_rgb(255, 88, 92);
    uint8_t a = spark_alpha(0.55 + 0.38 * pulse);
    int w = (int)cv->width;
    int h = (int)cv->height;
    if (w < 4 || h < 3) return false;

    /* Corner caution beacons on trek's own pane perimeter. */
    spark_glyph(cv, 0, 0, "\xE2\x97\x86", fg, a);
    spark_glyph(cv, w - 1, 0, "\xE2\x97\x86", fg, a);
    spark_glyph(cv, 0, h - 1, "\xE2\x97\x86", fg, a);
    spark_glyph(cv, w - 1, h - 1, "\xE2\x97\x86", fg, a);

    double span = (double)(w > 12 ? 8 : w / 2) * (0.7 + 0.3 * pulse);
    double mid_x = (double)w;
    spark_line(cv, mid_x - span, 1.0, mid_x + span, 1.0, fg, spark_alpha(0.48 + 0.30 * pulse));
    spark_line(cv, mid_x - span, (double)(h - 1) * 4.0 + 2.0, mid_x + span,
               (double)(h - 1) * 4.0 + 2.0, fg, spark_alpha(0.48 + 0.30 * pulse));
    if (needs_anim_out) *needs_anim_out = true;
    return true;
}
