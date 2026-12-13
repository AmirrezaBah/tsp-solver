#!/usr/bin/env bash
# Complete TSP experiment campaign: 21 x 3 x 2 x 2 = 252 runs.
# Usage: bash run_tsp_campaign.sh [--resume DIRECTORY] [--max-runs N]
set -euo pipefail
export LC_ALL=C

ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
TOTAL=252
TWO_OPT_LIMIT=2700
OR_OPT_LIMIT=3600
RESUME=''
MAX_RUNS=$TOTAL
OUT=''

usage() {
    echo 'Usage: bash run_tsp_campaign.sh [--resume DIRECTORY] [--max-runs N]'
    echo 'Default: run all 252 configurations sequentially.'
    echo '--resume: reuse a campaign directory and skip successful configurations.'
    echo '--max-runs: stop after N new attempts (optional, useful for a smoke test).'
}
while (($#)); do
    case "$1" in
        --resume) [[ $# -ge 2 ]] || { usage; exit 2; }; RESUME=$2; shift 2 ;;
        --max-runs) [[ $# -ge 2 && $2 =~ ^[1-9][0-9]{0,2}$ ]] || { usage; exit 2; }; MAX_RUNS=$2; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) usage; exit 2 ;;
    esac
done

for cmd in python3 sha256sum flock make gcc; do
    command -v "$cmd" >/dev/null || { echo "Missing required command: $cmd" >&2; exit 1; }
done

# Exact original instance manifest, sorted by DIMENSION (not filename).
# Each SHA-256 digest was computed from the provided instance archive.
readarray -t MANIFEST <<'MANIFEST_END'
48 att48.tsp 7a7b04423c4463e873ec5d1f0592ad4a5cba168018e3f4edfd7f7e541fde03ac
52 berlin52.tsp 8496a5838133e3c3eb25a9fa8893b1ac302593fc8dc325350643a0cabd8abadc
76 pr76.tsp 5746518c9358041835e887663ad6c8b65432ff4b21eabf69e46417b4324ddcec
532 att532.tsp ac1707613da7f07e65604dbfb52bdbcfe572747f01e776cc82d39659b52b18fc
1173 pcb1173.tsp 14f0665de450385aa6a59a6f002e8e99103d4550550d38525fa6deb5169d5920
1400 fl1400.tsp 7afc62a19f3c691f13193fbc55865938097071370882174c926aff722db42a7c
1577 fl1577.tsp cb473802e29b1f4190980683bd4dd16a12e7fdcf3a80d0448c52fdda27d2e5a5
1655 d1655.tsp d0467ac6193c1fcc09038c40691f7cc8bd061004a6ebfaf443e2675e9211f384
2103 d2103.tsp df39e98c45bdb377085491f5d273abde1634991a71c5b0b43f1cf65d755964b0
2152 u2152.tsp 11674ff5e28ab66ca4cf0a379fc2f45c60041c83e09a76fe22dd1d58f8f9c41a
2319 u2319.tsp a7156ff00bb77eade4578d2ea8380de08334983e74c194985981a4bee5f4825f
3038 pcb3038.tsp 25081ac540357ec34935a4b366f32e58b0d605565b888f876211769ec972b87a
3795 fl3795.tsp cd71aa52a4528e5425f639ade7183addc90b7a97d3809fe3d783449111ce06aa
4461 fnl4461.tsp bf07fbb812efbb179e573ee419b40979cd7dc56daafce0d4ee4eebcd55804241
7397 pla7397.tsp 0c79283fb194355c531fcb6227d4ce377504023b039c53e51d5a44d58cf29998
11849 rl11849.tsp abbfe2a3b9a039e7b86c8b01fcc4644ed2e7dc7a2b20f111392e07c20803386c
14051 brd14051.tsp ddfb0884fef819603869179f887b6a653f945b522c087b95c14a35babc1086ca
15112 d15112.tsp 45db9c1bd76685076c5a88f2e0cb3d86da35c2ac6ac027e000ed6cf5d9aca431
18512 d18512.tsp a3c9c7cce1821929052cf48a63a08a84cdbea718f5a219ac88d72b68c4357651
33810 pla33810.tsp 4f9f6755fb1bec037acde65387d04c512f6a3aa99288c4dc375dd135d90d1691
85900 pla85900.tsp a26144f6a9bc949c388334d954167f02da862f6134d5c3ab18bf14ce9f79ac20
MANIFEST_END

verify_instances() {
    local directory=$1 line n name digest
    local -a actual
    shopt -s nullglob
    actual=("$directory"/*.tsp)
    shopt -u nullglob
    [[ ${#actual[@]} -eq 21 ]] || { echo "Expected exactly 21 .tsp files in $directory" >&2; return 1; }
    for line in "${MANIFEST[@]}"; do
        read -r n name digest <<< "$line"
        printf '%s  %s\n' "$digest" "$name"
    done | (cd -- "$directory" && sha256sum --check --quiet)
}

# Each run is committed to its own atomic CSV row. Rebuilding the summary
# from these rows makes resuming safe even if a run was interrupted.
HEADER='run_id,instance,number_of_cities,distance_metric,initialization_method,optimization_method,search_time_limit_seconds,start_datetime,finish_datetime,wall_time_seconds,search_time_seconds,initial_length,accepted_moves,final_length,absolute_improvement,improvement_percent,status,exit_code,log_file,diagnostic'
refresh_csv() {
    local tmp="$OUT/results.csv.tmp" row
    printf '%s\n' "$HEADER" > "$tmp"
    for row in "$OUT"/rows/*.csv; do
        [[ -f "$row" ]] || continue
        cat -- "$row" >> "$tmp"
    done
    mv -f -- "$tmp" "$OUT/results.csv"
}

on_exit() {
    local rc=$?
    if [[ -n "$OUT" && -d "$OUT/rows" ]]; then
        printf '\nResults directory: %s\nCSV: %s/results.csv\n' "$OUT" "$OUT"
        if ((rc != 0)) && [[ -f "$OUT/snapshot.sha256" ]]; then
            printf 'To resume: bash %q --resume %q\n' "$ROOT/run_tsp_campaign.sh" "$OUT"
        fi
    fi
}
trap on_exit EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

if [[ -z "$RESUME" ]]; then
    [[ -f "$ROOT/Makefile" && -d "$ROOT/src" && -d "$ROOT/include" && -d "$ROOT/instances" ]] || {
        echo 'Place the script in the project directory containing Makefile, src/, include/ and instances/.' >&2; exit 1;
    }
    verify_instances "$ROOT/instances"
    OUT=$(mktemp -d "$ROOT/campaign_$(date +%Y%m%d_%H%M%S)_XXXXXX")
    mkdir -p "$OUT/rows" "$OUT/logs" "$OUT/snapshot/src" "$OUT/snapshot/include" "$OUT/snapshot/instances"
else
    OUT=$(cd -- "$RESUME" && pwd -P)
    [[ -d "$OUT/rows" && -d "$OUT/logs" && -f "$OUT/snapshot.sha256" && -x "$OUT/snapshot/tsp" ]] || {
        echo 'Not a valid completed-build campaign directory.' >&2; exit 1;
    }
fi

# Prevent two script processes from writing to the same campaign.
exec 9>"$OUT/.campaign.lock"
flock -n 9 || { echo 'This campaign is already running.' >&2; exit 1; }

if [[ -z "$RESUME" ]]; then
    # Build and run an isolated snapshot; never edit original project files.
    cp -- "$ROOT/Makefile" "$OUT/snapshot/"
    cp -- "$ROOT"/src/*.c "$OUT/snapshot/src/"
    cp -- "$ROOT"/include/*.h "$OUT/snapshot/include/"
    cp -- "$ROOT"/instances/*.tsp "$OUT/snapshot/instances/"
    cp -- "${BASH_SOURCE[0]}" "$OUT/campaign_script.sh"
    verify_instances "$OUT/snapshot/instances"
    echo 'Building the isolated project snapshot...'
    if ! (cd -- "$OUT/snapshot" && make clean && make) > "$OUT/build.log" 2>&1; then
        cat -- "$OUT/build.log" >&2
        echo 'Build failed; no experiments were run.' >&2
        exit 1
    fi
    if grep -Ei 'warning:|error:' "$OUT/build.log"; then
        echo 'Compiler diagnostic found. Review build.log before benchmarking.' >&2
        exit 1
    fi
    [[ -x "$OUT/snapshot/tsp" && -f "$OUT/snapshot/libtsp.a" ]] || { echo 'Build artifacts missing.' >&2; exit 1; }
    (cd -- "$OUT/snapshot" && sha256sum Makefile src/*.c include/*.h instances/*.tsp tsp libtsp.a) > "$OUT/snapshot.sha256"
    {
        printf 'Campaign created: %s\n' "$(date --iso-8601=seconds)"
        printf '2-opt limit (s): %s\nOr-opt limit (s): %s\n' "$TWO_OPT_LIMIT" "$OR_OPT_LIMIT"
        printf 'Timing: sequential runs; search limit excludes initialization and output.\n'
        printf 'Compiler flags: see build.log.\n\n'
        uname -a
        cat /etc/os-release
        gcc --version
        make --version
        if command -v lscpu >/dev/null; then lscpu; fi
        printf '\nSeed definition from source:\n'
        grep -n 'RANDOM_SEED' "$OUT/snapshot/src/main.c" || true
    } > "$OUT/environment.txt"
else
    # Keep identical campaign settings, executable, source and instances.
    cmp -s -- "${BASH_SOURCE[0]}" "$OUT/campaign_script.sh" || {
        echo "The campaign script differs from the original. Resume with the unchanged script." >&2; exit 1;
    }
    (cd -- "$OUT/snapshot" && sha256sum --check --quiet "$OUT/snapshot.sha256")
    verify_instances "$OUT/snapshot/instances"
fi

refresh_csv

# Python is only a standard-library helper for monotonic wall-clock timing,
# structured RESULT parsing, tour validation, and atomic CSV row writing.
run_one() {
    python3 - "$OUT" "$1" "$2" "$3" "$4" "$5" "$6" "$7" <<'PYTHON_END'
import csv
import datetime as dt
import decimal
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time

out = Path(sys.argv[1])
run_id, instance, cities, metric, initial, move, limit = sys.argv[2:]
n = int(cities)
snapshot = out / 'snapshot'
row_path = out / 'rows' / f'{run_id}.csv'
log = out / 'logs' / f'{run_id}_{Path(instance).stem}_{metric}_{initial}_{move}_{time.time_ns()}.log'
command = [str(snapshot / 'tsp'), str(snapshot / 'instances' / instance), metric, initial, move, limit]

def timestamp():
    return dt.datetime.now().astimezone().isoformat(timespec='milliseconds')

def interrupted(signum, frame):
    raise KeyboardInterrupt

signal.signal(signal.SIGTERM, interrupted)
start = timestamp()
t0 = time.monotonic()
rc = None
child = None
try:
    with log.open('wb') as f:
        child = subprocess.Popen(command, cwd=snapshot, stdout=f, stderr=subprocess.STDOUT, start_new_session=True)
        rc = child.wait()
except KeyboardInterrupt:
    if child is not None and child.poll() is None:
        child.terminate()
        try:
            child.wait(timeout=5)
        except subprocess.TimeoutExpired:
            child.kill()
            child.wait()
    print(f'Interrupted run {run_id}; partial log kept. Resume will retry this run.', file=sys.stderr)
    sys.exit(130)
except OSError as exc:
    diagnostic = str(exc)
    rc = 126
else:
    diagnostic = ''
wall = time.monotonic() - t0
finish = timestamp()

status = 'error'
search = before = after = moves = gain = percentage = ''
try:
    if rc != 0:
        raise ValueError(diagnostic or f'Solver exited with code {rc}')
    lines = log.read_text(encoding='utf-8', errors='replace').splitlines()
    results = [line for line in lines if line.startswith('RESULT,')]
    if len(results) != 1:
        raise ValueError(f'Expected exactly one RESULT line; found {len(results)}')
    fields = results[0].split(',')
    if len(fields) != 10 or fields[1:5] != [instance, metric, initial, move]:
        raise ValueError('RESULT fields do not match requested configuration')
    _, _, _, _, _, b, a, m, s, state = fields
    if state not in ('local_optimum', 'time_limit'):
        raise ValueError(f'Unexpected solver status {state}')
    D = decimal.Decimal
    bnum, anum, snum = map(D, (b, a, s))
    if not all(v.is_finite() and v >= 0 for v in (bnum, anum, snum)) or not re.fullmatch(r'[0-9]+', m):
        raise ValueError('Invalid numeric RESULT fields')
    if anum > bnum:
        raise ValueError('Reported final length exceeds initial length')
    # Verify the full returned tour, including the 85,900-city case.
    if lines.count('Final tour:') != 1:
        raise ValueError('Missing or duplicated final tour heading')
    begin = lines.index('Final tour:') + 1
    end = lines.index(results[0])
    tour = [int(token) for line in lines[begin:end] for token in line.split()]
    if len(tour) != n or tour[0] != 1 or len(set(tour)) != n or min(tour) != 1 or max(tour) != n:
        raise ValueError('Final tour is not a permutation of 1..n starting at city 1')
    before, after, moves, search = b, a, m, s
    gain = f'{bnum-anum:.2f}'
    percentage = f'{100*(bnum-anum)/bnum:.6f}' if bnum else ''
    status = state
    diagnostic = ''
except (OSError, ValueError, decimal.InvalidOperation, IndexError) as exc:
    diagnostic = str(exc).replace('\r', ' ').replace('\n', ' ')

row = [run_id, instance, cities, metric, initial, move, limit, start, finish,
       f'{wall:.6f}', search, before, moves, after, gain, percentage, status, rc,
       str(log.relative_to(out)), diagnostic]
tmp = row_path.with_suffix('.tmp')
with tmp.open('w', newline='', encoding='utf-8') as f:
    csv.writer(f, lineterminator='\n').writerow(row)
    f.flush()
    os.fsync(f.fileno())
os.replace(tmp, row_path)
if status == 'error':
    print(f'  ERROR: {diagnostic} (log: {log.name})', flush=True)
else:
    print(f'  {status} | search={search}s | wall={wall:.3f}s | moves={moves} | improvement={percentage}%', flush=True)
PYTHON_END
}

attempted=0
id=0
skipped=0
errors=0
for line in "${MANIFEST[@]}"; do
    read -r n instance digest <<< "$line"
    for metric in euclidean rounded manhattan; do
        for initial in random nn; do
            for move in 2opt oropt; do
                id=$((id+1))
                printf -v run_id '%03d' "$id"
                row="$OUT/rows/$run_id.csv"
                # Fields 17/18 are status and process exit code. Skip only
                # successful rows; error rows are retried on --resume.
                if [[ -f "$row" ]] && awk -F, '$17 ~ /^(local_optimum|time_limit)$/ && $18 == 0 {ok=1} END{exit !ok}' "$row"; then
                    skipped=$((skipped+1))
                    continue
                fi
                if ((attempted >= MAX_RUNS)); then
                    echo "Stopped after $attempted new attempts as requested."
                    printf 'To resume: bash %q --resume %q\n' "$ROOT/run_tsp_campaign.sh" "$OUT"
                    exit 0
                fi
                limit=$TWO_OPT_LIMIT
                [[ $move != oropt ]] || limit=$OR_OPT_LIMIT
                printf '[%s/%s] %s (%s cities) | %s | %s | %s | limit=%ss | %s\n' \
                    "$run_id" "$TOTAL" "$instance" "$n" "$metric" "$initial" "$move" "$limit" "$(date --iso-8601=seconds)"
                run_one "$run_id" "$instance" "$n" "$metric" "$initial" "$move" "$limit"
                refresh_csv
                attempted=$((attempted+1))
                if ! awk -F, '$17 ~ /^(local_optimum|time_limit)$/ && $18 == 0 {ok=1} END{exit !ok}' "$row"; then
                    errors=$((errors+1))
                fi
            done
        done
    done
done

printf '\nCampaign reached the end of the schedule. New attempts: %s; previously successful: %s; errors this session: %s.\n' "$attempted" "$skipped" "$errors"
awk -F, 'NR>1 {count[$17]++; total++} END {printf "CSV rows: %d / 252 | local_optimum: %d | time_limit: %d | error: %d\n", total, count["local_optimum"], count["time_limit"], count["error"]}' "$OUT/results.csv"
if ((errors > 0)); then
    echo 'Some configurations failed. Review their logs; --resume will retry them.' >&2
    exit 1
fi
echo 'All 252 configurations completed successfully (including time-limited runs).'
