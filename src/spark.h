/* Sparse Braille and glyph spark animation engine for shell and pane events. */
#ifndef PIXY_SPARK_H
#define PIXY_SPARK_H

#include "pixy.h"

typedef enum {
    /* Type (8) */
    SPARK_SCOPE = 0,
    SPARK_EMBER,
    SPARK_FOUNTAIN,
    SPARK_RELAY,
    SPARK_FIREFLIES,
    SPARK_PRISM,
    SPARK_TYPEWRITER,
    SPARK_PLASMA,
    /* Move 1 char (2) */
    SPARK_CHEVRON,
    SPARK_AFTERIMAGE,
    /* Jump (9) */
    SPARK_COMET,
    SPARK_SHADOW,
    SPARK_GRAPPLE,
    SPARK_PORTALS,
    SPARK_LIGHTCYCLE,
    SPARK_COMIC_PANELS,
    SPARK_LIGHTNING,
    SPARK_WARP,
    SPARK_LASER,
    /* Complete (8) */
    SPARK_OVERPRINT,
    SPARK_HARD_DROP,
    SPARK_FLIPBOARD,
    SPARK_ZIPPER,
    SPARK_INKBRUSH,
    SPARK_TERRAIN_SCAN,
    SPARK_NEON_SWEEP,
    /* Backspace (4) */
    SPARK_VORTEX,
    SPARK_CHOMP,
    SPARK_IMPLODE,
    SPARK_VAPORIZE,
    /* Forward delete (3) */
    SPARK_SHATTER,
    SPARK_SUPERNOVA,
    SPARK_GLITCH,
    /* Cut word (5) */
    SPARK_SLASH,
    SPARK_SWALLOW,
    SPARK_GRAVITY_WELL,
    SPARK_ROLLUP,
    SPARK_BLACKHOLE,
    /* Yank / paste (5) */
    SPARK_REJOIN,
    SPARK_RELEASE,
    SPARK_GRAVITY_RETURN,
    SPARK_UNROLL,
    SPARK_MATERIALIZE,
    /* Space (2) */
    SPARK_RIPPLES,
    SPARK_SEISMIC,
    /* History (6) */
    SPARK_TAPE_SEEK,
    SPARK_ETCHING,
    SPARK_HARD_CUT,
    SPARK_PAGES,
    SPARK_DITHER_DRIFT,
    SPARK_TIMEWARP,
    /* Transpose (3) */
    SPARK_CUBE_TURN,
    SPARK_CROSSING,
    SPARK_ORBIT,
    /* Lifecycle & pane triggers (6) */
    SPARK_LAUNCH_FLARE,
    SPARK_SHOCKWAVE,
    SPARK_ABORT_CRACKLE,
    SPARK_EXIT_BURST,
    SPARK_ERROR_GLITCH,
    SPARK_FOCUS_FRAME,
    /* Semantic command & environment HUD (15) */
    SPARK_UNKNOWN_FLASH,
    SPARK_VALID_PING,
    SPARK_MACRO_PEEK,
    SPARK_MISSING_PATH,
    SPARK_CLOBBER_WARN,
    SPARK_UNCLOSED_MARK,
    SPARK_SUDO_AURA,
    SPARK_DANGER_PULSE,
    SPARK_BRANCH_GUARD,
    SPARK_SECRET_SHIELD,
    SPARK_CONTEXT_FRAME,
    SPARK_JOBS_BADGE,
    SPARK_DIRENV_PULSE,
    SPARK_LONG_DONE,
    SPARK_EXIT_CUE,
    /* Multiplexer & pane native HUDs (13) */
    SPARK_PANE_STATUS,
    SPARK_PROGRESS_BAR,
    SPARK_SYNC_BROADCAST,
    SPARK_PASSWORD_SHIELD,
    SPARK_ZOOM_BURST,
    SPARK_COPY_MODE,
    SPARK_SEARCH_MODE,
    SPARK_TAB_SWEEP,
    SPARK_CHIP_SLIDE,
    SPARK_BELL_RIPPLE,
    SPARK_SCROLL_EDGE,
    SPARK_SHARE_BADGE,
    SPARK_RUNNING_PULSE,
    /* Extended shell, editor & lifecycle effects (16) */
    SPARK_VI_MODE,
    SPARK_LANG_TOGGLE,
    SPARK_PAIR_GLIMMER,
    SPARK_GLOB_NOMATCH,
    SPARK_GLOB_EXPAND,
    SPARK_COORD_PING,
    SPARK_ABBR_SWEEP,
    SPARK_HINT_GLIDE,
    SPARK_REPAIR_FLASH,
    SPARK_CHAIN_STOPPED,
    SPARK_JOB_NOTIFY,
    SPARK_CD_SWEEP,
    SPARK_VETO_FLASH,
    SPARK_SECRET_PULSE,
    SPARK_SYNC_PULSE,
    SPARK_COPY_FLASH,
    /* Outer-border mux & editor polish effects (12) */
    SPARK_CAPTURE_PULSE,
    SPARK_SPLIT_FLASH,
    SPARK_RESIZE_EDGE,
    SPARK_PROMPT_JUMP,
    SPARK_CONFIG_RELOAD,
    SPARK_UNSET_VAR,
    SPARK_OPERATOR_GLINT,
    SPARK_RECALL_ARG,
    SPARK_UNDO_WAVE,
    SPARK_CASE_FLIP,
    SPARK_SEARCH_ACCEPT,
    SPARK_VI_OP,
    /* Screen-space multiplexer UI effects (6) */
    SPARK_TAB_SPARK,
    SPARK_SPLIT_ZIP,
    SPARK_FOCUS_HOP,
    SPARK_FLOAT_POP,
    SPARK_FLOAT_MATRIX,
    SPARK_SPLIT_MATRIX,
    SPARK_ZOOM_SHOCKWAVE,
    SPARK_CHIP_SPARK,
    SPARK_BAR_CLICK,
    SPARK_FOCUS_WAKE,
    /* Round 2 Oslo & clear effects (13) */
    SPARK_CLEAR_TRAIL,
    SPARK_TRASH_WHOOSH,
    SPARK_JOB_STASH,
    SPARK_FINDER_LENS,
    SPARK_MENU_FAN,
    SPARK_SCRATCH_PORTAL,
    SPARK_MARK_PIN,
    SPARK_MAKE_FORGE,
    SPARK_NAV_WARP,
    SPARK_SSH_TUNNEL,
    SPARK_REWRITE_WINK,
    SPARK_IDLE_DRIFT,
    SPARK_USER_SPARK,
    /* Trek file-explorer effects (14) */
    SPARK_TREK_GLIDE,
    SPARK_TREK_WARP,
    SPARK_TREK_FOLD,
    SPARK_TREK_TAB,
    SPARK_TREK_PREVIEW,
    SPARK_TREK_CREATE,
    SPARK_TREK_RENAME,
    SPARK_TREK_YANK,
    SPARK_TREK_DANGER,
    SPARK_TREK_DELETE,
    SPARK_TREK_GIT,
    SPARK_TREK_SCAN,
    SPARK_TREK_BOUNCE,
    SPARK_TREK_MODE,
    SPARK_TREK_BOOT,
    SPARK_TREK_DIALOG,
    SPARK_TREK_TYPE,
    SPARK_TREK_CLICK,
    SPARK_TREK_SCROLL,
    SPARK_TREK_GRAPH,
    SPARK_EFFECT_COUNT
} PixySparkEffect;

typedef enum {
    PIXY_BORDER_SOLID = 0,
    PIXY_BORDER_CHASE,
    PIXY_BORDER_PROGRESS,
    PIXY_BORDER_SWEEP,
    PIXY_BORDER_EDGE,
} PixyBorderMode;

typedef struct {
    bool enabled;
    uint16_t fps;
    double intensity;
    double scale;
    double speed;
    bool cadence;
    bool dampen;
    bool term_palette;
    bool has_accent;
    uint8_t accent_r;
    uint8_t accent_g;
    uint8_t accent_b;
    bool effects[SPARK_EFFECT_COUNT];
} PixySparkConfig;

typedef struct PixySparkState PixySparkState;
typedef struct PixySparkCanvas PixySparkCanvas;

typedef struct {
    int lua_ref;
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
    uint32_t seed;
    const char *text;
    const char *alt;
} PixyCustomSparkEvent;

typedef void (*PixyCustomSparkFn)(void *ud, PixySparkCanvas *cv, const PixyCustomSparkEvent *ev,
                                  double t);

void pixy_spark_config_defaults(PixySparkConfig *cfg);
void pixy_spark_set_all(PixySparkConfig *cfg, bool on);
bool pixy_spark_apply_preset(PixySparkConfig *cfg, const char *preset);
int pixy_spark_effect_by_name(const char *name);
const char *pixy_spark_effect_name(int index);
bool pixy_spark_effect_default(int index);

PixySparkState *pixy_spark_new(const PixySparkConfig *cfg);
void pixy_spark_free(PixySparkState *state);
void pixy_spark_set_config(PixySparkState *state, const PixySparkConfig *cfg);
void pixy_spark_register_custom(PixySparkState *state, const char *topic, const char *action,
                                int32_t duration_ms, int lua_ref);

void pixy_spark_ingest(PixySparkState *state, const PixyJson *req);
void pixy_spark_set_palette(PixySparkState *state, const PixyJson *req);
bool pixy_spark_render_layers(PixySparkState *state, int64_t now_ms, PixyBuf *layers_json,
                              bool *active_out, uint32_t *next_frame_ms_out);
bool pixy_spark_render_layers_ex(PixySparkState *state, int64_t now_ms, PixyBuf *layers_json,
                                 bool *active_out, uint32_t *next_frame_ms_out,
                                 PixyCustomSparkFn custom_fn, void *custom_ud);

/* Canvas drawing primitives exported for custom Lua spark callbacks. */
void pixy_spark_canvas_dot(PixySparkCanvas *cv, double px, double py, uint8_t r, uint8_t g,
                           uint8_t b, uint8_t alpha);
void pixy_spark_canvas_line(PixySparkCanvas *cv, double x0, double y0, double x1, double y1,
                            uint8_t r, uint8_t g, uint8_t b, uint8_t alpha);
void pixy_spark_canvas_ring(PixySparkCanvas *cv, double cx, double cy, double rx, double ry,
                            int samples, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha);
void pixy_spark_canvas_arc(PixySparkCanvas *cv, double cx, double cy, double rx, double ry,
                           double a0, double a1, int samples, uint8_t r, uint8_t g, uint8_t b,
                           uint8_t alpha);
void pixy_spark_canvas_glyph(PixySparkCanvas *cv, int cx, int cy, const char *glyph, uint8_t r,
                             uint8_t g, uint8_t b, uint8_t alpha, bool has_bg, uint8_t br,
                             uint8_t bg, uint8_t bb);
void pixy_spark_canvas_tint(PixySparkCanvas *cv, int cx, int cy, bool has_fg, uint8_t r, uint8_t g,
                            uint8_t b, bool has_bg, uint8_t br, uint8_t bg, uint8_t bb,
                            uint8_t alpha);
void pixy_spark_canvas_border(PixySparkCanvas *cv, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha);
void pixy_spark_canvas_border_ex(PixySparkCanvas *cv, uint8_t r, uint8_t g, uint8_t b,
                                 uint8_t alpha, PixyBorderMode mode, uint16_t pos, uint16_t span,
                                 int8_t dir);
uint16_t pixy_spark_canvas_width(const PixySparkCanvas *cv);
uint16_t pixy_spark_canvas_height(const PixySparkCanvas *cv);

#endif /* PIXY_SPARK_H */
