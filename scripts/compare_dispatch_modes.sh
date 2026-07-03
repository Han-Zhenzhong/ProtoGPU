#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

BUILD_DIR="${1:-build}"
WORKLOAD_JSON="${2:-assets/workloads/smoke_single_stream.json}"
BASE_CONFIG_JSON="${3:-assets/sim_configs/sim_simple_config.json}"
CONFIG="${CONFIG:-Release}"

cd "$REPO_ROOT"

need_build=0
if [[ ! -d "$BUILD_DIR" ]]; then
  need_build=1
fi

if [[ $need_build -eq 0 ]]; then
  if [[ ! -f "$BUILD_DIR/gpu-sim-cli" && ! -f "$BUILD_DIR/gpu-sim-cli.exe" && ! -f "$BUILD_DIR/$CONFIG/gpu-sim-cli" && ! -f "$BUILD_DIR/$CONFIG/gpu-sim-cli.exe" ]]; then
    need_build=1
  fi
fi

if [[ $need_build -eq 1 ]]; then
  echo "[dispatch-ab] build artifacts missing; building first"
  BUILD_TESTING=ON bash "$SCRIPT_DIR/build_all.sh" "$BUILD_DIR" "$CONFIG"
fi

CLI_CANDIDATES=(
  "$BUILD_DIR/gpu-sim-cli"
  "$BUILD_DIR/gpu-sim-cli.exe"
  "$BUILD_DIR/$CONFIG/gpu-sim-cli"
  "$BUILD_DIR/$CONFIG/gpu-sim-cli.exe"
)

CLI=""
for exe in "${CLI_CANDIDATES[@]}"; do
  if [[ -f "$exe" ]]; then
    CLI="$exe"
    break
  fi
done

if [[ -z "$CLI" ]]; then
  echo "error: cannot find gpu-sim-cli under $BUILD_DIR (config=$CONFIG)" >&2
  exit 2
fi

if [[ ! -f "$WORKLOAD_JSON" ]]; then
  echo "error: workload json not found: $WORKLOAD_JSON" >&2
  exit 2
fi

if [[ ! -f "$BASE_CONFIG_JSON" ]]; then
  echo "error: base config json not found: $BASE_CONFIG_JSON" >&2
  exit 2
fi

OUT_DIR="$BUILD_DIR/test_out/dispatch_ab"
rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR"

make_mode_config() {
  local mode="$1"
  local out="$2"

  # Keep base settings, but force sim.uop_dispatch_mode.
  # 1) remove any existing uop_dispatch_mode key
  # 2) inject the desired key at the beginning of the sim object
  perl -0777 -pe 's/"uop_dispatch_mode"\s*:\s*"[^"]*"\s*,?\s*//g; s/"sim"\s*:\s*\{/"sim": {"uop_dispatch_mode": "__MODE__",/s; s/,\s*}/}/g' "$BASE_CONFIG_JSON" \
    | sed "s/__MODE__/$mode/g" > "$out"
}

run_mode() {
  local mode="$1"
  local cfg="$2"
  local trace="$3"
  local stats="$4"
  local stdout_file="$5"
  local stderr_file="$6"

  echo "[dispatch-ab] running mode=$mode"
  set +e
  "$CLI" \
    --config "$cfg" \
    --workload "$WORKLOAD_JSON" \
    --trace "$trace" \
    --stats "$stats" \
    >"$stdout_file" 2>"$stderr_file"
  local rc=$?
  set -e

  if [[ $rc -ne 0 ]]; then
    echo "error: mode=$mode failed (exit=$rc)" >&2
    echo "--- stdout ($stdout_file) ---" >&2
    tail -n 200 "$stdout_file" >&2 || true
    echo "--- stderr ($stderr_file) ---" >&2
    tail -n 200 "$stderr_file" >&2 || true
    exit $rc
  fi
}

extract_steps() {
  local stdout_file="$1"
  local steps
  steps="$(sed -n 's/^Simulation completed in \([0-9][0-9]*\) steps$/\1/p' "$stdout_file" | tail -n 1)"
  if [[ -z "$steps" ]]; then
    echo "error: failed to parse steps from $stdout_file" >&2
    echo "--- stdout ($stdout_file) ---" >&2
    cat "$stdout_file" >&2
    exit 1
  fi
  echo "$steps"
}

normalize_stats() {
  local file="$1"
  tr -d '[:space:]' < "$file" \
    | sed -E 's/"uop\.dispatch\.registry_miss\.exec":[0-9]+,?//g' \
    | sed -E 's/"uop\.dispatch\.registry_miss\.mem":[0-9]+,?//g' \
    | sed -E 's/"uop\.dispatch\.registry_miss\.ctrl":[0-9]+,?//g' \
    | sed -E 's/"uop\.dispatch\.name_fallback":[0-9]+,?//g' \
    | sed -E 's/,}/}/g' \
    | sed -E 's/\{,/{/g'
}

action_histogram() {
  local trace="$1"
  grep -o '"action":"[^"]*"' "$trace" | sort | uniq -c | tr -s ' '
}

CFG_SWITCH="$OUT_DIR/config.switch_only.json"
CFG_REGISTRY="$OUT_DIR/config.registry_first.json"

make_mode_config "switch_only" "$CFG_SWITCH"
make_mode_config "registry_first" "$CFG_REGISTRY"

TRACE_SWITCH="$OUT_DIR/trace.switch_only.jsonl"
STATS_SWITCH="$OUT_DIR/stats.switch_only.json"
OUT_SWITCH="$OUT_DIR/stdout.switch_only.txt"
ERR_SWITCH="$OUT_DIR/stderr.switch_only.txt"

TRACE_REGISTRY="$OUT_DIR/trace.registry_first.jsonl"
STATS_REGISTRY="$OUT_DIR/stats.registry_first.json"
OUT_REGISTRY="$OUT_DIR/stdout.registry_first.txt"
ERR_REGISTRY="$OUT_DIR/stderr.registry_first.txt"

run_mode "switch_only" "$CFG_SWITCH" "$TRACE_SWITCH" "$STATS_SWITCH" "$OUT_SWITCH" "$ERR_SWITCH"
run_mode "registry_first" "$CFG_REGISTRY" "$TRACE_REGISTRY" "$STATS_REGISTRY" "$OUT_REGISTRY" "$ERR_REGISTRY"

if [[ ! -s "$STATS_SWITCH" || ! -s "$STATS_REGISTRY" ]]; then
  echo "error: missing stats outputs under $OUT_DIR" >&2
  exit 1
fi

if [[ ! -s "$TRACE_SWITCH" || ! -s "$TRACE_REGISTRY" ]]; then
  echo "error: missing trace outputs under $OUT_DIR" >&2
  exit 1
fi

steps_switch="$(extract_steps "$OUT_SWITCH")"
steps_registry="$(extract_steps "$OUT_REGISTRY")"

if [[ "$steps_switch" != "$steps_registry" ]]; then
  echo "error: step count mismatch" >&2
  echo "  switch_only=$steps_switch" >&2
  echo "  registry_first=$steps_registry" >&2
  exit 1
fi

norm_switch="$(normalize_stats "$STATS_SWITCH")"
norm_registry="$(normalize_stats "$STATS_REGISTRY")"

if [[ "$norm_switch" != "$norm_registry" ]]; then
  echo "error: normalized stats mismatch (excluding dispatch telemetry keys)" >&2
  echo "--- switch_only stats ---" >&2
  cat "$STATS_SWITCH" >&2
  echo "--- registry_first stats ---" >&2
  cat "$STATS_REGISTRY" >&2
  exit 1
fi

hist_switch="$(action_histogram "$TRACE_SWITCH")"
hist_registry="$(action_histogram "$TRACE_REGISTRY")"
if [[ "$hist_switch" != "$hist_registry" ]]; then
  echo "error: trace action histogram mismatch" >&2
  echo "--- switch_only histogram ---" >&2
  printf '%s\n' "$hist_switch" >&2
  echo "--- registry_first histogram ---" >&2
  printf '%s\n' "$hist_registry" >&2
  exit 1
fi

echo "[dispatch-ab] OK"
echo "[dispatch-ab] workload: $WORKLOAD_JSON"
echo "[dispatch-ab] base config: $BASE_CONFIG_JSON"
echo "[dispatch-ab] steps: $steps_switch"
echo "[dispatch-ab] normalized stats equivalent: yes"
echo "[dispatch-ab] trace action histogram equivalent: yes"
echo "[dispatch-ab] outputs: $OUT_DIR"
