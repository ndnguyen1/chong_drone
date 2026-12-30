#!/usr/bin/env bash
# Build (if needed) and flash over USB DFU via controller/Makefile.
set -euo pipefail
cd "$(dirname "$0")/../controller"
make flash
