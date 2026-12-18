/* The painter, answering on a pipe.
 *
 * A caller writes one request and reads one response. Each message is a
 * four-byte big-endian length followed by one JSON value. The selector in a
 * request is a zone name, so what a view contains is decided by the
 * configuration and never by this file.
 *
 * There used to be a socket server here as well, and it was the wrong shape for
 * what a painter is: one process every caller on the machine shared, serialised
 * behind a single accept loop, still running the configuration it was started
 * with long after that file had changed, and with nothing that ever shut it
 * down. A caller that spawns pixy owns it instead -- and the pipe closing is
 * the whole shutdown protocol.
 */
#include "pixy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "host.h"

#define MAX_FRAME (1024u * 1024)

static bool read_exact(int fd, void *into, size_t want) {
    unsigned char *at = into;
    while (want) {
        ssize_t got = read(fd, at, want);
        if (got <= 0) return false;
        at += got;
        want -= (size_t)got;
    }
    return true;
}

static bool write_all(int fd, const void *from, size_t len) {
    const unsigned char *at = from;
    while (len) {
        ssize_t sent = write(fd, at, len);
        if (sent <= 0) return false;
        at += sent;
        len -= (size_t)sent;
    }
    return true;
}

/* One request, one response, on whatever pair of descriptors carries them.
 *
 * Split from the socket loop so the SAME framing serves a connection and a
 * pipe: a host that speaks this needs one encoder and one decoder, and picks a
 * transport rather than a protocol. A socket passes its fd for both; stdio
 * passes 0 and 1. */
static bool answer(PixyEngine *engine, int in_fd, int out_fd) {
    unsigned char header[4];
    if (!read_exact(in_fd, header, 4)) return false;
    size_t length = ((size_t)header[0] << 24) | ((size_t)header[1] << 16) |
                    ((size_t)header[2] << 8) | header[3];
    if (length > MAX_FRAME) return false;
    char *body = malloc(length + 1);
    if (!body) return false;
    if (!read_exact(in_fd, body, length)) {
        free(body);
        return false;
    }
    body[length] = '\0';

    PixyBuf response = {0};
    PixyJson *request = pixy_json_parse(body, length);
    if (!request) {
        pixy_buf_str(&response,
                     "{\"error\":\"invalid request: not JSON\",\"ok\":false,\"version\":1}");
    } else {
        const PixyJson *op = pixy_json_get(request, "op");
        size_t op_len = 0;
        const char *op_text = op ? pixy_json_string(op, &op_len) : NULL;
        if (op_text && op_len == 5 && memcmp(op_text, "event", 5) == 0) {
            if (!pixy_engine_handle_event(engine, request, &response)) {
                pixy_buf_str(&response,
                             "{\"error\":\"overlay event failed\",\"ok\":false,\"version\":1}");
            }
            pixy_json_free(request);
            free(body);
            unsigned char oh[4] = {(unsigned char)(response.len >> 24),
                                   (unsigned char)(response.len >> 16),
                                   (unsigned char)(response.len >> 8), (unsigned char)response.len};
            bool ok_sent =
                write_all(out_fd, oh, 4) && write_all(out_fd, response.data, response.len);
            pixy_buf_free(&response);
            return ok_sent;
        }
        if (op_text && op_len == 7 && memcmp(op_text, "palette", 7) == 0) {
            if (!pixy_engine_set_palette(engine, request, &response)) {
                pixy_buf_str(&response,
                             "{\"error\":\"overlay palette failed\",\"ok\":false,\"version\":1}");
            }
            pixy_json_free(request);
            free(body);
            unsigned char oh[4] = {(unsigned char)(response.len >> 24),
                                   (unsigned char)(response.len >> 16),
                                   (unsigned char)(response.len >> 8), (unsigned char)response.len};
            bool ok_sent =
                write_all(out_fd, oh, 4) && write_all(out_fd, response.data, response.len);
            pixy_buf_free(&response);
            return ok_sent;
        }
        if (op_text && op_len == 4 && memcmp(op_text, "tick", 4) == 0) {
            const PixyJson *now = pixy_json_get(request, "now_ms");
            int64_t now_ms = now ? (int64_t)pixy_json_number(now) : 0;
            if (!pixy_engine_tick(engine, now_ms, &response)) {
                pixy_buf_str(&response,
                             "{\"error\":\"overlay tick failed\",\"ok\":false,\"version\":1}");
            }
            pixy_json_free(request);
            free(body);
            unsigned char oh[4] = {(unsigned char)(response.len >> 24),
                                   (unsigned char)(response.len >> 16),
                                   (unsigned char)(response.len >> 8), (unsigned char)response.len};
            bool ok_sent =
                write_all(out_fd, oh, 4) && write_all(out_fd, response.data, response.len);
            pixy_buf_free(&response);
            return ok_sent;
        }

        const PixyJson *select = pixy_json_get(request, "select");
        size_t count = pixy_json_count(select);
        char **names = calloc(count ? count : 1, sizeof(char *));
        size_t found = 0;
        for (size_t i = 0; i < count; i++) {
            size_t len = 0;
            const char *text = pixy_json_string(pixy_json_at(select, i), &len);
            if (text) names[found++] = strndup(text, len);
        }

        const PixyJson *mode = pixy_json_get(request, "mode");
        size_t mode_len = 0;
        const char *mode_text = mode ? pixy_json_string(mode, &mode_len) : NULL;
        PixyRequest render = {0};
        render.select = names;
        render.select_count = found;
        render.mode = PIXY_MODE_RUN;
        if (mode_text && mode_len == 7 && memcmp(mode_text, "surface", 7) == 0)
            render.mode = PIXY_MODE_SURFACE;
        else if (mode_text && mode_len == 4 && memcmp(mode_text, "line", 4) == 0)
            render.mode = PIXY_MODE_LINE;
        const PixyJson *target = pixy_json_get(request, "target");
        size_t tgt_len = 0;
        const char *tgt_text = target ? pixy_json_string(target, &tgt_len) : NULL;
        if (tgt_text) {
            render.has_target = true;
            render.target = tgt_len == 4 && memcmp(tgt_text, "ansi", 4) == 0   ? PIXY_TARGET_ANSI
                            : tgt_len == 4 && memcmp(tgt_text, "bash", 4) == 0 ? PIXY_TARGET_BASH
                            : tgt_len == 3 && memcmp(tgt_text, "zsh", 3) == 0  ? PIXY_TARGET_ZSH
                                                                               : PIXY_TARGET_PLAIN;
        } else if (render.mode == PIXY_MODE_LINE) {
            render.has_target = true;
            render.target = PIXY_TARGET_ANSI;
        }
        const PixyJson *layer = pixy_json_get(request, "layer");
        if (layer) {
            if (pixy_json_kind(layer) == PIXY_JSON_BOOL) {
                render.layer_mode = pixy_json_bool(layer) ? PIXY_LAYER_ON : PIXY_LAYER_OFF;
            } else {
                size_t llen = 0;
                const char *ltext = pixy_json_string(layer, &llen);
                if (ltext && llen == 2 && memcmp(ltext, "on", 2) == 0)
                    render.layer_mode = PIXY_LAYER_ON;
                else if (ltext && llen == 3 && memcmp(ltext, "off", 3) == 0)
                    render.layer_mode = PIXY_LAYER_OFF;
            }
        }
        const PixyJson *graphics = pixy_json_get(request, "graphics");
        size_t gfx_len = 0;
        const char *gfx_text = graphics ? pixy_json_string(graphics, &gfx_len) : NULL;
        if (gfx_text) {
            if (gfx_len == 5 && memcmp(gfx_text, "kitty", 5) == 0)
                render.graphics = PIXY_GRAPHICS_KITTY;
            else if (gfx_len == 6 && memcmp(gfx_text, "blocks", 6) == 0)
                render.graphics = PIXY_GRAPHICS_BLOCKS;
        }
        const PixyJson *width = pixy_json_get(request, "width");
        const PixyJson *height = pixy_json_get(request, "height");
        const PixyJson *now = pixy_json_get(request, "now_ms");
        render.width = width ? (uint16_t)pixy_json_number(width) : 80;
        render.height = height ? (uint16_t)pixy_json_number(height) : 1;
        if (now) {
            render.has_now_ms = true;
            render.now_ms = (uint64_t)pixy_json_number(now);
        }
        const PixyJson *ahead = pixy_json_get(request, "frames_ms");
        if (ahead) render.frames_ms = (uint32_t)pixy_json_number(ahead);

        /* A host flattens its state across the context: the nested `values` map
         * wins over a top-level name of its own, and `env` stays the host's. */
        PixyBuf context = {0};
        const PixyJson *given = pixy_json_get(request, "context");
        pixy_buf_str(&context, "{\"values\":{");
        bool first = true;
        for (size_t i = 0; i < pixy_json_count(given); i++) {
            size_t key_len = 0;
            const char *key = pixy_json_key(given, i, &key_len);
            if ((key_len == 6 && memcmp(key, "values", 6) == 0) ||
                (key_len == 3 && memcmp(key, "env", 3) == 0))
                continue;
            if (!first) pixy_buf_str(&context, ",");
            first = false;
            pixy_buf_json_string(&context, key, key_len);
            pixy_buf_str(&context, ":");
            pixy_json_write(pixy_json_at(given, i), &context);
        }
        const PixyJson *values = given ? pixy_json_get(given, "values") : NULL;
        for (size_t i = 0; i < pixy_json_count(values); i++) {
            size_t key_len = 0;
            const char *key = pixy_json_key(values, i, &key_len);
            if (!first) pixy_buf_str(&context, ",");
            first = false;
            pixy_buf_json_string(&context, key, key_len);
            pixy_buf_str(&context, ":");
            pixy_json_write(pixy_json_at(values, i), &context);
        }
        pixy_buf_str(&context, "}");
        const PixyJson *env = given ? pixy_json_get(given, "env") : NULL;
        if (env) {
            pixy_buf_str(&context, ",\"env\":");
            pixy_json_write(env, &context);
        }
        pixy_buf_str(&context, "}");
        render.context_json = context.data;
        render.context_json_len = context.len;

        PixyOutput output;
        pixy_clear_error();
        if (found == 0) {
            pixy_buf_str(&response,
                         "{\"error\":\"a request names no view\",\"ok\":false,\"version\":1}");
        } else if (render.frames_ms) {
            PixyOutput *frames = NULL;
            size_t count = 0;
            if (pixy_engine_filmstrip(engine, &render, &frames, &count)) {
                PixyBuf payload = {0};
                pixy_filmstrip_json(frames, count, &payload);
                pixy_buf_str(&response, "{\"ok\":true,\"output\":");
                pixy_buf_add(&response, payload.data, payload.len);
                pixy_buf_str(&response, ",\"version\":1}");
                pixy_buf_free(&payload);
                pixy_frames_free(frames, count);
            } else {
                pixy_buf_str(&response, "{\"error\":");
                pixy_buf_json_string(&response, pixy_error_message(), strlen(pixy_error_message()));
                pixy_buf_str(&response, ",\"ok\":false,\"version\":1}");
                pixy_clear_error();
            }
        } else if (pixy_engine_render(engine, &render, &output)) {
            PixyBuf payload = {0};
            pixy_output_json(&output, &payload);
            pixy_buf_str(&response, "{\"ok\":true,\"output\":");
            pixy_buf_add(&response, payload.data, payload.len);
            pixy_buf_str(&response, ",\"version\":1}");
            pixy_buf_free(&payload);
            pixy_output_free(&output);
        } else {
            pixy_buf_str(&response, "{\"error\":");
            pixy_buf_json_string(&response, pixy_error_message(), strlen(pixy_error_message()));
            pixy_buf_str(&response, ",\"ok\":false,\"version\":1}");
            pixy_clear_error();
        }

        for (size_t i = 0; i < found; i++) free(names[i]);
        free(names);
        pixy_buf_free(&context);
        pixy_json_free(request);
    }
    free(body);

    unsigned char out_header[4] = {(unsigned char)(response.len >> 24),
                                   (unsigned char)(response.len >> 16),
                                   (unsigned char)(response.len >> 8), (unsigned char)response.len};
    bool sent = write_all(out_fd, out_header, 4) && write_all(out_fd, response.data, response.len);
    pixy_buf_free(&response);
    return sent;
}

/* The same protocol, on stdin and stdout, for a host that would rather own its
 * painter than share one.
 *
 * A socket painter is a single process every session on the machine talks to:
 * one config to restart, one accept loop serialising everyone, and a stale one
 * outliving the binary that made it. Over a pipe the host spawns its own, keeps
 * it for as long as it wants it, and takes it down with itself -- while sending
 * byte-identical frames, so neither side needs a second code path.
 *
 * Loops until stdin closes, so one child answers many requests and the Lua VM
 * and config are paid for once rather than per frame. */
int pixy_serve_stdio(const char *config_path) {
    PixyPaths paths;
    if (!pixy_paths_discover(&paths)) return pixy_error_code();
    PixyConfigSource source;
    if (!pixy_config_load(config_path, &paths, &source)) return pixy_error_code();
    char watched[4096];
    snprintf(watched, sizeof(watched), "%s", source.path);
    PixyEngine *engine = pixy_engine_load(&source, &paths);
    pixy_config_free(&source);
    if (!engine) return pixy_error_code();

    struct stat info;
    time_t stamp = stat(watched, &info) == 0 ? info.st_mtime : 0;

    for (;;) {
        /* Saving the file is the whole reload procedure. */
        if (watched[0] && stat(watched, &info) == 0 && info.st_mtime != stamp) {
            stamp = info.st_mtime;
            PixyConfigSource next;
            if (pixy_config_load(config_path, &paths, &next)) {
                PixyEngine *reloaded = pixy_engine_load(&next, &paths);
                pixy_config_free(&next);
                if (reloaded) {
                    pixy_engine_free(engine);
                    engine = reloaded;
                } else {
                    fprintf(stderr, "pixy serve --stdio: keeping the last config: %s\n",
                            pixy_error_message());
                    pixy_clear_error();
                }
            }
        }
        if (!answer(engine, 0, 1)) break;
    }
    pixy_engine_free(engine);
    return 0;
}
