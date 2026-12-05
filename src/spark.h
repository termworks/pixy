/* Sparse Braille and glyph spark animation engine for shell editing events. */
#ifndef PIXY_SPARK_H
#define PIXY_SPARK_H

#include "pixy.h"

typedef enum {
    /* Type (4) */
    SPARK_SCOPE = 0,
    SPARK_EMBER,
    SPARK_FOUNTAIN,
    SPARK_RELAY,
    /* Move 1 char (1) */
    SPARK_CHEVRON,
    /* Jump (6) */
    SPARK_COMET,
    SPARK_SHADOW,
    SPARK_GRAPPLE,
    SPARK_PORTALS,
    SPARK_LIGHTCYCLE,
    SPARK_COMIC_PANELS,
    /* Complete (6) */
    SPARK_OVERPRINT,
    SPARK_HARD_DROP,
    SPARK_FLIPBOARD,
    SPARK_ZIPPER,
    SPARK_INKBRUSH,
    SPARK_TERRAIN_SCAN,
    /* Backspace (2) */
    SPARK_VORTEX,
    SPARK_CHOMP,
    /* Forward delete (1) */
    SPARK_SHATTER,
    /* Cut word (4) */
    SPARK_SLASH,
    SPARK_SWALLOW,
    SPARK_GRAVITY_WELL,
    SPARK_ROLLUP,
    /* Yank / paste (4) */
    SPARK_REJOIN,
    SPARK_RELEASE,
    SPARK_GRAVITY_RETURN,
    SPARK_UNROLL,
    /* Space (2) */
    SPARK_RIPPLES,
    SPARK_SEISMIC,
    /* History (5) */
    SPARK_TAPE_SEEK,
    SPARK_ETCHING,
    SPARK_HARD_CUT,
    SPARK_PAGES,
    SPARK_DITHER_DRIFT,
    /* Transpose (2) */
    SPARK_CUBE_TURN,
    SPARK_CROSSING,
    SPARK_EFFECT_COUNT
} PixySparkEffect;

typedef struct {
    bool enabled;
    uint16_t fps;
    bool effects[SPARK_EFFECT_COUNT];
} PixySparkConfig;

typedef struct PixySparkState PixySparkState;

void pixy_spark_config_defaults(PixySparkConfig *cfg);
void pixy_spark_set_all(PixySparkConfig *cfg, bool on);
int pixy_spark_effect_by_name(const char *name);
const char *pixy_spark_effect_name(int index);
bool pixy_spark_effect_default(int index);

PixySparkState *pixy_spark_new(const PixySparkConfig *cfg);
void pixy_spark_free(PixySparkState *state);
void pixy_spark_set_config(PixySparkState *state, const PixySparkConfig *cfg);

void pixy_spark_ingest(PixySparkState *state, const PixyJson *req);
bool pixy_spark_render_layers(PixySparkState *state, int64_t now_ms, PixyBuf *layers_json,
                              bool *active_out, uint32_t *next_frame_ms_out);

#endif /* PIXY_SPARK_H */
