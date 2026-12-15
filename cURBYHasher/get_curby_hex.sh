#!/usr/bin/env bash
set -euo pipefail

if (( BASH_VERSINFO[0] < 4 )); then
  echo "Error: Bash 4.0+ is required (found ${BASH_VERSION})." >&2
  exit 1
fi

declare -i PULSE_INDEX=0
declare -i LAST_PULSE_INDEX=-1
declare -i PULSE_EPOCH=0
declare -i DIGITS_PER_FACTOR=1
declare -i CHUNK_SIZE=2
declare -i POLL_INTERVAL=0
declare -i MAP_EXPLICIT=0
declare -i CHAIN_EXPLICIT=0
declare TARGET_PULSE="latest"
declare PULSE_TIMESTAMP=""
declare PULSE_CID=""
declare HEX_OUTPUT=""
declare PASSWORD_INPUT=""
declare VERIFY_HASH=""
declare -A OP_MAP=()
declare -A NUM_MAP=()

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_MAPPING_FILE="${SCRIPT_DIR}/pair_mappings.conf"
MAPPING_FILE="$DEFAULT_MAPPING_FILE"

# Known CURBy Network Chain CIDs (https://colorado.edu)
DEFAULT_CHAIN_ALIAS="curby-rng"
DEFAULT_CHAIN_CID="bafyriqci6f3st2mg7gq733ho4zvvth32zpy2mtiylixwmhoz6d627eo3jfpmbxepe54u2zdvymonq5sp3armtm4rodxsynsirr5g3xsbd3q4s"
CHAIN_CID="$DEFAULT_CHAIN_CID"
CHAIN_LABEL="$DEFAULT_CHAIN_ALIAS"

resolve_chain_selection() {
  local input="${1:-}"
  local normalized
  normalized="$(printf '%s' "$input" | tr '[:upper:]' '[:lower:]' | xargs)"

  case "$normalized" in
    ""|"1"|"curby-rng"|"rng"|"default"|"$DEFAULT_CHAIN_CID")
      CHAIN_CID="$DEFAULT_CHAIN_CID"
      CHAIN_LABEL="curby-rng (Classical 60s Beacon - Default)"
      ;;
    "2"|"drand"|"drand-mirror"|"bafyriqa5k2d3t3r774geicueaed2wc2fosjwqeexfhwbptfgq7rcn5mwucnhfeuxu2nxbrch3rl6yqjlozhuswo5ln3xwjm35iftt3tpqlcgs")
      CHAIN_CID="bafyriqa5k2d3t3r774geicueaed2wc2fosjwqeexfhwbptfgq7rcn5mwucnhfeuxu2nxbrch3rl6yqjlozhuswo5ln3xwjm35iftt3tpqlcgs"
      CHAIN_LABEL="drand-mirror (No ISO timestamp; uses round/index)"
      ;;
    "3"|"curby-q"|"quantum"|"dirng"|"bafyriqhijw5soalbtppuwwjbskfiriqy6swa5qd5trgbzx4nypnu7mp7iyhx7m2iin2nxnglmngvjgirzb7bvlisxq3uygoik7ozbybxnftiw")
      CHAIN_CID="bafyriqhijw5soalbtppuwwjbskfiriqy6swa5qd5trgbzx4nypnu7mp7iyhx7m2iin2nxnglmngvjgirzb7bvlisxq3uygoik7ozbybxnftiw"
      CHAIN_LABEL="curby-q (Quantum DIRNG - Historical/Paused; phase-dependent metadata)"
      ;;
    "4"|"bell"|"nist-bell"|"nist-bell-experiment"|"bafyriqe3zxf5g4ifgqhea5zozxpdcfi5qcpkfpogtxzbizmmuxdjuzuq44a2cifbr7xplo4kcfsdz2c5pxfxektavrqxxb3nvbmclxz7qiz6e")
      CHAIN_CID="bafyriqe3zxf5g4ifgqhea5zozxpdcfi5qcpkfpogtxzbizmmuxdjuzuq44a2cifbr7xplo4kcfsdz2c5pxfxektavrqxxb3nvbmclxz7qiz6e"
      CHAIN_LABEL="nist-bell-experiment (Historical/Paused; status/queued/result union)"
      ;;
    "5"|"timestamp"|"curby-timestamp"|"tsa"|"bafyriqgdssb6xcnhimkaosz2rndn4cqwqa4iute5ebyldwcucbk7pgzrrhscaslqc4omaqoqezhqp3r7yi2qcrvu6hwrjce7ccj77ukengwa2")
      CHAIN_CID="bafyriqgdssb6xcnhimkaosz2rndn4cqwqa4iute5ebyldwcucbk7pgzrrhscaslqc4omaqoqezhqp3r7yi2qcrvu6hwrjce7ccj77ukengwa2"
      CHAIN_LABEL="curby-timestamp (Historical/Paused; RFC 3161 TSA token, no ISO timestamp)"
      ;;
    "6"|"seam"|"seam-chain"|"bafyriqei75kvbmjdbw5rixjmmm6nsoc4ik2wnd2vuk62zerd54geirmhewywnirfuzlwub45wgaft44tf3wabzxv6fcursbkgcaqouulhyfsc")
      CHAIN_CID="bafyriqei75kvbmjdbw5rixjmmm6nsoc4ik2wnd2vuk62zerd54geirmhewywnirfuzlwub45wgaft44tf3wabzxv6fcursbkgcaqouulhyfsc"
      CHAIN_LABEL="seam (ES256 separator chain; minimal timestamp payload)"
      ;;
    "7"|"weather"|"weather-chain"|"bafyriqakpv26jtrxzfo5hf5ysmpj4vkhy62pvti4mryrjqf3ezgx4rgiw7iu3dnkh55hoi757al45jtq7rrfs2jv7ybhnqfhrkfbfebofgzdm")
      CHAIN_CID="bafyriqakpv26jtrxzfo5hf5ysmpj4vkhy62pvti4mryrjqf3ezgx4rgiw7iu3dnkh55hoi757al45jtq7rrfs2jv7ybhnqfhrkfbfebofgzdm"
      CHAIN_LABEL="weather (ES256 Boulder weather; uses Unix 'dt' instead of ISO timestamp)"
      ;;
    bafy*)
      CHAIN_CID="$input"
      CHAIN_LABEL="custom-cid (${input:0:16}...)"
      ;;
    *)
      echo "Error: Unknown chain alias or invalid CID '$input'." >&2
      echo "Valid aliases: curby-rng, drand, curby-q, bell, timestamp, seam, weather, or a full bafy... CID." >&2
      exit 1
      ;;
  esac
}

print_chain_guide() {
  cat <<EOF
Available CURBy Network Chains & Data Differences:
  [1] curby-rng (Default) - Active classical 60s beacon. Includes ISO timestamp & index.
  [2] drand               - Active drand.love mirror. Omits ISO timestamp; uses round/index.
  [3] curby-q             - Quantum DIRNG chain (paused/historical). Multi-phase payloads.
  [4] bell                - NIST Bell experiment (paused/historical). Status/result union.
  [5] timestamp           - RFC 3161 TSA chain (paused/historical). Binary TSA token, no ISO timestamp.
  [6] seam                - ES256 logical separator chain. Minimal timestamp-only payload.
  [7] weather             - ES256 Boulder weather chain. Uses Unix 'dt' field instead of ISO timestamp.
  (Or paste any full Twine chain CID starting with 'bafy...')
EOF
}

usage() {
  cat <<EOF
Usage: $(basename "$0") [OPTIONS]

Status:
  EARLY PROOF OF CONCEPT — Built within the past 24 hours. Expect breaking
  changes, incomplete edge-case coverage, and active API iteration.

Modes:
  (Default)               Single snapshot: binds password to current pulse.
  --poll <seconds>        Live monitor: clears screen and updates hash on new pulses.
  --verify <hash_string>  Verify password against the exact pulse in <hash_string>.

Options:
  -d, --digits <int>      Mapped digits per numerical factor (default: 1)
  -c, --chain <id|alias>  CURBy chain CID or alias (default: curby-rng)
                          Aliases: curby-rng, drand, curby-q, bell, timestamp, seam, weather
  -m, --map <file>        Path to external mapping file (prompts if omitted; default: <script_dir>/pair_mappings.conf)
  -i, --index <int>       Specific historical pulse index (default: latest)
  -p, --password <str>    Password string (prompts without echo if omitted)
  -h, --help              Show this help message

Chain Differences Note:
  All CURBy chains emit 512-bit SHA3-512 CIDs (used for the 128-char hex stream),
  but metadata varies: 'curby-rng' provides standard ISO timestamps, 'drand' and
  'timestamp' omit ISO timestamps, 'weather' uses Unix 'dt', and historical/paused
  chains ('curby-q', 'bell', 'timestamp') do not advance on 'latest'.
EOF
  exit 0
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    -d|--digits)   DIGITS_PER_FACTOR=$((10#$2)); shift 2 ;;
    -c|--chain)    resolve_chain_selection "$2"; CHAIN_EXPLICIT=1; shift 2 ;;
    -m|--map)      MAPPING_FILE="$2"; MAP_EXPLICIT=1; shift 2 ;;
    -i|--index)    TARGET_PULSE="$2"; shift 2 ;;
    -p|--password) PASSWORD_INPUT="$2"; shift 2 ;;
    --poll)        POLL_INTERVAL=$((10#$2)); shift 2 ;;
    --verify)      VERIFY_HASH="$2"; shift 2 ;;
    -h|--help)     usage ;;
    *) echo "Unknown option: $1" >&2; usage ;;
  esac
done

if (( CHAIN_EXPLICIT == 0 )) && [[ -z "${CURBY_NONINTERACTIVE:-}" ]] && [[ -t 0 ]]; then
  echo ""
  print_chain_guide
  read -rp "Select CURBy chain [1-7, alias, or CID] [default: ${DEFAULT_CHAIN_ALIAS}]: " CUSTOM_CHAIN_INPUT
  resolve_chain_selection "$CUSTOM_CHAIN_INPUT"
fi

if (( MAP_EXPLICIT == 0 )) && [[ -z "${CURBY_NONINTERACTIVE:-}" ]] && [[ -t 0 ]]; then
  read -rp "Enter path to mapping file [${DEFAULT_MAPPING_FILE}]: " CUSTOM_MAP_INPUT
  if [[ -n "$CUSTOM_MAP_INPUT" ]]; then
    MAPPING_FILE="${CUSTOM_MAP_INPUT/#\~/$HOME}"
  fi
fi

if [[ -n "$VERIFY_HASH" ]]; then
  if [[ "$VERIFY_HASH" =~ ^curby:([0-9]+):c([0-9]+):d([0-9]+):([0-9a-f]+)$ ]]; then
    TARGET_PULSE="${BASH_REMATCH[1]}"
    EXPECTED_CHUNK="${BASH_REMATCH[2]}"
    DIGITS_PER_FACTOR=$((10#${BASH_REMATCH[3]}))
  else
    echo "Error: Invalid hash format." >&2
    exit 1
  fi
fi

(( DIGITS_PER_FACTOR < 1 )) && { echo "Error: Digits must be >= 1." >&2; exit 1; }
[[ ! -f "$MAPPING_FILE" ]] && { echo "Error: Mapping file not found at '$MAPPING_FILE'" >&2; exit 1; }

# shellcheck source=/dev/null
source "$MAPPING_FILE"

if [[ -n "$VERIFY_HASH" && "$CHUNK_SIZE" -ne "$EXPECTED_CHUNK" ]]; then
  echo "Error: Hash requires CHUNK_SIZE=${EXPECTED_CHUNK}, file has CHUNK_SIZE=${CHUNK_SIZE}." >&2
  exit 1
fi

if [[ -z "$PASSWORD_INPUT" ]]; then
  read -rsp "Enter password: " PASSWORD_INPUT
  echo ""
fi
[[ -z "$PASSWORD_INPUT" ]] && { echo "Error: Password cannot be empty." >&2; exit 1; }

declare -i HEX_TOTAL_LEN=128
declare -i CHUNKS_PER_TERM=$(( 1 + DIGITS_PER_FACTOR ))
declare -i CHARS_PER_TERM=$(( CHUNK_SIZE * CHUNKS_PER_TERM ))
declare -i COMPLETE_TERMS=$(( HEX_TOTAL_LEN / CHARS_PER_TERM ))
declare -i USED_CHARS=$(( COMPLETE_TERMS * CHARS_PER_TERM ))

(( COMPLETE_TERMS < 1 )) && { echo "Error: Term size (${CHARS_PER_TERM}) exceeds 128 chars." >&2; exit 1; }

process_pulse() {
  local target="$1"
  local base_host="random.colorado.edu"
  local api_path="api/chains"
  local api_url="https://${base_host}/${api_path}/${CHAIN_CID}/pulses/${target}"

  # Pipe curl directly to Python so binary CAR/CBOR responses never hit Bash string variables
  local parsed_meta
    local parsed_meta
  parsed_meta=$(curl -fsSL --compressed -H "Accept: application/json" "$api_url" | python3 -c '
import base64, json, re, sys
from datetime import datetime, timezone

raw = sys.stdin.buffer.read()
if not raw:
    sys.exit("Empty response from CURBy API")

hex_str = ""
pulse_idx = ""
ts = ""
epoch = 0
ts_note = ""

try:
    text = raw.decode("utf-8")
    obj = json.loads(text)
    if isinstance(obj, list) and len(obj) > 0:
        obj = next(iter(obj))

    if isinstance(obj, dict) and "error" in obj:
        err_msg = obj["error"].get("message", "Unknown API error")
        sys.exit(f"CURBy API Error: {err_msg}")

    cid = obj.get("cid", {}).get("/") or obj.get("/") or ""
    data_content = obj.get("data", {}).get("content", obj.get("content", obj))
    payload = data_content.get("payload", {}) if isinstance(data_content, dict) else {}

    raw_idx = data_content.get("index") if isinstance(data_content, dict) else None
    if raw_idx is None and isinstance(payload, dict):
        raw_idx = payload.get("round")
    if raw_idx is not None:
        pulse_idx = str(raw_idx)

    if isinstance(payload, dict):
        if isinstance(payload.get("timestamp"), str) and payload["timestamp"]:
            ts = payload["timestamp"]
        elif isinstance(payload.get("dt"), (int, float)):
            epoch = int(payload["dt"])
            ts = datetime.fromtimestamp(epoch, tz=timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        elif "tsa" in payload or "token" in payload or "timestampToken" in payload:
            ts_note = "unavailable (rfc3161-tsa-token)"
    elif isinstance(payload, str) and re.match(r"^\d{4}-\d{2}-\d{2}T", payload):
        ts = payload

    if not ts and isinstance(data_content, dict) and isinstance(data_content.get("timestamp"), str):
        ts = data_content["timestamp"]

    if cid.startswith("b"):
        b32_data = cid[1:].upper()
        padding = "=" * ((8 - len(b32_data) % 8) % 8)
        hex_str = base64.b32decode(b32_data + padding)[-64:].hex()
except (UnicodeDecodeError, json.JSONDecodeError):
    matches = list(re.finditer(rb"\x01.\x14\x40", raw, re.DOTALL))
    if not matches or len(raw) < matches[0].start() + 4 + 64:
        sys.exit(f"Could not locate SHA3-512 CID digest in binary payload (len={len(raw)}, head={raw[:24].hex()})")
    pos = matches[0].start()
    hex_str = raw[pos + 4 : pos + 4 + 64].hex()
    ts_note = "unavailable (binary-car-payload)"

if not hex_str:
    sys.exit("Failed to extract 512-bit pulse digest")

if ts and epoch == 0:
    try:
        epoch = int(datetime.fromisoformat(ts.replace("Z", "+00:00")).timestamp())
    except ValueError:
        epoch = 0

if not ts:
    ts = ts_note if ts_note else "unavailable (omitted-by-chain)"

print(f"{pulse_idx}|{ts}|{epoch}|{hex_str}")
' "$CHAIN_CID")
IFS='|' read -r raw_index PULSE_TIMESTAMP PULSE_EPOCH HEX_OUTPUT <<< "$parsed_meta"

# Fallback to requested numeric index if chain payload omitted index metadata

if [[ -z "$raw_index" && "$target" =~ ^[0-9]+$ ]]; then
raw_index="$target"
fi
if [[ -z "$raw_index" || -z "$HEX_OUTPUT" ]]; then
echo "Error: Failed to parse required fields from API response." >&2
return 1
fi
PULSE_INDEX=$((10#$raw_index))
if (( POLL_INTERVAL > 0 && PULSE_INDEX == LAST_PULSE_INDEX )); then
return 2
fi
LAST_PULSE_INDEX=$PULSE_INDEX
local -a parsed_ops=()
local -a parsed_factors=()
local expr_preview=""
for (( t=0; t<COMPLETE_TERMS; t++ )); do
local term_offset=$(( t * CHARS_PER_TERM ))
local op_chunk="${HEX_OUTPUT:term_offset:CHUNK_SIZE}"
local op_symbol="${OP_MAP[$op_chunk]:-}"
[[ -z "$op_symbol" ]] && { echo "Error: Unmapped op chunk '$op_chunk'." >&2; return 1; }
local factor_str=""
for (( d=1; d<=DIGITS_PER_FACTOR; d++ )); do
local digit_offset=$(( term_offset + (d * CHUNK_SIZE) ))
local num_chunk="${HEX_OUTPUT:digit_offset:CHUNK_SIZE}"
local digit_val="${NUM_MAP[$num_chunk]:-}"
[[ -z "$digit_val" ]] && { echo "Error: Unmapped num chunk '$num_chunk'." >&2; return 1; }
factor_str+="$digit_val"
done
parsed_ops+=("$op_symbol")
parsed_factors+=("$factor_str")
expr_preview+="${op_symbol} ${factor_str} "
done
if (( POLL_INTERVAL > 0 )); then
clear
echo "=== CURBy LIVE BEACON MONITOR (Polling every ${POLL_INTERVAL}s | Ctrl+C to stop) ==="
fi
echo "Chain             : $CHAIN_LABEL"
echo "Chain CID         : $CHAIN_CID"
echo "Pulse Index       : $PULSE_INDEX"
echo "Timestamp (ISO)   : $PULSE_TIMESTAMP"
echo "Timestamp (Unix)  : $PULSE_EPOCH"
echo "128-Char Hex      : $HEX_OUTPUT"
echo "Transform Chain   : [ASCII ^ Prev] ${expr_preview% } (Used: ${USED_CHARS}/128 chars)"
echo "--------------------------------------------------------------------------------"
printf "%-5s | %-6s | %-10s | %-22s | %-16s\n" "Pos" "Char" "ASCII Dec" "Unsigned 64-Bit Result" "Fixed-Width Hex"
echo "--------------------------------------------------------------------------------"
local mask_mode="true"
[[ -z "$VERIFY_HASH" && "$POLL_INTERVAL" -eq 0 ]] && mask_mode="false"
  mapfile -t calc_lines < <(python3 - "$PASSWORD_INPUT" "${parsed_ops[*]}" "${parsed_factors[*]}" "$mask_mode" <<'PY'
import sys

password = sys.argv[1]
ops = sys.argv[2].split()
factors = [int(f) for f in sys.argv[3].split()]
mask_mode = (sys.argv[4] == "true")

MASK64 = 0xFFFFFFFFFFFFFFFF
prev_acc = 0
composite_hex = []
uint64_vector = []

for idx, ch in enumerate(password, start=1):
    ascii_val = ord(ch) & 0xFF
    acc = (ascii_val ^ prev_acc) & MASK64
    for op, factor in zip(ops, factors):
        if op == "+":
            acc = (acc + factor) & MASK64
        elif op == "-":
            acc = (acc - factor) & MASK64
        elif op == "*":
            acc = (acc * factor) & MASK64
        elif op == "^":
            acc = (acc ^ factor) & MASK64
    prev_acc = acc
    hex_block = f"{acc:016x}"
    composite_hex.append(hex_block)
    uint64_vector.append(str(acc))
    print(f"ROW|{idx}|{'*' if mask_mode else ch}|{ascii_val}|{acc}|{hex_block}")

print(f"FINAL|{','.join(uint64_vector)}|{''.join(composite_hex)}")
PY
)
local composite_hex="" uint64_csv=""
for line in "${calc_lines[@]}"; do
IFS='|' read -r tag col1 col2 col3 col4 col5 <<< "$line"
if [[ "$tag" == "ROW" ]]; then
printf "%-5s | %-6s | %-10s | %-22s | %s\n" "$col1" "$col2" "$col3" "$col4" "$col5"
elif [[ "$tag" == "FINAL" ]]; then
uint64_csv="$col1"
composite_hex="$col2"
fi
done
COMPUTED_HASH="curby:${PULSE_INDEX}:c${CHUNK_SIZE}:d${DIGITS_PER_FACTOR}:${composite_hex}"
echo "--------------------------------------------------------------------------------"
echo "Unsigned Vector   : [${uint64_csv}]"
echo "Quantifiable Hash : ${COMPUTED_HASH}"
}
if [[ -n "$VERIFY_HASH" ]]; then
process_pulse "$TARGET_PULSE"
echo "--------------------------------------------------------------------------------"
if [[ "$COMPUTED_HASH" == "$VERIFY_HASH" ]]; then
echo "VERIFICATION      : [MATCH] Password verified against Pulse #${PULSE_INDEX} on ${CHAIN_LABEL}."
exit 0
else
echo "VERIFICATION      : [MISMATCH] Computed hash does not match stored record." >&2
exit 1
fi
elif (( POLL_INTERVAL > 0 )); then
trap 'echo -e "\nStopped live beacon monitor."; exit 0' INT TERM
while true; do
status=0
process_pulse "latest" || status=$?
if (( status == 2 )); then
printf "\rWaiting for new pulse on %s... (Current: #%d | Last checked: %s)" "$CHAIN_LABEL" "$PULSE_INDEX" "$(date -u +%H:%M:%SZ)"
fi
sleep "$POLL_INTERVAL"
done
else
process_pulse "$TARGET_PULSE"
fi