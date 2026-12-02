#!/usr/bin/env bash
set -euo pipefail
root="$GITHUB_WORKSPACE"
evidence="$root/evidence"
harness="$root/harness/.github/scripts"
mkdir -p "$evidence"
exec > >(tee "$evidence/driver.log") 2>&1
set -x
base=3b454b9f5ea385ba3dfcbed2a3eb9bf6e670fe70
candidate=7fa5a78ec0a470297e51d631b239a89b6a4d114b
test "$(git -C "$root/base" rev-parse HEAD)" = "$base"
test "$(git -C "$root/pr944" rev-parse HEAD)" = "$candidate"
python3 "$harness/pr944-glx-results.py" manifest "$root" "$evidence"
{
  date --iso-8601=seconds
  uname -a
  cat /etc/os-release
  lscpu
  dpkg --print-architecture
  dpkg --print-foreign-architectures
  dpkg-query -W libgl1-mesa-dri libglx-mesa0 mesa-libgallium xvfb libx11-6 libxext6
  cmake --version
  c++ --version
  env | LC_ALL=C sort | grep -E '^(ImageOS|ImageVersion|RUNNER_OS|RUNNER_ARCH|GITHUB_(SHA|RUN_ID|RUN_ATTEMPT)|COIN_|GLX_|LIBGL_|MESA_|GALLIUM_|CTEST_|CMAKE_)' || true
  df -h /dev/shm
} > "$evidence/environment.log" 2>&1

for label in base pr944; do
  src="$root/$label"
  build="$RUNNER_TEMP/pr944-$label-build"
  stage="$RUNNER_TEMP/pr944-$label-stage"
  out="$evidence/$label"
  mkdir -p "$out"
  git -C "$src" status --porcelain > "$out/source-before.txt"
  test ! -s "$out/source-before.txt"
  cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$stage" -DCOIN_BUILD_LEGACY_GL_RENDERER=ON \
    -DCOIN_BUILD_TESTS=ON -DCOIN_STRICT_WARNINGS=ON > "$out/configure.log" 2>&1
  cmake --build "$build" --target install --config Release --parallel 4 > "$out/build.log" 2>&1
  cp "$build/CMakeCache.txt" "$out/CMakeCache.txt"
  ctest --test-dir "$build" --show-only=json-v1 > "$out/test-inventory.json"
  ldd "$build/bin/CoinSceneTextureBackgroundTest" > "$out/linked-libraries.log"
  sha256sum "$build/bin/CoinSceneTextureBackgroundTest" "$build/lib/"libCoin.so.* > "$out/build-hashes.txt"
done
python3 "$harness/pr944-glx-results.py" order "$evidence"
last=$(cat "$evidence/pbuffer-index.txt")

run_ctest() {
  local label=$1 name=$2; shift 2
  local build="$RUNNER_TEMP/pr944-$label-build" out="$evidence/$label/$name"
  mkdir -p "$out"
  local status=0
  # Match the CI environment; do not force a particular Gallium driver.
  COIN_GLXGLUE_NO_PBUFFERS=1 COIN_GLX_PIXMAP_DIRECT_RENDERING=1 LIBGL_ALWAYS_SOFTWARE=1 \
    xvfb-run -a ctest --test-dir "$build" -C Release -j1 -V \
      --output-on-failure --output-junit "$out/tests.xml" "$@" > "$out/ctest.log" 2>&1 || status=$?
  printf '%s\n' "$status" > "$out/ctest.exit"
  cp "$build/Testing/Temporary/LastTest.log" "$out/LastTest.log"
  tail -25 "$out/ctest.log"
}

# Full suites retain the exact preceding test sequence, with original binaries.
run_ctest base full
run_ctest pr944 full
# Reverse the source order for independent repetitions of all predecessors.
for repeat in 1 2; do
  run_ctest pr944 "prefix-$repeat" -I "1,$last"
  run_ctest base "prefix-$repeat" -I "1,$last"
done

# Graphics inventory runs after every unmodified comparison, on a fresh display.
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a bash -c '
  xdpyinfo
  glxinfo -B
  glxinfo -t
' > "$evidence/glx-inventory.log" 2>&1

# Instrument a separate fixture copy only. Never modify either source checkout.
for label in base pr944; do
  src="$root/$label"
  stage="$RUNNER_TEMP/pr944-$label-stage"
  out="$evidence/$label/diagnostic"
  mkdir -p "$out"
  python3 "$harness/pr944-glx-results.py" fixture "$src" "$out"
  c++ -O2 -std=c++17 "$out/BackgroundDiagnostic.cpp" -I"$harness" -I"$stage/include" \
    -L"$stage/lib" -Wl,-rpath,"$stage/lib" -lCoin -lGL -lX11 \
    -o "$out/BackgroundDiagnostic" > "$out/build.log" 2>&1
  for mode in fbo pbuffer; do
    status=0
    if [[ "$mode" == pbuffer ]]; then nofbo=1; nopbuffers=0; else nofbo=0; nopbuffers=1; fi
    COIN_EGL=0 COIN_DONT_USE_FBO="$nofbo" COIN_GLERROR_DEBUGGING=0 COIN_DEBUG_GLGLUE=1 \
    COIN_GLXGLUE_NO_PBUFFERS="$nopbuffers" COIN_GLX_PIXMAP_DIRECT_RENDERING=1 \
    COIN_OFFSCREEN_STENCIL_BITS=1 LIBGL_ALWAYS_SOFTWARE=1 \
      xvfb-run -a timeout 30s "$out/BackgroundDiagnostic" "$mode" > "$out/$mode.log" 2>&1 || status=$?
    printf '%s\n' "$status" > "$out/$mode.exit"
  done
  git -C "$src" status --porcelain > "$evidence/$label/source-after.txt"
  cmp "$evidence/$label/source-before.txt" "$evidence/$label/source-after.txt"
  git -C "$src" diff --check > "$evidence/$label/diff-check.log"
done
python3 "$harness/pr944-glx-results.py" summarize "$evidence"
