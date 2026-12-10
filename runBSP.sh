#!/bin/bash

MATLAB_ROOT=/software/matlab-R2026a

export LD_LIBRARY_PATH="$MATLAB_ROOT/bin/glnxa64:$MATLAB_ROOT/extern/bin/glnxa64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

exec "$SCRIPT_DIR/build/BetterSerialPlotter" "$@"
