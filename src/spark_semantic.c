/* Semantic command and environment visual feedback overlays (in-place tint + real border only). */
#include "spark_internal.h"

#include <string.h>

/* unknown-flash: double-pulse crimson tint + symmetric ±1-row sparks on unknown command. */
static void draw_unknown_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;

    double pulse = fabs(sin(t * PIXY_PI * 2.0)) * (1.0 - t * 0.45);
    if (t < 0.12) pulse = fmax(pulse, 0.92);
    uint8_t a = spark_alpha(pulse * 0.92);
    SparkRgb fg = spark_rgb(255, 110, 120);
    SparkRgb bg = spark_rgb(135, 22, 34);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }

    if (t < 0.72) {
        double u = spark_ease_out(t / 0.72);
        double spread = (1.2 + u * 4.5) * in->scale;
        double off = fmin(4.5, 0.8 + u * 3.0);
        SparkRgb sp = spark_rgb(255, 75, 88);
        uint8_t sa = spark_alpha((1.0 - u) * 0.85);
        spark_dot_sym(cv, (double)in->x0 * 2.0 - spread, in->y0, off, sp, sa, in->intensity);
        spark_dot_sym(cv, (double)(in->x0 + len) * 2.0 + spread, in->y0, off, sp, sa,
                      in->intensity);
    }
}

/* valid-ping: subtle emerald or violet tint sweep across a recognized command word. */
static void draw_valid_ping(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;
    bool special = strcmp(in->alt, "macro") == 0 || strcmp(in->alt, "alias") == 0;
    SparkRgb fg = special ? spark_rgb(215, 165, 255) : spark_rgb(95, 235, 175);
    SparkRgb bg = special ? spark_rgb(52, 28, 78) : spark_rgb(18, 62, 46);
    uint8_t a = spark_alpha(sin(t * PIXY_PI) * 0.65);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
}

/* macro-peek: brief violet tint + symmetric ±1-row glimmers on alias/macro word. */
static void draw_macro_peek(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    if (in->alt[0] == '\0') return;
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;
    SparkRgb fg = spark_rgb(215, 170, 255);
    SparkRgb bg = spark_rgb(48, 28, 74);
    uint8_t a = spark_alpha(sin(t * PIXY_PI) * 0.72);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
    double u = spark_ease_out(t);
    double off = fmin(3.8, 0.8 + u * 2.2);
    uint8_t sa = spark_alpha((1.0 - t) * 0.82);
    spark_dot_sym(cv, (double)in->x0 * 2.0 - u * 2.5 * in->scale, in->y0, off, fg, sa,
                  in->intensity);
    spark_dot_sym(cv, (double)(in->x0 + len) * 2.0 + u * 2.5 * in->scale, in->y0, off, fg, sa,
                  in->intensity);
}

/* missing-path: amber-red pulse + symmetric ±1-row sparks on bad file argument. */
static void draw_missing_path(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;
    double pulse = fabs(sin(t * PIXY_PI * 2.0)) * (1.0 - t * 0.4);
    uint8_t a = spark_alpha(pulse * 0.88);
    SparkRgb fg = spark_rgb(255, 165, 95);
    SparkRgb bg = spark_rgb(104, 42, 18);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
    if (t < 0.7) {
        double u = spark_ease_out(t / 0.7);
        double spread = (1.0 + u * 3.8) * in->scale;
        double off = fmin(4.2, 0.7 + u * 2.6);
        uint8_t sa = spark_alpha((1.0 - u) * 0.8);
        spark_dot_sym(cv, (double)in->x0 * 2.0 - spread, in->y0, off, fg, sa, in->intensity);
        spark_dot_sym(cv, (double)(in->x0 + len) * 2.0 + spread, in->y0, off, fg, sa,
                      in->intensity);
    }
}

/* clobber-warn: amber-gold pulse + symmetric ±1-row sparks on `> existing_file`. */
static void draw_clobber_warn(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;
    double pulse = fabs(sin(t * PIXY_PI * 2.0)) * (1.0 - t * 0.4);
    uint8_t a = spark_alpha(pulse * 0.9);
    SparkRgb fg = spark_rgb(255, 195, 75);
    SparkRgb bg = spark_rgb(92, 54, 12);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
    if (t < 0.7) {
        double u = spark_ease_out(t / 0.7);
        double spread = (1.0 + u * 3.8) * in->scale;
        double off = fmin(4.2, 0.7 + u * 2.6);
        uint8_t sa = spark_alpha((1.0 - u) * 0.8);
        spark_dot_sym(cv, (double)in->x0 * 2.0 - spread, in->y0, off, fg, sa, in->intensity);
        spark_dot_sym(cv, (double)(in->x0 + len) * 2.0 + spread, in->y0, off, fg, sa,
                      in->intensity);
    }
}

/* long-done: radial sparkle burst at cursor when a >=5s command finishes. */
static void draw_long_done(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool ok = in->status == 0;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    SparkRgb col = ok ? spark_rgb(65, 225, 155) : spark_rgb(255, 85, 95);
    SparkRgb hot = ok ? spark_rgb(220, 255, 235) : spark_rgb(255, 210, 145);
    double cx = in->unfocused ? ((double)cv->width * 2.0 - 5.0) : ((double)in->x0 * 2.0 + 1.0);
    double cy = in->unfocused ? 3.5 : ((double)in->y0 * 4.0 + 2.0);
    double pulse = in->unfocused ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 4.0))) : fade;
    double rx = (1.6 + u * 7.5) * in->scale;
    double ry = fmin(4.2, 1.0 + u * 3.2);
    spark_ring(cv, cx, cy, rx, ry, 20, col, spark_alpha(pulse * 0.82));
    int n = spark_count(12, in->intensity, 8, 20);
    for (int i = 0; i < n; i++) {
        double ang = (double)i / (double)n * PIXY_PI * 2.0 + t * 1.4;
        double d = (2.0 + u * 9.5) * in->scale;
        spark_dot_glow(cv, cx + cos(ang) * d, cy + sin(ang) * fmin(4.4, d * 0.45),
                       (i & 1) ? hot : col, spark_alpha(pulse * 0.90), in->intensity);
    }
}

/* direnv-pulse: horizontal sparkle sweep across the prompt row on direnv transitions. */
static void draw_direnv_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    bool loaded = strcmp(in->text, "loaded") == 0;
    bool failed = strcmp(in->text, "failed") == 0 || strcmp(in->text, "denied") == 0;
    SparkRgb col = loaded ? spark_rgb(75, 230, 165)
                          : (failed ? spark_rgb(255, 85, 95) : spark_rgb(245, 180, 65));
    SparkRgb hot = spark_rgb(235, 255, 245);
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double wpx = (double)cv->width * 2.0;
    double head = u * wpx;
    int n = spark_count(16, in->intensity, 10, 28);
    for (int i = 0; i < n; i++) {
        double frac = (double)i / (double)(n - 1);
        double px = head - frac * 18.0 * in->scale;
        if (px < 0.0 || px >= wpx) continue;
        double off = 0.8 + sin(frac * PIXY_PI) * 2.2;
        spark_dot_sym(cv, px, in->y0, off, spark_rgb_lerp(hot, col, frac),
                      spark_alpha(fade * (1.0 - frac * 0.75) * 0.88), in->intensity);
    }
}

/* exit-cue: brief horizontal glitch sparks at cursor for notable non-zero exits. */
static void draw_exit_cue(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    SparkRgb col;
    switch (in->status) {
    case 126:
    case 130:
        col = spark_rgb(255, 195, 105);
        break;
    case 127:
        col = spark_rgb(255, 125, 115);
        break;
    case 137:
    case 139:
        col = spark_rgb(255, 75, 88);
        break;
    case 141:
        col = spark_rgb(155, 200, 255);
        break;
    default:
        return;
    }
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.45) / 0.55);
    double cx = (double)in->x0 * 2.0 + 1.0;
    double cy = (double)in->y0 * 4.0 + 2.0;
    double span = (3.5 + u * 8.5) * in->scale;
    spark_line(cv, cx - span, cy - 1.5, cx + span, cy - 1.5, col, spark_alpha(fade * 0.85));
    spark_line(cv, cx - span * 0.7, cy + 1.5, cx + span * 0.7, cy + 1.5, col,
               spark_alpha(fade * 0.70));
}

bool spark_draw_semantic(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    switch (in->effect) {
    case SPARK_UNKNOWN_FLASH:
        draw_unknown_flash(cv, in, t);
        return true;
    case SPARK_VALID_PING:
        draw_valid_ping(cv, in, t);
        return true;
    case SPARK_MACRO_PEEK:
        draw_macro_peek(cv, in, t);
        return true;
    case SPARK_MISSING_PATH:
        draw_missing_path(cv, in, t);
        return true;
    case SPARK_CLOBBER_WARN:
        draw_clobber_warn(cv, in, t);
        return true;
    case SPARK_LONG_DONE:
        draw_long_done(cv, in, t);
        return true;
    case SPARK_DIRENV_PULSE:
        draw_direnv_pulse(cv, in, t);
        return true;
    case SPARK_EXIT_CUE:
        draw_exit_cue(cv, in, t);
        return true;
    default:
        return false;
    }
}

bool spark_pane_has_semantic(const PixySparkConfig *cfg, const SparkSemanticPane *sp) {
    if (!cfg || !sp || !sp->pane[0]) return false;
    if (sp->danger_active && cfg->effects[SPARK_DANGER_PULSE]) return true;
    if (sp->elevated_active && cfg->effects[SPARK_SUDO_AURA]) return true;
    if (sp->branch_active && cfg->effects[SPARK_BRANCH_GUARD]) return true;
    if (sp->unclosed_active && cfg->effects[SPARK_UNCLOSED_MARK]) return true;
    if (sp->secret_active && cfg->effects[SPARK_SECRET_SHIELD]) return true;
    if (sp->env_active && cfg->effects[SPARK_CONTEXT_FRAME] &&
        (sp->env_root || sp->env_prod || sp->env_ssh))
        return true;
    if ((sp->jobs_running > 0 || sp->jobs_stopped > 0) && cfg->effects[SPARK_JOBS_BADGE])
        return true;
    return spark_pane_has_mux(cfg, sp);
}

bool spark_draw_pane_semantic(PixySparkCanvas *cv, const PixySparkConfig *cfg,
                              const SparkSemanticPane *sp, int64_t now_ms, bool *needs_anim_out,
                              uint32_t *sleep_ms_out) {
    if (!cv || !cfg || !sp) return false;
    bool drew = false;
    bool border_set = false;

    /* 1. Highest priority: destructive command hazard pulse (in-place tint + flanking sparks). */
    if (sp->danger_active && cfg->effects[SPARK_DANGER_PULSE]) {
        double phase = (double)(now_ms - sp->danger_ms) * 0.0065;
        double pulse = 0.55 + 0.45 * sin(phase);
        bool critical = strcmp(sp->danger_sev, "critical") == 0;
        SparkRgb fg = critical ? spark_rgb(255, 90, 85) : spark_rgb(255, 165, 70);
        SparkRgb bg = critical ? spark_rgb(125, 18, 24) : spark_rgb(96, 42, 12);
        uint8_t ta = spark_alpha(0.45 + 0.45 * pulse);
        int len = sp->danger_len > 0 ? sp->danger_len : 4;
        if (len > 48) len = 48;
        for (int i = 0; i < len; i++) {
            spark_tint(cv, sp->danger_x0 + i, sp->danger_y0, true, fg, true, bg, ta);
        }
        double off = 1.0 + 1.6 * pulse;
        spark_dot_sym(cv, (double)sp->danger_x0 * 2.0 - 1.5, sp->danger_y0, off, fg,
                      spark_alpha(0.55 + 0.40 * pulse), 1.0);
        spark_dot_sym(cv, (double)(sp->danger_x0 + len) * 2.0 + 1.5, sp->danger_y0, off, fg,
                      spark_alpha(0.55 + 0.40 * pulse), 1.0);
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 2. Elevated execution aura (`sudo`, `doas`, `su`, `pkexec`, `run0`): outer ring allowed. */
    if (sp->elevated_active && cfg->effects[SPARK_SUDO_AURA]) {
        double phase = (double)(now_ms - sp->elev_ms) * 0.0038;
        double breath = 0.55 + 0.45 * sin(phase);
        SparkRgb fg = spark_rgb(255, 115, 95);
        SparkRgb bg = spark_rgb(108, 22, 28);
        int len = sp->elev_len > 0 ? sp->elev_len : 4;
        if (len > 24) len = 24;
        for (int i = 0; i < len; i++) {
            spark_tint(cv, sp->elev_x0 + i, sp->elev_y0, true, fg, true, bg,
                       spark_alpha(0.42 + 0.30 * breath));
        }
        if (!border_set) {
            spark_border(cv, spark_rgb(255, 92, 84), spark_alpha(0.55 + 0.32 * breath));
            border_set = true;
        }
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    int badge_x = (int)cv->width - 2;
    if (badge_x < 0) badge_x = 0;

    /* 3. Protected git branch guard (`main`, `master`, detached `HEAD`). */
    if (sp->branch_active && cfg->effects[SPARK_BRANCH_GUARD]) {
        spark_glyph(cv, badge_x, 0, "\xE2\x97\x86", spark_rgb(255, 205, 95), 78);
        drew = true;
    }

    /* 4. Unclosed delimiter highlight on the exact opening quote/bracket cell. */
    if (sp->unclosed_active && cfg->effects[SPARK_UNCLOSED_MARK]) {
        spark_tint(cv, sp->unclosed_x0, sp->unclosed_y0, true, spark_rgb(255, 205, 85), true,
                   spark_rgb(88, 56, 12), 82);
        drew = true;
    }

    /* 5. Private / secret command shield corner badge. */
    if (sp->secret_active && cfg->effects[SPARK_SECRET_SHIELD]) {
        double cx = (double)badge_x * 2.0 + 1.0;
        spark_ring(cv, cx, 2.0, 2.0, 1.5, 10, spark_rgb(175, 165, 255), 72);
        drew = true;
    }

    /* 6. Persistent sensitive environment context (`ROOT`, `PROD`, `SSH`). */
    if (sp->env_active && cfg->effects[SPARK_CONTEXT_FRAME] &&
        (sp->env_root || sp->env_prod || sp->env_ssh)) {
        SparkRgb fg = sp->env_root
                          ? spark_rgb(255, 95, 100)
                          : (sp->env_prod ? spark_rgb(255, 170, 75) : spark_rgb(105, 210, 255));
        spark_glyph(cv, badge_x, 0, "\xE2\x9C\xA7", fg, sp->env_root ? 84 : 68);
        drew = true;
    }

    /* 7. Background / stopped shell jobs corner pip. */
    if ((sp->jobs_running > 0 || sp->jobs_stopped > 0) && cfg->effects[SPARK_JOBS_BADGE]) {
        SparkRgb fg = sp->jobs_stopped > 0 ? spark_rgb(255, 200, 110) : spark_rgb(120, 220, 255);
        double cx = (double)badge_x * 2.0 + 1.0;
        spark_dot_glow(cv, cx - 1.0, 2.0, fg, 70, 1.0);
        spark_dot_glow(cv, cx + 1.0, 2.0, fg, 70, 1.0);
        drew = true;
    }

    if (spark_draw_pane_mux(cv, cfg, sp, now_ms, &border_set, needs_anim_out, sleep_ms_out)) {
        drew = true;
    }

    return drew;
}
