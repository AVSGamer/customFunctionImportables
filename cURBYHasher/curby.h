#ifndef CURBY_H
#define CURBY_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
    #endif

    /* Cross-platform shared library export macros (libcurby.so / curby.dll) */
    #if defined(_WIN32) || defined(__CYGWIN__)
    #ifdef CURBY_BUILD_SHARED
    #define CURBY_API __declspec(dllexport)
    #elif defined(CURBY_USE_SHARED)
    #define CURBY_API __declspec(dllimport)
    #else
    #define CURBY_API
    #endif
    #else
    #if defined(__GNUC__) && __GNUC__ >= 4
    #define CURBY_API __attribute__((visibility("default")))
    #else
    #define CURBY_API
    #endif
    #endif

    /* Known CURBy Network Chain CIDs */
    #define CURBY_CHAIN_RNG       "bafyriqci6f3st2mg7gq733ho4zvvth32zpy2mtiylixwmhoz6d627eo3jfpmbxepe54u2zdvymonq5sp3armtm4rodxsynsirr5g3xsbd3q4s"
    #define CURBY_CHAIN_DRAND     "bafyriqa5k2d3t3r774geicueaed2wc2fosjwqeexfhwbptfgq7rcn5mwucnhfeuxu2nxbrch3rl6yqjlozhuswo5ln3xwjm35iftt3tpqlcgs"
    #define CURBY_CHAIN_QUANTUM   "bafyriqhijw5soalbtppuwwjbskfiriqy6swa5qd5trgbzx4nypnu7mp7iyhx7m2iin2nxnglmngvjgirzb7bvlisxq3uygoik7ozbybxnftiw"
    #define CURBY_CHAIN_BELL      "bafyriqe3zxf5g4ifgqhea5zozxpdcfi5qcpkfpogtxzbizmmuxdjuzuq44a2cifbr7xplo4kcfsdz2c5pxfxektavrqxxb3nvbmclxz7qiz6e"
    #define CURBY_CHAIN_TIMESTAMP "bafyriqgdssb6xcnhimkaosz2rndn4cqwqa4iute5ebyldwcucbk7pgzrrhscaslqc4omaqoqezhqp3r7yi2qcrvu6hwrjce7ccj77ukengwa2"
    #define CURBY_CHAIN_SEAM      "bafyriqei75kvbmjdbw5rixjmmm6nsoc4ik2wnd2vuk62zerd54geirmhewywnirfuzlwub45wgaft44tf3wabzxv6fcursbkgcaqouulhyfsc"
    #define CURBY_CHAIN_WEATHER   "bafyriqakpv26jtrxzfo5hf5ysmpj4vkhy62pvti4mryrjqf3ezgx4rgiw7iu3dnkh55hoi757al45jtq7rrfs2jv7ybhnqfhrkfbfebofgzdm"

    #define CURBY_DEFAULT_CHAIN_CID CURBY_CHAIN_RNG
    #define CURBY_DEFAULT_API_HOST  "https://random.colorado.edu"
    #define CURBY_DEFAULT_MAP_PATH  "pair_mappings.conf"
    #define CURBY_HEX_LEN           128
    #define CURBY_DIGEST_BYTES      64

    /* Status / error codes returned by library functions */
    typedef enum {
        CURBY_OK = 0,
        CURBY_ERR_INVALID_ARG = 1,
        CURBY_ERR_IO = 2,
        CURBY_ERR_PARSE_MAP = 3,
        CURBY_ERR_PARSE_PULSE = 4,
        CURBY_ERR_UNMAPPED_CHUNK = 5,
        CURBY_ERR_TERM_OVERFLOW = 6,
        CURBY_ERR_INVALID_HASH_FMT = 7,
        CURBY_ERR_CHUNK_MISMATCH = 8,
        CURBY_ERR_VERIFY_MISMATCH = 9,
        CURBY_ERR_NETWORK = 10,
        CURBY_ERR_OOM = 11,
        CURBY_ERR_NO_HTTP_SUPPORT = 12,
        CURBY_ERR_UNKNOWN_CHAIN = 13
    } curby_status_t;

    /* Opaque handle holding loaded OP_MAP, NUM_MAP, and CHUNK_SIZE */
    typedef struct curby_map curby_map_t;

    /* Parsed randomness pulse metadata and 512-bit SHA3 digest */
    typedef struct {
        uint64_t index;
        char timestamp_iso[64];
        int64_t timestamp_unix;
        uint8_t digest[CURBY_DIGEST_BYTES];
        char hex_128[CURBY_HEX_LEN + 1];
    } curby_pulse_t;

    /* Per-character transformation step details */
    typedef struct {
        size_t position;          /* 1-based character index */
        uint8_t ascii_val;        /* Unsigned byte value of character */
        uint64_t result_u64;      /* Unsigned 64-bit accumulator result */
        char hex_block[17];       /* 16-char lowercase zero-padded hex + NUL */
    } curby_char_step_t;

    /* Complete return structure produced by hashing functions */
    typedef struct {
        curby_status_t status;    /* CURBY_OK on success */
        char chain_cid[128];      /* Resolved CURBy chain CID */
        char chain_label[96];     /* Human-readable chain description */
        uint64_t pulse_index;     /* Pulse index (or drand round) used */
        int chunk_size;           /* CHUNK_SIZE from loaded mapping file */
        int digits_per_factor;    /* Digits per factor used */
        int complete_terms;       /* Number of complete transformation terms */
        int used_hex_chars;       /* Number of hex chars consumed (<= 128) */
        char pulse_hex[CURBY_HEX_LEN + 1];
        char timestamp_iso[64];
        int64_t timestamp_unix;

        size_t char_count;        /* Length of password / number of 64-bit blocks */
        uint64_t *vector;         /* Heap array of uint64_t results [char_count] */
        curby_char_step_t *steps; /* Heap array of per-character step details [char_count] */
        char *composite_hex;      /* Heap string of concatenated 16-char hex blocks */
        char *formatted_hash;     /* Heap string: "curby:<idx>:c<chunk>:d<digits>:<hex>" */
    } curby_result_t;

    /* -------------------------------------------------------------------------
     * Chain Resolution & Mapping Management
     * ------------------------------------------------------------------------- */

    /* Resolves a chain alias ("curby-rng", "drand", "curby-q", "bell",
     * "timestamp", "seam", "weather"), number ("1"-"7"), or full "bafy..." CID.
     * Passing NULL or "" resolves to CURBY_DEFAULT_CHAIN_CID ("curby-rng"). */
    CURBY_API curby_status_t curby_resolve_chain(
        const char *chain_input,
        char out_cid[128],
        char out_label[96]
    );

    /* Loads a pair_mappings.conf file. If map_path is NULL or empty, defaults to
     * "pair_mappings.conf" in the current working directory. */
    CURBY_API curby_status_t curby_load_mapping(const char *map_path, curby_map_t **out_map);

    /* Returns the CHUNK_SIZE configured in the loaded mapping table (or -1 if NULL). */
    CURBY_API int curby_map_chunk_size(const curby_map_t *map);

    /* Frees all memory associated with a loaded mapping table. */
    CURBY_API void curby_free_mapping(curby_map_t *map);

    /* -------------------------------------------------------------------------
     * Pulse Parsing & Offline Hashing
     * ------------------------------------------------------------------------- */

    /* Parses raw bytes (either DAG-JSON or binary IPLD CARv1) from the CURBy API.
     * Handles schema differences across chains (ISO timestamp, weather 'dt',
     * drand 'round', or omitted timestamps). */
    CURBY_API curby_status_t curby_parse_pulse(
        const uint8_t *raw_bytes,
        size_t raw_len,
        uint64_t fallback_index,
        curby_pulse_t *out_pulse
    );

    /* Computes the cURBY hash from a loaded map and parsed pulse.
     * Pass digits_per_factor <= 0 to use default (1).
     * Caller must release out_result using curby_free_result(). */
    CURBY_API curby_status_t curby_compute_hash(
        const curby_map_t *map,
        const curby_pulse_t *pulse,
        const char *password,
        int digits_per_factor,
        curby_result_t *out_result
    );

    /* Convenience wrapper: parses raw API response bytes and computes the hash.
     * If map_path is NULL, loads "pair_mappings.conf" automatically. */
    CURBY_API curby_status_t curby_hash_password_from_payload(
        const char *password,
        const uint8_t *raw_payload,
        size_t payload_len,
        uint64_t fallback_index,
        const char *map_path,
        int digits_per_factor,
        curby_result_t *out_result
    );

    /* Verifies a password against an existing "curby:<idx>:c<chunk>:d<digits>:<blocks>"
     * string using pre-fetched pulse payload bytes for that pulse index. */
    CURBY_API curby_status_t curby_verify_hash_from_payload(
        const char *password,
        const char *verify_hash_str,
        const uint8_t *raw_payload,
        size_t payload_len,
        const char *map_path,
        bool *out_is_match,
        curby_result_t *out_result
    );

    /* -------------------------------------------------------------------------
     * Live HTTP Convenience API (Requires compiling with -DCURBY_USE_CURL -lcurl)
     * ------------------------------------------------------------------------- */

    /* Minimum-parameter live entry point:
     *   password          - Required non-empty password string
     *   chain_id_or_alias - NULL or "" for default "curby-rng", or alias/CID
     *   target_pulse      - NULL or "latest" for current pulse, or decimal string
     *   map_path          - NULL for "./pair_mappings.conf", or explicit path
     *   digits_per_factor - <= 0 for default (1)
     *   out_result        - Populated result struct (free with curby_free_result) */
    CURBY_API curby_status_t curby_hash_password_live(
        const char *password,
        const char *chain_id_or_alias,
        const char *target_pulse,
        const char *map_path,
        int digits_per_factor,
        curby_result_t *out_result
    );

    /* Live verification entry point: parses pulse index from verify_hash_str,
     * fetches that exact historical pulse from the specified chain (or default
     * "curby-rng" if NULL), and verifies the password. */
    CURBY_API curby_status_t curby_verify_password_live(
        const char *password,
        const char *chain_id_or_alias,
        const char *verify_hash_str,
        const char *map_path,
        bool *out_is_match,
        curby_result_t *out_result
    );

    /* -------------------------------------------------------------------------
     * Memory & Diagnostics
     * ------------------------------------------------------------------------- */

    /* Frees heap buffers inside a curby_result_t structure. */
    CURBY_API void curby_free_result(curby_result_t *result);

    /* Returns a human-readable message for any curby_status_t code. */
    CURBY_API const char *curby_strerror(curby_status_t status);

    #ifdef __cplusplus
}
#endif

#endif /* CURBY_H */
