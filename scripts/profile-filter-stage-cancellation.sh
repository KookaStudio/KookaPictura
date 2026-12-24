#!/usr/bin/env bash
# Run the OpenSpec per-tile-filter-cancellation native stage matrix.
set -u

if [[ $# != 2 || ! -x "$1" ]]; then
    printf 'Usage: %s QT_TEST_DRIVER EVIDENCE_DIRECTORY\n' "$0" >&2
    exit 2
fi
if [[ -z "${QT_QPA_PLATFORM:-}" || "$QT_QPA_PLATFORM" == offscreen || "$QT_QPA_PLATFORM" == minimal ]]; then
    printf 'Set QT_QPA_PLATFORM to the native display backend.\n' >&2
    exit 2
fi

driver=$1
evidence=$2
mkdir -p "$evidence" || exit 2
unset PICTURA_PROFILE_FILTER_WORKSPACES PICTURA_TEST_SHARD
failed=0
run_case() {
    local suite=$1 case_name=$2 stage=$3 tool=${4:-}
    local name=${stage//\//_}
    local sample status log
    if [[ -n "$tool" ]]; then
        name="$name-tool-$tool"
    fi
    for sample in warmup 1 2 3; do
        log="$evidence/$name-$sample.log"
        PICTURA_FILTER_CANCEL_STAGE="$stage" PICTURA_FILTER_CANCEL_TOOL="$tool" \
            "$driver" --suite "$suite" "$case_name" -maxwarnings 0 >"$log" 2>&1
        status=$?
        printf '%s\n' "$status" >"$log.exit"
        if ((status != 0)) || ! grep -qF "filter cancellation $stage completed_work" "$log"; then
            printf 'Unverified stage %s sample %s. See %s\n' "$name" "$sample" "$log" >&2
            failed=1
        fi
    done
}

for stage in \
    awa-viewport-constraints awa-detail-overlay awa-detail-draw awa-constraint-save awa-constraint-load \
    awa-viewport/awa-source awa-solve/awa-fine awa-solve/awa-solve \
    awa-viewport/awa-workspace-band awa-detail/awa-workspace-band \
    awa-viewport/awa-geometry awa-hit/awa-inverse awa-selection/awa-selection; do
    run_case tst_adaptive_wide_angle profileStageCancellation "$stage"
done
for stage in \
    vp-grid-prepare vp-grid-draw vp-plane-hit vp-plane-cycle vp-plane-press vp-plane-drag \
    vp-select-plane vp-eyedropper vp-preview-capture vp-preview-publish vp-preview-merge \
    vp-open/vp-layer-source vp-open/vp-backdrop-band vp-preview/vp-snapshot-copy \
    vp-preview/vp-view vp-finish/vp-grid-lines vp-finish/vp-map-root vp-float-edit/vp-heal-sweep; do
    run_case tst_vanishing_point_retouch profileStageCancellation "$stage"
done
for stage in vp-tool-press vp-tool-drag vp-tool-release; do
    for tool in 2 3 4 5; do
        run_case tst_vanishing_point_retouch profileStageCancellation "$stage" "$tool"
    done
done
for stage in mask-blend mask-target-convert mask-target-write; do
    run_case tst_filter_cancel profile_masked_output_cancellation "$stage"
done
exit "$failed"
