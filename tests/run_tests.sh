#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Current-format regression suite. Build firmware first for generated tables and target checks.
# EXTENDED=1 additionally runs all UI goldens and bounded sanitizers/fuzzing.
set -eu
cd "$(dirname "$0")/.."
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
OUT=build/host
mkdir -p "$OUT"
CC="${CC:-cc} -O1 -w -Ibuild/gen -Ifirmware/src -I$OUT"
python3 tools/check_layers.py
python3 tests/layers_test.py
python3 tests/runtime_report_test.py
python3 tools/bundle_editor.py --check
"${PYTHON:-python3}" tests/branding_assets_test.py
for test in scheduler scheduler_ui storage shared_reset upreset user_journal preset_poly settings input text_ref midi_uart persistence backup web_sample_store project_slots project_owned project_ui bank editor generative generative_graph generative_mute generative_cue_keys generative_impact generative_build generative_drop generative_dynamics generative_melody generative_space generative_clear generative_transport generative_session generative_timer velocity_continuity generative_accel generative_percent branding dualcore_recovery runtime_optimization runtime_protocol flt_pole feat13 ui ui_rows preset_browser audio dsp_precision fmini_cache engine_optimization stereo sample mb synth fmini midi_control midi_out ties arp_rec arp_seq; do
    echo "== $test"
    $CC -o "$OUT/${test}_test" "tests/${test}_test.c" -lm
    "$OUT/${test}_test"
done
echo "== engine workloads and Neon Tides loop regression"
$CC -o "$OUT/engine_workload_profile" tests/engine_workload_profile.c -lm
node tests/engine_workload_profile.mjs "$OUT/engine_workload_profile"
echo "== SMK-37 storage owner"
$CC -Ifirmware/hal -DBOARD_SMK37=1 -o "$OUT/smk_owner_test" tests/smk_owner_test.c
"$OUT/smk_owner_test"
echo "== SMK-37 sample path"
$CC -DBOARD_SMK37=1 -DTEST_SMK_SAMPLES_ONLY=1 '-DSMK_DATA_FAMILY="TEST"' -o "$OUT/smk_samples_test" tests/editor_test.c -lm
"$OUT/smk_samples_test"
echo "== threaded dual-core smoke"
$CC -pthread -DUNDERTOW_ADAPTIVE=1 -DVOICES_2CORE=8 -o "$OUT/dualcore_test" tests/dualcore_test.c -lm
SCENE='mix: PHYS FM6' "$OUT/dualcore_test"
SCENE='mix: SYNTH FMINI' "$OUT/dualcore_test"
$CC -pthread -DC1_TEST_FIXED_BUDGET=1 -o "$OUT/dualcore_sixteen" tests/dualcore_test.c -lm
SCENE='mix: PHYS FM6' "$OUT/dualcore_sixteen"
BUDGET=1 "$OUT/dualcore_sixteen"
if [ "${DUALCORE_EXTENDED:-0}" = 1 ]; then "$OUT/dualcore_test"; fi
if [ "${TSAN:-0}" = 1 ]; then
    $CC -pthread -DVOICES_2CORE=8 -g -fsanitize=thread -o "$OUT/dualcore_tsan" tests/dualcore_test.c -lm
    SCENE='mix: PHYS FM6' "$OUT/dualcore_tsan"
fi
echo "== flash-time LED refresh"
$CC -DTEST_FLASH_LED_SCAN=1 -o "$OUT/input_flash_test" tests/input_test.c
"$OUT/input_flash_test"
python3 tests/flash_led_target_test.py
python3 tools/memory_report.py --check --output "$OUT/memory-report.json"
echo "== muted audio equivalence"
$CC -o "$OUT/muted_fast" tests/muted_continuity_test.c -lm
$CC -DUNDERTOW_SILENT_MIX_FASTPATH=0 -o "$OUT/muted_reference" tests/muted_continuity_test.c -lm
"$OUT/muted_fast" > "$OUT/muted-fast.txt"
"$OUT/muted_reference" > "$OUT/muted-reference.txt"
cmp "$OUT/muted-fast.txt" "$OUT/muted-reference.txt"
echo "== six-track RAM/audio profile"
$CC -o "$OUT/ram_audio_profile" tests/ram_audio_profile.c -lm
"$OUT/ram_audio_profile" > "$OUT/ram-audio-profile.jsonl"
python3 -c 'import json; from pathlib import Path; r=[json.loads(s) for s in Path("build/host/ram-audio-profile.jsonl").read_text().splitlines()]; assert len(r)==4 and r[0]["pcm_hash"]==r[1]["pcm_hash"] and all(x["energy"] for x in r); print("RAM/audio profile: four six-track workloads; neutral PCM identical")'
echo "== portable project files"
$CC -o "$OUT/project_file_test" tests/project_file_test.c -lm
"$OUT/project_file_test" "$OUT/project-file-fixture.json"
node web/test_project.mjs "$OUT/project-file-fixture.json"
echo "== v1.2 projects on sample-free FM-1"
$CC -DUNDERTOW_USER_SAMPLES=0 -DUNDERTOW_ONDEMAND_FM6=1 -DUNDERTOW_VERSION='"v1.5"' -o "$OUT/project_file_no_samples_test" tests/project_file_test.c -lm
"$OUT/project_file_no_samples_test" "$OUT/project-file-no-samples.json"
node web/test_project_import.mjs "$OUT/project-file-no-samples.json"
echo "== FM-1 storage with reclaimed user-sample range"
$CC -DUNDERTOW_USER_SAMPLES=0 -o "$OUT/project_owned_no_samples_test" tests/project_owned_test.c -lm
"$OUT/project_owned_no_samples_test"
echo "== FM-1 on-demand FM6 patch storage"
$CC -DUNDERTOW_USER_SAMPLES=0 -DUNDERTOW_ONDEMAND_FM6=1 -o "$OUT/project_owned_on_demand_test" tests/project_owned_test.c -lm
"$OUT/project_owned_on_demand_test"
# 44.1-kHz ring/load/drift simulations.
echo "== USB product names"
$CC -DT_CDC=0 -DT_UAC=1 -DT_LAYOUT=0 -DT_ON=0 -o "$OUT/usb_string_test" tests/usb_string_test.c
"$OUT/usb_string_test"
$CC -DUNDERTOW_LOADER=1 -DT_CDC=0 -DT_UAC=0 -DT_LAYOUT=0 -DT_ON=0 -o "$OUT/usb_loader_string_test" tests/usb_string_test.c
"$OUT/usb_loader_string_test"
echo "== uac"
$CC -DHALF_FRAMES=1024 -DT_CDC=1 -o "$OUT/uac_test" tests/uac_test.c -lm
"$OUT/uac_test"
node web/test_project_import.mjs
node web/test_web.mjs
node web/test_backup.mjs
python3 tests/target_budget.py build/undertow.dis tests/target_budget.txt
python3 tests/font_metrics_test.py
"${PYTHON:-python3}" tests/text_spacing_test.py
python3 tests/noinit_check.py build/undertow.dis
python3 tests/install_test.py
echo "== loader"
$CC -o "$OUT/ldr_test" tests/ldr_test.c
"$OUT/ldr_test" "$(python3 tools/current_firmware.py)"
if [ "${EXTENDED:-0}" = 1 ]; then
    FV=$(sed -n 's/^#define UNDERTOW_VERSION "\([^"]*\)".*/\1/p' firmware/src/undertow.c)
    $CC "-DUNDERTOW_VERSION=\"$FV\"" '-D__DATE__="Jan  1 2026"' -o "$OUT/ui_render" tests/ui_render.c -lm
    mkdir -p build/ui_new/ppm build/ui_slot
    UI_GOLDEN=tests/ui_golden.txt "$OUT/ui_render" build/ui_new build/ui_slot
    SAN="$CC -g -fsanitize=address,undefined -fno-sanitize=shift,signed-integer-overflow,bounds,object-size,pointer-overflow -fno-omit-frame-pointer"
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
    for test in dualcore_recovery dsp_precision stereo sample; do
        $SAN -o "$OUT/${test}_san" "tests/${test}_test.c" -lm
        "$OUT/${test}_san"
    done
    $SAN -o "$OUT/fuzz_proj" tests/fuzz_proj.c -lm
    "$OUT/fuzz_proj" 1000 13
fi
# Real generated projects are optional fixtures; produce them with the groove tools first.
if [ "${GROOVE_PROJECTS:-0}" = 1 ]; then
    node tools/review_performance_grooves.mjs --reuse
fi
python3 tools/check_branding.py --build
echo "ALL HOST TESTS PASSED"
