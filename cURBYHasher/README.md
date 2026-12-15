# CURBy Randomness Mapping & Quantifiable Password Hasher

> [!WARNING]
> **Project Status: EARLY PROOF OF CONCEPT**  
> Built as an early proof of concept. Expect breaking changes, incomplete edge-case coverage, and active API iteration.

A deterministic transformation utility and portable C99/C++ library (`curby.h` / `curby.c`) that fetches 512-bit SHA3-512 randomness pulses from the University of Colorado Boulder CURBy (Colorado University Randomness Beacon) Twine network, maps hex chunks into mathematical operators and numeric factors, and evaluates chained unsigned 64-bit integer operations across input passwords.

## Core Architecture

1. **Multi-Chain Twine Beacon Ingestion (`get_curby_hex.sh` / `curby.c`):**
   * Queries `https://colorado.edu<CHAIN_CID>/pulses/<target>` (latest or a specific pulse index).
   * Defaults to CURBy-RNG (`bafyriqci6f3st2mg7gq733ho4zvvth32zpy2mtiylixwmhoz6d627eo3jfpmbxepe54u2zdvymonq5sp3armtm4rodxsynsirr5g3xsbd3q4s`), while allowing selection of any CURBy network chain via alias, menu number (`1`–`7`), or full `bafy...` CID.
   * Extracts the 512-bit (128-hex-character) SHA3-512 CID digest from either DAG-JSON (Base32 CIDv1 `b...`) or binary IPLD CARv1/CBOR payloads (`0x01 <codec> 0x14 0x40` + 64-byte digest).
   * Automatically adapts to schema differences across chains (ISO-8601 timestamp, OpenWeatherMap Unix integer `dt`, `drand` round fallback, or omitted/binary TSA timestamps).

2. **Customizable Hex-to-Operation Mapping (`pair_mappings.conf` & `generate_mappings.sh`):**
   * `CHUNK_SIZE` is automatically loaded from the selected `pair_mappings.conf` file (and validated during `--verify`).
   * Maps fixed-width hex chunks to arithmetic/bitwise operators (`+`, `-`, `*`, `^`) via `OP_MAP` and non-zero digits (`1`–`9`, preventing zero-multiplication collapse) via `NUM_MAP`.

3. **Chained Unsigned 64-Bit Evaluation:**
   * Slices the 128-character hex stream into complete transformation terms of length `CHUNK_SIZE * (1 + DIGITS_PER_FACTOR)`.
   * Evaluates each password character sequentially using unsigned 64-bit wraparound arithmetic (\(\bmod 2^{64}\)):
     \[\text{Acc}_{i} = f_{\text{terms}}\big(\text{ASCII}(c_{i}) \oplus \text{Acc}_{i-1}\big) \pmod{2^{64}}, \quad \text{Acc}_{0} = 0\]
   * Emits a self-describing verifiable hash string:
     ```text
     curby:<pulse_index>:c<chunk_size>:d<digits_per_factor>:<16_hex_chars_per_password_char>
     ```

## Supported CURBy Network Chains

All CURBy chains emit 512-bit SHA3-512 CIDs (used to derive the 128-character hex stream), though payload metadata varies by chain:

| # | Alias | Chain Name | Status | Metadata & Timestamp Behavior |
|---|---|---|---|---|
| 1 | `curby-rng` *(Default)* | CURBy-RNG | Active (60s) | Standard ISO-8601 `payload.timestamp` and `index`. |
| 2 | `drand` | drand Mirror | Active | Omits ISO timestamp (`unavailable (omitted-by-chain)`); uses `round` / `index`. |
| 3 | `curby-q` | CURBy-Q (DIRNG) | Paused / Historical | Multi-phase quantum rounds; timestamp depends on pulse phase. |
| 4 | `bell` | NIST Bell Experiment | Paused / Historical | Status/queued/result union payload with ISO timestamp. |
| 5 | `timestamp` | CURBy-Timestamp | Paused / Historical | RFC 3161 TSA token (`freetsa.org`); omits plain ISO timestamp. |
| 6 | `seam` | Seam Chain | Active | ES256-signed logical separator chain with minimal ISO timestamp. |
| 7 | `weather` | Weather Chain | Active (5m) | ES256-signed Boulder weather; converts Unix integer `dt` to UTC ISO-8601. |

You can also pass any custom Twine chain CID beginning with `bafy...`.

## Repository Files

| File | Description |
|---|---|
| `get_curby_hex.sh` | Bash + Python CLI utility supporting interactive prompts, snapshot, `--poll`, and `--verify` modes. |
| `generate_mappings.sh` | Mapping generator creating `pair_mappings.conf` files in sequential or random mode (`-l 1..128`). |
| `generate_mappings.c` | Standalone zero-dependency C99 port of `generate_mappings.sh` (`generate_mappings` / `generate_mappings.exe`) seeded via OS entropy (`/dev/urandom` or Windows `BCryptGenRandom`). |
| `pair_mappings.conf` | Pre-generated 4-character random hex lookup table ($16^4 = 65,536$ entries per map). |
| `curby.h` & `curby.c` | Portable C99/C++ library exposing structured types (`curby_result_t`) with zero external dependencies (optional `libcurl` HTTP support). |
| `main.c` | Standalone C CLI wrapper (`curby_cli`) built on `curby.h` / `curby.c`. |
| `Makefile` | Build and test automation for `libcurby.so` / `libcurby.dylib`, `curby.dll`, `curby_cli`, and test suites. |
| `test_suite.sh` | Unified offline & live test harness validating both the Bash scripts and the C binary (`--impl c`). |

## Requirements

* **Bash Implementation:**
  * `bash` 4.0+ (associative arrays)
  * `curl`
  * `python3` (standard library only: `base64`, `json`, `re`, `datetime`)
* **C Implementation & Shared Library:**
  * Any C99 / C++11+ compiler (`gcc`, `clang`, MSVC, or `x86_64-w64-mingw32-gcc` for Windows DLL)
  * `libcurl` development headers (`libcurl4-openssl-dev` / `curl`) for live HTTP functions (`-DCURBY_USE_CURL`), or build with `make no-curl` for zero external dependencies.

## CLI Usage (`get_curby_hex.sh` & `curby_cli`)

When `-c` or `-m` are omitted in an interactive terminal, both `get_curby_hex.sh` and `curby_cli` prompt you to select a chain (defaulting to `curby-rng`) and a mapping file path (defaulting to `./pair_mappings.conf`). Set `CURBY_NONINTERACTIVE=1` to skip prompts in automated scripts.

```bash
chmod +x get_curby_hex.sh generate_mappings.sh test_suite.sh

# 1. Interactive snapshot (prompts for chain, mapping file, and hidden password)
./get_curby_hex.sh

# 2. Non-interactive snapshot on default curby-rng chain with 2 digits per factor
./get_curby_hex.sh -c curby-rng -m ./pair_mappings.conf -d 2 -p "MySecretPassword"

# 3. Query the drand mirror or Boulder weather chain
./get_curby_hex.sh -c drand -m ./pair_mappings.conf -p "MySecretPassword"
./get_curby_hex.sh -c weather -m ./pair_mappings.conf -p "MySecretPassword"

# 4. Live beacon monitor (polls every 10 seconds and updates on new pulses)
./get_curby_hex.sh -c curby-rng -m ./pair_mappings.conf --poll 10 -p "MySecretPassword"

# 5. Verify a password against an existing hash record
./get_curby_hex.sh -m ./pair_mappings.conf \
  --verify "curby:1649719:c4:d1:0000000000018e4f0000000005400e2f00000011b83107ef00003bcda5796eaf00c9d60e79d615efa93270db3289104f0a3ce3ca8e968aaf8d80cba13c14990f" \
  -p "mySecret"
```

## Generating Custom Mapping Tables

```bash
# Generate a full 2-character sequential mapping table (16^2 = 256 keys)
./generate_mappings.sh -l 2 -m sequential -o seq_len2.conf

# Generate a 4-character randomized mapping table (16^4 = 65,536 keys)
./generate_mappings.sh -l 4 -m random -o pair_mappings.conf
```

#### Standalone C99 Generator (`generate_mappings.c`)
If you prefer a native binary without Bash (or are running on Windows):

```bash
# Compile on Linux / macOS
cc -O2 -std=c99 -Wall -Wextra -pedantic generate_mappings.c -o generate_mappings

# Cross-compile for Windows (MinGW-w64)
x86_64-w64-mingw32-gcc -O2 -std=c99 -Wall -Wextra -pedantic generate_mappings.c -o generate_mappings.exe -lbcrypt

# Generate sequential or randomized mapping tables
./generate_mappings -l 2 -m sequential -o seq_len2.conf
./generate_mappings -l 4 -m random -o pair_mappings.conf
```

## Building & Using the C / C++ Library (`curby.h` & `curby.c`)

### Build Targets (`Makefile`)

```bash
make            # Build libcurby.so (or .dylib on macOS) and curby_cli
make lib        # Build shared library only
make cli        # Build standalone CLI binary only
make no-curl    # Build zero-dependency shared library without libcurl
make dll        # Cross-compile Windows curby.dll via MinGW-w64
make install    # Install curby.h, libcurby.so, and curby_cli to /usr/local
make clean      # Remove build artifacts
```

### Calling Functions & Parameters

Include `"curby.h"` in your C or C++ project. Depending on whether you want the library to fetch pulses over HTTP itself or process a payload you already fetched, call one of the primary entry points:

#### 1. `curby_hash_password_live(...)` (Built-in HTTP fetch via `libcurl`)

```c
curby_status_t curby_hash_password_live(
    const char *password,           // [Required] Non-empty password string (e.g., "mySecret")
    const char *chain_id_or_alias,  // [Optional] NULL or "" -> "curby-rng"; or "drand", "weather", "bafy..."
    const char *target_pulse,       // [Optional] NULL or "latest" -> current pulse; or e.g. "1649719"
    const char *map_path,           // [Optional] NULL or "" -> "./pair_mappings.conf"; or custom path
    int digits_per_factor,          // [Optional] <= 0 -> default (1); or >= 1 (e.g., 2)
    curby_result_t *out_result      // [Required] Pointer to a curby_result_t struct to populate
);
```

#### 2. `curby_hash_password_from_payload(...)` (Zero-dependency offline / custom HTTP mode)

```c
curby_status_t curby_hash_password_from_payload(
    const char *password,           // [Required] Non-empty password string
    const uint8_t *raw_payload,     // [Required] Raw bytes of CURBy DAG-JSON or binary CAR response
    size_t payload_len,             // [Required] Byte length of raw_payload
    uint64_t fallback_index,        // [Optional] Pulse index fallback if CAR payload omits metadata (e.g., 42)
    const char *map_path,           // [Optional] NULL or "" -> "./pair_mappings.conf"
    int digits_per_factor,          // [Optional] <= 0 -> default (1)
    curby_result_t *out_result      // [Required] Pointer to a curby_result_t struct to populate
);
```

#### 3. `curby_verify_password_live(...)` / `curby_verify_hash_from_payload(...)` (Verification)

```c
curby_status_t curby_verify_password_live(
    const char *password,           // [Required] Candidate password to check
    const char *chain_id_or_alias,  // [Optional] NULL -> "curby-rng"
    const char *verify_hash_str,    // [Required] Stored "curby:<idx>:c<chunk>:d<digits>:<blocks>" string
    const char *map_path,           // [Optional] NULL -> "./pair_mappings.conf"
    bool *out_is_match,             // [Optional] Set to true if password matches, false otherwise
    curby_result_t *out_result      // [Optional] Populated result struct (pass NULL if not needed)
);
```

Working with the Returned curby_result_t Data Type

Every hashing function populates a curby_result_t structure and returns a curby_status_t enum (CURBY_OK == 0 on success). The caller can directly read any of the fields below:

| **Field** | **C Data Type** | **Description** |
|---|---|---|
| `status` | `curby_status_t` | Execution status code (`CURBY_OK` on success). |
| `formatted_hash` | `char *` | Complete verifiable hash string (`"curby:<idx>:c<chunk>:d<digits>:<hex>"`). |
| `vector` | `uint64_t *` | Array of `char_count` unsigned 64-bit integer results (one per password character). |
| `composite_hex` | `char *` | Concatenated lowercase 16-char hex blocks (`char_count * 16` chars, no prefix). |
| `steps` | `curby_char_step_t *` | Per-character breakdown array (`position`, `ascii_val`, `result_u64`, `hex_block`). |
| `char_count` | `size_t` | Length of the password (number of elements in `vector` and `steps`). |
| `pulse_index` | `uint64_t` | Pulse index (or `drand` round) used for the calculation. |
| `pulse_hex` | `char` (129-byte buffer) | Raw 128-character SHA3-512 pulse hex string + NUL terminator. |
| `timestamp_iso` | `char` (64-byte buffer) | Pulse timestamp in UTC ISO-8601 format (or status note if omitted by chain). |
| `timestamp_unix` | `int64_t` | Unix epoch timestamp in seconds (`0` if omitted by chain). |
| `chain_cid` | `char` (128-byte buffer) | Resolved CURBy Twine chain CID. |
| `chain_label` | `char` (96-byte buffer) | Human-readable name/description of the chain used. |
| `chunk_size` | `int` | `CHUNK_SIZE` read from the mapping file. |
| `digits_per_factor` | `int` | Digits per factor used in the calculation. |
| `complete_terms` | `int` | Number of complete transformation terms parsed from `pulse_hex`. |
| `used_hex_chars` | `int` | Total pulse hex characters consumed (<= 128). |

> **Memory Management:** Always call `curby_free_result(&res)` when you are finished reading `res` to free the heap-allocated buffers (`formatted_hash`, `vector`, `composite_hex`, and `steps`).

---

### Complete C / C++ Usage Examples

#### Example A: Minimum Required Inputs (Using All Defaults)

```c
#include <stdio.h>
#include "curby.h"

int main(void) {
    curby_result_t res;

    /* Minimum inputs: password + NULL/0 defaults ("curby-rng", "latest", "./pair_mappings.conf", d=1) */
    curby_status_t st = curby_hash_password_live("mySecret", NULL, NULL, NULL, 0, &res);
    if (st != CURBY_OK) {
        fprintf(stderr, "CURBy error: %s\n", curby_strerror(st));
        return 1;
    }

    /* 1. Store or print the full verifiable hash string */
    printf("Verifiable Hash : %s\n", res.formatted_hash);

    /* 2. Inspect pulse metadata */
    printf("Chain           : %s\n", res.chain_label);
    printf("Pulse #%llu      : %s (Unix: %lld)\n",
           (unsigned long long)res.pulse_index,
           res.timestamp_iso,
           (long long)res.timestamp_unix);

    /* 3. Consume the raw 64-bit integer vector & per-character step details */
    for (size_t i = 0; i < res.char_count; i++) {
        printf("Char %zu (ASCII %u) -> u64: %llu | hex: %s\n",
               res.steps[i].position,
               (unsigned int)res.steps[i].ascii_val,
               (unsigned long long)res.vector[i],
               res.steps[i].hex_block);
    }

    /* Release heap buffers inside curby_result_t */
    curby_free_result(&res);
    return 0;
}
```

#### Example B: Explicit Parameters & Password Verification

```c
#include <stdio.h>
#include "curby.h"

int main(void) {
    curby_result_t res;

    /* Explicit parameters: password, "weather" chain, pulse "100", custom map path, 2 digits/factor */
    curby_status_t st = curby_hash_password_live(
        "CorrectHorseBatteryStaple",
        "weather",
        "100",
        "./pair_mappings.conf",
        2,
        &res
    );
    if (st != CURBY_OK) {
        fprintf(stderr, "Hash failed: %s\n", curby_strerror(st));
        return 1;
    }

    printf("Generated: %s\n", res.formatted_hash);

    /* Verify a candidate password against the generated hash string */
    bool is_match = false;
    curby_status_t vst = curby_verify_password_live(
        "CorrectHorseBatteryStaple",
        "weather",
        res.formatted_hash,
        "./pair_mappings.conf",
        &is_match,
        NULL /* Pass NULL if you don't need a second curby_result_t */
    );

    if (vst == CURBY_OK && is_match) {
        printf("Verification succeeded!\n");
    }

    curby_free_result(&res);
    return 0;
}
```

#### Compiling & Linking Your Application

```bash
# Link dynamically against libcurby.so (Linux/macOS)
gcc -O2 -std=c99 app.c -L. -Wl,-rpath,. -lcurby -o app

# Or compile curby.c directly into your project without a separate shared library
gcc -O2 -std=c99 -DCURBY_USE_CURL app.c curby.c -lcurl -o app
```

---

## Running the Test Suite

`test_suite.sh` runs 18 offline checks (mapping generator validation, 64-bit golden test vectors, DAG-JSON & binary CAR parsing, multi-chain schemas, and negative edge cases) plus an optional live beacon check (`--live`):

```bash
make test           # Run offline test suites for both Bash and C
make test-live      # Run offline + live network suites for both Bash and C

# Or invoke test_suite.sh directly:
./test_suite.sh --live
./test_suite.sh --live --impl c --native-bin ./curby_cli
```

License

Licensed under the GNU General Public License v3.0 — see LICENSE for details.
