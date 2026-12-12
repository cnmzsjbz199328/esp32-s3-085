#!/usr/bin/env bash
# Shared-core checks from the S3 project: the reused C6 files must match the C6
# copy, then the C6 host tests and the golden-byte self-test run in the C6 repo
# (they cover the shared core this firmware compiles unchanged).
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/sync_core.sh --check
C6_DESK=$(cd -P c6-coop-reference/.. && pwd)
(cd "$C6_DESK/.." && bash Desk/test/run_host_tests.sh && python3 Desk/tools/coop_peer.py --selftest)
