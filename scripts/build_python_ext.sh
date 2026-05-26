#!/usr/bin/env bash
set -euo pipefail

PYTHON=${1:-python3}
CXX=${CXX:-g++}

INCLUDES=$($PYTHON -m pybind11 --includes)
EXT_SUFFIX=$($PYTHON -c "import sysconfig; print(sysconfig.get_config_var('EXT_SUFFIX'))")

OUT=matchzero${EXT_SUFFIX}

echo "Building Python extension as ${OUT} using ${CXX}"

COMMON_FLAGS=( -O3 -Wall -shared -std=c++17 -fPIC )

ARGS=("${COMMON_FLAGS[@]}" ${INCLUDES} src/bindings.cpp src/order_book.cpp src/snapshot.cpp src/trade_log.cpp)

if [[ "$(uname)" == "Darwin" ]]; then
  # macOS needs dynamic lookup for Python symbols
  EXTRA=( -undefined dynamic_lookup )
else
  EXTRA=()
fi

${CXX} "${ARGS[@]}" "${EXTRA[@]}" -o "${OUT}"

echo "Built ${OUT}" 
