cURBYHasher

Non-AI Generated Note from Author(Khayeel): This is personal endeavor project in collaboration or with usage of Google Gemini's Free Tier LLM. The concept is mine, I merely asked the LLM to help make the construction faster, by doing the manual wirting of code and essentially skipping having to learn the usual nuances of differences in computer/programming languages.

⚠️ Status: Early Proof of Concept
Built within the past 24 hours. Expect breaking changes, evolving APIs, and active iteration. Do not use in production security environments without independent cryptographic review.
cURBYHasher is a deterministic, pulse-bound password hashing and verification utility powered by the University of Colorado Boulder's CURBy (Colorado University Randomness Beacon) quantum randomness pulses.
Instead of relying solely on static salts, cURBYHasher binds a password to a specific, publicly verifiable 512-bit SHA3-512 quantum randomness pulse. Using configurable hex lookup tables (OP_MAP and NUM_MAP), it translates the pulse digest into a deterministic sequence of 64-bit modular arithmetic operations (+, -, *, ^) chained across every character of the input password.

Features

• Beacon-Bound Hashing: Anchors every derived hash to an immutable CURBy pulse index (curby:<index>:c<chunk>:d<digits>:<blocks>).
• Deterministic 64-Bit Arithmetic Engine: Evaluates chained unsigned 64-bit (uint64_t) wrap-around operations per input character, ensuring exact parity across Bash, Python, and C/C++ implementations.
• Customizable Mapping Tables: Supports both sequential and randomized hex chunk lookup tables (1 to 128 hex characters per key) with non-zero numeric factors (1–9) to prevent zero-multiplication collapse.
• Snapshot, Live Polling, and Verification Modes: Generate one-off hashes, monitor live beacon updates in real time, or verify a password against a historical pulse index.
• DAG-JSON & Binary CARv1 Support: Parses standard CURBy DAG-JSON responses (including Zstandard-compressed payloads) as well as raw binary IPLD CARv1 archives.
• Cross-Language Roadmap: Includes a portable test suite designed to validate the Bash prototype alongside native C/C++ and shared library builds.

Repository Structure


File	Description
get_curby_hex.sh
	Main CLI tool for fetching CURBy pulses, deriving hashes, live polling, and verifying passwords.
generate_mappings.sh
	Automates generating pair_mappings.conf lookup tables (OP_MAP and NUM_MAP) in sequential or random mode.
test_suite.sh
	Automated unit, golden-vector, edge-case, and live beacon integration test suite.
curby.c / curby.h
	(Planned / In Progress) Portable C source and public ABI header for embedding in native applications.
libcurby.so
	(Planned / In Progress) Linux/Unix shared library build.
curby.dll
	(Planned / In Progress) Windows dynamic-link library build.


Prerequisites

• Bash (4.0+ for associative arrays)
• Python 3 (3.8+, standard library only)
• curl (compiled with --compressed / zstd support)

Quick Start


1. Generate a Mapping Configuration

Create a hex-to-operator and hex-to-digit mapping file (pair_mappings.conf):
bash
# Generate a full 2-character hex mapping (256 entries per map) sequentially
./generate_mappings.sh -l 2 -m sequential -o pair_mappings.conf

# Or generate 500 randomized 3-character hex entries
./generate_mappings.sh -l 3 -m random -c 500 -o custom_mappings.conf
Use code with caution.

2. Hash a Password (Snapshot Mode)

Fetch the latest CURBy quantum pulse and derive a hash:
bash
./get_curby_hex.sh -m pair_mappings.conf -d 1 -p "MySecretPassword!"
Use code with caution.
Example output format:
text
curby:<pulse_index>:c<chunk_size>:d<digits>:<64-bit_hex_blocks>
Use code with caution.

3. Verify a Password

Re-fetch the exact historical pulse embedded in the hash string and verify the password:
bash
./get_curby_hex.sh -m pair_mappings.conf --verify "curby:1647536:c2:d1:..." -p "MySecretPassword!"
Use code with caution.

4. Live Beacon Polling

Continuously monitor new CURBy pulses and recompute the bound hash automatically:
bash
./get_curby_hex.sh -m pair_mappings.conf --poll 10 -p "MySecretPassword!"
Use code with caution.

Running the Test Suite

test_suite.sh validates mapping generation, 64-bit arithmetic golden vectors, negative edge cases, and live network round-trips:
bash
# Run offline unit & golden vector tests (Suites A, B, and C)
./test_suite.sh

# Include live CURBy network integration tests (Suite D)
RUN_LIVE_TESTS=1 ./test_suite.sh
Use code with caution.

How the Hash Derivation Works

1. Pulse Retrieval: Fetches a 512-bit (128 hex character) SHA3-512 digest from a CURBy pulse (latest or a specific <index>).
2. Term Extraction: Slices the 128-character hex digest into terms of size CHUNK_SIZE * (1 + DIGITS_PER_FACTOR).
	• The first CHUNK_SIZE hex chars select an operator (+, -, *, ^) via OP_MAP.
	• Subsequent CHUNK_SIZE blocks build a multi-digit integer factor (1–9 per digit) via NUM_MAP.
3. Chained 64-Bit Evaluation: For each byte/character \(c_{i}\) of the password:
\(\text{acc}_{i}=(c_{i}\oplus \text{acc}_{i-1})\mod 2^{64}\)
Every extracted (operator, factor) pair is applied sequentially to \(\text{acc}_{i}\) modulo 2⁶⁴, and the resulting 16-character lowercase hex block is appended to the output string.
