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
#define MAX_CANVAS_CELLS 1024
#define MAX_CUSTOM_DEFS 32

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} SparkRgb;

typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t braille;
    bool has_glyph;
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
    int relay_n;
    int relay_x[4];
    int relay_y[4];
    char text[96];
    char alt[96];
} SparkInstance;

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

bool spark_draw_extra(PixySparkCanvas *cv, const SparkInstance *in, double t);

#endif /* PIXY_SPARK_INTERNAL_H */
