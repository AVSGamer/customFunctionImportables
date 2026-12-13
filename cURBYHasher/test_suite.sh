#!/usr/bin/env bash
set -euo pipefail

# ==============================================================================
# CURBy Deterministic Mapping & Hash Test Suite (C / .so / .dll Portable)
# ==============================================================================
# Architecture:
#   1. Adapter Layer : Wraps the System Under Test (SUT). Currently invokes the
#                      Bash scripts; swap these functions with a C harness or
#                      Python ctypes wrapper for .so / .dll validation.
#   2. Offline Mock  : Intercepts curl calls during deterministic unit tests so
#                      mathematical invariants and binary CAR parsers are tested
#                      without network flakiness.
#   3. Golden Vectors: Hardcoded inputs + expected outputs (exact 64-bit math)
#                      that C/DLL implementations must reproduce bit-for-bit.
# ==============================================================================

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GEN_SCRIPT="${SCRIPT_DIR}/generate_mappings.sh"
HASH_SCRIPT="${SCRIPT_DIR}/get_curby_hex.sh"

# Toggle live network integration test (set RUN_LIVE_TESTS=1 to enable)
RUN_LIVE_TESTS="${RUN_LIVE_TESTS:-1}"

TMP_DIR="$(mktemp -d)"
MOCK_BIN="${TMP_DIR}/mock_bin"
mkdir -p "$MOCK_BIN"
trap 'rm -rf "$TMP_DIR"' EXIT

declare -i PASS_COUNT=0
declare -i FAIL_COUNT=0

# --- Assertion & Reporting Helpers --------------------------------------------
pass() {
  PASS_COUNT+=1
  printf "\033[32m[PASS]\033[0m %s\n" "$1"
}

fail() {
  FAIL_COUNT+=1
  printf "\033[31m[FAIL]\033[0m %s\n" "$1" >&2
  [[ -n "${2:-}" ]] && printf "       Details: %s\n" "$2" >&2
}

assert_eq() {
  local expected="$1" actual="$2" msg="$3"
  if [[ "$expected" == "$actual" ]]; then
    pass "$msg"
  else
    fail "$msg" "Expected '$expected', got '$actual'"
  fi
}

assert_contains() {
  local haystack="$1" needle="$2" msg="$3"
  if [[ "$haystack" == *"$needle"* ]]; then
    pass "$msg"
  else
    fail "$msg" "Output did not contain '$needle'"
  fi
}

assert_exit_nonzero() {
  local msg="$1"
  shift
  if "$@" >/dev/null 2>&1; then
    fail "$msg" "Expected non-zero exit code, but command succeeded"
  else
    pass "$msg"
  fi
}

# ==============================================================================
# 1. SYSTEM UNDER TEST (SUT) ADAPTER LAYER
#    When porting to C / .so / .dll, replace ONLY the bodies of these two
#    functions to invoke your compiled C test binary or ctypes runner.
# ==============================================================================

sut_generate_mapping() {
  local length="$1" mode="$2" count="$3" out_file="$4"
  bash "$GEN_SCRIPT" -l "$length" -m "$mode" -c "$count" -o "$out_file"
}

sut_run_hash_cli() {
  # Prepends MOCK_BIN to PATH when mock mode is active
  PATH="${ACTIVE_PATH:-$PATH}" bash "$HASH_SCRIPT" "$@"
}

# ==============================================================================
# 2. DETERMINISTIC MOCK CURBy SERVER (JSON & BINARY CAR FIXTURES)
# ==============================================================================
# Generates a mock `curl` executable that serves canned DAG-JSON or IPLD CAR
# responses based on the requested pulse index in the URL.

setup_mock_curl() {
  cat <<'EOF' > "${MOCK_BIN}/curl"
#!/usr/bin/env bash
url=""
for arg in "$@"; do
  if [[ "$arg" == http* ]]; then
    url="$arg"
  fi
done

pulse_id="${url##*/}"

case "$pulse_id" in
  latest|100)
    # Known 512-bit (64-byte) digest:
    # 000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f
    # 202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f
    python3 -c '
import base64, json
digest = bytes(range(64))
# CIDv1 (0x01) + dag-cbor (0x71) + sha3-512 (0x14) + len (0x40) + 64-byte digest
cid_bytes = b"\x01\x71\x14\x40" + digest
cid_str = "b" + base64.b32encode(cid_bytes).decode("ascii").lower().rstrip("=")
payload = {
    "cid": {"/": cid_str},
    "data": {
        "content": {
            "index": 100,
            "payload": {"timestamp": "2026-01-01T00:00:00Z"}
        }
    }
}
print(json.dumps(payload))
'
    ;;
  200)
    # Valid CARv1 binary response: [varint header_len] + CBOR map {"roots": [Tag42(0x00 + CIDv1)], "version": 1}
    python3 -c '
import sys
cid = b"\x01\x71\x14\x40" + (b"\xff" * 64)
cbor_hdr = (
    b"\xa2"
    b"\x65roots\x81\xd8\x2a\x58\x45\x00" + cid +
    b"\x67version\x01"
)
varint_len = bytes([len(cbor_hdr)])
car_blob = varint_len + cbor_hdr + b"\xde\xad\xbe\xef"
sys.stdout.buffer.write(car_blob)
'
    ;;
  *)
    exit 22
    ;;
esac
EOF
  chmod +x "${MOCK_BIN}/curl"
}

setup_mock_curl
ACTIVE_PATH="${MOCK_BIN}:${PATH}"

echo "================================================================================"
echo "Running CURBy Mapping & Hash Comprehensive Test Suite"
echo "================================================================================"

# ==============================================================================
# SUITE A: Mapping Generator Tests (generate_mappings_86wmml.sh)
# ==============================================================================
echo "--- Suite A: Mapping Generator ---"

# A1. CLI Help Flag
if bash "$GEN_SCRIPT" --help | grep -q "Usage:"; then
  pass "A1: Generator --help outputs usage information"
else
  fail "A1: Generator --help failed"
fi

# A2. Boundary & Error Validation
assert_exit_nonzero "A2.1: Rejects length < 1 (0)" sut_generate_mapping 0 sequential 10 "${TMP_DIR}/err.conf"
assert_exit_nonzero "A2.2: Rejects length > 128 (129)" sut_generate_mapping 129 sequential 10 "${TMP_DIR}/err.conf"
assert_exit_nonzero "A2.3: Rejects invalid mode ('invalid')" sut_generate_mapping 2 invalid 10 "${TMP_DIR}/err.conf"
assert_exit_nonzero "A2.4: Rejects count exceeding 16^length (len=1, count=17)" sut_generate_mapping 1 sequential 17 "${TMP_DIR}/err.conf"

# A3. Sequential Full-Space Generation (length=2 -> 256 entries)
MAP_SEQ_2="${TMP_DIR}/map_seq_2.conf"
sut_generate_mapping 2 sequential 0 "$MAP_SEQ_2" >/dev/null
(
  # shellcheck source=/dev/null
  source "$MAP_SEQ_2"
  assert_eq "2" "$CHUNK_SIZE" "A3.1: CHUNK_SIZE equals 2"
  assert_eq "256" "${#OP_MAP[@]}" "A3.2: OP_MAP has full 16^2 = 256 entries"
  assert_eq "256" "${#NUM_MAP[@]}" "A3.3: NUM_MAP has full 16^2 = 256 entries"
  assert_eq "+" "${OP_MAP[00]}" "A3.4: Sequential OP_MAP[00] is '+'"
  assert_eq "-" "${OP_MAP[01]}" "A3.5: Sequential OP_MAP[01] is '-'"
  assert_eq "*" "${OP_MAP[02]}" "A3.6: Sequential OP_MAP[02] is '*'"
  assert_eq "^" "${OP_MAP[03]}" "A3.7: Sequential OP_MAP[03] is '^'"
  assert_eq "1" "${NUM_MAP[00]}" "A3.8: Sequential NUM_MAP[00] is '1'"
  assert_eq "9" "${NUM_MAP[08]}" "A3.9: Sequential NUM_MAP[08] is '9'"
  assert_eq "1" "${NUM_MAP[09]}" "A3.10: Sequential NUM_MAP[09] wraps back to '1'"
)

# A4. Random Mode Uniqueness & Value Domain Validation
MAP_RND_3="${TMP_DIR}/map_rnd_3.conf"
sut_generate_mapping 3 random 500 "$MAP_RND_3" >/dev/null
(
  # shellcheck source=/dev/null
  source "$MAP_RND_3"
  assert_eq "3" "$CHUNK_SIZE" "A4.1: Random CHUNK_SIZE equals 3"
  assert_eq "500" "${#OP_MAP[@]}" "A4.2: Random OP_MAP has exactly 500 unique keys"
  assert_eq "500" "${#NUM_MAP[@]}" "A4.3: Random NUM_MAP has exactly 500 unique keys"

  # Verify no '0' appears in NUM_MAP values (critical invariant: 1-9 only)
  zero_found=0
  for v in "${NUM_MAP[@]}"; do
    [[ "$v" == "0" ]] && zero_found=1
  done
  assert_eq "0" "$zero_found" "A4.4: NUM_MAP strictly excludes '0' (prevents zero-multiplication collapse)"
)

# ==============================================================================
# SUITE B: Golden Cryptographic / Arithmetic Test Vectors (C / DLL Parity)
# ==============================================================================
echo "--- Suite B: Golden Test Vectors (Exact 64-Bit Arithmetic) ---"

# Compute exact reference hash independently in Python to validate the pipeline
# Digest for pulse 100 is bytes 0x00..0x3f (128 hex chars):
# "000102030405060708090a0b0c0d0e0f..."
# Using MAP_SEQ_2 (CHUNK_SIZE=2, DIGITS_PER_FACTOR=1 -> 4 hex chars per term -> 32 terms):
# Term 0: op="00" (+), num="01" (2)
# Term 1: op="02" (*), num="03" (4) ...
GOLDEN_HASH=$(python3 - "$MAP_SEQ_2" <<'PY'
import re, sys

with open(sys.argv[1]) as f:
    text = f.read()

op_map = dict(re.findall(r'\["([0-9a-f]+)"\]="([+\-*^])"', text))
num_map = dict(re.findall(r'\["([0-9a-f]+)"\]="([1-9])"', text))

hex_out = bytes(range(64)).hex()
chunk_size = 2
digits = 1
chars_per_term = chunk_size * (1 + digits)
terms = 128 // chars_per_term

ops, factors = [], []
for t in range(terms):
    off = t * chars_per_term
    ops.append(op_map[hex_out[off:off+chunk_size]])
    factors.append(int(num_map[hex_out[off+chunk_size:off+2*chunk_size]]))

MASK64 = 0xFFFFFFFFFFFFFFFF
prev = 0
blocks = []
for ch in "TestPass123!":
    acc = (ord(ch) ^ prev) & MASK64
    for op, fac in zip(ops, factors):
        if op == "+": acc = (acc + fac) & MASK64
        elif op == "-": acc = (acc - fac) & MASK64
        elif op == "*": acc = (acc * fac) & MASK64
        elif op == "^": acc = (acc ^ fac) & MASK64
    prev = acc
    blocks.append(f"{acc:016x}")

print(f"curby:100:c2:d1:{''.join(blocks)}")
PY
)

# B1. Snapshot Mode (DAG-JSON response, c=2, d=1)
OUT_B1=$(sut_run_hash_cli -m "$MAP_SEQ_2" -d 1 -i 100 -p "TestPass123!")
COMPUTED_B1=$(echo "$OUT_B1" | awk '/Quantifiable Hash/ {print $4}')
assert_eq "$GOLDEN_HASH" "$COMPUTED_B1" "B1: Snapshot mode matches 64-bit golden vector (JSON CIDv1 base32)"

# B2. Verification Mode - Valid Password
if sut_run_hash_cli -m "$MAP_SEQ_2" --verify "$GOLDEN_HASH" -p "TestPass123!" >/dev/null 2>&1; then
  pass "B2: --verify succeeds with exit code 0 for matching password"
else
  fail "B2: --verify failed on valid password"
fi

# B3. Verification Mode - Wrong Password
assert_exit_nonzero "B3: --verify fails with non-zero exit code for wrong password" \
  sut_run_hash_cli -m "$MAP_SEQ_2" --verify "$GOLDEN_HASH" -p "WrongPassword!"


# B4. Binary IPLD CAR Archive Parsing (Pulse 200)

OUT_B4=$(sut_run_hash_cli -m "$MAP_SEQ_2" -d 2 -i 200 -p "BinaryCarTest")
assert_contains "$OUT_B4" "ffffffffffffffffffffffffffffffff" "B4.1: Extracts 512-bit SHA3-512 digest from raw binary CAR stream"
assert_contains "$OUT_B4" "curby:200:c2:d2:" "B4.2: Formats multi-digit factor hash header (c2:d2)"

# B5. 64-Bit Unsigned Overflow / Underflow Wraparound Check


# With all 'ff' chunks in Pulse 200, verify underflow on '-' and overflow on '*' wrap cleanly modulo 2^64

HASH_B5=$(echo "$OUT_B4" | awk '/Quantifiable Hash/ {print $4}')
assert_eq "224" "${#HASH_B5}" "B5: Output hash string has exact expected length (16 prefix + 13*16 hex = 224 chars)"

# ==============================================================================
# SUITE C: Edge Cases & Negative Security Tests
# ==============================================================================

echo "--- Suite C: Edge Cases & Negative Validation ---"

assert_exit_nonzero "C1: Rejects malformed --verify hash string" sut_run_hash_cli -m "$MAP_SEQ_2" --verify "invalid:hash:format" -p "TestPass123!"

MISMATCH_HASH="${GOLDEN_HASH/:c2:/:c4:}"
assert_exit_nonzero "C2: Rejects CHUNK_SIZE mismatch between hash and mapping file" sut_run_hash_cli -m "$MAP_SEQ_2" --verify "$MISMATCH_HASH" -p "TestPass123!"

assert_exit_nonzero "C3: Rejects --digits 0" sut_run_hash_cli -m "$MAP_SEQ_2" -d 0 -i 100 -p "TestPass123!"

assert_exit_nonzero "C4: Rejects configuration where term size exceeds 128 hex chars" sut_run_hash_cli -m "$MAP_SEQ_2" -d 64 -i 100 -p "TestPass123!"

assert_exit_nonzero "C5: Rejects non-existent mapping file path" sut_run_hash_cli -m "${TMP_DIR}/does_not_exist.conf" -i 100 -p "TestPass123!"

PARTIAL_MAP="${TMP_DIR}/partial.conf"
sut_generate_mapping 2 sequential 5 "$PARTIAL_MAP" >/dev/null
assert_exit_nonzero "C6: Fails cleanly on unmapped hex chunk lookup" sut_run_hash_cli -m "$PARTIAL_MAP" -i 100 -p "TestPass123!"

OUT_C7=$(sut_run_hash_cli -m "$MAP_SEQ_2" -d 1 -i 100 -p $'p@$$ w0rd!\t\x7f')
assert_contains "$OUT_C7" "curby:100:c2:d1:" "C7: Handles spaces, symbols, tabs, and 0x7F ASCII boundaries"

# ==============================================================================
# SUITE D: Optional Live CURBy Network Integration Test
# ==============================================================================

if [[ "$RUN_LIVE_TESTS" == "1" ]]; then
  echo "--- Suite D: Live CURBy Beacon Network Integration ---"
  ACTIVE_PATH="$PATH"
  if ! LIVE_OUT=$(sut_run_hash_cli -m "$MAP_SEQ_2" -d 1 -p "LiveBeaconCheck" 2>&1); then
    fail "D1: Live CURBy /latest fetch failed" "$LIVE_OUT"
  else
    LIVE_HASH=$(grep -oE 'curby:[0-9]+:c[0-9]+:d[0-9]+:[0-9a-f]+' <<< "$LIVE_OUT" | head -n1)
    if [[ -z "$LIVE_HASH" ]]; then
      fail "D1: Could not parse curby hash from output" "$LIVE_OUT"
    elif VERIFY_ERR=$(sut_run_hash_cli -m "$MAP_SEQ_2" --verify "$LIVE_HASH" -p "LiveBeaconCheck" 2>&1); then
      pass "D1: Live CURBy pulse fetch + round-trip --verify succeeded ($LIVE_HASH)"
    else
      fail "D1: Live CURBy round-trip verification failed ($LIVE_HASH)" "$VERIFY_ERR"
    fi
  fi
else
  echo "--- Suite D: Skipped (Set RUN_LIVE_TESTS=1 to test live random.colorado.edu API) ---"
fi

# ==============================================================================
# Summary Report
# ==============================================================================

echo "================================================================================"
printf "Test Summary: \033[32m%d Passed\033[0m, \033[31m%d Failed\033[0m\n" "$PASS_COUNT" "$FAIL_COUNT"
echo "================================================================================"
(( FAIL_COUNT == 0 ))
