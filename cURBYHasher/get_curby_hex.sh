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
declare TARGET_PULSE="latest"
declare PULSE_TIMESTAMP=""
declare PULSE_CID=""
declare HEX_OUTPUT=""
declare PASSWORD_INPUT=""
declare VERIFY_HASH=""
declare -A OP_MAP=()
declare -A NUM_MAP=()

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MAPPING_FILE="${SCRIPT_DIR}/pair_mappings.conf"
CHAIN_CID="bafyriqci6f3st2mg7gq733ho4zvvth32zpy2mtiylixwmhoz6d627eo3jfpmbxepe54u2zdvymonq5sp3armtm4rodxsynsirr5g3xsbd3q4s"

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
  -m, --map <file>        Path to external mapping file (default: ./pair_mappings.conf)
  -i, --index <int>       Specific historical pulse index (default: latest)
  -p, --password <str>    Password string (prompts without echo if omitted)
  -h, --help              Show this help message

Native Bindings & Source Implementations:
  This repository also provides native C source and compiled library versions
  for direct integration into external applications (FFI, C/C++, Python, etc.):
    - curby.c / curby.h   Portable C source and public ABI header files
    - libcurby.so         Prebuilt / buildable Linux/Unix shared library
    - curby.dll           Prebuilt / buildable Windows dynamic-link library
EOF
  exit 0
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    -d|--digits)   DIGITS_PER_FACTOR=$((10#$2)); shift 2 ;;
    -m|--map)      MAPPING_FILE="$2"; shift 2 ;;
    -i|--index)    TARGET_PULSE="$2"; shift 2 ;;
    -p|--password) PASSWORD_INPUT="$2"; shift 2 ;;
    --poll)        POLL_INTERVAL=$((10#$2)); shift 2 ;;
    --verify)      VERIFY_HASH="$2"; shift 2 ;;
    -h|--help)     usage ;;
    *) echo "Unknown option: $1" >&2; usage ;;
  esac
done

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
  parsed_meta=$(curl -fsSL --compressed -H "Accept: application/json" "$api_url" | python3 -c '
import base64, json, sys
from datetime import datetime, timezone

raw = sys.stdin.buffer.read()
if not raw:
    sys.exit("Empty response from CURBy API")

hex_str = ""
pulse_idx = ""
ts = ""

# Case 1: Standard DAG-JSON response
try:
    text = raw.decode("utf-8")
    obj = json.loads(text)
    if isinstance(obj, list) and len(obj) > 0:
        obj = obj[0]

    cid = obj.get("cid", {}).get("/") or obj.get("/") or ""
    data_content = obj.get("data", {}).get("content", obj.get("content", obj))
    pulse_idx = str(data_content.get("index", ""))
    ts = data_content.get("payload", {}).get("timestamp", "")

    if cid.startswith("b"):
        b32_data = cid[1:].upper()
        padding = "=" * ((8 - len(b32_data) % 8) % 8)
        hex_str = base64.b32decode(b32_data + padding)[-64:].hex()
except (UnicodeDecodeError, json.JSONDecodeError):
    import re
    # Match CIDv1 (0x01) + <1-byte codec> + sha3-512 (0x14) + 64-byte length (0x40)
    matches = list(re.finditer(rb"\x01.\x14\x40", raw, re.DOTALL))
    if not matches or len(raw) < matches[0].start() + 4 + 64:
        sys.exit(f"Could not locate SHA3-512 CID digest in binary payload (len={len(raw)}, head={raw[:24].hex()})")
    pos = matches[0].start()
    hex_str = raw[pos + 4 : pos + 4 + 64].hex()

if not hex_str:
    sys.exit("Failed to extract 512-bit pulse digest")

epoch = int(datetime.fromisoformat(ts.replace("Z", "+00:00")).timestamp()) if ts else 0
print(f"{pulse_idx}|{ts or "historical-car"}|{epoch}|{hex_str}")
')

  IFS='|' read -r raw_index PULSE_TIMESTAMP PULSE_EPOCH HEX_OUTPUT <<< "$parsed_meta"

  # In --verify mode, TARGET_PULSE is already the known integer index if CAR omitted metadata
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
composite_hex, uint64_vector = [], []

for idx, ch in enumerate(password, start=1):
    ascii_val = ord(ch) & 0xFF
    acc = (ascii_val ^ prev_acc) & MASK64
    for op, factor in zip(ops, factors):
        if op == "+": acc = (acc + factor) & MASK64
        elif op == "-": acc = (acc - factor) & MASK64
        elif op == "*": acc = (acc * factor) & MASK64
        elif op == "^": acc = (acc ^ factor) & MASK64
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
    echo "VERIFICATION      : [MATCH] Password verified against Pulse #${PULSE_INDEX}."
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
      printf "\rWaiting for new pulse... (Current: #%d | Last checked: %s)" "$PULSE_INDEX" "$(date -u +%H:%M:%SZ)"
    fi
    sleep "$POLL_INTERVAL"
  done
else
  process_pulse "$TARGET_PULSE"
fi
