#!/usr/bin/env bash
# S3 host checks: the S3 PWR key policy test, then the shared-core checks: the reused C6 files must match the C6
# copy, then the C6 host tests and the golden-byte self-test run in the C6 repo
# (they cover the shared core this firmware compiles unchanged).
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/sync_core.sh --check
# S3-only pure logic: the PWR key policy (hal/pwr_key_s3.h).
OUT_S3=${OUT_S3:-/tmp/s3_host_build}
mkdir -p "$OUT_S3"
c++ -std=c++17 -fsanitize=undefined -fno-sanitize-recover=undefined -g -O1 -Wall -Wextra \
    tools/pwr_key_test.cpp -o "$OUT_S3/pwr_key_test"
perl -e 'alarm 30; exec @ARGV' "$OUT_S3/pwr_key_test"
C6_DESK=$(cd -P c6-coop-reference/.. && pwd)
(cd "$C6_DESK/.." && bash Desk/test/run_host_tests.sh && python3 Desk/tools/coop_peer.py --selftest)
