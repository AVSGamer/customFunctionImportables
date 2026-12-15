#define _POSIX_C_SOURCE 200809L
#include "curby.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef CURBY_USE_CURL
#include <curl/curl.h>
#endif

/* =========================================================================
 * Chain Alias & CID Resolution
 * ========================================================================= */

static void str_to_lower_trimmed(const char *src, char *dst, size_t dst_cap) {
    if (!src || dst_cap == 0) return;
    while (*src && isspace((unsigned char)*src)) src++;
    size_t len = strlen(src);
    while (len > 0 && isspace((unsigned char)src[len - 1])) len--;
    if (len >= dst_cap) len = dst_cap - 1;
    for (size_t i = 0; i < len; i++) {
        dst[i] = (char)tolower((unsigned char)src[i]);
    }
    dst[len] = '\0';
}

CURBY_API curby_status_t curby_resolve_chain(
    const char *chain_input,
    char out_cid[128],
    char out_label[96]
) {
    if (!out_cid || !out_label) return CURBY_ERR_INVALID_ARG;

    char norm[256] = {0};
    if (chain_input) {
        str_to_lower_trimmed(chain_input, norm, sizeof(norm));
    }

    if (norm[0] == '\0' || strcmp(norm, "1") == 0 ||
        strcmp(norm, "curby-rng") == 0 || strcmp(norm, "rng") == 0 ||
        strcmp(norm, "default") == 0 || strcmp(norm, CURBY_CHAIN_RNG) == 0) {
        snprintf(out_cid, 128, "%s", CURBY_CHAIN_RNG);
    snprintf(out_label, 96, "curby-rng (Classical 60s Beacon - Default)");
    return CURBY_OK;
        }

        if (strcmp(norm, "2") == 0 || strcmp(norm, "drand") == 0 ||
            strcmp(norm, "drand-mirror") == 0 || strcmp(norm, CURBY_CHAIN_DRAND) == 0) {
            snprintf(out_cid, 128, "%s", CURBY_CHAIN_DRAND);
        snprintf(out_label, 96, "drand-mirror (No ISO timestamp; uses round/index)");
        return CURBY_OK;
            }

            if (strcmp(norm, "3") == 0 || strcmp(norm, "curby-q") == 0 ||
                strcmp(norm, "quantum") == 0 || strcmp(norm, "dirng") == 0 ||
                strcmp(norm, CURBY_CHAIN_QUANTUM) == 0) {
                snprintf(out_cid, 128, "%s", CURBY_CHAIN_QUANTUM);
            snprintf(out_label, 96, "curby-q (Quantum DIRNG - Historical/Paused)");
            return CURBY_OK;
                }

                if (strcmp(norm, "4") == 0 || strcmp(norm, "bell") == 0 ||
                    strcmp(norm, "nist-bell") == 0 || strcmp(norm, "nist-bell-experiment") == 0 ||
                    strcmp(norm, CURBY_CHAIN_BELL) == 0) {
                    snprintf(out_cid, 128, "%s", CURBY_CHAIN_BELL);
                snprintf(out_label, 96, "nist-bell-experiment (Historical/Paused)");
                return CURBY_OK;
                    }

                    if (strcmp(norm, "5") == 0 || strcmp(norm, "timestamp") == 0 ||
                        strcmp(norm, "curby-timestamp") == 0 || strcmp(norm, "tsa") == 0 ||
                        strcmp(norm, CURBY_CHAIN_TIMESTAMP) == 0) {
                        snprintf(out_cid, 128, "%s", CURBY_CHAIN_TIMESTAMP);
                    snprintf(out_label, 96, "curby-timestamp (RFC 3161 TSA; no ISO timestamp)");
                    return CURBY_OK;
                        }

                        if (strcmp(norm, "6") == 0 || strcmp(norm, "seam") == 0 ||
                            strcmp(norm, "seam-chain") == 0 || strcmp(norm, CURBY_CHAIN_SEAM) == 0) {
                            snprintf(out_cid, 128, "%s", CURBY_CHAIN_SEAM);
                        snprintf(out_label, 96, "seam (ES256 separator chain)");
                        return CURBY_OK;
                            }

                            if (strcmp(norm, "7") == 0 || strcmp(norm, "weather") == 0 ||
                                strcmp(norm, "weather-chain") == 0 || strcmp(norm, CURBY_CHAIN_WEATHER) == 0) {
                                snprintf(out_cid, 128, "%s", CURBY_CHAIN_WEATHER);
                            snprintf(out_label, 96, "weather (ES256 Boulder weather; Unix 'dt')");
                            return CURBY_OK;
                                }

                                if (strncmp(norm, "bafy", 4) == 0 && strlen(norm) < 128) {
                                    snprintf(out_cid, 128, "%s", norm);
                                    snprintf(out_label, 96, "custom-cid (%.16s...)", norm);
                                    return CURBY_OK;
                                }

                                return CURBY_ERR_UNKNOWN_CHAIN;
}

/* =========================================================================
 * Open-Addressed Hash Table for OP_MAP & NUM_MAP
 * ========================================================================= */

typedef struct {
    char *key;
    char op;      /* '+', '-', '*', '^', or '\0' if unset */
    int digit;    /* 0..9, or -1 if unset */
} curby_entry_t;

struct curby_map {
    int chunk_size;
    size_t capacity;
    size_t count;
    curby_entry_t *entries;
};

static uint64_t fnv1a_hash(const char *s, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint8_t)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static curby_status_t map_resize(curby_map_t *map, size_t new_cap) {
    curby_entry_t *new_entries = (curby_entry_t *)calloc(new_cap, sizeof(curby_entry_t));
    if (!new_entries) return CURBY_ERR_OOM;

    for (size_t i = 0; i < new_cap; i++) {
        new_entries[i].digit = -1;
    }

    if (map->entries) {
        for (size_t i = 0; i < map->capacity; i++) {
            curby_entry_t *old = &map->entries[i];
            if (old->key) {
                size_t len = strlen(old->key);
                size_t idx = (size_t)(fnv1a_hash(old->key, len) & (new_cap - 1));
                while (new_entries[idx].key) {
                    idx = (idx + 1) & (new_cap - 1);
                }
                new_entries[idx] = *old;
            }
        }
        free(map->entries);
    }

    map->entries = new_entries;
    map->capacity = new_cap;
    return CURBY_OK;
}

static curby_entry_t *map_upsert(curby_map_t *map, const char *key, size_t key_len) {
    if (map->capacity == 0 || (map->count + 1) * 10 >= map->capacity * 7) {
        size_t next_cap = map->capacity == 0 ? 1024 : map->capacity * 2;
        if (map_resize(map, next_cap) != CURBY_OK) return NULL;
    }

    size_t idx = (size_t)(fnv1a_hash(key, key_len) & (map->capacity - 1));
    while (map->entries[idx].key) {
        if (strncmp(map->entries[idx].key, key, key_len) == 0 &&
            map->entries[idx].key[key_len] == '\0') {
            return &map->entries[idx];
            }
            idx = (idx + 1) & (map->capacity - 1);
    }

    char *dup = (char *)malloc(key_len + 1);
    if (!dup) return NULL;
    memcpy(dup, key, key_len);
    dup[key_len] = '\0';

    map->entries[idx].key = dup;
    map->entries[idx].op = '\0';
    map->entries[idx].digit = -1;
    map->count++;
    return &map->entries[idx];
}

static const curby_entry_t *map_find(const curby_map_t *map, const char *key, size_t key_len) {
    if (!map || map->capacity == 0) return NULL;
    size_t idx = (size_t)(fnv1a_hash(key, key_len) & (map->capacity - 1));
    size_t start = idx;
    while (map->entries[idx].key) {
        if (strncmp(map->entries[idx].key, key, key_len) == 0 &&
            map->entries[idx].key[key_len] == '\0') {
            return &map->entries[idx];
            }
            idx = (idx + 1) & (map->capacity - 1);
        if (idx == start) break;
    }
    return NULL;
}

/* =========================================================================
 * Mapping File Parser (pair_mappings.conf)
 * ========================================================================= */

CURBY_API curby_status_t curby_load_mapping(const char *map_path, curby_map_t **out_map) {
    if (!out_map) return CURBY_ERR_INVALID_ARG;
    *out_map = NULL;

    const char *path = (map_path && map_path[0] != '\0') ? map_path : CURBY_DEFAULT_MAP_PATH;
    FILE *fp = fopen(path, "rb");
    if (!fp) return CURBY_ERR_IO;

    curby_map_t *map = (curby_map_t *)calloc(1, sizeof(curby_map_t));
    if (!map) {
        fclose(fp);
        return CURBY_ERR_OOM;
    }
    map->chunk_size = 2;

    enum { SEC_NONE = 0, SEC_OP = 1, SEC_NUM = 2 } section = SEC_NONE;
    char line[2048];

    while (fgets(line, sizeof(line), fp)) {
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0' || *p == '#') continue;

        char *cs = strstr(p, "CHUNK_SIZE=");
        if (cs) {
            int val = (int)strtol(cs + 11, NULL, 10);
            if (val > 0) map->chunk_size = val;
            continue;
        }

        if (strstr(p, "OP_MAP=(")) {
            section = SEC_OP;
            continue;
        }
        if (strstr(p, "NUM_MAP=(")) {
            section = SEC_NUM;
            continue;
        }
        if (*p == ')') {
            section = SEC_NONE;
            continue;
        }

        int target_sec = section;
        char *cursor = p;
        if (strncmp(cursor, "OP_MAP[", 7) == 0) {
            target_sec = SEC_OP;
            cursor += 6;
        } else if (strncmp(cursor, "NUM_MAP[", 8) == 0) {
            target_sec = SEC_NUM;
            cursor += 7;
        }

        if (target_sec != SEC_NONE && *cursor == '[') {
            char *q1 = strchr(cursor, '"');
            if (!q1) continue;
            char *q2 = strchr(q1 + 1, '"');
            if (!q2) continue;

            size_t key_len = (size_t)(q2 - (q1 + 1));
            char *eq = strchr(q2 + 1, '=');
            if (!eq) continue;

            char *v1 = strchr(eq + 1, '"');
            if (!v1) continue;
            char *v2 = strchr(v1 + 1, '"');
            if (!v2 || v2 == v1 + 1) continue;

            curby_entry_t *entry = map_upsert(map, q1 + 1, key_len);
            if (!entry) {
                curby_free_mapping(map);
                fclose(fp);
                return CURBY_ERR_OOM;
            }

            if (target_sec == SEC_OP) {
                entry->op = *(v1 + 1);
            } else if (target_sec == SEC_NUM) {
                if (isdigit((unsigned char)*(v1 + 1))) {
                    entry->digit = *(v1 + 1) - '0';
                }
            }
        }
    }

    fclose(fp);

    if (map->count == 0) {
        curby_free_mapping(map);
        return CURBY_ERR_PARSE_MAP;
    }

    *out_map = map;
    return CURBY_OK;
}

CURBY_API int curby_map_chunk_size(const curby_map_t *map) {
    return map ? map->chunk_size : -1;
}

CURBY_API void curby_free_mapping(curby_map_t *map) {
    if (!map) return;
    if (map->entries) {
        for (size_t i = 0; i < map->capacity; i++) {
            free(map->entries[i].key);
        }
        free(map->entries);
    }
    free(map);
}

/* =========================================================================
 * Multi-Chain Pulse Payload Decoder (DAG-JSON + Base32 CIDv1 & Binary CAR)
 * ========================================================================= */

static int base32_char_val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a';
    if (c >= '2' && c <= '7') return (c - '2') + 26;
    return -1;
}

static size_t base32_decode(const char *src, size_t src_len, uint8_t *dst, size_t dst_cap) {
    uint32_t buffer = 0;
    int bits_left = 0;
    size_t count = 0;

    for (size_t i = 0; i < src_len; i++) {
        if (src[i] == '=' || isspace((unsigned char)src[i])) continue;
        int val = base32_char_val(src[i]);
        if (val < 0) return 0;

        buffer = (buffer << 5) | (uint32_t)val;
        bits_left += 5;
        if (bits_left >= 8) {
            if (count >= dst_cap) return 0;
            dst[count++] = (uint8_t)((buffer >> (bits_left - 8)) & 0xFFU);
            bits_left -= 8;
        }
    }
    return count;
}

static void digest_to_hex(const uint8_t digest[CURBY_DIGEST_BYTES], char out_hex[CURBY_HEX_LEN + 1]) {
    static const char hex_chars[] = "0123456789abcdef";
    for (size_t i = 0; i < CURBY_DIGEST_BYTES; i++) {
        out_hex[i * 2]     = hex_chars[(digest[i] >> 4) & 0x0F];
        out_hex[i * 2 + 1] = hex_chars[digest[i] & 0x0F];
    }
    out_hex[CURBY_HEX_LEN] = '\0';
}

static int64_t utc_tm_to_epoch(int year, int mon, int day, int hour, int min, int sec) {
    int y = year - (mon <= 2 ? 1 : 0);
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned m = (unsigned)mon;
    unsigned doy = (153 * (m + (m > 2 ? (unsigned)-3 : 9)) + 2) / 5 + (unsigned)day - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t days = (int64_t)era * 146097 + (int64_t)doe - 719468;
    return days * 86400 + hour * 3600 + min * 60 + sec;
}

static void epoch_to_iso8601_utc(int64_t epoch, char out_iso[64]) {
    time_t t = (time_t)epoch;
    struct tm utc_tm;
    #if defined(_WIN32)
    gmtime_s(&utc_tm, &t);
    #else
    gmtime_r(&t, &utc_tm);
    #endif
    strftime(out_iso, 64, "%Y-%m-%dT%H:%M:%SZ", &utc_tm);
}

static int64_t parse_iso8601_utc(const char *ts) {
    int year = 0, mon = 0, day = 0, hour = 0, min = 0, sec = 0;
    if (sscanf(ts, "%d-%d-%dT%d:%d:%d", &year, &mon, &day, &hour, &min, &sec) >= 6) {
        return utc_tm_to_epoch(year, mon, day, hour, min, sec);
    }
    return 0;
}

static const char *find_json_key(const char *json, size_t len, const char *key) {
    char pattern[128];
    int plen = snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    if (plen <= 0 || (size_t)plen >= sizeof(pattern)) return NULL;

    const char *end = json + len;
    const char *p = json;
    while (p < end - plen) {
        if (memcmp(p, pattern, (size_t)plen) == 0) {
            const char *colon = p + plen;
            while (colon < end && isspace((unsigned char)*colon)) colon++;
            if (colon < end && *colon == ':') {
                colon++;
                while (colon < end && isspace((unsigned char)*colon)) colon++;
                return colon;
            }
        }
        p++;
    }
    return NULL;
}

CURBY_API curby_status_t curby_parse_pulse(
    const uint8_t *raw_bytes,
    size_t raw_len,
    uint64_t fallback_index,
    curby_pulse_t *out_pulse
) {
    if (!raw_bytes || raw_len == 0 || !out_pulse) return CURBY_ERR_INVALID_ARG;
    memset(out_pulse, 0, sizeof(*out_pulse));

    size_t start = 0;
    while (start < raw_len && isspace((unsigned char)raw_bytes[start])) start++;

    bool parsed_digest = false;

    if (start < raw_len && (raw_bytes[start] == '{' || raw_bytes[start] == '[')) {
        const char *json = (const char *)raw_bytes;

        /* 1. Index extraction: standard 'index', or fallback to drand 'round' */
        const char *idx_val = find_json_key(json, raw_len, "index");
        if (!idx_val || !isdigit((unsigned char)*idx_val)) {
            idx_val = find_json_key(json, raw_len, "round");
        }
        if (idx_val && isdigit((unsigned char)*idx_val)) {
            out_pulse->index = strtoull(idx_val, NULL, 10);
        } else {
            out_pulse->index = fallback_index;
        }

        /* 2. Timestamp extraction across chain schemas */
        const char *ts_val = find_json_key(json, raw_len, "timestamp");
        if (ts_val && *ts_val == '"') {
            const char *ts_end = (const char *)memchr(ts_val + 1, '"', (size_t)((json + raw_len) - (ts_val + 1)));
            if (ts_end) {
                size_t tlen = (size_t)(ts_end - (ts_val + 1));
                if (tlen >= sizeof(out_pulse->timestamp_iso)) tlen = sizeof(out_pulse->timestamp_iso) - 1;
                memcpy(out_pulse->timestamp_iso, ts_val + 1, tlen);
                out_pulse->timestamp_iso[tlen] = '\0';
                out_pulse->timestamp_unix = parse_iso8601_utc(out_pulse->timestamp_iso);
            }
        } else {
            /* Check weather chain OpenWeatherMap Unix integer 'dt' */
            const char *dt_val = find_json_key(json, raw_len, "dt");
            if (dt_val && isdigit((unsigned char)*dt_val)) {
                out_pulse->timestamp_unix = (int64_t)strtoll(dt_val, NULL, 10);
                epoch_to_iso8601_utc(out_pulse->timestamp_unix, out_pulse->timestamp_iso);
            } else if (find_json_key(json, raw_len, "timestampToken") ||
                find_json_key(json, raw_len, "tsa")) {
                snprintf(out_pulse->timestamp_iso, sizeof(out_pulse->timestamp_iso),
                         "unavailable (rfc3161-tsa-token)");
                } else {
                    snprintf(out_pulse->timestamp_iso, sizeof(out_pulse->timestamp_iso),
                             "unavailable (omitted-by-chain)");
                }
        }

        /* 3. Extract "/": "b..." CIDv1 string */
        const char *cid_val = find_json_key(json, raw_len, "/");
        if (cid_val && *cid_val == '"' && cid_val[1] == 'b') {
            const char *cid_end = (const char *)memchr(cid_val + 1, '"', (size_t)((json + raw_len) - (cid_val + 1)));
            if (cid_end) {
                size_t b32_len = (size_t)(cid_end - (cid_val + 2));
                uint8_t decoded[128];
                size_t dec_len = base32_decode(cid_val + 2, b32_len, decoded, sizeof(decoded));
                if (dec_len >= CURBY_DIGEST_BYTES) {
                    memcpy(out_pulse->digest, decoded + (dec_len - CURBY_DIGEST_BYTES), CURBY_DIGEST_BYTES);
                    parsed_digest = true;
                }
            }
        }
    }

    /* Binary IPLD CARv1 fallback */
    if (!parsed_digest && raw_len >= 4 + CURBY_DIGEST_BYTES) {
        for (size_t i = 0; i <= raw_len - (4 + CURBY_DIGEST_BYTES); i++) {
            if (raw_bytes[i] == 0x01 &&
                raw_bytes[i + 2] == 0x14 &&
                raw_bytes[i + 3] == 0x40) {
                memcpy(out_pulse->digest, raw_bytes + i + 4, CURBY_DIGEST_BYTES);
            out_pulse->index = fallback_index;
            snprintf(out_pulse->timestamp_iso, sizeof(out_pulse->timestamp_iso),
                     "unavailable (binary-car-payload)");
            out_pulse->timestamp_unix = 0;
            parsed_digest = true;
            break;
                }
        }
    }

    if (!parsed_digest) return CURBY_ERR_PARSE_PULSE;

    digest_to_hex(out_pulse->digest, out_pulse->hex_128);
    return CURBY_OK;
}

/* =========================================================================
 * Core 64-Bit Hash Computation & Verification
 * ========================================================================= */

CURBY_API curby_status_t curby_compute_hash(
    const curby_map_t *map,
    const curby_pulse_t *pulse,
    const char *password,
    int digits_per_factor,
    curby_result_t *out_result
) {
    if (!map || !pulse || !password || password[0] == '\0' || !out_result) {
        return CURBY_ERR_INVALID_ARG;
    }

    memset(out_result, 0, sizeof(*out_result));
    int digits = (digits_per_factor <= 0) ? 1 : digits_per_factor;
    int chunk_size = map->chunk_size;

    if (chunk_size <= 0 || chunk_size > CURBY_HEX_LEN) {
        return CURBY_ERR_PARSE_MAP;
    }

    int chunks_per_term = 1 + digits;
    int chars_per_term = chunk_size * chunks_per_term;
    int complete_terms = CURBY_HEX_LEN / chars_per_term;
    int used_chars = complete_terms * chars_per_term;

    if (complete_terms < 1) {
        return CURBY_ERR_TERM_OVERFLOW;
    }

    char *ops = (char *)malloc((size_t)complete_terms);
    uint64_t *factors = (uint64_t *)malloc((size_t)complete_terms * sizeof(uint64_t));
    if (!ops || !factors) {
        free(ops);
        free(factors);
        return CURBY_ERR_OOM;
    }

    for (int t = 0; t < complete_terms; t++) {
        size_t term_offset = (size_t)(t * chars_per_term);
        const curby_entry_t *op_entry = map_find(map, pulse->hex_128 + term_offset, (size_t)chunk_size);
        if (!op_entry || op_entry->op == '\0') {
            free(ops);
            free(factors);
            return CURBY_ERR_UNMAPPED_CHUNK;
        }
        ops[t] = op_entry->op;

        uint64_t factor_val = 0;
        for (int d = 1; d <= digits; d++) {
            size_t digit_offset = term_offset + (size_t)(d * chunk_size);
            const curby_entry_t *num_entry = map_find(map, pulse->hex_128 + digit_offset, (size_t)chunk_size);
            if (!num_entry || num_entry->digit < 0) {
                free(ops);
                free(factors);
                return CURBY_ERR_UNMAPPED_CHUNK;
            }
            factor_val = (factor_val * 10ULL) + (uint64_t)num_entry->digit;
        }
        factors[t] = factor_val;
    }

    size_t pw_len = strlen(password);
    uint64_t *vector = (uint64_t *)malloc(pw_len * sizeof(uint64_t));
    curby_char_step_t *steps = (curby_char_step_t *)calloc(pw_len, sizeof(curby_char_step_t));
    char *composite_hex = (char *)malloc(pw_len * 16 + 1);
    char *formatted_hash = (char *)malloc(pw_len * 16 + 96);

    if (!vector || !steps || !composite_hex || !formatted_hash) {
        free(ops);
        free(factors);
        free(vector);
        free(steps);
        free(composite_hex);
        free(formatted_hash);
        return CURBY_ERR_OOM;
    }

    uint64_t prev_acc = 0;
    for (size_t i = 0; i < pw_len; i++) {
        uint8_t ascii_val = (uint8_t)password[i];
        uint64_t acc = ((uint64_t)ascii_val) ^ prev_acc;

        for (int t = 0; t < complete_terms; t++) {
            switch (ops[t]) {
                case '+': acc = acc + factors[t]; break;
                case '-': acc = acc - factors[t]; break;
                case '*': acc = acc * factors[t]; break;
                case '^': acc = acc ^ factors[t]; break;
                default: break;
            }
        }

        prev_acc = acc;
        vector[i] = acc;

        steps[i].position = i + 1;
        steps[i].ascii_val = ascii_val;
        steps[i].result_u64 = acc;
        snprintf(steps[i].hex_block, sizeof(steps[i].hex_block), "%016llx", (unsigned long long)acc);
        memcpy(composite_hex + (i * 16), steps[i].hex_block, 16);
    }
    composite_hex[pw_len * 16] = '\0';

    snprintf(
        formatted_hash,
            pw_len * 16 + 96,
             "curby:%llu:c%d:d%d:%s",
             (unsigned long long)pulse->index,
             chunk_size,
             digits,
             composite_hex
    );

    free(ops);
    free(factors);

    out_result->status = CURBY_OK;
    snprintf(out_result->chain_cid, sizeof(out_result->chain_cid), "%s", CURBY_DEFAULT_CHAIN_CID);
    snprintf(out_result->chain_label, sizeof(out_result->chain_label), "curby-rng (Classical 60s Beacon - Default)");
    out_result->pulse_index = pulse->index;
    out_result->chunk_size = chunk_size;
    out_result->digits_per_factor = digits;
    out_result->complete_terms = complete_terms;
    out_result->used_hex_chars = used_chars;
    memcpy(out_result->pulse_hex, pulse->hex_128, CURBY_HEX_LEN + 1);
    memcpy(out_result->timestamp_iso, pulse->timestamp_iso, sizeof(out_result->timestamp_iso));
    out_result->timestamp_unix = pulse->timestamp_unix;
    out_result->char_count = pw_len;
    out_result->vector = vector;
    out_result->steps = steps;
    out_result->composite_hex = composite_hex;
    out_result->formatted_hash = formatted_hash;

    return CURBY_OK;
}

static bool parse_verify_header(
    const char *verify_str,
    uint64_t *out_pulse_idx,
    int *out_chunk_size,
    int *out_digits,
    const char **out_hex_blocks
) {
    if (!verify_str || strncmp(verify_str, "curby:", 6) != 0) return false;
    const char *p = verify_str + 6;
    char *endp = NULL;

    if (!isdigit((unsigned char)*p)) return false;
    uint64_t idx = strtoull(p, &endp, 10);
    if (!endp || strncmp(endp, ":c", 2) != 0) return false;

    p = endp + 2;
    if (!isdigit((unsigned char)*p)) return false;
    long chunk = strtol(p, &endp, 10);
    if (!endp || strncmp(endp, ":d", 2) != 0) return false;

    p = endp + 2;
    if (!isdigit((unsigned char)*p)) return false;
    long digits = strtol(p, &endp, 10);
    if (!endp || *endp != ':') return false;

    const char *blocks = endp + 1;
    if (*blocks == '\0') return false;
    for (const char *h = blocks; *h; h++) {
        if (!((*h >= '0' && *h <= '9') || (*h >= 'a' && *h <= 'f'))) return false;
    }

    *out_pulse_idx = idx;
    *out_chunk_size = (int)chunk;
    *out_digits = (int)digits;
    *out_hex_blocks = blocks;
    return true;
}

CURBY_API curby_status_t curby_hash_password_from_payload(
    const char *password,
    const uint8_t *raw_payload,
    size_t payload_len,
    uint64_t fallback_index,
    const char *map_path,
    int digits_per_factor,
    curby_result_t *out_result
) {
    if (!out_result) return CURBY_ERR_INVALID_ARG;
    memset(out_result, 0, sizeof(*out_result));

    curby_map_t *map = NULL;
    curby_status_t st = curby_load_mapping(map_path, &map);
    if (st != CURBY_OK) {
        out_result->status = st;
        return st;
    }

    curby_pulse_t pulse;
    st = curby_parse_pulse(raw_payload, payload_len, fallback_index, &pulse);
    if (st != CURBY_OK) {
        curby_free_mapping(map);
        out_result->status = st;
        return st;
    }

    st = curby_compute_hash(map, &pulse, password, digits_per_factor, out_result);
    curby_free_mapping(map);
    out_result->status = st;
    return st;
}

CURBY_API curby_status_t curby_verify_hash_from_payload(
    const char *password,
    const char *verify_hash_str,
    const uint8_t *raw_payload,
    size_t payload_len,
    const char *map_path,
    bool *out_is_match,
    curby_result_t *out_result
) {
    if (out_is_match) *out_is_match = false;
    if (!password || !verify_hash_str || !raw_payload) return CURBY_ERR_INVALID_ARG;

    uint64_t expected_idx = 0;
    int expected_chunk = 0;
    int expected_digits = 0;
    const char *expected_blocks = NULL;

    if (!parse_verify_header(verify_hash_str, &expected_idx, &expected_chunk, &expected_digits, &expected_blocks)) {
        return CURBY_ERR_INVALID_HASH_FMT;
    }

    curby_map_t *map = NULL;
    curby_status_t st = curby_load_mapping(map_path, &map);
    if (st != CURBY_OK) return st;

    if (map->chunk_size != expected_chunk) {
        curby_free_mapping(map);
        return CURBY_ERR_CHUNK_MISMATCH;
    }

    curby_pulse_t pulse;
    st = curby_parse_pulse(raw_payload, payload_len, expected_idx, &pulse);
    if (st != CURBY_OK) {
        curby_free_mapping(map);
        return st;
    }

    curby_result_t local_res;
    st = curby_compute_hash(map, &pulse, password, expected_digits, &local_res);
    curby_free_mapping(map);
    if (st != CURBY_OK) return st;

    bool matched = (strcmp(local_res.formatted_hash, verify_hash_str) == 0);
    if (out_is_match) *out_is_match = matched;

    if (out_result) {
        *out_result = local_res;
    } else {
        curby_free_result(&local_res);
    }

    return matched ? CURBY_OK : CURBY_ERR_VERIFY_MISMATCH;
}

/* =========================================================================
 * Optional libcurl HTTP Fetchers (-DCURBY_USE_CURL -lcurl)
 * ========================================================================= */

#ifdef CURBY_USE_CURL
typedef struct {
    uint8_t *data;
    size_t size;
} curl_buf_t;

static size_t curl_write_cb(void *contents, size_t size, size_t nmemb, void *userp) {
    size_t realsize = size * nmemb;
    curl_buf_t *mem = (curl_buf_t *)userp;
    uint8_t *ptr = (uint8_t *)realloc(mem->data, mem->size + realsize + 1);
    if (!ptr) return 0;
    mem->data = ptr;
    memcpy(mem->data + mem->size, contents, realsize);
    mem->size += realsize;
    mem->data[mem->size] = 0;
    return realsize;
}

static curby_status_t fetch_pulse_http(
    const char *chain_cid,
    const char *target,
    uint8_t **out_data,
    size_t *out_len
) {
    const char *base_host = getenv("CURBY_API_BASE_URL");
    if (!base_host || base_host[0] == '\0') base_host = CURBY_DEFAULT_API_HOST;

    const char *cid = (chain_cid && chain_cid[0] != '\0') ? chain_cid : CURBY_DEFAULT_CHAIN_CID;
    const char *tgt = (target && target[0] != '\0') ? target : "latest";
    char url[512];
    snprintf(url, sizeof(url), "%s/api/chains/%s/pulses/%s", base_host, cid, tgt);

    CURL *curl = curl_easy_init();
    if (!curl) return CURBY_ERR_NETWORK;

    curl_buf_t chunk = {0};
    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Accept: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK || http_code >= 400 || !chunk.data || chunk.size == 0) {
        free(chunk.data);
        return CURBY_ERR_NETWORK;
    }

    *out_data = chunk.data;
    *out_len = chunk.size;
    return CURBY_OK;
}
#endif

CURBY_API curby_status_t curby_hash_password_live(
    const char *password,
    const char *chain_id_or_alias,
    const char *target_pulse,
    const char *map_path,
    int digits_per_factor,
    curby_result_t *out_result
) {
    #ifdef CURBY_USE_CURL
    if (!out_result) return CURBY_ERR_INVALID_ARG;
    memset(out_result, 0, sizeof(*out_result));

    char chain_cid[128];
    char chain_label[96];
    curby_status_t st = curby_resolve_chain(chain_id_or_alias, chain_cid, chain_label);
    if (st != CURBY_OK) {
        out_result->status = st;
        return st;
    }

    uint8_t *raw = NULL;
    size_t raw_len = 0;
    st = fetch_pulse_http(chain_cid, target_pulse, &raw, &raw_len);
    if (st != CURBY_OK) {
        out_result->status = st;
        return st;
    }

    uint64_t fallback = 0;
    if (target_pulse && isdigit((unsigned char)target_pulse[0])) {
        fallback = strtoull(target_pulse, NULL, 10);
    }

    st = curby_hash_password_from_payload(
        password, raw, raw_len, fallback, map_path, digits_per_factor, out_result
    );
    free(raw);

    if (st == CURBY_OK) {
        snprintf(out_result->chain_cid, sizeof(out_result->chain_cid), "%s", chain_cid);
        snprintf(out_result->chain_label, sizeof(out_result->chain_label), "%s", chain_label);
    }
    return st;
    #else
    (void)password;
    (void)chain_id_or_alias;
    (void)target_pulse;
    (void)map_path;
    (void)digits_per_factor;
    if (out_result) {
        memset(out_result, 0, sizeof(*out_result));
        out_result->status = CURBY_ERR_NO_HTTP_SUPPORT;
    }
    return CURBY_ERR_NO_HTTP_SUPPORT;
    #endif
}

CURBY_API curby_status_t curby_verify_password_live(
    const char *password,
    const char *chain_id_or_alias,
    const char *verify_hash_str,
    const char *map_path,
    bool *out_is_match,
    curby_result_t *out_result
) {
    #ifdef CURBY_USE_CURL
    if (out_is_match) *out_is_match = false;
    char chain_cid[128];
    char chain_label[96];
    curby_status_t st = curby_resolve_chain(chain_id_or_alias, chain_cid, chain_label);
    if (st != CURBY_OK) return st;

    uint64_t expected_idx = 0;
    int expected_chunk = 0;
    int expected_digits = 0;
    const char *blocks = NULL;

    if (!parse_verify_header(verify_hash_str, &expected_idx, &expected_chunk, &expected_digits, &blocks)) {
        return CURBY_ERR_INVALID_HASH_FMT;
    }

    char idx_buf[32];
    snprintf(idx_buf, sizeof(idx_buf), "%llu", (unsigned long long)expected_idx);

    uint8_t *raw = NULL;
    size_t raw_len = 0;
    st = fetch_pulse_http(chain_cid, idx_buf, &raw, &raw_len);
    if (st != CURBY_OK) return st;

    st = curby_verify_hash_from_payload(
        password, verify_hash_str, raw, raw_len, map_path, out_is_match, out_result
    );
    free(raw);

    if (out_result && (st == CURBY_OK || st == CURBY_ERR_VERIFY_MISMATCH)) {
        snprintf(out_result->chain_cid, sizeof(out_result->chain_cid), "%s", chain_cid);
        snprintf(out_result->chain_label, sizeof(out_result->chain_label), "%s", chain_label);
    }
    return st;
    #else
    (void)password;
    (void)chain_id_or_alias;
    (void)verify_hash_str;
    (void)map_path;
    (void)out_result;
    if (out_is_match) *out_is_match = false;
    return CURBY_ERR_NO_HTTP_SUPPORT;
    #endif
}

/* =========================================================================
 * Cleanup & Error Strings
 * ========================================================================= */

CURBY_API void curby_free_result(curby_result_t *result) {
    if (!result) return;
    free(result->vector);
    free(result->steps);
    free(result->composite_hex);
    free(result->formatted_hash);
    memset(result, 0, sizeof(*result));
}

CURBY_API const char *curby_strerror(curby_status_t status) {
    switch (status) {
        case CURBY_OK:                   return "Success";
        case CURBY_ERR_INVALID_ARG:      return "Invalid argument or empty password";
        case CURBY_ERR_IO:               return "Failed to open mapping file";
        case CURBY_ERR_PARSE_MAP:        return "Invalid or empty mapping file";
        case CURBY_ERR_PARSE_PULSE:      return "Failed to parse CURBy JSON or CAR pulse payload";
        case CURBY_ERR_UNMAPPED_CHUNK:   return "Encountered unmapped hex chunk in pulse";
        case CURBY_ERR_TERM_OVERFLOW:    return "Transformation term size exceeds 128 hex characters";
        case CURBY_ERR_INVALID_HASH_FMT: return "Invalid curby:<index>:c<chunk>:d<digits>:<blocks> format";
        case CURBY_ERR_CHUNK_MISMATCH:   return "Hash CHUNK_SIZE does not match loaded mapping file";
        case CURBY_ERR_VERIFY_MISMATCH:  return "Computed hash does not match verification record";
        case CURBY_ERR_NETWORK:          return "HTTP request to CURBy beacon failed";
        case CURBY_ERR_OOM:              return "Out of memory";
        case CURBY_ERR_NO_HTTP_SUPPORT:  return "Library compiled without CURBY_USE_CURL HTTP support";
        case CURBY_ERR_UNKNOWN_CHAIN:    return "Unknown CURBy chain alias or invalid CID";
        default:                         return "Unknown error";
    }
}
