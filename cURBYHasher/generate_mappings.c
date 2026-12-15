/*
 * generate_mappings.c - Standalone C99 port of generate_mappings.sh
 *
 * Generates sequential or randomized hex-to-operator/digit lookup tables
 * (pair_mappings.conf) for CURBy Randomness Mapping & Password Hasher.
 *
 * Usage:
 *   ./generate_mappings [-l <chunk_len>] [-m sequential|random] [-o <output_file>]
 */

#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#ifdef _MSC_VER
#pragma comment(lib, "bcrypt.lib")
#endif
#endif

#define MAX_CHUNK_LEN 128

static const char HEX_CHARS[] = "0123456789abcdef";
static const char OPS[4]        = { '+', '-', '*', '^' };
static const char NUMS[9]       = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };

/* --- Fast SplitMix64 / Xoshiro256** PRNG seeded from OS entropy --- */
typedef struct {
    uint64_t s[4];
} rng_state_t;

static uint64_t splitmix64(uint64_t *x) {
    uint64_t z = (*x += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

static inline uint64_t rotl64(const uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

static uint64_t rng_next(rng_state_t *rng) {
    const uint64_t result = rotl64(rng->s[1] * 5, 7) * 9;
    const uint64_t t = rng->s[1] << 17;
    rng->s[2] ^= rng->s[0];
    rng->s[3] ^= rng->s[1];
    rng->s[1] ^= rng->s[2];
    rng->s[0] ^= rng->s[3];
    rng->s[2] ^= t;
    rng->s[3] = rotl64(rng->s[3], 45);
    return result;
}

static uint32_t rng_bounded(rng_state_t *rng, uint32_t bound) {
    uint64_t x = rng_next(rng);
    uint64_t m = (uint64_t)(uint32_t)x * (uint64_t)bound;
    uint32_t l = (uint32_t)m;
    if (l < bound) {
        uint32_t t = -bound % bound;
        while (l < t) {
            x = rng_next(rng);
            m = (uint64_t)(uint32_t)x * (uint64_t)bound;
            l = (uint32_t)m;
        }
    }
    return (uint32_t)(m >> 32);
}

static bool rng_seed_os(rng_state_t *rng) {
    uint64_t seed_buf[4] = { 0 };
    bool seeded = false;

#ifdef _WIN32
    if (BCryptGenRandom(NULL, (PUCHAR)seed_buf, sizeof(seed_buf),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0) {
        seeded = true;
    }
#else
    FILE *urand = fopen("/dev/urandom", "rb");
    if (urand) {
        if (fread(seed_buf, 1, sizeof(seed_buf), urand) == sizeof(seed_buf)) {
            seeded = true;
        }
        fclose(urand);
    }
#endif

    if (!seeded) {
        uint64_t fallback = (uint64_t)time(NULL) ^ ((uint64_t)clock() << 32) ^ (uintptr_t)&rng;
        for (int i = 0; i < 4; i++) {
            seed_buf[i] = splitmix64(&fallback);
        }
    }

    for (int i = 0; i < 4; i++) {
        rng->s[i] = seed_buf[i];
    }
    return seeded;
}

static void print_usage(const char *prog) {
    fprintf(stderr,
        "Usage: %s [-l <chunk_len>] [-m sequential|random] [-o <output_file>]\n"
        "\n"
        "Options:\n"
        "  -l <len>    Hex chunk length (1..128, default: 4)\n"
        "  -m <mode>   Mapping generation mode: 'sequential' or 'random' (default: random)\n"
        "  -o <file>   Output configuration file path (default: ./pair_mappings.conf)\n"
        "  -h          Show this help message\n",
        prog);
}

int main(int argc, char **argv) {
    int chunk_len = 4;
    bool random_mode = true;
    const char *out_path = "pair_mappings.conf";

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-l") == 0 && i + 1 < argc) {
            char *end = NULL;
            long val = strtol(argv[++i], &end, 10);
            if (!end || *end != '\0' || val < 1 || val > MAX_CHUNK_LEN) {
                fprintf(stderr, "Error: -l must be an integer between 1 and %d.\n", MAX_CHUNK_LEN);
                return 1;
            }
            chunk_len = (int)val;
        } else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            const char *mode = argv[++i];
            if (strcmp(mode, "random") == 0) {
                random_mode = true;
            } else if (strcmp(mode, "sequential") == 0) {
                random_mode = false;
            } else {
                fprintf(stderr, "Error: -m must be 'sequential' or 'random'.\n");
                return 1;
            }
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Error: Unknown or incomplete argument '%s'\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (chunk_len > 6) {
        fprintf(stderr,
            "Error: Full 16^%d key enumeration exceeds practical memory/disk limits (max supported full table: -l 6).\n",
            chunk_len);
        return 1;
    }

    uint64_t total_keys = 1ULL << (4 * chunk_len);
    rng_state_t rng;
    if (random_mode) {
        rng_seed_os(&rng);
    }

    FILE *fp = fopen(out_path, "wb");
    if (!fp) {
        fprintf(stderr, "Error: Could not open '%s' for writing: %s\n", out_path, strerror(errno));
        return 1;
    }

    /* Buffered I/O for fast multi-megabyte table generation */
    setvbuf(fp, NULL, _IOFBF, 1 << 20);

    fprintf(fp, "# CURBy Hex Chunk Mapping Configuration\n");
    fprintf(fp, "# Generated by generate_mappings (C99) | mode=%s | keys=%" PRIu64 "\n",
            random_mode ? "random" : "sequential", total_keys);
    fprintf(fp, "CHUNK_SIZE=%d\n\n", chunk_len);

    char key[MAX_CHUNK_LEN + 1];
    key[chunk_len] = '\0';

    /* Write OP_MAP */
    fprintf(fp, "declare -A OP_MAP=(\n");
    for (uint64_t idx = 0; idx < total_keys; idx++) {
        uint64_t tmp = idx;
        for (int pos = chunk_len - 1; pos >= 0; pos--) {
            key[pos] = HEX_CHARS[tmp & 0x0FULL];
            tmp >>= 4;
        }
        char op = random_mode ? OPS[rng_bounded(&rng, 4)] : OPS[idx % 4];
        fprintf(fp, "  [\"%s\"]=\"%c\"\n", key, op);
    }
    fprintf(fp, ")\n\n");

    /* Write NUM_MAP */
    fprintf(fp, "declare -A NUM_MAP=(\n");
    for (uint64_t idx = 0; idx < total_keys; idx++) {
        uint64_t tmp = idx;
        for (int pos = chunk_len - 1; pos >= 0; pos--) {
            key[pos] = HEX_CHARS[tmp & 0x0FULL];
            tmp >>= 4;
        }
        char num = random_mode ? NUMS[rng_bounded(&rng, 9)] : NUMS[idx % 9];
        fprintf(fp, "  [\"%s\"]=\"%c\"\n", key, num);
    }
    fprintf(fp, ")\n");

    if (fclose(fp) != 0) {
        fprintf(stderr, "Error: Failed while closing '%s': %s\n", out_path, strerror(errno));
        return 1;
    }

    printf("Generated %s mapping table: %s (CHUNK_SIZE=%d, %" PRIu64 " entries per map)\n",
           random_mode ? "random" : "sequential", out_path, chunk_len, total_keys);
    return 0;
}
