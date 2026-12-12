/* Sprite packs (`PIXYPK2` on disk). */
#include "pixy.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "miniz.h"

#define PACK_MAGIC "PIXYPK2\0"
#define PACK_HEADER 60
#define MAX_PACK_SIZE (256u * 1024u * 1024u)
#define MAX_INDEX_SIZE (16u * 1024u * 1024u)
#define MAX_META_SIZE (64u * 1024u)
#define MAX_ITEMS 16384u
#define MAX_ITEM_SIZE (1024u * 1024u)

static uint64_t fnv1a_init(void) {
    return 1469598103934665603ULL;
}

static uint64_t fnv1a_update(uint64_t hash, const unsigned char *bytes, size_t len) {
    for (size_t i = 0; i < len; i++) {
        hash ^= bytes[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static uint64_t fnv1a(const unsigned char *bytes, size_t len) {
    return fnv1a_update(fnv1a_init(), bytes, len);
}

static uint32_t read_be32(const unsigned char *at) {
    return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

static uint64_t read_be64(const unsigned char *at) {
    uint64_t value = 0;
    for (int i = 0; i < 8; i++) value = (value << 8) | at[i];
    return value;
}

static void write_be16(PixyBuf *buf, uint16_t value) {
    char bytes[2] = {(char)(value >> 8), (char)value};
    pixy_buf_add(buf, bytes, 2);
}

static void write_be32(PixyBuf *buf, uint32_t value) {
    char bytes[4] = {(char)(value >> 24), (char)(value >> 16), (char)(value >> 8), (char)value};
    pixy_buf_add(buf, bytes, 4);
}

static void write_be64(PixyBuf *buf, uint64_t value) {
    char bytes[8];
    for (int i = 0; i < 8; i++) bytes[i] = (char)(value >> (56 - i * 8));
    pixy_buf_add(buf, bytes, 8);
}

static unsigned char *inflate_raw(const unsigned char *bytes, size_t len, size_t raw_size) {
    if (raw_size > MAX_ITEM_SIZE) return NULL;
    unsigned char *out = malloc(raw_size + 1);
    if (!out) return NULL;
    size_t written = tinfl_decompress_mem_to_mem(out, raw_size, bytes, len, 0);
    if (written == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED || written != raw_size) {
        free(out);
        return NULL;
    }
    out[raw_size] = '\0';
    return out;
}

/* ---------------------------------------------------------- pixypack v2 */

typedef struct {
    char name[256];
    uint32_t raw_size;
    uint32_t stored_size;
    uint64_t checksum;
    uint64_t offset;
} IndexEntry;

typedef struct {
    FILE *file;
    char source[256];
    char license[256];
    char attribution[256];
    uint64_t data_start;
    uint64_t data_len;
    uint64_t content_hash;
    IndexEntry *entries;
    size_t count;
} PackIndex;

static void pack_index_close(PackIndex *idx) {
    if (idx->file) fclose(idx->file);
    free(idx->entries);
    memset(idx, 0, sizeof(*idx));
}

static bool read_exact(FILE *file, void *buf, size_t len) {
    return len == 0 || fread(buf, 1, len, file) == len;
}

static bool pack_index_open(const char *path, PackIndex *out) {
    memset(out, 0, sizeof(*out));
    FILE *file = fopen(path, "rb");
    if (!file) {
        pixy_fail(PIXY_EXIT_TRANSPORT, "failed to read %s: %s", path, strerror(errno));
        return false;
    }
    struct stat info;
    if (fstat(fileno(file), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < PACK_HEADER ||
        (uint64_t)info.st_size > MAX_PACK_SIZE) {
        fclose(file);
        pixy_fail(PIXY_EXIT_TRANSPORT, "%s is not a valid pixy pack", path);
        return false;
    }
    uint64_t file_len = (uint64_t)info.st_size;

    unsigned char header[PACK_HEADER];
    if (!read_exact(file, header, PACK_HEADER) || memcmp(header, PACK_MAGIC, 8) != 0 ||
        read_be32(header + 8) != 2) {
        fclose(file);
        pixy_fail(PIXY_EXIT_TRANSPORT, "%s is not a pixy pack", path);
        return false;
    }

    uint32_t count = read_be32(header + 12);
    uint32_t source_len = read_be32(header + 16);
    uint32_t license_len = read_be32(header + 20);
    uint32_t attribution_len = read_be32(header + 24);
    uint64_t index_len = read_be64(header + 28);
    uint64_t data_len = read_be64(header + 36);
    uint64_t index_hash = read_be64(header + 44);
    uint64_t content_hash = read_be64(header + 52);

    uint64_t meta_len = (uint64_t)source_len + license_len + attribution_len;
    if (count > MAX_ITEMS || meta_len > MAX_META_SIZE || index_len > MAX_INDEX_SIZE ||
        PACK_HEADER + meta_len + index_len + data_len > file_len) {
        fclose(file);
        pixy_fail(PIXY_EXIT_TRANSPORT, "%s is truncated", path);
        return false;
    }

    unsigned char *meta = malloc((size_t)(meta_len ? meta_len : 1));
    unsigned char *index = malloc((size_t)(index_len ? index_len : 1));
    if (!meta || !index) {
        free(meta);
        free(index);
        fclose(file);
        pixy_fail(PIXY_EXIT_TRANSPORT, "out of memory");
        return false;
    }
    if (!read_exact(file, meta, (size_t)meta_len) || !read_exact(file, index, (size_t)index_len)) {
        free(meta);
        free(index);
        fclose(file);
        pixy_fail(PIXY_EXIT_TRANSPORT, "%s is truncated", path);
        return false;
    }
    if (fnv1a(index, (size_t)index_len) != index_hash) {
        free(meta);
        free(index);
        fclose(file);
        pixy_fail(PIXY_EXIT_TRANSPORT, "%s has a corrupt index", path);
        return false;
    }

    size_t at = 0;
    memcpy(out->source, meta + at,
           source_len < sizeof(out->source) - 1 ? source_len : sizeof(out->source) - 1);
    at += source_len;
    memcpy(out->license, meta + at,
           license_len < sizeof(out->license) - 1 ? license_len : sizeof(out->license) - 1);
    at += license_len;
    memcpy(out->attribution, meta + at,
           attribution_len < sizeof(out->attribution) - 1 ? attribution_len
                                                          : sizeof(out->attribution) - 1);
    free(meta);

    out->entries = calloc(count ? count : 1, sizeof(IndexEntry));
    if (!out->entries) {
        free(index);
        fclose(file);
        pixy_fail(PIXY_EXIT_TRANSPORT, "out of memory");
        return false;
    }
    size_t cursor = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (cursor + 26 > index_len) break;
        uint16_t name_len = (uint16_t)((index[cursor] << 8) | index[cursor + 1]);
        uint32_t raw_size = read_be32(index + cursor + 2);
        uint32_t stored_size = read_be32(index + cursor + 6);
        uint64_t checksum = read_be64(index + cursor + 10);
        uint64_t offset = read_be64(index + cursor + 18);
        cursor += 26;
        if (cursor + name_len > index_len || offset + stored_size > data_len) break;
        IndexEntry *entry = &out->entries[out->count];
        size_t copy = name_len < sizeof(entry->name) - 1 ? name_len : sizeof(entry->name) - 1;
        memcpy(entry->name, index + cursor, copy);
        entry->name[copy] = '\0';
        cursor += name_len;
        entry->raw_size = raw_size;
        entry->stored_size = stored_size;
        entry->checksum = checksum;
        entry->offset = offset;
        out->count++;
    }
    free(index);

    if (out->count != count) {
        free(out->entries);
        fclose(file);
        memset(out, 0, sizeof(*out));
        pixy_fail(PIXY_EXIT_TRANSPORT, "%s has a truncated index", path);
        return false;
    }
    out->file = file;
    out->data_start = PACK_HEADER + meta_len + index_len;
    out->data_len = data_len;
    out->content_hash = content_hash;
    return true;
}

static unsigned char *read_entry_bytes(PackIndex *idx, const IndexEntry *entry,
                                       unsigned char **stored_out) {
    if (entry->stored_size > MAX_ITEM_SIZE * 2 || entry->raw_size > MAX_ITEM_SIZE) return NULL;
    if (fseeko(idx->file, (off_t)(idx->data_start + entry->offset), SEEK_SET) != 0) return NULL;
    unsigned char *stored = malloc(entry->stored_size ? entry->stored_size : 1);
    if (!stored) return NULL;
    if (!read_exact(idx->file, stored, entry->stored_size)) {
        free(stored);
        return NULL;
    }
    unsigned char *raw = inflate_raw(stored, entry->stored_size, entry->raw_size);
    if (stored_out) {
        *stored_out = stored;
    } else {
        free(stored);
    }
    if (!raw) return NULL;
    if (fnv1a(raw, entry->raw_size) != entry->checksum) {
        free(raw);
        return NULL;
    }
    return raw;
}

static bool fill_pack_meta(const PackIndex *idx, PixyPack *out) {
    memset(out, 0, sizeof(*out));
    memcpy(out->source, idx->source, sizeof(out->source));
    memcpy(out->license, idx->license, sizeof(out->license));
    memcpy(out->attribution, idx->attribution, sizeof(out->attribution));
    out->items = calloc(idx->count ? idx->count : 1, sizeof(PixyPackItem));
    if (!out->items) {
        pixy_fail(PIXY_EXIT_TRANSPORT, "out of memory");
        return false;
    }
    for (size_t i = 0; i < idx->count; i++) {
        memcpy(out->items[i].name, idx->entries[i].name, sizeof(out->items[i].name));
        out->items[i].raw_size = idx->entries[i].raw_size;
        out->items[i].checksum = idx->entries[i].checksum;
    }
    out->count = idx->count;
    return true;
}

bool pixy_pack_index(const char *path, PixyPack *out) {
    PackIndex idx;
    if (!pack_index_open(path, &idx)) return false;
    bool ok = fill_pack_meta(&idx, out);
    pack_index_close(&idx);
    return ok;
}

bool pixy_pack_load(const char *path, PixyPack *out) {
    PackIndex idx;
    if (!pack_index_open(path, &idx)) return false;
    if (!fill_pack_meta(&idx, out)) {
        pack_index_close(&idx);
        return false;
    }
    for (size_t i = 0; i < idx.count; i++) {
        unsigned char *raw = read_entry_bytes(&idx, &idx.entries[i], NULL);
        out->items[i].bytes = raw;
        out->items[i].len = raw ? idx.entries[i].raw_size : 0;
    }
    pack_index_close(&idx);
    return true;
}

bool pixy_pack_check(const char *path, size_t *count_out) {
    PackIndex idx;
    if (!pack_index_open(path, &idx)) return false;
    uint64_t content_hash = fnv1a_init();
    for (size_t i = 0; i < idx.count; i++) {
        const IndexEntry *entry = &idx.entries[i];
        unsigned char *stored = NULL;
        unsigned char *raw = read_entry_bytes(&idx, entry, &stored);
        if (!raw) {
            free(stored);
            pack_index_close(&idx);
            pixy_fail(PIXY_EXIT_TRANSPORT, "%s: corrupt item '%s'", path, entry->name);
            return false;
        }
        content_hash =
            fnv1a_update(content_hash, (const unsigned char *)entry->name, strlen(entry->name));
        unsigned char be[8];
        for (int b = 0; b < 8; b++)
            be[b] = (unsigned char)((uint64_t)entry->stored_size >> (56 - b * 8));
        content_hash = fnv1a_update(content_hash, be, 8);
        content_hash = fnv1a_update(content_hash, stored, entry->stored_size);
        free(stored);
        free(raw);
    }
    size_t count = idx.count;
    uint64_t expected_hash = idx.content_hash;
    pack_index_close(&idx);
    if (content_hash != expected_hash) {
        pixy_fail(PIXY_EXIT_TRANSPORT, "%s has a corrupt content checksum", path);
        return false;
    }
    if (count_out) *count_out = count;
    return true;
}

unsigned char *pixy_pack_read_item(const char *path, const char *name, size_t *len) {
    if (!path || !name || !*name) return NULL;
    PackIndex idx;
    if (!pack_index_open(path, &idx)) {
        pixy_clear_error();
        return NULL;
    }
    const IndexEntry *found = NULL;
    size_t lo = 0, hi = idx.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int cmp = strcmp(idx.entries[mid].name, name);
        if (cmp == 0) {
            found = &idx.entries[mid];
            break;
        }
        if (cmp < 0) lo = mid + 1;
        else hi = mid;
    }
    if (!found) {
        for (size_t i = 0; i < idx.count; i++) {
            if (strcmp(idx.entries[i].name, name) == 0) {
                found = &idx.entries[i];
                break;
            }
        }
    }
    unsigned char *raw = NULL;
    if (found) {
        raw = read_entry_bytes(&idx, found, NULL);
        if (raw && len) *len = found->raw_size;
    }
    pack_index_close(&idx);
    return raw;
}

void pixy_pack_free(PixyPack *pack) {
    for (size_t i = 0; i < pack->count; i++) free(pack->items[i].bytes);
    free(pack->items);
    pack->items = NULL;
    pack->count = 0;
}

/* ------------------------------------------------------------------ build */

typedef struct {
    char name[256];
    unsigned char *raw;
    size_t raw_len;
    unsigned char *stored;
    size_t stored_len;
    uint64_t checksum;
} BuildItem;

static int compare_items(const void *left, const void *right) {
    return strcmp(((const BuildItem *)left)->name, ((const BuildItem *)right)->name);
}

static bool collect(const char *root, const char *prefix, BuildItem **items, size_t *count,
                    size_t *cap) {
    char directory[4096];
    snprintf(directory, sizeof(directory), "%s%s%s", root, prefix[0] ? "/" : "", prefix);
    DIR *dir = opendir(directory);
    if (!dir) return false;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] == '.') continue;
        char relative[512];
        snprintf(relative, sizeof(relative), "%s%s%s", prefix, prefix[0] ? "/" : "", entry->d_name);
        char full[4096];
        snprintf(full, sizeof(full), "%s/%s", root, relative);
        struct stat info;
        if (lstat(full, &info) != 0) continue;
        if (S_ISDIR(info.st_mode)) {
            collect(root, relative, items, count, cap);
            continue;
        }
        if (!S_ISREG(info.st_mode)) continue;
        if (*count >= MAX_ITEMS) continue;
        FILE *file = fopen(full, "rb");
        if (!file) continue;
        unsigned char *raw = malloc(MAX_ITEM_SIZE + 1);
        if (!raw) {
            fclose(file);
            continue;
        }
        size_t got = fread(raw, 1, MAX_ITEM_SIZE + 1, file);
        fclose(file);
        if (got > MAX_ITEM_SIZE) {
            free(raw);
            continue;
        }
        if (*count == *cap) {
            *cap = *cap ? *cap * 2 : 128;
            BuildItem *grown = realloc(*items, *cap * sizeof(BuildItem));
            if (!grown) {
                free(raw);
                closedir(dir);
                return false;
            }
            *items = grown;
        }
        BuildItem *item = &(*items)[*count];
        memset(item, 0, sizeof(*item));
        size_t name_len = strlen(relative);
        if (name_len >= sizeof(item->name)) {
            free(raw);
            continue;
        }
        memcpy(item->name, relative, name_len + 1);
        item->raw = raw;
        item->raw_len = got;
        item->checksum = fnv1a(raw, got);
        mz_ulong bound = mz_compressBound((mz_ulong)got);
        item->stored = malloc(bound ? bound : 1);
        mz_ulong stored_len = bound;
        if (!item->stored || mz_compress2(item->stored, &stored_len, raw, (mz_ulong)got,
                                          MZ_BEST_COMPRESSION) != MZ_OK) {
            free(item->stored);
            free(raw);
            continue;
        }
        /* Strip the two zlib header bytes and four-byte adler tail for raw deflate. */
        item->stored_len = stored_len - 6;
        memmove(item->stored, item->stored + 2, item->stored_len);
        free(raw);
        item->raw = NULL;
        (*count)++;
    }
    closedir(dir);
    return true;
}

bool pixy_pack_build(const char *directory, const char *output, const char *source,
                     const char *license, const char *attribution) {
    BuildItem *items = NULL;
    size_t count = 0, cap = 0;
    if (!collect(directory, "", &items, &count, &cap) || count == 0) {
        pixy_fail(PIXY_EXIT_USAGE, "no items under %s", directory);
        return false;
    }
    qsort(items, count, sizeof(BuildItem), compare_items);

    PixyBuf index = {0};
    uint64_t offset = 0;
    uint64_t content_hash = fnv1a_init();
    for (size_t i = 0; i < count; i++) {
        size_t name_len = strlen(items[i].name);
        write_be16(&index, (uint16_t)name_len);
        write_be32(&index, (uint32_t)items[i].raw_len);
        write_be32(&index, (uint32_t)items[i].stored_len);
        write_be64(&index, items[i].checksum);
        write_be64(&index, offset);
        pixy_buf_str(&index, items[i].name);
        offset += items[i].stored_len;

        content_hash = fnv1a_update(content_hash, (const unsigned char *)items[i].name, name_len);
        unsigned char be[8];
        for (int b = 0; b < 8; b++)
            be[b] = (unsigned char)((uint64_t)items[i].stored_len >> (56 - b * 8));
        content_hash = fnv1a_update(content_hash, be, 8);
        content_hash = fnv1a_update(content_hash, items[i].stored, items[i].stored_len);
    }

    PixyBuf head = {0};
    pixy_buf_add(&head, PACK_MAGIC, 8);
    write_be32(&head, 2);
    write_be32(&head, (uint32_t)count);
    write_be32(&head, (uint32_t)strlen(source));
    write_be32(&head, (uint32_t)strlen(license));
    write_be32(&head, (uint32_t)strlen(attribution));
    write_be64(&head, (uint64_t)index.len);
    write_be64(&head, offset);
    write_be64(&head, fnv1a((const unsigned char *)index.data, index.len));
    write_be64(&head, content_hash);
    pixy_buf_str(&head, source);
    pixy_buf_str(&head, license);
    pixy_buf_str(&head, attribution);
    pixy_buf_add(&head, index.data, index.len);

    bool ok = false;
    FILE *file = fopen(output, "wb");
    if (file) {
        ok = fwrite(head.data, 1, head.len, file) == head.len;
        for (size_t i = 0; ok && i < count; i++) {
            if (items[i].stored_len)
                ok = fwrite(items[i].stored, 1, items[i].stored_len, file) == items[i].stored_len;
        }
        if (fclose(file) != 0) ok = false;
    }
    if (!ok) pixy_fail(PIXY_EXIT_TRANSPORT, "failed to write %s", output);

    for (size_t i = 0; i < count; i++) {
        free(items[i].raw);
        free(items[i].stored);
    }
    free(items);
    pixy_buf_free(&index);
    pixy_buf_free(&head);
    return ok;
}
