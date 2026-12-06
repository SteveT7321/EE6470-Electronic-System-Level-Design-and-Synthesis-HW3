#!/usr/bin/env bash
# Synthesise mm_col (HW3 median + mean filter, one column step) with Bambu and
# co-simulate the RTL with Verilator.
#   BAMBU=/path/to/bambu ./run.sh [VARIANT...]      (default: BASE UNROLL UNROLL_4P)
# Variants: BASE, UNROLL (see mm_top.c), UNROLL_4P = UNROLL + 4-port memories.
# Tested with Bambu 2026.11 (AppImage) + Verilator 4.028 on Ubuntu 20.04.
# Extracted AppImage: source squashfs-root/usr/settings.sh first, BAMBU=bambu.
# Older distros also need BAMBU_RTLIB (see Final-FFT/part1-hls/bambu/run.sh).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
BAMBU=${BAMBU:-bambu}
VARIANTS=${*:-BASE UNROLL UNROLL_4P}
if [ -n "${BAMBU_RTLIB:-}" ]; then
	export LD_LIBRARY_PATH="$BAMBU_RTLIB${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

for variant in $VARIANTS; do
	src_variant=$variant; extra=()
	case $variant in
	UNROLL_4P) src_variant=UNROLL; extra=(--channels-type=MEM_ACC_NN --channels-number=4) ;;
	esac
	# Software checks first: small testbench, then the full image vs the Python reference
	gcc -O2 -Wno-unknown-pragmas -DVARIANT_$src_variant=1 "$HERE/mm_top.c" "$HERE/tb.c" -o "$TMP/tb"
	"$TMP/tb"
	gcc -O2 -Wno-unknown-pragmas -DVARIANT_$src_variant=1 "$HERE/mm_top.c" "$HERE/host_check.c" -o "$TMP/hc"
	"$TMP/hc" "$HERE/../filter_base/lena_std_short_noise.bmp" "$TMP/out.bmp"
	python3 "$HERE/../reference/mm_reference.py" check "$HERE/../filter_base/lena_std_short_noise.bmp" "$TMP/out.bmp"

	out="$HERE/out-$variant"
	mkdir -p "$out"
	(
		cd "$out"
		"$BAMBU" "$HERE/mm_top.c" --top-fname=mm_col -O2 -DVARIANT_$src_variant=1 \
			--clock-period=10 "${extra[@]}" \
			--generate-tb="$HERE/tb.c" --simulate --simulator=VERILATOR \
			2>&1 | tee bambu.log
	)
	grep -iE "cycles|area|frequency|flip-flops" "$out/bambu.log" | tail -20 || true
done
