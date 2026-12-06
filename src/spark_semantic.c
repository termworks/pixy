/* Semantic command and environment visual feedback overlays. */
#include "spark_internal.h"

#include <stdio.h>
#include <string.h>

/* Safe bottom-row Y for pane-level HUDs; never draws on row 0 or over the cursor row. */
int spark_hud_bottom_y(const PixySparkCanvas *cv, int cursor_y) {
    if (!cv || cv->height < 3) return -1;
    int by = (int)cv->height - 1;
    if (cursor_y >= by) return -1;
    return by;
}

/* Draw a pill badge anchored at right_x and return the next available right_x to its left. */
int spark_draw_badge(PixySparkCanvas *cv, int right_x, int y, const char *label, SparkRgb fg,
                     SparkRgb bg, uint8_t alpha) {
    if (!label || !label[0] || y <= 0 || y >= (int)cv->height || alpha == 0) return right_x;
    size_t len = spark_utf8_len(label);
    if (len == 0) return right_x;
    int start_x = right_x - (int)len + 1;
    if (start_x < 1) start_x = 1;
    for (size_t i = 0; i < len; i++) {
        char ch[8];
        if (spark_utf8_at(label, i, ch) > 0) {
            spark_glyph_bg(cv, start_x + (int)i, y, ch, fg, bg, alpha);
        }
    }
    return start_x - 2;
}

void spark_draw_inline_pill(PixySparkCanvas *cv, int anchor_x, int y0, const char *label,
                            SparkRgb fg, SparkRgb bg, uint8_t alpha) {
    if (!label || !label[0] || alpha == 0) return;
    int hy = y0 > 0 ? y0 - 1 : y0 + 1;
    if (hy < 0 || hy >= (int)cv->height) return;
    size_t len = spark_utf8_len(label);
    if (len == 0) return;
    int start_x = anchor_x;
    if (start_x + (int)len > (int)cv->width) start_x = (int)cv->width - (int)len;
    if (start_x < 0) start_x = 0;
    for (size_t i = 0; i < len; i++) {
        char ch[8];
        if (spark_utf8_at(label, i, ch) > 0) {
            spark_glyph_bg(cv, start_x + (int)i, hy, ch, fg, bg, alpha);
        }
    }
}

/* unknown-flash: double-pulse crimson tint + symmetric ±1-row sparks + optional typo pill. */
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

    if (in->alt[0] != '\0') {
        char hint[72];
        snprintf(hint, sizeof(hint), " ? %.40s ", in->alt);
        double fade = 1.0 - spark_clamp01((t - 0.55) / 0.45);
        spark_draw_inline_pill(cv, in->x0, in->y0, hint, spark_rgb(255, 212, 145),
                               spark_rgb(56, 22, 26), spark_alpha(fade * 0.95));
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

/* macro-peek: brief violet tint + ghost expansion pill when an alias/macro finishes on Space. */
static void draw_macro_peek(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    if (in->alt[0] == '\0') return;
    int len = in->word_len > 0 ? in->word_len : (int)spark_utf8_len(in->text);
    if (len < 1) len = 1;
    if (len > 48) len = 48;
    double fade = 1.0 - spark_clamp01((t - 0.45) / 0.55);
    SparkRgb fg = spark_rgb(215, 170, 255);
    SparkRgb bg = spark_rgb(48, 28, 74);
    uint8_t a = spark_alpha(sin(t * PIXY_PI) * 0.65);
    for (int i = 0; i < len; i++) {
        spark_tint(cv, in->x0 + i, in->y0, true, fg, true, bg, a);
    }
    char pill[80];
    snprintf(pill, sizeof(pill), " \xE2\x86\x92 %.44s ", in->alt);
    spark_draw_inline_pill(cv, in->x0, in->y0, pill, spark_rgb(230, 200, 255), bg,
                           spark_alpha(fade * 0.92));
}

/* missing-path: amber-red pulse + symmetric sparks + `? missing` pill on bad file argument. */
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
    double fade = 1.0 - spark_clamp01((t - 0.5) / 0.5);
    spark_draw_inline_pill(cv, in->x0, in->y0, " ? missing ", spark_rgb(255, 205, 130),
                           spark_rgb(68, 30, 14), spark_alpha(fade * 0.92));
}

/* clobber-warn: amber pulse + symmetric sparks + `! overwrite` pill on `> existing_file`. */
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
    double fade = 1.0 - spark_clamp01((t - 0.5) / 0.5);
    spark_draw_inline_pill(cv, in->x0, in->y0, " ! overwrite ", spark_rgb(255, 215, 110),
                           spark_rgb(66, 38, 10), spark_alpha(fade * 0.92));
}

/* long-done: real border flash + bottom-edge Braille sweep + duration pill (>=5s cmd). */
static void draw_long_done(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    int h = (int)in->pane_h;
    if (w < 6 || h < 3) return;
    bool ok = in->status == 0;
    SparkRgb col = ok ? spark_rgb(65, 225, 155) : spark_rgb(255, 85, 95);
    SparkRgb bright = ok ? spark_rgb(185, 255, 220) : spark_rgb(255, 190, 195);
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);

    double border_pulse = in->unfocused ? (0.45 + 0.55 * fabs(sin(t * PIXY_PI * 4.0))) : fade;
    spark_border(cv, col, spark_alpha(border_pulse * (in->unfocused ? 0.92 : 0.72)));

    int by = spark_hud_bottom_y(cv, in->y0);
    if (by < 0) return;
    double py = (double)by * 4.0 + 3.0;
    int sweep = (int)round(u * (double)w);
    int mid = w;
    for (int i = 0; i <= sweep; i++) {
        double dist = sweep > 0 ? (double)i / (double)sweep : 0.0;
        SparkRgb c = spark_rgb_lerp(col, bright, dist * 0.6);
        uint8_t a = spark_alpha(fade * (0.35 + 0.65 * dist));
        spark_dot(cv, (double)(mid - i), py, c, a);
        spark_dot(cv, (double)(mid + i), py, c, a);
    }

    char tag[40];
    unsigned secs = (unsigned)((in->cmd_ms + 500u) / 1000u);
    if (in->unfocused) {
        snprintf(tag, sizeof(tag), ok ? " BG ok %us " : " BG err %d (%us) ", in->status, secs);
    } else {
        snprintf(tag, sizeof(tag), ok ? " ok %us " : " err %d (%us) ", in->status, secs);
    }
    spark_draw_badge(cv, w - 2, by, tag, bright, ok ? spark_rgb(16, 56, 40) : spark_rgb(76, 18, 24),
                     spark_alpha(fade));
}

/* direnv-pulse: real border glow + bottom-edge Braille shimmer + status pill. */
static void draw_direnv_pulse(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 6 || cv->height < 3) return;
    bool loaded = strcmp(in->text, "loaded") == 0;
    bool failed = strcmp(in->text, "failed") == 0 || strcmp(in->text, "denied") == 0;
    bool blocked = strcmp(in->text, "blocked") == 0;
    SparkRgb col = loaded ? spark_rgb(75, 230, 165)
                          : (failed ? spark_rgb(255, 85, 95) : spark_rgb(245, 180, 65));
    SparkRgb bg =
        loaded ? spark_rgb(18, 56, 42) : (failed ? spark_rgb(72, 18, 24) : spark_rgb(66, 44, 12));
    double u = spark_ease_out(t);
    double fade = 1.0 - spark_clamp01((t - 0.35) / 0.65);

    spark_border(cv, col, spark_alpha(fade * 0.60));
    int by = spark_hud_bottom_y(cv, in->y0);
    if (by < 0) return;

    double py = (double)by * 4.0 + 3.0;
    int head = (int)round(u * (double)(w * 2 - 1));
    int tail = 24;
    for (int px = head - tail; px <= head; px++) {
        if (px < 0 || px >= w * 2) continue;
        double rel = (double)(px - (head - tail)) / (double)tail;
        spark_dot(cv, (double)px, py, col, spark_alpha(fade * rel * 0.9));
    }
    const char *label = loaded
                            ? " env + "
                            : (strcmp(in->text, "denied") == 0
                                   ? " env denied "
                                   : (failed ? " env ! " : (blocked ? " env allow? " : " env - ")));
    spark_draw_badge(cv, w - 2, by, label, col, bg, spark_alpha(fade));
}

/* exit-cue: compact smart exit-code badge on the bottom-right rail + border glint. */
static void draw_exit_cue(PixySparkCanvas *cv, const SparkInstance *in, double t) {
    int w = (int)in->pane_w;
    if (w < 12 || cv->height < 3) return;
    const char *label = NULL;
    SparkRgb fg = spark_rgb(255, 175, 165);
    SparkRgb bg = spark_rgb(76, 20, 26);
    switch (in->status) {
    case 126:
        label = " 126 perm denied ";
        fg = spark_rgb(255, 195, 105);
        bg = spark_rgb(74, 42, 14);
        break;
    case 127:
        label = " 127 not found ";
        break;
    case 130:
        label = " 130 ^C ";
        fg = spark_rgb(255, 205, 115);
        bg = spark_rgb(66, 42, 16);
        break;
    case 137:
        label = " 137 SIGKILL ";
        fg = spark_rgb(255, 115, 125);
        bg = spark_rgb(92, 16, 24);
        break;
    case 139:
        label = " 139 SIGSEGV ";
        fg = spark_rgb(255, 115, 125);
        bg = spark_rgb(92, 16, 24);
        break;
    case 141:
        label = " 141 SIGPIPE ";
        fg = spark_rgb(175, 210, 255);
        bg = spark_rgb(24, 42, 68);
        break;
    default:
        return;
    }
    double fade = 1.0 - spark_clamp01((t - 0.55) / 0.45);
    spark_border(cv, fg, spark_alpha(fade * 0.55));
    int by = spark_hud_bottom_y(cv, in->y0);
    if (by >= 0) {
        spark_draw_badge(cv, w - 2, by, label, fg, bg, spark_alpha(fade * 0.92));
    }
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
    int w = (int)cv->width;
    int hud_y = spark_hud_bottom_y(cv, sp->cursor_y);
    int rail_x = w - 2;
    bool border_set = false;

    /* 1. Highest priority: destructive command hazard pulse. */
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
        spark_border(cv, fg, spark_alpha(0.65 + 0.35 * pulse));
        border_set = true;
        if (hud_y >= 0) {
            char tag[48];
            snprintf(tag, sizeof(tag), " ! %.24s ",
                     sp->danger_text[0] ? sp->danger_text : sp->danger_kind);
            rail_x = spark_draw_badge(cv, rail_x, hud_y, tag, spark_rgb(255, 235, 215), bg,
                                      spark_alpha(0.75 + 0.25 * pulse));
        }
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 2. Elevated execution aura (`sudo`, `doas`, `su`, `pkexec`, `run0`). */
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
        if (hud_y >= 0) {
            char tag[32];
            if (sp->elev_word[0] && strcmp(sp->elev_word, "sudo") != 0) {
                snprintf(tag, sizeof(tag), " %.12s ", sp->elev_word);
            } else {
                snprintf(tag, sizeof(tag), " SUDO ");
            }
            rail_x = spark_draw_badge(cv, rail_x, hud_y, tag, spark_rgb(255, 220, 200), bg,
                                      spark_alpha(0.70 + 0.25 * breath));
        }
        drew = true;
        if (needs_anim_out) *needs_anim_out = true;
    }

    /* 3. Protected git branch guard (`main`, `master`, detached `HEAD`). */
    if (sp->branch_active && cfg->effects[SPARK_BRANCH_GUARD]) {
        SparkRgb fg = spark_rgb(255, 205, 95);
        SparkRgb bg = spark_rgb(82, 48, 12);
        if (hud_y >= 0) {
            char tag[48];
            snprintf(tag, sizeof(tag), " git:%.16s ",
                     sp->branch_name[0] ? sp->branch_name : "main");
            rail_x = spark_draw_badge(cv, rail_x, hud_y, tag, fg, bg, 90);
        }
        if (!border_set) {
            spark_border(cv, fg, 62);
            border_set = true;
        }
        drew = true;
    }

    /* 4. Unclosed delimiter highlight on the exact opening quote/bracket cell. */
    if (sp->unclosed_active && cfg->effects[SPARK_UNCLOSED_MARK]) {
        spark_tint(cv, sp->unclosed_x0, sp->unclosed_y0, true, spark_rgb(255, 205, 85), true,
                   spark_rgb(88, 56, 12), 82);
        drew = true;
    }

    /* 5. Private / secret command shield badge. */
    if (sp->secret_active && cfg->effects[SPARK_SECRET_SHIELD]) {
        SparkRgb fg = spark_rgb(175, 165, 255);
        SparkRgb bg = spark_rgb(38, 32, 74);
        if (!border_set) {
            spark_border(cv, fg, 54);
            border_set = true;
        }
        if (hud_y >= 0) {
            rail_x = spark_draw_badge(cv, rail_x, hud_y, " PRIVATE ", fg, bg, 88);
        }
        drew = true;
    }

    /* 6. Persistent sensitive environment context (`ROOT`, `PROD`, `SSH`). */
    if (sp->env_active && cfg->effects[SPARK_CONTEXT_FRAME] &&
        (sp->env_root || sp->env_prod || sp->env_ssh)) {
        SparkRgb fg = sp->env_root
                          ? spark_rgb(255, 95, 100)
                          : (sp->env_prod ? spark_rgb(255, 170, 75) : spark_rgb(105, 210, 255));
        SparkRgb bg = sp->env_root ? spark_rgb(86, 18, 24)
                                   : (sp->env_prod ? spark_rgb(78, 44, 12) : spark_rgb(18, 48, 72));
        if (!border_set) {
            spark_border(cv, fg, sp->env_root ? 74 : 52);
            border_set = true;
        }
        if (hud_y >= 0) {
            char tag[56];
            const char *lbl = sp->env_label[0]
                                  ? sp->env_label
                                  : (sp->env_root ? "ROOT" : (sp->env_prod ? "PROD" : "SSH"));
            snprintf(tag, sizeof(tag), " %.32s ", lbl);
            rail_x = spark_draw_badge(cv, rail_x, hud_y, tag, fg, bg, 86);
        }
        drew = true;
    }

    /* 7. Background / stopped shell jobs badge. */
    if ((sp->jobs_running > 0 || sp->jobs_stopped > 0) && cfg->effects[SPARK_JOBS_BADGE]) {
        if (hud_y >= 0) {
            char tag[40];
            if (sp->jobs_running > 0 && sp->jobs_stopped > 0) {
                snprintf(tag, sizeof(tag), " %u bg %u stop ", sp->jobs_running, sp->jobs_stopped);
            } else if (sp->jobs_stopped > 0) {
                snprintf(tag, sizeof(tag), " %u stop ", sp->jobs_stopped);
            } else {
                snprintf(tag, sizeof(tag), " %u bg ", sp->jobs_running);
            }
            SparkRgb fg =
                sp->jobs_stopped > 0 ? spark_rgb(255, 200, 110) : spark_rgb(120, 220, 255);
            SparkRgb bg = sp->jobs_stopped > 0 ? spark_rgb(66, 44, 14) : spark_rgb(20, 48, 66);
            rail_x = spark_draw_badge(cv, rail_x, hud_y, tag, fg, bg, 84);
        }
        drew = true;
    }

    if (spark_draw_pane_mux(cv, cfg, sp, now_ms, hud_y, &rail_x, &border_set, needs_anim_out,
                            sleep_ms_out)) {
        drew = true;
    }

    return drew;
}
