/* Kitty graphics protocol detection and native animation encoding. */
#include "kitty.h"

#include "host.h"
#include "miniz.h"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define KITTY_CHUNK 4096u

static bool contains_bytes(const char *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0 || hay_len < nlen) return false;
    for (size_t i = 0; i + nlen <= hay_len; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) return true;
    }
    return false;
}

static bool has_da1_reply(const char *buf, size_t len) {
    for (size_t i = 0; i + 2 < len; i++) {
        if (buf[i] != '\033' || buf[i + 1] != '[' || buf[i + 2] != '?') continue;
        for (size_t j = i + 3; j < len; j++) {
            unsigned char ch = (unsigned char)buf[j];
            if (ch == 'c') return true;
            if (!((ch >= '0' && ch <= '9') || ch == ';')) break;
        }
    }
    return false;
}

static bool probe_kitty_tty(long timeout_ms) {
    int tty = open("/dev/tty", O_RDWR | O_NOCTTY);
    if (tty < 0) return false;
    if (!isatty(tty)) {
        close(tty);
        return false;
    }
    struct termios saved;
    if (tcgetattr(tty, &saved) != 0) {
        close(tty);
        return false;
    }
    sigset_t blocked, previous;
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGINT);
    sigaddset(&blocked, SIGQUIT);
    sigaddset(&blocked, SIGTERM);
    sigprocmask(SIG_BLOCK, &blocked, &previous);

    struct termios raw = saved;
    raw.c_lflag &= (tcflag_t) ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;

    bool supported = false;
    if (tcsetattr(tty, TCSANOW, &raw) == 0) {
        static const char query[] = "\033_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\033\\\033[c";
        if (write(tty, query, sizeof(query) - 1) == (ssize_t)(sizeof(query) - 1)) {
            char buffer[512];
            size_t len = 0;
            long long deadline = pixy_now_ms() + (timeout_ms > 0 ? timeout_ms : 50);
            while (len + 1 < sizeof(buffer)) {
                long long left = deadline - pixy_now_ms();
                if (left <= 0) break;
                struct pollfd waiting = {.fd = tty, .events = POLLIN};
                int ready = poll(&waiting, 1, (int)left);
                if (ready <= 0) break;
                ssize_t got = read(tty, buffer + len, sizeof(buffer) - 1 - len);
                if (got <= 0) break;
                len += (size_t)got;
                if (contains_bytes(buffer, len, "\033_Gi=31;OK")) supported = true;
                /* Wait for the DA1 sentinel so its bytes do not leak to the shell. */
                if (has_da1_reply(buffer, len)) break;
            }
        }
        tcsetattr(tty, TCSANOW, &saved);
    }
    sigprocmask(SIG_SETMASK, &previous, NULL);
    close(tty);
    return supported;
}

bool pixy_kitty_supported(long timeout_ms) {
    const char *env = getenv("PIXY_GRAPHICS");
    if (env && *env) {
        if (strcmp(env, "kitty") == 0) return true;
        if (strcmp(env, "blocks") == 0 || strcmp(env, "none") == 0 || strcmp(env, "off") == 0)
            return false;
    }
    if (!isatty(STDOUT_FILENO)) return false;
    static int cached = -1;
    if (cached < 0) cached = probe_kitty_tty(timeout_ms) ? 1 : 0;
    return cached == 1;
}

uint32_t pixy_kitty_image_id(const char *pack, const char *name, uint16_t cols, uint16_t rows) {
    uint64_t hash = 1469598103934665603ULL;
    const char *parts[2] = {pack ? pack : "", name ? name : ""};
    for (int p = 0; p < 2; p++) {
        for (const unsigned char *at = (const unsigned char *)parts[p]; *at; at++) {
            hash ^= *at;
            hash *= 1099511628211ULL;
        }
        hash ^= 0xffu;
        hash *= 1099511628211ULL;
    }
    hash ^= cols;
    hash *= 1099511628211ULL;
    hash ^= rows;
    hash *= 1099511628211ULL;
    return (uint32_t)(hash % 0x7fffff00ULL) + 100u;
}

static char *base64_encode(const unsigned char *in, size_t len, size_t *out_len) {
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t encoded = ((len + 2u) / 3u) * 4u;
    char *out = malloc(encoded + 1u);
    if (!out) return NULL;
    size_t dst = 0;
    for (size_t i = 0; i < len; i += 3u) {
        uint32_t v = (uint32_t)in[i] << 16;
        if (i + 1u < len) v |= (uint32_t)in[i + 1u] << 8;
        if (i + 2u < len) v |= (uint32_t)in[i + 2u];
        out[dst++] = table[(v >> 18) & 0x3fu];
        out[dst++] = table[(v >> 12) & 0x3fu];
        out[dst++] = (i + 1u < len) ? table[(v >> 6) & 0x3fu] : '=';
        out[dst++] = (i + 2u < len) ? table[v & 0x3fu] : '=';
    }
    out[dst] = '\0';
    if (out_len) *out_len = dst;
    return out;
}

static bool write_chunks(PixyBuf *out, const char *first_hdr, const char *cont_hdr, const char *b64,
                         size_t b64_len) {
    size_t offset = 0;
    bool first = true;
    do {
        size_t chunk = b64_len - offset;
        if (chunk > KITTY_CHUNK) chunk = KITTY_CHUNK;
        int more = (offset + chunk < b64_len) ? 1 : 0;
        if (first) {
            if (!pixy_buf_fmt(out, "\033_G%s,m=%d;", first_hdr, more)) return false;
            first = false;
        } else {
            if (!pixy_buf_fmt(out, "\033_G%sm=%d;", cont_hdr, more)) return false;
        }
        if (chunk && !pixy_buf_add(out, b64 + offset, chunk)) return false;
        if (!pixy_buf_str(out, "\033\\")) return false;
        offset += chunk;
    } while (offset < b64_len);
    return true;
}

static bool encode_frame(const PixyPixelSprite *spr, uint16_t frame, unsigned char *rgba,
                         unsigned char *zbuf, mz_ulong zbound, const char *first_hdr,
                         const char *cont_hdr, PixyBuf *out) {
    size_t rgba_len = (size_t)spr->width * (size_t)spr->height * 4u;
    pixy_sprite_frame_rgba(spr, frame, rgba);
    mz_ulong zlen = zbound;
    if (mz_compress2(zbuf, &zlen, rgba, (mz_ulong)rgba_len, MZ_DEFAULT_COMPRESSION) != MZ_OK)
        return false;
    size_t b64_len = 0;
    char *b64 = base64_encode(zbuf, (size_t)zlen, &b64_len);
    if (!b64) return false;
    bool ok = write_chunks(out, first_hdr, cont_hdr, b64, b64_len);
    free(b64);
    return ok;
}

bool pixy_kitty_encode(const PixyPixelSprite *spr, uint32_t image_id, uint16_t cols, uint16_t rows,
                       PixyBuf *out) {
    if (!spr || spr->frame_count == 0 || cols == 0 || rows == 0) return false;
    size_t rgba_len = (size_t)spr->width * (size_t)spr->height * 4u;
    unsigned char *rgba = malloc(rgba_len);
    mz_ulong zbound = mz_compressBound((mz_ulong)rgba_len);
    unsigned char *zbuf = malloc((size_t)(zbound ? zbound : 1));
    if (!rgba || !zbuf) {
        free(rgba);
        free(zbuf);
        return false;
    }

    char header[160];
    snprintf(header, sizeof(header), "a=T,f=32,o=z,s=%u,v=%u,c=%u,r=%u,i=%u,q=2", spr->width,
             spr->height, cols, rows, image_id);
    bool ok = encode_frame(spr, 0, rgba, zbuf, zbound, header, "", out);

    for (uint16_t f = 1; ok && f < spr->frame_count; f++) {
        uint16_t delay = pixy_sprite_delay_ms(spr, f);
        snprintf(header, sizeof(header), "a=f,i=%u,f=32,o=z,s=%u,v=%u,z=%u,X=1,q=2", image_id,
                 spr->width, spr->height, delay);
        ok = encode_frame(spr, f, rgba, zbuf, zbound, header, "a=f,", out);
    }

    if (ok && spr->frame_count > 1) {
        uint16_t delay0 = pixy_sprite_delay_ms(spr, 0);
        ok = pixy_buf_fmt(out, "\033_Ga=a,i=%u,r=1,z=%u,q=2;\033\\", image_id, delay0) &&
             pixy_buf_fmt(out, "\033_Ga=a,i=%u,s=3,v=1,q=2;\033\\", image_id);
    }

    free(rgba);
    free(zbuf);
    return ok;
}

bool pixy_kitty_encode_frame(const PixyPixelSprite *spr, uint16_t frame, uint32_t image_id,
                             uint16_t cols, uint16_t rows, PixyBuf *out) {
    if (!spr || frame >= spr->frame_count || cols == 0 || rows == 0) return false;
    size_t rgba_len = (size_t)spr->width * (size_t)spr->height * 4u;
    unsigned char *rgba = malloc(rgba_len);
    mz_ulong zbound = mz_compressBound((mz_ulong)rgba_len);
    unsigned char *zbuf = malloc((size_t)(zbound ? zbound : 1));
    if (!rgba || !zbuf) {
        free(rgba);
        free(zbuf);
        return false;
    }

    char header[160];
    snprintf(header, sizeof(header), "a=T,f=32,o=z,s=%u,v=%u,c=%u,r=%u,i=%u,C=1,q=2", spr->width,
             spr->height, cols, rows, image_id);
    bool ok = encode_frame(spr, frame, rgba, zbuf, zbound, header, "", out);

    free(rgba);
    free(zbuf);
    return ok;
}
