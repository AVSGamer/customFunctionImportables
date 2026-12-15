#!/usr/bin/env bash
set -euo pipefail
export CURBY_NONINTERACTIVE=1

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GEN_SCRIPT="${SCRIPT_DIR}/generate_mappings.sh"
MAIN_SCRIPT="${SCRIPT_DIR}/get_curby_hex.sh"

# Implementation target adapter (supports Bash and C / .so / .dll builds)
IMPL_MODE="bash"
NATIVE_BIN="${CURBY_NATIVE_BIN:-}"

usage() {
  cat <<EOF
Usage: $(basename "$0") [OPTIONS]

Runs the offline and online verification suite for CURBy Mapping & Hash scripts.

Options:
  --live                  Also run a live network test against random.colorado.edu
  --impl <bash|c>         Target implementation to test (default: bash)
  --native-bin <path>     Path to compiled C CLI wrapper / harness when --impl c
  -h, --help              Show this help message
EOF
  exit 0
}

RUN_LIVE=0
while [[ $# -gt 0 ]]; do
  case "$1" in
    --live)       RUN_LIVE=1; shift ;;
    --impl)       IMPL_MODE="$2"; shift 2 ;;
    --native-bin) NATIVE_BIN="$2"; shift 2 ;;
    -h|--help)    usage ;;
    *) echo "Unknown option: $1" >&2; usage ;;
  esac
done

TMP_DIR="$(mktemp -d)"
MOCK_PID=""
cleanup() {
  if [[ -n "$MOCK_PID" ]]; then
    kill "$MOCK_PID" 2>/dev/null || true
  fi
  rm -rf "$TMP_DIR"
}
trap cleanup EXIT

declare -i PASS_COUNT=0
declare -i FAIL_COUNT=0

pass() {
  PASS_COUNT+=1
  printf "\033[0;32m[PASS]\033[0m %s\n" "$1"
}

fail() {
  FAIL_COUNT+=1
  printf "\033[0;31m[FAIL]\033[0m %s\n" "$1" >&2
}

assert_eq() {
  local actual="$1" expected="$2" label="$3"
  if [[ "$actual" == "$expected" ]]; then
    pass "$label"
  else
    fail "$label (expected: '$expected', actual: '$actual')"
  fi
}

assert_contains() {
  local haystack="$1" needle="$2" label="$3"
  if [[ "$haystack" == *"$needle"* ]]; then
    pass "$label"
  else
    fail "$label (expected substring: '$needle')"
  fi
}

MOCK_PORT=""
run_hasher() {
  if [[ "$IMPL_MODE" == "bash" ]]; then
    PATH="${TMP_DIR}/bin:${PATH}" bash "$MAIN_SCRIPT" "$@"
  elif [[ "$IMPL_MODE" == "c" ]]; then
    [[ -z "$NATIVE_BIN" || ! -x "$NATIVE_BIN" ]] && {
      echo "Error: --impl c requires --native-bin <executable> (or CURBY_NATIVE_BIN)." >&2
      exit 1
    }
    CURBY_API_BASE_URL="http://127.0.0.1:${MOCK_PORT}" "$NATIVE_BIN" "$@"
  else
    echo "Error: Unknown --impl '$IMPL_MODE'" >&2
    exit 1
  fi
}

echo "================================================================================"
echo "Running CURBy Mapping & Hash Comprehensive Test Suite (impl: ${IMPL_MODE})"
echo "================================================================================"

echo "--- Suite A: Mapping Generator ---"

HELP_OUT="$(bash "$GEN_SCRIPT" --help)"
assert_contains "$HELP_OUT" "Usage:" "A1: Generator --help outputs usage information"

for bad_case in \
  "-l 0|length < 1 (0)" \
  "-l 129|length > 128 (129)" \
  "-m invalid|invalid mode ('invalid')" \
  "-l 1 -c 17|count exceeding 16^length (len=1, count=17)"
do
  IFS='|' read -r args desc <<< "$bad_case"
  # shellcheck disable=SC2086
  if bash "$GEN_SCRIPT" $args -o "${TMP_DIR}/bad.conf" >/dev/null 2>&1; then
    fail "A2: Should reject $desc"
  else
    pass "A2: Rejects $desc"
  fi
done

SEQ_MAP="${TMP_DIR}/seq_len2.conf"
bash "$GEN_SCRIPT" -l 2 -m sequential -o "$SEQ_MAP" >/dev/null
(
  # shellcheck source=/dev/null
  source "$SEQ_MAP"
  [[ "$CHUNK_SIZE" -eq 2 ]] || exit 11
  [[ "${#OP_MAP[@]}" -eq 256 ]] || exit 12
  [[ "${#NUM_MAP[@]}" -eq 256 ]] || exit 13
  [[ "${OP_MAP[00]}" == "+" ]] || exit 14
  [[ "${OP_MAP[01]}" == "-" ]] || exit 15
  [[ "${OP_MAP[02]}" == "*" ]] || exit 16
  [[ "${OP_MAP[03]}" == "^" ]] || exit 17
  [[ "${NUM_MAP[00]}" == "1" ]] || exit 18
  [[ "${NUM_MAP[08]}" == "9" ]] || exit 19
  [[ "${NUM_MAP[09]}" == "1" ]] || exit 20
) && pass "A3: Sequential len=2 full 256-entry maps & cycle verified" \
  || fail "A3: Sequential len=2 map verification failed (code $?)"

RAND_MAP="${TMP_DIR}/rand_len3.conf"
bash "$GEN_SCRIPT" -l 3 -m random -c 500 -o "$RAND_MAP" >/dev/null
(
  # shellcheck source=/dev/null
  source "$RAND_MAP"
  [[ "$CHUNK_SIZE" -eq 3 ]] || exit 21
  [[ "${#OP_MAP[@]}" -eq 500 ]] || exit 22
  [[ "${#NUM_MAP[@]}" -eq 500 ]] || exit 23
  for v in "${NUM_MAP[@]}"; do
    [[ "$v" != "0" ]] || exit 24
  done
) && pass "A4: Random len=3 (500 entries) excludes zero-multiplication" \
  || fail "A4: Random len=3 verification failed (code $?)"

echo "--- Suite B: Golden Test Vectors & Multi-Chain Schemas ---"

mkdir -p "${TMP_DIR}/bin"
FIXTURE_JSON="${TMP_DIR}/pulse_42.json"
FIXTURE_CAR="${TMP_DIR}/pulse_42.car"
FIXTURE_DRAND="${TMP_DIR}/pulse_drand.json"
FIXTURE_WEATHER="${TMP_DIR}/pulse_weather.json"

python3 - "$FIXTURE_JSON" "$FIXTURE_CAR" "$FIXTURE_DRAND" "$FIXTURE_WEATHER" <<'PY'
import base64, json, sys

_, f_json, f_car, f_drand, f_weather = sys.argv

hex_digest = "".join(f"{i:02x}" for i in range(64))
digest_bytes = bytes.fromhex(hex_digest)

# CIDv1 (0x01) + dag-cbor (0x71) + sha3-512 (0x14) + length 64 (0x40) + digest
cid_bytes = b"\x01\x71\x14\x40" + digest_bytes
cid_str = "b" + base64.b32encode(cid_bytes).decode("ascii").rstrip("=").lower()

# 1. Standard curby-rng DAG-JSON
doc_rng = {
    "cid": {"/": cid_str},
    "data": {
        "content": {
            "index": 42,
            "payload": {"timestamp": "2026-01-01T00:00:00Z"}
        }
    }
}
with open(f_json, "w", encoding="utf-8") as f:
    json.dump(doc_rng, f)

# 2. Binary CAR payload
with open(f_car, "wb") as f:
    f.write(b"\x3a\xa2\x65roots\x81\xd8\x2a\x58\x25\x00" + cid_bytes + b"\x00\x01payload")

# 3. drand-mirror DAG-JSON (no ISO timestamp, uses round)
doc_drand = {
    "cid": {"/": cid_str},
    "data": {
        "content": {
            "payload": {"round": 777, "randomness": "deadbeef"}
        }
    }
}
with open(f_drand, "w", encoding="utf-8") as f:
    json.dump(doc_drand, f)

# 4. weather DAG-JSON (uses Unix integer 'dt')
doc_weather = {
    "cid": {"/": cid_str},
    "data": {
        "content": {
            "index": 88,
            "payload": {"dt": 1767225600, "weather": [{"main": "Clear"}]}
        }
    }
}
with open(f_weather, "w", encoding="utf-8") as f:
    json.dump(doc_weather, f)
PY

if [[ "$IMPL_MODE" == "bash" ]]; then
  cat > "${TMP_DIR}/bin/curl" <<EOF
#!/usr/bin/env bash
url="\${!#}"
case "\$url" in
  *bafyriqa5k2d3*) cat "${FIXTURE_DRAND}" ;;
  *bafyriqakpv26*) cat "${FIXTURE_WEATHER}" ;;
  */pulses/999*)   cat "${FIXTURE_CAR}" ;;
  *)               cat "${FIXTURE_JSON}" ;;
esac
EOF
  chmod +x "${TMP_DIR}/bin/curl"
elif [[ "$IMPL_MODE" == "c" ]]; then
  MOCK_PORT="$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1]); s.close()')"
  python3 - "$MOCK_PORT" "$FIXTURE_JSON" "$FIXTURE_CAR" "$FIXTURE_DRAND" "$FIXTURE_WEATHER" <<'PY' &
import http.server, socketserver, sys

_, port_str, f_json, f_car, f_drand, f_weather = sys.argv
port = int(port_str)

class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if "bafyriqa5k2d3" in self.path:
            target = f_drand
        elif "bafyriqakpv26" in self.path:
            target = f_weather
        elif "/pulses/999" in self.path:
            target = f_car
        else:
            target = f_json
        with open(target, "rb") as fp:
            data = fp.read()
        self.send_response(200)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def log_message(self, *args):
        pass

socketserver.TCPServer.allow_reuse_address = True
with socketserver.TCPServer(("127.0.0.1", port), Handler) as httpd:
    httpd.serve_forever()
PY
  MOCK_PID=$!
  sleep 0.15
fi

OUT_D2="$(run_hasher -m "$SEQ_MAP" -d 2 -p "Ab" -i 42)"
HASH_D2="$(printf '%s\n' "$OUT_D2" | awk -F': ' '/^Quantifiable Hash/{print $2}')"
EXPECTED_D2="curby:42:c2:d2:0000000551e968734a682629ecd0bef3"
assert_eq "$HASH_D2" "$EXPECTED_D2" "B1: Golden vector (d=2, pw='Ab', default curby-rng)"

if run_hasher -m "$SEQ_MAP" --verify "$EXPECTED_D2" -p "Ab" >/dev/null 2>&1; then
  pass "B2: --verify succeeds for matching password"
else
  fail "B2: --verify failed for matching password"
fi

if run_hasher -m "$SEQ_MAP" --verify "$EXPECTED_D2" -p "Ac" >/dev/null 2>&1; then
  fail "B3: --verify should fail on wrong password"
else
  pass "B3: --verify rejects wrong password"
fi

OUT_CAR="$(run_hasher -m "$SEQ_MAP" -d 2 -p "Ab" -i 999)"
HASH_CAR="$(printf '%s\n' "$OUT_CAR" | awk -F': ' '/^Quantifiable Hash/{print $2}')"
assert_eq "$HASH_CAR" "curby:999:c2:d2:0000000551e968734a682629ecd0bef3" "B4: Binary CAR payload extracts SHA3-512 CID"

OUT_DRAND="$(run_hasher -c drand -m "$SEQ_MAP" -d 2 -p "Ab")"
assert_contains "$OUT_DRAND" "Pulse Index       : 777" "B5.1: drand chain extracts 'round' as Pulse Index"
assert_contains "$OUT_DRAND" "Timestamp (ISO)   : unavailable (omitted-by-chain)" "B5.2: drand chain handles missing ISO timestamp"

OUT_WEATHER="$(run_hasher -c weather -m "$SEQ_MAP" -d 2 -p "Ab")"
assert_contains "$OUT_WEATHER" "Timestamp (ISO)   : 2026-01-01T00:00:00Z" "B6.1: weather chain converts Unix 'dt' to ISO timestamp"
assert_contains "$OUT_WEATHER" "Timestamp (Unix)  : 1767225600" "B6.2: weather chain preserves Unix 'dt' epoch"

echo "--- Suite C: Negative & Edge Cases ---"

if run_hasher -m "${TMP_DIR}/nonexistent.conf" -p "test" >/dev/null 2>&1; then
  fail "C1: Should fail on missing mapping file"
else
  pass "C1: Rejects missing mapping file"
fi

if run_hasher -c invalid-chain -m "$SEQ_MAP" -p "test" >/dev/null 2>&1; then
  fail "C2: Should fail on unknown chain alias"
else
  pass "C2: Rejects unknown chain alias"
fi

if run_hasher -m "$SEQ_MAP" -d 65 -p "test" >/dev/null 2>&1; then
  fail "C3: Should fail when term length > 128 chars"
else
  pass "C3: Rejects term size exceeding 128 chars"
fi

if (( RUN_LIVE == 1 )); then
  echo "--- Suite D: Live Network Integration ---"
  if [[ "$IMPL_MODE" == "c" ]]; then
    LIVE_OUT="$(CURBY_API_BASE_URL="" "$NATIVE_BIN" -m "$SEQ_MAP" -d 1 -p "livecheck")"
  else
    LIVE_OUT="$(bash "$MAIN_SCRIPT" -m "$SEQ_MAP" -d 1 -p "livecheck")"
  fi

LIVE_HASH="$(printf '%s\n' "$LIVE_OUT" | awk -F': ' '/^Quantifiable Hash/{print $2}')"
  if [[ "$LIVE_HASH" =~ ^curby:[0-9]+:c2:d1:[0-9a-f]{144}$ ]]; then
    pass "D1: Live CURBy network snapshot produced valid hash ($LIVE_HASH)"
  else
    fail "D1: Live CURBy network test returned unexpected format: '$LIVE_HASH'"
  fi
fi

echo "================================================================================"
printf "Test Summary: %d Passed, %d Failed\n" "$PASS_COUNT" "$FAIL_COUNT"
echo "================================================================================"
(( FAIL_COUNT == 0 ))