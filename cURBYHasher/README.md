# CURBy Randomness Mapping & Quantifiable Password Hasher

> **Project Status: EARLY PROOF OF CONCEPT**  
> Built as an early proof of concept. Expect breaking changes, incomplete edge-case coverage, and active API iteration.

Non-AI Generated Note from Author(Khayeel): This is personal endeavor project in collaboration or with usage of Google Gemini's Free Tier LLM. The concept is mine, I merely asked the LLM to help make the construction faster, by doing the manual writing of code and essentially skipping having to learn the usual nuances of differences in computer/programming languages.

A deterministic transformation utility and portable C99/C++ library (`curby.h` / `curby.c`) that fetches 512-bit SHA3-512 randomness pulses from the [University of Colorado Boulder CURBy (Colorado University Randomness Beacon)](https://random.colorado.edu) Twine network, maps hex chunks into mathematical operators and numeric factors, and evaluates chained unsigned 64-bit integer operations across input passwords.

---

## Core Architecture

1. **Multi-Chain Twine Beacon Ingestion (`get_curby_hex.sh` / `curby.c`):**
   * Queries `https://random.colorado.edu/api/chains/<CHAIN_CID>/pulses/<target>` (`latest` or a specific pulse index).
   * Defaults to **CURBy-RNG** (`bafyriqci6f3st2mg7gq733ho4zvvth32zpy2mtiylixwmhoz6d627eo3jfpmbxepe54u2zdvymonq5sp3armtm4rodxsynsirr5g3xsbd3q4s`), while allowing selection of any CURBy network chain via alias, menu number (`1–7`), or full `bafy...` CID.
   * Extracts the 512-bit (128-hex-character) SHA3-512 CID digest from either **DAG-JSON** (Base32 CIDv1 `b...`) or **binary IPLD CARv1/CBOR** payloads (`0x01 <codec> 0x14 0x40` + 64-byte digest).
   * Automatically adapts to schema differences across chains (ISO-8601 `timestamp`, OpenWeatherMap Unix integer `dt`, drand `round` fallback, or omitted/binary TSA timestamps).
2. **Customizable Hex-to-Operation Mapping (`pair_mappings.conf` & `generate_mappings.sh`):**
   * `CHUNK_SIZE` is automatically loaded from the selected `pair_mappings.conf` file (and validated during `--verify`).
   * Maps fixed-width hex chunks to arithmetic/bitwise operators (`+`, `-`, `*`, `^`) via `OP_MAP` and non-zero digits (`1–9`, preventing zero-multiplication collapse) via `NUM_MAP`.
3. **Chained Unsigned 64-Bit Evaluation:**
   * Slices the 128-character hex stream into complete transformation terms of length `CHUNK_SIZE * (1 + DIGITS_PER_FACTOR)`.
   * Evaluates each password character sequentially with unsigned 64-bit wraparound arithmetic (`mod 2^64`):
     \[\text{Acc}_i = f_{\text{terms}}\big(\text{ASCII}(c_i) \oplus \text{Acc}_{i-1}\big) \pmod{2^{64}}, \quad \text{Acc}_0 = 0\]
   * Emits a self-describing verifiable hash string:
     ```text
     curby:<pulse_index>:c<chunk_size>:d<digits_per_factor>:<16_hex_chars_per_password_char>
     ```

---

## Supported CURBy Network Chains

All CURBy chains emit 512-bit SHA3-512 CIDs (used to derive the 128-character hex stream), though payload metadata varies by chain:

| # | Alias | Chain Name | Status | Metadata & Timestamp Behavior |
| :- | :--- | :--- | :--- | :--- |
| `1` | `curby-rng` *(Default)* | CURBy-RNG | Active (60s) | Standard ISO-8601 `payload.timestamp` and `index`. |
| `2` | `drand` | drand Mirror | Active | Omits ISO timestamp (`unavailable (omitted-by-chain)`); uses `round` / `index`. |
| `3` | `curby-q` | CURBy-Q (DIRNG) | Paused / Historical | Multi-phase quantum rounds; timestamp depends on pulse phase. |
| `4` | `bell` | NIST Bell Experiment | Paused / Historical | Status/queued/result union payload with ISO timestamp. |
| `5` | `timestamp` | CURBy-Timestamp | Paused / Historical | RFC 3161 TSA token (`freetsa.org`); omits plain ISO timestamp. |
| `6` | `seam` | Seam Chain | Active | ES256-signed logical separator chain with minimal ISO timestamp. |
| `7` | `weather` | Weather Chain | Active (5m) | ES256-signed Boulder weather; converts Unix integer `dt` to UTC ISO-8601. |

You can also pass any custom Twine chain CID beginning with `bafy...`.

---

## Repository Files

| File | Description |
| :--- | :--- |
| `get_curby_hex.sh` | Bash + Python CLI utility supporting interactive prompts, snapshot, `--poll`, and `--verify` modes. |
| `generate_mappings.sh` | Mapping generator creating `pair_mappings.conf` files in `sequential` or `random` mode (`-l 1..128`). |
| `pair_mappings.conf` | Pre-generated 4-character random hex lookup table ($16^4 = 65,536$ entries per map). |
| `curby.h` & `curby.c` | Portable C99/C++ library exposing structured types (`curby_result_t`) with zero external dependencies (optional `libcurl` HTTP support). |
| `main.c` | Standalone C CLI wrapper (`curby_cli`) built on `curby.h` / `curby.c`. |
| `Makefile` | Build and test automation for `libcurby.so` / `libcurby.dylib`, `curby.dll`, `curby_cli`, and test suites. |
| `test_suite.sh` | Unified offline & live test harness validating both the Bash scripts and the C binary (`--impl c`). |

---

## Requirements

* **Bash Implementation:**
  * `bash` 4.0+ (associative arrays)
  * `curl`
  * `python3` (standard library only: `base64`, `json`, `re`, `datetime`)
* **C Implementation & Shared Library:**
  * Any C99 / C++11+ compiler (`gcc`, `clang`, MSVC, or `x86_64-w64-mingw32-gcc` for Windows DLL)
  * `libcurl` development headers (`libcurl4-openssl-dev` / `curl`) for live HTTP functions (`-DCURBY_USE_CURL`), or build with `make no-curl` for zero external dependencies.

---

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

### Generating Custom Mapping Tables

```bash
# Generate a full 2-character sequential mapping table (16^2 = 256 keys)
./generate_mappings.sh -l 2 -m sequential -o seq_len2.conf

# Generate a 4-character randomized mapping table (16^4 = 65,536 keys)
./generate_mappings.sh -l 4 -m random -o pair_mappings.conf
```

---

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

### Embedding in C or C++ Applications

Include `"curby.h"` and call `curby_hash_password_live()` (or `curby_hash_password_from_payload()` when supplying your own HTTP bytes). Passing `NULL` / `0` for optional arguments automatically uses the defaults (`curby-rng`, `"latest"`, `"pair_mappings.conf"`, `digits = 1`):

```c
#include <stdio.h>
#include "curby.h"

int main(void) {
    curby_result_t res;

    curby_status_t st = curby_hash_password_live(
        "mySecret", /* required password */
        NULL,       /* chain alias or CID (NULL -> "curby-rng") */
        NULL,       /* target pulse (NULL -> "latest") */
        NULL,       /* mapping file path (NULL -> "pair_mappings.conf") */
        0,          /* digits per factor (<= 0 -> 1) */
        &res
    );

    if (st != CURBY_OK) {
        fprintf(stderr, "CURBy error: %s\n", curby_strerror(st));
        return 1;
    }

    printf("Chain          : %s\n", res.chain_label);
    printf("Pulse Index    : %llu\n", (unsigned long long)res.pulse_index);
    printf("Formatted Hash : %s\n", res.formatted_hash);
    printf("Block 0 (u64)  : %llu\n", (unsigned long long)res.vector[0]);

    curby_free_result(&res);
    return 0;
}
```

Compile and link against `libcurby.so`:
```bash
gcc -O2 -std=c99 app.c -L. -Wl,-rpath,. -lcurby -o app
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
