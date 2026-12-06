/* Multiplexer, pane-native, modal, and extended shell spark effects. */
#include "spark_internal.h"

#include <stdio.h>
#include <string.h>

#define RUNNING_THRESHOLD_MS 2500

/* ----------------------------------------------------- timed mux/pane fx */

/* Directional subpixel Braille shimmer along the bottom pixel edge (never row 0). */
static void draw_bottom_wave(PixySparkCanvas *cv, int w, int by, int dir, double u, double fade,
                             SparkRgb c0, SparkRgb c1, int tail) {
    if (by < 0) return;
    double py = (double)by * 4.0 + 3.0;
    int span = w * 2 - 1;
    int head = dir >= 0 ? (int)round(u * (double)span) : (int)round((1.0 - u) * (double)span);
    for (int k = 0; k <= tail; k++) {
        int px = dir >= 0 ? head - k : head + k;
        if (px < 0 || px > span) continue;
        double rel = 1.0 - (double)k / (double)(tail + 1);
        spark_dot(cv, (double)px, py, spark_rgb_lerp(c0, c1, rel * 0.6),
                  spark_alpha(fade * rel * 0.92));
    }
}

/* Center-out subpixel Braille shimmer along the bottom pixel edge (never row 0). */
static void draw_bottom_center_sweep(PixySparkCanvas *cv, int w, int by, double u, double fade,
                                     SparkRgb col, int max_half) {
    if (by < 0) return;
    double py = (double)by * 4.0 + 3.0;
    int mid = w;
    int reach = (int)round(u * (double)max_half);
    for (int i = 0; i <= reach; i++) {
        double rel = reach > 0 ? (double)i / (double)reach : 1.0;
        uint8_t a = spark_alpha(fade * (0.35 + 0.65 * rel) * 0.88);
        spark_dot(cv, (double)(mid - i), py, col, a);
        spark_dot(cv, (double)(mid + i), py, col, a);
    }
}

/* tab-sweep: real border glow + directional bottom Braille shimmer + bottom-right pill. */
static void draw_tab_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    SparkRgb c0 = spark_rgb(80, 215, 255);
    SparkRgb c1 = spark_rgb(195, 245, 255);
    spark_border(cv, c0, spark_alpha(fade * 0.65));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_wave(cv, w, by, in->dir, u, fade, c0, c1, 28);
    if (by >= 0 && in->prefix > 0 && in->word_len > 0) {
        char tag[36];
        snprintf(tag, sizeof(tag), " tab %d/%d ", in->prefix, in->word_len);
        spark_draw_badge(cv, w - 2, by, tag, c1, spark_rgb(18, 44, 66), spark_alpha(fade * 0.92));
    }
}

/* chip-slide: real border glint + directional bottom Braille wave + bottom-right pill. */
static void draw_chip_slide(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.3) / 0.7);
    SparkRgb fg = spark_rgb(175, 165, 255);
    SparkRgb hi = spark_rgb(230, 225, 255);
    spark_border(cv, fg, spark_alpha(fade * 0.68));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_wave(cv, w, by, in->dir, u, fade, fg, hi, 22);
    if (by >= 0) {
        char tag[28];
        snprintf(tag, sizeof(tag), " chip #%d ", in->prefix);
        spark_draw_badge(cv, w - 2, by, tag, hi, spark_rgb(38, 30, 74), spark_alpha(fade * 0.92));
    }
}

/* zoom-burst: real border pulse + symmetric cursor-local zoom ring (never row 0 border). */
static void draw_zoom_burst(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    int h = (int)in->pane_h;
    if (w < 6 || h < 3) return;
    bool active = in->status != 0;
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double prog = active ? u : (1.0 - u);
    SparkRgb col = active ? spark_rgb(100, 230, 255) : spark_rgb(145, 175, 215);
    spark_border(cv, col, spark_alpha(fade * 0.75));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, prog, fade, col, w);
}

/* bell-ripple: real border pulse + bottom shimmer (stronger on unfocused panes). */
static void draw_bell_ripple(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    int h = (int)in->pane_h;
    if (w < 6 || h < 3) return;
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    double pulse = in->unfocused ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 3.0))) : fade;
    SparkRgb col = spark_rgb(255, 200, 85);
    SparkRgb hi = spark_rgb(255, 240, 175);
    spark_border(cv, col, spark_alpha(pulse * (in->unfocused ? 0.92 : 0.68)));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, spark_ease_out(t), pulse, spark_rgb_lerp(col, hi, 1.0 - t),
                             w);
    if (by >= 0 && in->unfocused) {
        spark_draw_badge(cv, w - 2, by, " BELL ", hi, spark_rgb(88, 54, 12), spark_alpha(fade));
    }
}

/* copy-flash: real emerald border glint + bottom-right `copied` pill on yank. */
static void draw_copy_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    SparkRgb col = spark_rgb(95, 235, 170);
    SparkRgb hi = spark_rgb(205, 255, 230);
    spark_border(cv, col, spark_alpha(fade * 0.65));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, spark_ease_out(t), fade * 0.85, col, w / 2);
    if (by >= 0) {
        char tag[28];
        if (in->word_len > 0) {
            snprintf(tag, sizeof(tag), " copied %dB ", in->word_len);
        } else {
            snprintf(tag, sizeof(tag), " copied ");
        }
        spark_draw_badge(cv, w - 2, by, tag, hi, spark_rgb(18, 58, 42), spark_alpha(fade * 0.95));
    }
}

/* lang-toggle: real border shimmer + bottom Braille sweep on Shell <-> Lua switch. */
static void draw_lang_toggle(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    bool to_lua = strcmp(in->text, "lua") == 0;
    SparkRgb col = to_lua ? spark_rgb(160, 140, 255) : spark_rgb(80, 225, 200);
    SparkRgb bg = to_lua ? spark_rgb(40, 30, 82) : spark_rgb(16, 56, 52);
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    spark_border(cv, col, spark_alpha(fade * 0.70));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, u, fade, col, w);
    if (by >= 0) {
        spark_draw_badge(cv, w - 2, by, to_lua ? " LUA " : " SHELL ", spark_rgb(235, 240, 255), bg,
                         spark_alpha(fade * 0.95));
    }
}

/* chain-stopped: amber border pulse + bottom-right pill on resumable chain halt. */
static void draw_chain_stopped(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    double fade = 1.0 - spark_clamp01((t - 0.4) / 0.6);
    double pulse = 0.55 + 0.45 * fabs(sin(t * PIXY_PI * 2.0));
    SparkRgb col = spark_rgb(255, 185, 70);
    spark_border(cv, col, spark_alpha(fade * pulse * 0.78));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, spark_ease_out(t), fade * pulse, col, w / 2);
    if (by >= 0) {
        spark_draw_badge(cv, w - 2, by, " chain stopped ", spark_rgb(255, 230, 165),
                         spark_rgb(82, 46, 12), spark_alpha(fade * 0.95));
    }
}

/* job-notify: bottom-edge shimmer + real border pulse on background job finish/escalation. */
static void draw_job_notify(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    bool escalated = strcmp(in->alt, "escalated") == 0;
    bool ok = !escalated && in->status == 0;
    SparkRgb col = escalated ? spark_rgb(255, 68, 78)
                             : (ok ? spark_rgb(70, 230, 160) : spark_rgb(255, 95, 100));
    SparkRgb bg =
        escalated ? spark_rgb(108, 16, 24) : (ok ? spark_rgb(18, 56, 40) : spark_rgb(78, 18, 24));
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.4) / 0.6);
    double pulse = escalated ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 4.0))) : fade;
    spark_border(cv, col, spark_alpha(pulse * (escalated ? 0.95 : 0.72)));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, u, fade, col, w);
    if (by >= 0) {
        char tag[44];
        if (escalated) {
            snprintf(tag, sizeof(tag), " ESCALATED %.16s ", in->text[0] ? in->text : "SIGKILL");
        } else if (ok) {
            snprintf(tag, sizeof(tag), " [%d] done ", in->prefix > 0 ? in->prefix : 1);
        } else {
            snprintf(tag, sizeof(tag), " [%d] exit %d ", in->prefix > 0 ? in->prefix : 1,
                     in->status);
        }
        spark_draw_badge(cv, w - 2, by, tag, spark_rgb(255, 240, 235), bg,
                         spark_alpha(fade * 0.95));
    }
}

/* cd-sweep: quiet bottom-edge Braille shimmer on directory change (emerald in git repos). */
static void draw_cd_sweep(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    bool is_git = in->status != 0;
    SparkRgb col = is_git ? spark_rgb(80, 225, 165) : spark_rgb(100, 200, 245);
    SparkRgb hi = is_git ? spark_rgb(185, 255, 225) : spark_rgb(195, 238, 255);
    double fade = 1.0 - spark_clamp01((t - 0.3) / 0.7);
    spark_border(cv, col, spark_alpha(fade * 0.42));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_wave(cv, w, by, 1, spark_ease_out(t), fade * 0.85, col, hi, 22);
}

/* veto-flash: real amber border glint + bottom-right reason pill on veto/paste rejection. */
static void draw_veto_flash(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    bool ok = strcmp(in->text, "hist_ok") == 0;
    SparkRgb col = ok ? spark_rgb(95, 230, 210) : spark_rgb(255, 170, 75);
    SparkRgb bg = ok ? spark_rgb(18, 56, 52) : spark_rgb(84, 42, 14);
    double fade = 1.0 - spark_clamp01((t - 0.4) / 0.6);
    spark_border(cv, col, spark_alpha(fade * 0.72));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, spark_ease_out(t), fade * 0.8, col, w / 2);
    if (by >= 0) {
        const char *lbl = " vetoed ";
        if (strcmp(in->text, "exit") == 0) lbl = " exit blocked ";
        else if (strcmp(in->text, "paste_rejected") == 0) lbl = " paste rejected ";
        else if (strcmp(in->text, "hist_err") == 0) lbl = " ! history err ";
        else if (ok) lbl = " ! expanded ";
        spark_draw_badge(cv, w - 2, by, lbl, spark_rgb(255, 240, 220), bg,
                         spark_alpha(fade * 0.95));
    }
}

/* secret-pulse: brief violet border shimmer + bottom-right lock pill on secret store access. */
static void draw_secret_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    bool ok = in->status != 0;
    SparkRgb col = ok ? spark_rgb(180, 150, 255) : spark_rgb(255, 85, 95);
    SparkRgb bg = ok ? spark_rgb(44, 30, 82) : spark_rgb(88, 18, 24);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    spark_border(cv, col, spark_alpha(fade * 0.72));
    int by = spark_hud_bottom_y(cv, in->y0);
    if (by >= 0) {
        spark_draw_badge(cv, w - 2, by, ok ? " secret unlocked " : " secret denied ",
                         spark_rgb(240, 232, 255), bg, spark_alpha(fade * 0.95));
    }
}

/* sync-pulse: quiet cyan bottom-edge glint when remote universal vars or macros sync in. */
static void draw_sync_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    SparkRgb col = spark_rgb(100, 220, 255);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);
    spark_border(cv, col, spark_alpha(fade * 0.45));
    int by = spark_hud_bottom_y(cv, in->y0);
    draw_bottom_center_sweep(cv, w, by, spark_ease_out(t), fade, col, 28);
    if (by >= 0) {
        const char *lbl = strcmp(in->text, "macros") == 0 ? " macros synced " : " vars synced ";
        spark_draw_badge(cv, w - 2, by, lbl, spark_rgb(215, 245, 255), spark_rgb(18, 48, 68),
                         spark_alpha(fade * 0.9));
    }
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

/* glob-nomatch: amber tint pulse + symmetric ±1-row sparks + `? 0 matches` pill. */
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
    double fade = 1.0 - spark_clamp01((t - 0.5) / 0.5);
    spark_draw_inline_pill(cv, in->x0, in->y0, " ? 0 matches ", spark_rgb(255, 220, 130),
                           spark_rgb(66, 36, 12), spark_alpha(fade * 0.92));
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
    default:
        return false;
    }
}

/* --------------------------------------------------- persistent mux HUDs */

bool spark_pane_has_mux(const PixySparkConfig *cfg, const SparkSemanticPane *sp) {
    if (!cfg || !sp || !sp->pane[0]) return false;
    if (sp->sync_active && cfg->effects[SPARK_SYNC_BROADCAST]) return true;
    if (sp->pane_status != 0 && cfg->effects[SPARK_PANE_STATUS]) return true;
    if (sp->password_active && cfg->effects[SPARK_PASSWORD_SHIELD]) return true;
    if (sp->copy_active && cfg->effects[SPARK_COPY_MODE]) return true;
    if (sp->search_active && cfg->effects[SPARK_SEARCH_MODE]) return true;
    if (sp->vi_mode != 0 && cfg->effects[SPARK_VI_MODE]) return true;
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
                         const SparkSemanticPane *sp, int64_t now_ms, int hud_y, int *rail_x,
                         bool *border_set, bool *needs_anim_out, uint32_t *sleep_ms_out) {
    if (!cv || !cfg || !sp) return false;
    bool drew = false;
    int w = (int)cv->width;

    /* 1. Sync input broadcast hazard border + bottom-right SYNC badge. */
    if (sp->sync_active && cfg->effects[SPARK_SYNC_BROADCAST]) {
        double pulse = 0.55 + 0.45 * sin((double)(now_ms - sp->sync_ms) * 0.0055);
        SparkRgb fg = spark_rgb(255, 115, 75);
        SparkRgb bg = spark_rgb(102, 28, 18);
        if (!*border_set) {
            spark_border(cv, fg, spark_alpha(0.62 + 0.35 * pulse));
            *border_set = true;
        }
        if (hud_y >= 0) {
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, " SYNC ", spark_rgb(255, 232, 215), bg,
                                       spark_alpha(0.75 + 0.25 * pulse));
        }
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 2. OSC 1333/7501 pane status (`working`, `blocked`, `done`). */
    if (sp->pane_status != 0 && cfg->effects[SPARK_PANE_STATUS]) {
        char tag[48];
        if (sp->pane_status == 2) {
            double pulse = 0.50 + 0.50 * sin((double)(now_ms - sp->status_ms) * 0.0058);
            SparkRgb fg = spark_rgb(255, 185, 65);
            SparkRgb bg = spark_rgb(92, 48, 12);
            if (!*border_set) {
                spark_border(cv, fg, spark_alpha(0.58 + 0.40 * pulse));
                *border_set = true;
            }
            if (hud_y >= 0) {
                snprintf(tag, sizeof(tag), " %.24s ",
                         sp->status_note[0] ? sp->status_note : "BLOCKED");
                *rail_x = spark_draw_badge(cv, *rail_x, hud_y, tag, spark_rgb(255, 238, 195), bg,
                                           spark_alpha(0.75 + 0.25 * pulse));
            }
            if (needs_anim_out) *needs_anim_out = true;
        } else if (sp->pane_status == 3) {
            SparkRgb fg = spark_rgb(75, 230, 160);
            SparkRgb bg = spark_rgb(18, 60, 42);
            if (!*border_set) {
                spark_border(cv, fg, 68);
                *border_set = true;
            }
            if (hud_y >= 0) {
                snprintf(tag, sizeof(tag), " %.24s ",
                         sp->status_note[0] ? sp->status_note : "DONE");
                *rail_x =
                    spark_draw_badge(cv, *rail_x, hud_y, tag, spark_rgb(210, 255, 230), bg, 90);
            }
        } else {
            double breath = 0.50 + 0.50 * sin((double)(now_ms - sp->status_ms) * 0.0032);
            SparkRgb fg = spark_rgb(95, 205, 255);
            SparkRgb bg = spark_rgb(18, 46, 70);
            if (!*border_set) {
                spark_border(cv, fg, spark_alpha(0.35 + 0.28 * breath));
                *border_set = true;
            }
            if (hud_y >= 0) {
                snprintf(tag, sizeof(tag), " %.24s ",
                         sp->status_note[0] ? sp->status_note : "WORKING");
                *rail_x = spark_draw_badge(cv, *rail_x, hud_y, tag, spark_rgb(205, 238, 255), bg,
                                           spark_alpha(0.68 + 0.22 * breath));
            }
            if (needs_anim_out) *needs_anim_out = true;
        }
        drew = true;
    }

    /* 3. Password input shield (echo disabled). */
    if (sp->password_active && cfg->effects[SPARK_PASSWORD_SHIELD]) {
        SparkRgb fg = spark_rgb(175, 155, 255);
        SparkRgb bg = spark_rgb(42, 30, 78);
        if (!*border_set) {
            spark_border(cv, fg, 64);
            *border_set = true;
        }
        if (hud_y >= 0) {
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, " PASS ", fg, bg, 90);
        }
        drew = true;
    }

    /* 4. Copy mode / selection mode HUD. */
    if (sp->copy_active && cfg->effects[SPARK_COPY_MODE]) {
        SparkRgb fg = sp->copy_selecting ? spark_rgb(125, 245, 255) : spark_rgb(95, 210, 240);
        SparkRgb bg = spark_rgb(16, 52, 68);
        if (!*border_set) {
            spark_border(cv, fg, sp->copy_selecting ? 78 : 58);
            *border_set = true;
        }
        if (hud_y >= 0) {
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y,
                                       sp->copy_selecting ? " SELECT " : " COPY ", fg, bg, 90);
        }
        drew = true;
    }

    /* 5. Scrollback search mode HUD. */
    if (sp->search_active && cfg->effects[SPARK_SEARCH_MODE]) {
        SparkRgb fg = spark_rgb(255, 205, 95);
        SparkRgb bg = spark_rgb(76, 48, 14);
        if (!*border_set) {
            spark_border(cv, fg, 66);
            *border_set = true;
        }
        if (hud_y >= 0) {
            char tag[36];
            if (sp->search_matches > 0) {
                snprintf(tag, sizeof(tag), " SEARCH %d/%d ", sp->search_current + 1,
                         sp->search_matches);
            } else {
                snprintf(tag, sizeof(tag), " SEARCH ");
            }
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, tag, fg, bg, 90);
        }
        drew = true;
    }

    /* 6. Vi modal editing badge & border tint (Normal / Replace). */
    if (sp->vi_mode != 0 && cfg->effects[SPARK_VI_MODE]) {
        bool rep = sp->vi_mode == 2;
        SparkRgb fg = rep ? spark_rgb(255, 110, 120) : spark_rgb(255, 200, 95);
        SparkRgb bg = rep ? spark_rgb(86, 20, 28) : spark_rgb(74, 48, 14);
        if (!*border_set) {
            spark_border(cv, fg, rep ? 68 : 52);
            *border_set = true;
        }
        if (hud_y >= 0) {
            *rail_x =
                spark_draw_badge(cv, *rail_x, hud_y, rep ? " REPLACE " : " NORMAL ", fg, bg, 88);
        }
        drew = true;
    }

    /* 7. Zoomed pane quiet pill. */
    if (sp->zoom_active && cfg->effects[SPARK_ZOOM_BURST]) {
        if (hud_y >= 0) {
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, " ZOOM ", spark_rgb(165, 235, 255),
                                       spark_rgb(18, 48, 66), 84);
        }
        drew = true;
    }

    /* 8. Lua prompt language badge. */
    if (sp->lang_lua && cfg->effects[SPARK_LANG_TOGGLE]) {
        SparkRgb fg = spark_rgb(175, 160, 255);
        SparkRgb bg = spark_rgb(40, 30, 78);
        if (!*border_set) {
            spark_border(cv, fg, 48);
            *border_set = true;
        }
        if (hud_y >= 0) {
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, " LUA ", fg, bg, 86);
        }
        drew = true;
    }

    /* 9. Scrollback offset indicator. */
    if (sp->scrolled_active && cfg->effects[SPARK_SCROLL_EDGE]) {
        if (hud_y >= 0) {
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, " \xE2\x96\xB2 SCROLL ",
                                       spark_rgb(160, 210, 255), spark_rgb(22, 42, 68), 84);
        }
        drew = true;
    }

    /* 10. Observer sharing / live HTML server badges. */
    if ((sp->observers_count > 0 || sp->html_active) && cfg->effects[SPARK_SHARE_BADGE]) {
        if (hud_y >= 0 && sp->observers_count > 0) {
            char tag[32];
            snprintf(tag, sizeof(tag),
                     sp->observers_blocked ? " SHARE %d (locked) " : " SHARED %d ",
                     sp->observers_count);
            SparkRgb fg =
                sp->observers_blocked ? spark_rgb(255, 195, 95) : spark_rgb(105, 235, 175);
            SparkRgb bg = sp->observers_blocked ? spark_rgb(76, 46, 14) : spark_rgb(18, 56, 42);
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, tag, fg, bg, 86);
        }
        if (hud_y >= 0 && sp->html_active) {
            *rail_x = spark_draw_badge(cv, *rail_x, hud_y, " HTML ", spark_rgb(125, 225, 255),
                                       spark_rgb(18, 50, 68), 86);
        }
        drew = true;
    }

    /* 11. OSC 9;4 progress bar along the bottom-left pixel edge (clear of the right badge rail). */
    if (sp->progress_state != 0 && cfg->effects[SPARK_PROGRESS_BAR] && w >= 12) {
        SparkRgb col = spark_rgb(85, 225, 255);
        SparkRgb bg = spark_rgb(18, 46, 62);
        if (sp->progress_state == 2) {
            col = spark_rgb(255, 90, 95);
            bg = spark_rgb(80, 18, 24);
        } else if (sp->progress_state == 4) {
            col = spark_rgb(255, 195, 85);
            bg = spark_rgb(74, 46, 14);
        }
        if (!*border_set) {
            spark_border(cv, col, sp->progress_state == 2 ? 72 : 46);
            *border_set = true;
        }
        if (hud_y >= 0) {
            int bar_max = *rail_x - 3;
            if (bar_max > 24) bar_max = 24;
            if (bar_max >= 6) {
                double py = (double)hud_y * 4.0 + 3.0;
                if (sp->progress_state == 3) {
                    double phase = fmod((double)(now_ms - sp->progress_ms) * 0.0014, 1.0);
                    int head = 2 + (int)round(phase * (double)(bar_max * 2 - 2));
                    for (int px = 2; px <= bar_max * 2; px++) {
                        int d = spark_iabs(px - head);
                        if (d <= 6) {
                            uint8_t a = spark_alpha((1.0 - (double)d / 7.0) * 0.95);
                            spark_dot(cv, (double)px, py, col, a);
                        }
                    }
                    if (needs_anim_out) *needs_anim_out = true;
                } else {
                    int pct = sp->progress_pct > 100 ? 100 : (int)sp->progress_pct;
                    int filled = (bar_max * 2 * pct + 50) / 100;
                    for (int px = 0; px < bar_max * 2; px++) {
                        bool on = px < filled;
                        spark_dot(cv, (double)(2 + px), py, col, on ? 95 : 26);
                    }
                    char pct_tag[16];
                    if (sp->progress_state == 2) snprintf(pct_tag, sizeof(pct_tag), " ERR ");
                    else snprintf(pct_tag, sizeof(pct_tag), " %d%% ", pct);
                    int px = bar_max + 2;
                    size_t plen = spark_utf8_len(pct_tag);
                    if (px + (int)plen <= *rail_x) {
                        for (size_t i = 0; i < plen; i++) {
                            char ch[8];
                            if (spark_utf8_at(pct_tag, i, ch) > 0) {
                                spark_glyph_bg(cv, px + (int)i, hud_y, ch, col, bg, 88);
                            }
                        }
                    }
                }
            }
        }
        drew = true;
    }

    /* 12. Quiet long-running command heartbeat (stays invisible for the first 2.5s). */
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
            double breath = 0.50 + 0.50 * sin((double)(elapsed - RUNNING_THRESHOLD_MS) * 0.0028);
            SparkRgb col = spark_rgb(90, 210, 225);
            if (!*border_set) {
                spark_border(cv, col, spark_alpha(0.28 + 0.26 * breath));
                *border_set = true;
            }
            if (hud_y >= 0) {
                unsigned secs = (unsigned)(elapsed / 1000);
                char tag[24];
                snprintf(tag, sizeof(tag), " %us ", secs);
                *rail_x =
                    spark_draw_badge(cv, *rail_x, hud_y, tag, spark_rgb(190, 240, 248),
                                     spark_rgb(18, 48, 56), spark_alpha(0.60 + 0.22 * breath));
            }
            drew = true;
            if (needs_anim_out) *needs_anim_out = true;
        }
    }

    return drew;
}
