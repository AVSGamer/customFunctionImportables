customFunctionImportables

A collection of custom, portable C libraries and utilities designed for foreign function interface (FFI) inclusion across programming languages (C/C++, Python, Node.js, C#, Rust, and more).

Repository Structure

Show Code
Download diagram SVG

Included Libraries

1. W2N/ — High-Performance Word-to-Numerical Engine
A zero-header C engine that parses American English number phrases up to Quadrillions into unsigned 64-bit integers (americanNumberWordsToNumericals.dll / .so).
2. cURBYHasher/ — CURBy Randomness Mapping & Quantifiable Password Hasher
A multi-chain randomness beacon hasher and portable C99/C++ library (curby.dll / libcurby.so) that fetches 512-bit SHA3-512 pulses from the University of Colorado Boulder CURBy Twine network, maps hex chunks into arithmetic/bitwise operators (+, -, *, ^) and non-zero digits (1–9), and computes chained 64-bit password hashes.

# High-Performance Word-to-Numerical Engine

A zero-dependency, ultra-portable C engine that instantly converts American English number words into 64-bit unsigned integers. It supports precise grammatical validation and handles values up to **Quadrillions** natively, safely bypassing traditional 32-bit math limitations.

## Features
- **Zero Dependencies:** Compiles natively without any standard C library header requirements.
- **Strict Rule Engine:** Validates lexical hierarchy and steps out cleanly on rule violations.
- **Cross-Language FFI:** Designed specifically to be included as a dynamic shared library (`.dll` for Windows, `.so` for Linux).

---

## 🚀 How to Download the Binaries
Pre-compiled production binaries are automatically built by our cloud pipeline for every tag release. 
Go to the **Releases** tab on the right sidebar of this repository to download the latest deployment assets:
* Windows: `americanNumberWordsToNumericals.dll`
* Linux: `americanNumberWordsToNumericals.so`

---

## 🛠️ Cross-Language Integration Examples

### 1. JavaScript / Node.js Integration (via `ffi-napi`)
To load the compiled libraries natively inside Node.js, install the modern community-standard FFI bridge [1]:
```bash
npm install ffi-napi
```

Save this script as `test.js`. It dynamically detects your operating system and loads the appropriate library file [1]:

```javascript
const ffi = require('ffi-napi');
const path = require('path');
const os = require('os');

// 1. Automatically detect the environment and choose the correct file extension [1]
const isWindows = os.platform() === 'win32';
const libName = isWindows ? 'americanNumberWordsToNumericals.dll' : 'americanNumberWordsToNumericals.so';
const libPath = path.resolve(__dirname, libName);

// 2. Bind the exact native C function signatures using Javascript types [1]
const lib = ffi.Library(libPath, {
    // int word_to_numerical(const char* input_str, uint64_t* result)
    'word_to_numerical': ['int', ['string', 'uint64*']],
    // const char* get_last_error_message(void)
    'get_last_error_message': ['string', []]
});

// 3. Allocate a safe memory pointer container for the 64-bit return value [1]
const resultBuffer = Buffer.alloc(8); // 8 bytes for uint64 [1]
const inputString = "five hundred sixteen million two hundred thirty four thousand eight hundred twelve";

const status = lib.word_to_numerical(inputString, resultBuffer);

if (status === 0) {
    // Read the memory buffer as a 64-bit unsigned integer string [1]
    const numericResult = resultBuffer.readBigUInt64LE(0);
    console.log(`Success! Output Value: ${numericResult.toString()}`);
} else {
    const errorMsg = lib.get_last_error_message();
    console.log(`Engine Failed: ${errorMsg}`);
}
```

---

### 2. Python Integration (via `ctypes`)
Save this as `test.py`. It uses Python's built-in binding engine to track platform variations natively:

```python
import ctypes
import os
import sys

# 1. Detect platform extension dynamically
lib_name = "americanNumberWordsToNumericals.dll" if sys.platform == "win32" else "americanNumberWordsToNumericals.so"
dll_path = os.path.abspath(lib_name)
lib = ctypes.CDLL(dll_path)

# 2. Match the exact C function pointers signatures
lib.word_to_numerical.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_uint64)]
lib.word_to_numerical.restype = ctypes.c_int
lib.get_last_error_message.restype = ctypes.c_char_p

# 3. Allocation buffer configuration parameters
result = ctypes.c_uint64(0)
input_string = b"nine hundred ninety-nine billion two hundred thousand"

status = lib.word_to_numerical(input_string, ctypes.byref(result))

if status == 0:
    print(f"Success! Output Value: {result.value}")
else:
    error_msg = lib.get_last_error_message().decode('utf-8')
    print(f"Engine Failed: {error_msg}")
```

---

### 3. C# Integration (via P/Invoke)
Save this as `Program.cs`. Windows and Linux runtimes using modern .NET (Core 5+) automatically manage file extensions (`.dll` vs `.so`) when searching for the exact library tag string name:

```csharp
using System;
using System.Runtime.InteropServices;

class Program {
    // Leaves off file extensions; .NET Core resolves the file suffix depending on the host OS
    [DllImport("americanNumberWordsToNumericals", CallingConvention = CallingConvention.Cdecl)]
    public static extern int word_to_numerical(string inputStr, out ulong result);

    [DllImport("americanNumberWordsToNumericals", CallingConvention = CallingConvention.Cdecl)]
    public static extern IntPtr get_last_error_message();

    static void Main() {
        string input = "one thousand and thirty";
        
        if (word_to_numerical(input, out ulong numericResult) == 0) {
            Console.WriteLine(\$"Parsed Success: {numericResult}");
        } else {
            string errorLog = Marshal.PtrToStringAnsi(get_last_error_message());
            Console.WriteLine(\$"Error Flagged: {errorLog}");
        }
    }
}
```
---

## ⚖️ Legal Disclaimer & Security Implication Notice

### 1. Limitation of Liability
This software is provided "as is," without warranty of any kind, express or implied, including but not limited to the warranties of merchantability, fitness for a particular purpose, and non-infringement. In no event shall the authors, copyright holders, or maintainers be held liable for any claim, damages, or other liability—whether in an action of contract, tort, or otherwise—arising from, out of, or in connection with the software or the use or other dealings in the software. **By executing, including, or compiling this codebase, you agree that you do so entirely at your own risk, and the author will not be held responsible for any damages to your device, operating system, or production environments.**

### 2. The Implication of Standalone (Zero-Dependency) Codebases
This project intentionally uses **zero external standard libraries or system headers** (`#include`) to achieve absolute platform portability and seamless foreign language inclusion (FFI). To do this, standard foundational mechanisms (such as custom string comparison, string copying, and character array memory padding tracking routines) were manually written and adapted into the code. 

Developers choosing to utilize this engine must understand the systemic architectural trade-offs:
* **The Vulnerability Trap:** Traditional software configurations rely on upstream package managers or operating system distributions to automatically patch vulnerabilities (such as out-of-bounds reads, buffer overflows, or pointer mismanagement errors) inside standard runtimes. Because this library is completely standalone and incorporates customized algorithmic patterns, **any downstream bug discovered in our baseline logic will not be fixed by system security updates.**
* **Security Debt:** If security vulnerabilities are discovered in any underlying algorithms or code structures borrowed and modified within this engine, it remains the absolute responsibility of the developer integrating this binary to manually refactor, recompile, and redeploy their version patches.

### 3. Open Source Maintenance & Contribution
Maintaining a zero-dependency system library requires meticulous, defensive engineering to ensure memory interfaces stay secure across different language runtimes (Python, Node.js, C#, etc.). 

If you are a developer, systems engineer, or security researcher who wants to help audit, optimize, or maintain this code engine, your contributions are highly welcome. Please get in touch with me directly through my GitHub profile or by opening an issue/pull request in this repository to coordinate development updates.

### 4. Replaced Library Reference Matrix

To transition this codebase into a pure, zero-dependency engine, all functionalities previously imported from standard development environments were completely stripped out. For version control and dependency auditing purposes, here are the original system libraries and specifications that were referenced to construct our custom, standalone algorithms:

* **`<string.h>` (ISO/IEC 9899:1999 Standard C Runtime)**
  * *Replaced Functions:* `strcmp`, `strcpy`, `strtok`
  * *Implication:* Custom tokenization loop and string block matching logic were rewritten to prevent memory segmentation dependencies during multi-threaded cross-language pointer parsing.
* **`<ctype.h>` (ISO/IEC 9899:1999 Character Handling)**
  * *Replaced Functions:* `tolower`, `isalnum`
  * *Implication:* Lowercase mapping is now processed using a lightweight ASCII bit-shift structure (`c + 32`), eliminating dependencies on local system location tables.
* **`<stdlib.h>` (Standard Utility Library)**
  * *Replaced Functions:* `malloc`, `free`
  * *Implication:* Heap management routines were entirely removed. The engine executes inside pre-allocated stack bounds, completely eliminating memory leak vectors within host platforms like Python or Node.js.
* **`<stdint.h>` (Fixed-width Integer Types Specification)**
  * *Replaced Data Types:* `uint64_t`
  * *Implication:* Native integer type scaling was replaced with standard 64-bit primitive configurations (`unsigned long long`). This ensures that value processing up to Quadrillions remains fully stable on modern 64-bit CPU architectures without needing separate system mapping layers.

## 📊 Test Suite Performance Verification

Below is the verified test run log executing on the **Pure Zero-Dependency 64-bit Engine**. All semantic checks, 32-bit overflow scenarios, sanitation filters, and grammatical order validation rules score a perfect **38/38 passing rating**.

### Section 1: Standard Cardinal Numbers


| Test Status | Input Phrase | Output Value | Verification Type |
| :--- | :--- | :--- | :--- |
| 🟢 **PASS** | `"one"` | `1` | Exact Numerical Match |
| 🟢 **PASS** | `"eleven"` | `11` | Exact Numerical Match |
| 🟢 **PASS** | `"twenty"` | `20` | Exact Numerical Match |
| 🟢 **PASS** | `"twenty five"` | `25` | Exact Numerical Match |
| 🟢 **PASS** | `"four hundred"` | `400` | Exact Numerical Match |
| 🟢 **PASS** | `"nine hundred ninety nine"` | `999` | Exact Numerical Match |

### Section 2: Complex Scales (Thousands, Millions, Billions)


| Test Status | Input Phrase | Output Value | Verification Type |
| :--- | :--- | :--- | :--- |
| 🟢 **PASS** | `"one thousand thirty"` | `1030` | Linear Scale Accumulation |
| 🟢 **PASS** | `"one thousand three"` | `1003` | Intermittent Zero Padding |
| 🟢 **PASS** | `"four hundred fifty six thousand"` | `456000` | Triplet Modified Scale |
| 🟢 **PASS** | `"two million three hundred thousand forty five"` | `2300045` | Multi-Scale Concat |
| 🟢 **PASS** | `"five hundred sixteen million two hundred thirty four thousand eight hundred twelve"` | `516234812` | Full Scale Sequence |

### Section 3: 64-Bit Core Math Engine Scaling (Trillions & Quadrillions)


| Test Status | Input Phrase | Output Value | Verification Type |
| :--- | :--- | :--- | :--- |
| 🟢 **PASS** | `"two billion"` | `2000000000` | Native 64-Bit Boundary |
| 🟢 **PASS** | `"five trillion"` | `5000000000000` | Native 64-Bit Boundary |
| 🟢 **PASS** | `"one quadrillion"` | `1000000000000000` | Native 64-Bit Boundary |
| 🟢 **PASS** | `"two billion one hundred forty seven million four hundred eighty three thousand six hundred forty eight"` | `2147483648` | **32-Bit Overflow Pass** |
| 🟢 **PASS** | `"nine billion"` | `9000000000` | **32-Bit Overflow Pass** |
| 🟢 **PASS** | `"ninety nine billion"` | `99000000000` | **32-Bit Overflow Pass** |

### Section 4: Sanitization, Case, and "And" Stripping


| Test Status | Input Phrase | Output Value | Filter Applied |
| :--- | :--- | :--- | :--- |
| 🟢 **PASS** | `"one hundred and two"` | `102` | `and` Fluff Removal |
| 🟢 **PASS** | `"ONE THOUSAND AND THIRTY"` | `1030` | Uppercase Flattening |
| 🟢 **PASS** | `"  one   thousand   thirty  "` | `1030` | Multi-Space Compaction |
| 🟢 **PASS** | `"twenty-five"` | `25` | Hyphen-to-Space Mapping |
| 🟢 **PASS** | `"nine billion, two hundred thousand, and forty-two."` | `9000200042` | Punctuation Stripping |

### Section 5: Expected Vocabulary & Grammar Errors (New Cap Limit)


| Test Status | Input Phrase | Target Thrown Error String |
| :--- | :--- | :--- |
| 🟢 **PASS** | `"one billion thrity"` | `"is not an accepted word."` |
| 🟢 **PASS** | `"million five"` | `"The first word cannot be a denomination or scale unit."` |
| 🟢 **PASS** | `"hundred"` | `"The first word cannot be a denomination or scale unit."` |
| 🟢 **PASS** | `"one quintillion"` | `"Numbers over Quadrillions are unsupported."` |
| 🟢 **PASS** | `"one quadrillion quintillion"` | `"Wrong input: quadrillion cannot be followed by quintillion."` |

### Section 6: Rule Engine Violations


| Test Status | Input Phrase | Expected Core Validator Violation Log |
| :--- | :--- | :--- |
| 🟢 **PASS** | `"one two"` | `"one cannot be followed by two."` |
| 🟢 **PASS** | `"eleven two"` | `"eleven cannot be followed by two."` |
| 🟢 **PASS** | `"eleven twelve"` | `"eleven cannot be followed by twelve."` |
| 🟢 **PASS** | `"eleven hundred"` | `"eleven cannot be followed by hundred."` |
| 🟢 **PASS** | `"twenty eleven"` | `"twenty cannot be followed by eleven."` |
| 🟢 **PASS** | `"twenty hundred"` | `"twenty cannot be followed by hundred."` |
| 🟢 **PASS** | `"one hundred hundred"` | `"hundred cannot be followed by hundred."` |
| 🟢 **PASS** | `"one thousand million"` | `"thousand cannot be followed by million."` |
| 🟢 **PASS** | `"one billion billion"` | `"billion cannot be followed by billion."` |
| 🟢 **PASS** | `"one thousand hundred"` | `"thousand cannot be followed by hundred."` |

### Section 7: Extreme Ceiling Value Performance Verification


| Test Status | Input Phrase | Output Value |
| :--- | :--- | :--- |
| 🟢 **PASS** | `"nine hundred ninety nine quadrillion nine hundred ninety nine trillion nine hundred ninety nine billion nine hundred ninety nine million nine hundred ninety nine thousand nine hundred ninety nine"` | `999999999999999999` |

***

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

License

Licensed under the GNU General Public License v3.0 — see LICENSE for details.
