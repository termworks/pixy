/* Additional 26 spark effect renderers for editing, lifecycle, and pane events. */
#include "spark_internal.h"

#include <string.h>

/* fireflies: mirrored golden-lime bioluminescent specks bobbing above & below typed chars. */
static void draw_fireflies(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double bx = (double)in->x0 * 2.0 + 1.0;
    int count = spark_count(6, in->intensity, 3, 14);
    for (int i = 0; i < count; i++) {
        double phase = spark_rand01(in->seed, (uint32_t)i) * 6.283;
        double sx = (spark_rand01(in->seed, (uint32_t)(i + 30)) - 0.5) * 9.0 * in->scale;
        double sy = (2.2 + spark_rand01(in->seed, (uint32_t)(i + 60)) * 5.5) * in->scale;
        double px = bx + sx * spark_ease_out(t) + sin(t * 9.0 + phase) * 1.4;
        double off = 1.0 + sy * t + cos(t * 7.0 + phase) * 0.8;
        double pulse = 0.5 + 0.5 * sin(t * 18.0 + phase);
        SparkRgb c = spark_rgb_lerp(spark_rgb(185, 255, 95), spark_rgb(255, 245, 145), pulse);
        spark_dot_sym(cv, px, in->y0, off, c, spark_alpha((1.0 - t) * (0.45 + 0.55 * pulse)),
                      in->intensity);
    }
}

/* prism: mirrored rainbow chromatic dispersion fans splitting above & below the caret. */
static void draw_prism(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double bx = (double)in->x0 * 2.0 + 1.0;
    int rays = spark_count(7, in->intensity, 5, 14);
    double reach = (4.5 + spark_ease_out(t) * 6.0) * in->scale;
    double fade = 1.0 - t * t;
    for (int i = 0; i < rays; i++) {
        double u = rays > 1 ? (double)i / (double)(rays - 1) : 0.5;
        double ang = PIXY_PI * (0.15 + 0.7 * u);
        SparkRgb c = spark_hsv(u * 300.0 + t * 40.0, 0.9, 1.0);
        double r0 = reach * spark_clamp01(t * 1.1 - 0.15);
        double x0 = bx + cos(ang) * r0;
        double o0 = 1.0 + sin(ang) * r0 * 0.75;
        double x1 = bx + cos(ang) * reach;
        double o1 = 1.0 + sin(ang) * reach * 0.75;
        spark_line_sym(cv, x0, o0, x1, o1, in->y0, c, spark_alpha(fade));
    }
}

/* typewriter: bright mechanical strike flash and ink-mist halo around the typed char. */
static void draw_typewriter(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    char ch[8];
    double flash = 1.0 - spark_clamp01(t / 0.55);
    if (flash > 0.05 && spark_utf8_at(in->text, 0, ch) > 0) {
        spark_glyph_bg(cv, in->x0, in->y0, ch, spark_rgb(20, 22, 30),
                       spark_rgb_lerp(spark_rgb(255, 250, 225), spark_rgb(255, 195, 95), t),
                       spark_alpha(flash));
    }
    double bx = (double)in->x0 * 2.0 + 1.0;
    double by = (double)in->y0 * 4.0 + 1.5;
    double r = (1.5 + spark_ease_out(t) * 4.2) * in->scale;
    spark_ring(cv, bx, by, r, r * 0.85, spark_count(12, in->intensity, 8, 24),
               spark_rgb(235, 225, 200), spark_alpha((1.0 - t) * 0.7));
}

/* plasma: crackling violet-cyan electric plasma tendrils arcing from the caret. */
static void draw_plasma(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double bx = (double)in->x0 * 2.0 + 1.0;
    double by = (double)in->y0 * 4.0 + 1.5;
    int bolts = spark_count(4, in->intensity, 3, 9);
    double fade = 1.0 - t;
    for (int b = 0; b < bolts; b++) {
        double ang = spark_rand01(in->seed, (uint32_t)(b * 13)) * 2.0 * PIXY_PI;
        double len = (4.5 + spark_rand01(in->seed, (uint32_t)(b * 13 + 1)) * 5.0) * in->scale;
        double px = bx;
        double py = by;
        SparkRgb c = (b & 1) ? spark_rgb(195, 110, 255) : spark_rgb(80, 235, 255);
        for (int s = 1; s <= 4; s++) {
            double u = (double)s / 4.0 * spark_ease_out(t);
            double jitter =
                (spark_rand01(in->seed + (uint32_t)(t * 24.0), (uint32_t)(b * 7 + s)) - 0.5) * 2.6;
            double nx = bx + cos(ang) * len * u - sin(ang) * jitter;
            double ny = by + sin(ang) * len * u + cos(ang) * jitter;
            spark_line(cv, px, py, nx, ny, c, spark_alpha(fade));
            px = nx;
            py = ny;
        }
    }
}

/* afterimage: fading cyan-violet ghost cursor blocks trailing behind single-char moves. */
static void draw_afterimage(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double fade = 1.0 - t;
    SparkRgb c0 = spark_rgb(135, 235, 255);
    SparkRgb c1 = spark_rgb(155, 105, 255);
    spark_glyph(cv, in->x0, in->y0, "\xE2\x96\x92", spark_rgb_lerp(c0, c1, t),
                spark_alpha(fade * 0.9)); /* ▒ */
    int trail = spark_count(2, in->intensity, 1, 4);
    for (int i = 1; i <= trail; i++) {
        int gx = in->x0 - in->dir * i;
        double a = fade * (0.65 - (double)i * 0.14);
        if (a > 0.05) {
            spark_glyph(cv, gx, in->y0, "\xE2\x96\x91", c1, spark_alpha(a)); /* ░ */
        }
    }
}

/* lightning: jagged electric cyan-white bolt zapping from jump departure to arrival. */
static void draw_lightning(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double y0 = (double)in->y0 * 4.0 + 1.5;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y1 = (double)in->y1 * 4.0 + 1.5;
    double dx = x1 - x0;
    double dy = y1 - y0;
    double len = sqrt(dx * dx + dy * dy);
    if (len < 1.0) len = 1.0;
    double nx = -dy / len;
    double ny = dx / len;
    double fade = 1.0 - t * t;
    int segs = 10;
    uint32_t frame = (uint32_t)(t * 28.0);
    double px = x0;
    double py = y0;
    for (int i = 1; i <= segs; i++) {
        double u = (double)i / (double)segs;
        double jag = (i == segs) ? 0.0
                                 : (spark_rand01(in->seed + frame, (uint32_t)i) - 0.5) * 5.2 *
                                       in->scale * sin(u * PIXY_PI);
        double qx = x0 + dx * u + nx * jag;
        double qy = y0 + dy * u + ny * jag;
        SparkRgb core = spark_rgb_lerp(spark_rgb(235, 252, 255), spark_rgb(75, 195, 255), t);
        spark_line(cv, px, py, qx, qy, core, spark_alpha(fade));
        if (in->intensity >= 1.0 && (i & 1)) {
            spark_line(cv, px, py + 1.0, qx, qy + 1.0, spark_rgb(95, 140, 255),
                       spark_alpha(fade * 0.55));
        }
        px = qx;
        py = qy;
    }
    spark_ring(cv, x1, y1, (1.5 + t * 3.0) * in->scale, (1.5 + t * 2.2) * in->scale, 12,
               spark_rgb(200, 245, 255), spark_alpha(fade));
}

/* warp: hyperspace star streaks converging symmetrically into the jump destination. */
static void draw_warp(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double tx = (double)in->x1 * 2.0 + 1.0;
    int streaks = spark_count(7, in->intensity, 4, 14);
    double u = spark_ease_out(t);
    double fade = 1.0 - t * 0.85;
    for (int i = 0; i < streaks; i++) {
        double ang = (PIXY_PI * ((double)i + 0.5)) / (double)streaks;
        double r_far = (10.0 + spark_rand01(in->seed, (uint32_t)(i + 50)) * 5.5) * in->scale;
        double r0 = r_far * (1.0 - u);
        double r1 = r_far * spark_clamp01(1.0 - u + 0.28);
        SparkRgb c =
            spark_rgb_lerp(spark_rgb(100, 175, 255), spark_rgb(255, 255, 255), 1.0 - u * 0.4);
        spark_line_sym(cv, tx + cos(ang) * r0, sin(ang) * r0 * 0.65, tx + cos(ang) * r1,
                       sin(ang) * r1 * 0.65, in->y1, c, spark_alpha(fade));
    }
}

/* laser: crimson-magenta beam firing across the jump span with an impact burst. */
static void draw_laser(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double x0 = (double)in->x0 * 2.0 + 1.0;
    double y0 = (double)in->y0 * 4.0 + 1.5;
    double x1 = (double)in->x1 * 2.0 + 1.0;
    double y1 = (double)in->y1 * 4.0 + 1.5;
    double fade = 1.0 - t;
    SparkRgb hot = spark_rgb(255, 225, 240);
    SparkRgb beam = spark_rgb(255, 55, 135);
    spark_line(cv, x0, y0, x1, y1, hot, spark_alpha(fade));
    spark_line(cv, x0, y0 - 1.0, x1, y1 - 1.0, beam, spark_alpha(fade * 0.65));
    spark_line(cv, x0, y0 + 1.0, x1, y1 + 1.0, beam, spark_alpha(fade * 0.65));
    int sparks = spark_count(8, in->intensity, 4, 18);
    for (int i = 0; i < sparks; i++) {
        double a = (2.0 * PIXY_PI * (double)i) / (double)sparks + 0.3;
        double r = spark_ease_out(t) * 5.0 * in->scale;
        spark_dot_glow(cv, x1 + cos(a) * r, y1 + sin(a) * r * 0.8, spark_rgb_lerp(hot, beam, t),
                       spark_alpha(fade), in->intensity);
    }
}

/* matrix-rain: mirrored emerald rain columns converging from above & below onto text. */
static void draw_matrix_rain(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    static const char GLYPHS[] = "0123456789ABCDEF$#@%*+";
    int n = (int)spark_utf8_len(in->text);
    if (n <= 0) n = spark_iabs(in->x1 - in->x0);
    if (n < 3) n = 6;
    if (n > 48) n = 48;
    int drops = (int)round(3.0 * in->scale);
    if (drops < 2) drops = 2;
    if (drops > 5) drops = 5;
    for (int i = 0; i < n; i++) {
        double stagger = spark_rand01(in->seed, (uint32_t)i) * 0.3;
        double lt = spark_clamp01((t - stagger) / 0.7);
        if (lt <= 0.0 || lt >= 1.0) continue;
        int dist = drops - (int)round(lt * (double)drops);
        int x = in->x0 + i;
        for (int k = 0; k < 3; k++) {
            int row_off = dist + k;
            if (row_off > drops) continue;
            uint32_t idx = (uint32_t)(t * 32.0) + (uint32_t)(i * 7 + k * 3);
            char g[2] = {GLYPHS[idx % (sizeof(GLYPHS) - 1)], '\0'};
            SparkRgb c = (k == 0) ? spark_rgb(215, 255, 225) : spark_rgb(40, 225, 95);
            double a = (1.0 - lt * 0.7) * (1.0 - (double)k * 0.25);
            spark_glyph(cv, x, in->y0 - row_off, g, c, spark_alpha(a));
            if (row_off > 0) spark_glyph(cv, x, in->y0 + row_off, g, c, spark_alpha(a));
        }
    }
}

/* neon-sweep: blazing synthwave cyan/magenta light bar sweeping across completed text. */
static void draw_neon_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int n = (int)spark_utf8_len(in->text);
    if (n <= 0) n = spark_iabs(in->x1 - in->x0);
    if (n < 2) n = 6;
    if (n > 48) n = 48;
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    double bar = spark_ease_in_out(t) * (double)n;
    double fade = 1.0 - t * 0.7;
    double bx = ((double)lo + bar) * 2.0 + 1.0;
    double by = (double)in->y0 * 4.0 + 1.5;
    double half_h = 4.5 * in->scale;
    spark_line(cv, bx, by - half_h, bx, by + half_h, spark_rgb(255, 240, 255), spark_alpha(fade));
    spark_line(cv, bx - 1.5, by - half_h * 0.8, bx - 1.5, by + half_h * 0.8,
               spark_rgb(255, 70, 210), spark_alpha(fade * 0.85));
    spark_line(cv, bx + 1.5, by - half_h * 0.8, bx + 1.5, by + half_h * 0.8,
               spark_rgb(55, 235, 255), spark_alpha(fade * 0.85));
    for (int i = 0; i < n; i++) {
        double dist = fabs((double)i - bar);
        if (dist < 3.5) {
            char ch[8];
            if (spark_utf8_at(in->text, (size_t)i, ch) > 0) {
                SparkRgb c = spark_rgb_lerp(spark_rgb(255, 95, 220), spark_rgb(75, 240, 255),
                                            (double)i / (double)n);
                spark_glyph(cv, lo + i, in->y0, ch, c, spark_alpha((1.0 - dist / 3.5) * fade));
            }
        }
    }
}

/* implode: radial cyan-indigo particles collapsing into a bright flash on backspace. */
static void draw_implode(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    int count = spark_count(14, in->intensity, 8, 30);
    if (t < 0.72) {
        double u = spark_ease_out(t / 0.72);
        for (int i = 0; i < count; i++) {
            double a = (2.0 * PIXY_PI * (double)i) / (double)count +
                       spark_rand01(in->seed, (uint32_t)i) * 0.3;
            double r = (8.0 * (1.0 - u) + 0.5) * in->scale;
            SparkRgb c = spark_rgb_lerp(spark_rgb(90, 140, 255), spark_rgb(230, 250, 255), u);
            spark_dot_glow(cv, cx + cos(a) * r, cy + sin(a) * r * 0.8, c,
                           spark_alpha(0.35 + 0.65 * u), in->intensity);
        }
    } else {
        double ft = (t - 0.72) / 0.28;
        spark_glyph(cv, in->x0, in->y0, "\xE2\x9C\xA6", spark_rgb(245, 252, 255),
                    spark_alpha(1.0 - ft)); /* ✦ */
    }
}

/* vaporize: mirrored misty smoke tendrils dissipating symmetrically above & below. */
static void draw_vaporize(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    int puffs = spark_count(8, in->intensity, 4, 18);
    double fade = 1.0 - t;
    for (int i = 0; i < puffs; i++) {
        double phase = spark_rand01(in->seed, (uint32_t)i) * 6.283;
        double rise = (2.5 + spark_rand01(in->seed, (uint32_t)(i + 20)) * 5.5) * in->scale;
        double px = cx + sin(t * 7.0 + phase) * (1.5 + t * 2.5) * in->scale;
        SparkRgb c = spark_rgb_lerp(spark_rgb(210, 220, 235), spark_rgb(115, 130, 155), t);
        spark_dot_sym(cv, px, in->y0, 1.0 + rise * spark_ease_out(t), c, spark_alpha(fade * 0.8),
                      1.0);
    }
}

/* supernova: blinding flash + expanding fiery shock rings & debris on forward delete. */
static void draw_supernova(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double u = spark_ease_out(t);
    double fade = 1.0 - t * t;
    if (t < 0.28) {
        spark_glyph(cv, in->x0, in->y0, "\xE2\x9C\xB9", spark_rgb(255, 255, 235), 100); /* ✹ */
    }
    double r1 = (1.5 + u * 10.5) * in->scale;
    double r2 = (1.0 + u * 6.5) * in->scale;
    spark_ring(cv, cx, cy, r1, r1 * 0.7, spark_count(28, in->intensity, 18, 48),
               spark_rgb_lerp(spark_rgb(255, 235, 120), spark_rgb(255, 70, 145), u),
               spark_alpha(fade));
    spark_ring(cv, cx, cy, r2, r2 * 0.7, spark_count(18, in->intensity, 12, 34),
               spark_rgb_lerp(spark_rgb(255, 255, 240), spark_rgb(255, 145, 55), u),
               spark_alpha(fade * 0.85));
    int sparks = spark_count(12, in->intensity, 6, 24);
    for (int i = 0; i < sparks; i++) {
        double a = (2.0 * PIXY_PI * (double)i) / (double)sparks;
        double d = r1 * (0.7 + spark_rand01(in->seed, (uint32_t)i) * 0.45);
        spark_dot_glow(cv, cx + cos(a) * d, cy + sin(a) * d * 0.7, spark_rgb(255, 200, 110),
                       spark_alpha(fade), in->intensity);
    }
}

/* glitch: chromatic RGB scanline tear and corrupted block glyphs on forward delete. */
static void draw_glitch(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    static const char *const BLOCKS[4] = {"\xE2\x96\x93", "\xE2\x96\x92", "\xE2\x96\x84",
                                          "\xE2\x96\x80"};
    double fade = 1.0 - t;
    uint32_t step = (uint32_t)(t * 36.0);
    int spread = (int)ceil((1.5 + t * 4.0) * in->scale);
    for (int row = -1; row <= 1; row++) {
        int shift =
            (int)((spark_rand01(in->seed + step, (uint32_t)(row + 5)) - 0.5) * 2.0 * spread);
        const char *g = BLOCKS[(step + (uint32_t)(row + 2)) & 3u];
        spark_glyph(cv, in->x0 + shift - 1, in->y0 + row, g, spark_rgb(255, 55, 95),
                    spark_alpha(fade * 0.9));
        spark_glyph(cv, in->x0 + shift + 1, in->y0 + row, g, spark_rgb(55, 240, 255),
                    spark_alpha(fade * 0.9));
    }
}

/* blackhole: golden accretion disk pulling the entire cut span into a dark core. */
static void draw_blackhole(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + 5;
    double cx = (double)lo * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double fade = 1.0 - spark_clamp01((t - 0.72) / 0.28);
    double disk = (3.8 * (1.0 - t * 0.55) + 0.8) * in->scale;
    spark_ring(cv, cx, cy, disk * 1.4, disk * 0.55, 22, spark_rgb(255, 175, 55), spark_alpha(fade));
    spark_ring(cv, cx, cy, disk * 0.75, disk * 0.35, 14, spark_rgb(255, 235, 175),
               spark_alpha(fade));
    int count = spark_count(hi - lo + 4, in->intensity, 6, 36);
    for (int i = 0; i < count; i++) {
        double r0 = (2.0 + (double)i * 1.1) * in->scale;
        double r = r0 * (1.0 - spark_ease_out(t));
        double ang = t * 11.0 + (double)i * 0.65;
        SparkRgb c = spark_rgb_lerp(spark_rgb(255, 120, 45), spark_rgb(255, 240, 180), t);
        spark_dot_glow(cv, cx + cos(ang) * r * 1.3, cy + sin(ang) * r * 0.6, c,
                       spark_alpha(1.0 - t * 0.8), in->intensity);
    }
}

/* materialize: twin cyan holographic beams converging from above & below onto pasted text. */
static void draw_materialize(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int lo = in->x0 < in->x1 ? in->x0 : in->x1;
    int hi = in->x0 < in->x1 ? in->x1 : in->x0;
    if (hi <= lo) hi = lo + (int)spark_utf8_len(in->text);
    if (hi <= lo) hi = lo + 5;
    if (hi - lo > 48) hi = lo + 48;
    double scan_off = (1.0 - spark_ease_out(t)) * 5.0 * in->scale;
    double fade = 1.0 - t * 0.8;
    SparkRgb holo = spark_rgb(70, 245, 255);
    spark_line_sym(cv, (double)lo * 2.0, scan_off, (double)hi * 2.0, scan_off, in->y0,
                   spark_rgb(225, 255, 255), spark_alpha(fade));
    for (int x = lo; x < hi; x++) {
        double px = (double)x * 2.0 + 1.0;
        spark_line_sym(cv, px, 0.0, px, scan_off, in->y0, holo, spark_alpha(fade * 0.55));
        if (t > 0.35 && t < 0.85) {
            char ch[8];
            if (spark_utf8_at(in->text, (size_t)(x - lo), ch) > 0) {
                spark_glyph(cv, x, in->y0, ch, holo, spark_alpha((1.0 - t) * 1.4));
            }
        }
    }
}

/* fireworks: twin aerial sparkler bursts exploding symmetrically above & below on space. */
static void draw_fireworks(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double bx = (double)in->x0 * 2.0 + 1.0;
    int rays = spark_count(10, in->intensity, 6, 20);
    double u = spark_ease_out(t);
    double fade = 1.0 - t * t;
    double base_hue = (double)(in->seed % 360u);
    double burst_off = 3.5 * in->scale;
    for (int i = 0; i < rays; i++) {
        double a =
            (2.0 * PIXY_PI * (double)i) / (double)rays + spark_rand01(in->seed, (uint32_t)i) * 0.25;
        double spd = (3.5 + spark_rand01(in->seed, (uint32_t)(i + 30)) * 3.0) * in->scale;
        double px = bx + cos(a) * spd * u;
        double off = fabs(burst_off + sin(a) * spd * u * 0.7);
        SparkRgb c = spark_hsv(base_hue + (double)(i % 3) * 45.0, 0.9, 1.0);
        spark_dot_sym(cv, px, in->y0, off, c, spark_alpha(fade), in->intensity);
        if (t > 0.1) {
            double tu = spark_ease_out(t - 0.08);
            double poff = fabs(burst_off + sin(a) * spd * tu * 0.7);
            spark_dot_sym(cv, bx + cos(a) * spd * tu, in->y0, poff, c, spark_alpha(fade * 0.55),
                          1.0);
        }
    }
}

/* timewarp: concentric chrono-blue clockwork rings & spinning hands in history dir. */
static void draw_timewarp(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x1 * 2.0 + 1.0;
    double cy = (double)in->y1 * 4.0 + 1.5;
    double fade = 1.0 - t * 0.85;
    double r = (3.5 + spark_ease_out(t) * 5.0) * in->scale;
    SparkRgb chrono = spark_rgb(95, 195, 255);
    SparkRgb gold = spark_rgb(255, 225, 120);
    spark_ring(cv, cx, cy, r, r * 0.75, 24, chrono, spark_alpha(fade));
    spark_ring(cv, cx, cy, r * 0.55, r * 0.42, 16, spark_rgb(180, 230, 255),
               spark_alpha(fade * 0.75));
    double a1 = (double)in->dir * t * 9.0;
    double a2 = (double)in->dir * t * 3.5;
    spark_line(cv, cx, cy, cx + cos(a1) * r * 0.85, cy + sin(a1) * r * 0.65, gold,
               spark_alpha(fade));
    spark_line(cv, cx, cy, cx + cos(a2) * r * 0.5, cy + sin(a2) * r * 0.38,
               spark_rgb(255, 250, 230), spark_alpha(fade));
}

/* orbit: dual glowing orbs spiraling in a figure-eight exchange on transpose. */
static void draw_orbit(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double mx = (double)in->x0 * 2.0 + 2.0;
    double my = (double)in->y0 * 4.0 + 1.5;
    double fade = 1.0 - t * 0.75;
    double rx = 3.6 * in->scale;
    double ry = 3.2 * in->scale;
    SparkRgb c1 = spark_rgb(255, 125, 215);
    SparkRgb c2 = spark_rgb(95, 245, 195);
    int tail = spark_count(7, in->intensity, 4, 14);
    for (int k = 0; k < tail; k++) {
        double u = spark_clamp01(t - (double)k * 0.045);
        double ang = u * PIXY_PI * 2.0;
        double a = fade * (1.0 - (double)k / (double)tail);
        spark_dot_glow(cv, mx + cos(ang) * rx, my + sin(ang * 2.0) * ry * 0.5, c1, spark_alpha(a),
                       in->intensity);
        spark_dot_glow(cv, mx - cos(ang) * rx, my - sin(ang * 2.0) * ry * 0.5, c2, spark_alpha(a),
                       in->intensity);
    }
}

/* launch-flare: mirrored ignition plumes bursting above & below when pressing Enter. */
static void draw_launch_flare(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double u = spark_ease_out(t);
    double fade = 1.0 - t * t;
    int jets = spark_count(10, in->intensity, 6, 20);
    for (int i = 0; i < jets; i++) {
        double spread = (spark_rand01(in->seed, (uint32_t)i) - 0.5) * 14.0 * in->scale;
        double lift = (3.0 + spark_rand01(in->seed, (uint32_t)(i + 40)) * 5.5) * in->scale;
        double px = cx + spread * u;
        SparkRgb c = spark_rgb_lerp(spark_rgb(255, 240, 155), spark_rgb(80, 235, 255),
                                    spark_rand01(in->seed, (uint32_t)(i + 80)));
        spark_dot_sym(cv, px, in->y0, 1.0 + lift * u, c, spark_alpha(fade), in->intensity);
    }
    double wings = (4.0 + u * 12.0) * in->scale;
    spark_line_sym(cv, cx - wings, 0.0, cx + wings, 0.0, in->y0, spark_rgb(255, 210, 95),
                   spark_alpha(fade * 0.75));
}

/* shockwave: horizontal energy pulse sweeping outward across the command line on Enter. */
static void draw_shockwave(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double span = (double)(in->word_len > 6 ? in->word_len : 14) * 2.0 * in->scale;
    double u = spark_ease_out(t);
    double fade = 1.0 - t;
    double reach = u * span;
    SparkRgb c = spark_rgb_lerp(spark_rgb(230, 250, 255), spark_rgb(90, 185, 255), u);
    spark_arc(cv, cx - reach, cy, 2.2 * in->scale, 3.8 * in->scale, PIXY_PI * 0.65, PIXY_PI * 1.35,
              12, c, spark_alpha(fade));
    spark_arc(cv, cx + reach, cy, 2.2 * in->scale, 3.8 * in->scale, -PIXY_PI * 0.35, PIXY_PI * 0.35,
              12, c, spark_alpha(fade));
}

/* abort-crackle: crimson-orange static sparks and X-crackles bursting on Ctrl+C. */
static void draw_abort_crackle(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double u = spark_ease_out(t);
    double fade = 1.0 - t;
    double arm = (3.5 + u * 5.0) * in->scale;
    SparkRgb red = spark_rgb(255, 65, 85);
    SparkRgb orange = spark_rgb(255, 165, 55);
    spark_line(cv, cx - arm, cy - arm * 0.75, cx + arm, cy + arm * 0.75, red, spark_alpha(fade));
    spark_line(cv, cx - arm, cy + arm * 0.75, cx + arm, cy - arm * 0.75, orange, spark_alpha(fade));
    int sparks = spark_count(10, in->intensity, 6, 22);
    for (int i = 0; i < sparks; i++) {
        double a = spark_rand01(in->seed, (uint32_t)i) * 2.0 * PIXY_PI;
        double d = (2.5 + u * 8.5) * in->scale;
        spark_dot_glow(cv, cx + cos(a) * d, cy + sin(a) * d * 0.75, (i & 1) ? red : orange,
                       spark_alpha(fade), in->intensity);
    }
}

/* wipe-wave: twin cyan-white aurora curtains sweeping symmetrically from center to top & bottom. */
static void draw_wipe_wave(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double mid_y = (double)in->pane_h * 2.0;
    double w = (double)in->pane_w * 2.0;
    double span = spark_ease_out(t) * mid_y;
    double fade = 1.0 - t * 0.85;
    int step = w > 120.0 ? 4 : 2;
    for (int px = 0; px < (int)w; px += step) {
        double wave = sin((double)px * 0.12 + t * 12.0) * 1.8 * in->scale;
        SparkRgb c = spark_rgb_lerp(spark_rgb(80, 240, 255), spark_rgb(175, 255, 230),
                                    0.5 + 0.5 * sin((double)px * 0.08));
        spark_dot(cv, (double)px, mid_y - span - wave, c, spark_alpha(fade));
        spark_dot(cv, (double)px, mid_y + span + wave, c, spark_alpha(fade));
        spark_dot(cv, (double)px, mid_y - span - wave + 2.0, spark_rgb(60, 175, 235),
                  spark_alpha(fade * 0.55));
        spark_dot(cv, (double)px, mid_y + span + wave - 2.0, spark_rgb(60, 175, 235),
                  spark_alpha(fade * 0.55));
    }
}

/* exit-burst: emerald/gold burst on exit 0, crimson pulse ring on non-zero exit. */
static void draw_exit_burst(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 1.5;
    double u = spark_ease_out(t);
    double fade = 1.0 - t * t;
    if (in->status == 0) {
        SparkRgb ok1 = spark_rgb(85, 250, 155);
        SparkRgb ok2 = spark_rgb(255, 230, 115);
        double r = (1.8 + u * 8.0) * in->scale;
        spark_ring(cv, cx, cy, r, r * 0.65, spark_count(22, in->intensity, 14, 40), ok1,
                   spark_alpha(fade * 0.9));
        int pts = spark_count(10, in->intensity, 6, 22);
        for (int i = 0; i < pts; i++) {
            double a = (2.0 * PIXY_PI * (double)i) / (double)pts + u * 0.6;
            spark_dot_glow(cv, cx + cos(a) * r * 1.15, cy + sin(a) * r * 0.72, ok2,
                           spark_alpha(fade), in->intensity);
        }
    } else {
        SparkRgb err = spark_rgb(255, 65, 95);
        double r = (2.0 + u * 9.5) * in->scale;
        spark_ring(cv, cx, cy, r, r * 0.65, 24, err, spark_alpha(fade));
        spark_ring(cv, cx, cy, r * 0.6, r * 0.4, 16, spark_rgb(255, 165, 90),
                   spark_alpha(fade * 0.8));
    }
}

/* error-glitch: brief red CRT glitch bars near the prompt on non-zero exit status. */
static void draw_error_glitch(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    if (in->status == 0) return;
    double fade = 1.0 - t;
    uint32_t frame = (uint32_t)(t * 30.0);
    int bars = spark_count(4, in->intensity, 2, 8);
    SparkRgb red = spark_rgb(255, 55, 90);
    SparkRgb rose = spark_rgb(255, 145, 165);
    for (int b = 0; b < bars; b++) {
        double off_x = (spark_rand01(in->seed + frame, (uint32_t)b) - 0.25) * 18.0 * in->scale;
        double off_y = (double)(b - bars / 2) * 2.5;
        double len = (6.0 + spark_rand01(in->seed, (uint32_t)(b + 20)) * 12.0) * in->scale;
        double x0 = (double)in->x0 * 2.0 + off_x;
        double y = (double)in->y0 * 4.0 + 1.5 + off_y;
        spark_line(cv, x0, y, x0 + len, y, (b & 1) ? red : rose, spark_alpha(fade * 0.85));
    }
}

/* focus-frame: glowing corner brackets & sweeping border pulse on focused pane switch. */
static void draw_focus_frame(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    int h = (int)in->pane_h;
    if (w < 4 || h < 3) return;
    double u = spark_ease_out(t);
    double fade = 1.0 - t * t;
    SparkRgb glow = spark_rgb_lerp(spark_rgb(130, 245, 255), spark_rgb(95, 160, 255), t);
    uint8_t a = spark_alpha(fade);

    /* Crisp corner glyphs. */
    spark_glyph(cv, 0, 0, "\xE2\x95\xAD", glow, a);         /* ╭ */
    spark_glyph(cv, w - 1, 0, "\xE2\x95\xAE", glow, a);     /* ╮ */
    spark_glyph(cv, 0, h - 1, "\xE2\x95\xB0", glow, a);     /* ╰ */
    spark_glyph(cv, w - 1, h - 1, "\xE2\x95\xAF", glow, a); /* ╯ */

    /* Expanding corner brackets along top/bottom and left/right edges. */
    int reach_x = (int)round((2.0 + u * 8.0 * in->scale));
    int reach_y = (int)round((1.0 + u * 4.0 * in->scale));
    if (reach_x > w / 2 - 1) reach_x = w / 2 - 1;
    if (reach_y > h / 2 - 1) reach_y = h / 2 - 1;
    for (int i = 1; i <= reach_x; i++) {
        double edge_a = fade * (1.0 - (double)i / (double)(reach_x + 2));
        uint8_t ea = spark_alpha(edge_a);
        spark_glyph(cv, i, 0, "\xE2\x94\x80", glow, ea);             /* ─ */
        spark_glyph(cv, w - 1 - i, 0, "\xE2\x94\x80", glow, ea);     /* ─ */
        spark_glyph(cv, i, h - 1, "\xE2\x94\x80", glow, ea);         /* ─ */
        spark_glyph(cv, w - 1 - i, h - 1, "\xE2\x94\x80", glow, ea); /* ─ */
    }
    for (int j = 1; j <= reach_y; j++) {
        double edge_a = fade * (1.0 - (double)j / (double)(reach_y + 2));
        uint8_t ea = spark_alpha(edge_a);
        spark_glyph(cv, 0, j, "\xE2\x94\x82", glow, ea);             /* │ */
        spark_glyph(cv, w - 1, j, "\xE2\x94\x82", glow, ea);         /* │ */
        spark_glyph(cv, 0, h - 1 - j, "\xE2\x94\x82", glow, ea);     /* │ */
        spark_glyph(cv, w - 1, h - 1 - j, "\xE2\x94\x82", glow, ea); /* │ */
    }
}

bool spark_draw_extra(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    switch (in->effect) {
    case SPARK_FIREFLIES:
        draw_fireflies(cv, in, t);
        return true;
    case SPARK_PRISM:
        draw_prism(cv, in, t);
        return true;
    case SPARK_TYPEWRITER:
        draw_typewriter(cv, in, t);
        return true;
    case SPARK_PLASMA:
        draw_plasma(cv, in, t);
        return true;
    case SPARK_AFTERIMAGE:
        draw_afterimage(cv, in, t);
        return true;
    case SPARK_LIGHTNING:
        draw_lightning(cv, in, t);
        return true;
    case SPARK_WARP:
        draw_warp(cv, in, t);
        return true;
    case SPARK_LASER:
        draw_laser(cv, in, t);
        return true;
    case SPARK_MATRIX_RAIN:
        draw_matrix_rain(cv, in, t);
        return true;
    case SPARK_NEON_SWEEP:
        draw_neon_sweep(cv, in, t);
        return true;
    case SPARK_IMPLODE:
        draw_implode(cv, in, t);
        return true;
    case SPARK_VAPORIZE:
        draw_vaporize(cv, in, t);
        return true;
    case SPARK_SUPERNOVA:
        draw_supernova(cv, in, t);
        return true;
    case SPARK_GLITCH:
        draw_glitch(cv, in, t);
        return true;
    case SPARK_BLACKHOLE:
        draw_blackhole(cv, in, t);
        return true;
    case SPARK_MATERIALIZE:
        draw_materialize(cv, in, t);
        return true;
    case SPARK_FIREWORKS:
        draw_fireworks(cv, in, t);
        return true;
    case SPARK_TIMEWARP:
        draw_timewarp(cv, in, t);
        return true;
    case SPARK_ORBIT:
        draw_orbit(cv, in, t);
        return true;
    case SPARK_LAUNCH_FLARE:
        draw_launch_flare(cv, in, t);
        return true;
    case SPARK_SHOCKWAVE:
        draw_shockwave(cv, in, t);
        return true;
    case SPARK_ABORT_CRACKLE:
        draw_abort_crackle(cv, in, t);
        return true;
    case SPARK_WIPE_WAVE:
        draw_wipe_wave(cv, in, t);
        return true;
    case SPARK_EXIT_BURST:
        draw_exit_burst(cv, in, t);
        return true;
    case SPARK_ERROR_GLITCH:
        draw_error_glitch(cv, in, t);
        return true;
    case SPARK_FOCUS_FRAME:
        draw_focus_frame(cv, in, t);
        return true;
    default:
        return false;
    }
}
