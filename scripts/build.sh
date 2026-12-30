#!/usr/bin/env bash
# Deterministic build wrapper around controller/Makefile.
set -euo pipefail
cd "$(dirname "$0")/../controller"
make "$@"
