#!/usr/bin/env bash
set -euo pipefail
root="$GITHUB_WORKSPACE"
out="$root/evidence"
harness="$root/harness/.github/scripts"
build="$RUNNER_TEMP/base-build"
stage="$RUNNER_TEMP/base-stage"
mkdir -p "$out"
exec > >(tee "$out/driver.log") 2>&1
set -x
test "$(git -C "$root/base" rev-parse HEAD)" = 3b454b9f5ea385ba3dfcbed2a3eb9bf6e670fe70
git -C "$root/base" status --porcelain > "$out/source-before.txt"
test ! -s "$out/source-before.txt"
{
  uname -a
  dpkg-query -W libgl1-mesa-dri libglx-mesa0 mesa-libgallium xvfb
  cmake --version
  c++ --version
  env | LC_ALL=C sort | grep -E '^(ImageOS|ImageVersion|RUNNER_OS|RUNNER_ARCH|GITHUB_(SHA|RUN_ID|RUN_ATTEMPT)|COIN_|GLX_|LIBGL_|MESA_|GALLIUM_)' || true
} > "$out/environment.log" 2>&1
cmake -S "$root/base" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$stage" -DCOIN_BUILD_LEGACY_GL_RENDERER=ON \
  -DCOIN_BUILD_TESTS=ON -DCOIN_STRICT_WARNINGS=ON > "$out/configure.log" 2>&1
cmake --build "$build" --target install --parallel 4 > "$out/build.log" 2>&1
cp "$build/CMakeCache.txt" "$out/"
ctest --test-dir "$build" --show-only=json-v1 > "$out/test-inventory.json"
ldd "$build/bin/CoinSceneTextureBackgroundTest" > "$out/coin-linked-libraries.log"
sha256sum "$build/bin/CoinSceneTextureBackgroundTest" "$build/lib/"libCoin.so.* > "$out/build-hashes.txt"

# All primary controls precede instrumented fixture and GLX inventory.
for rep in 1 2; do
  for shm in on off; do
    opts='-screen 0 1280x1024x24'
    if [[ "$shm" == off ]]; then opts+=' -extension MIT-SHM'; fi
    directory="$out/original-$shm-$rep"; mkdir -p "$directory"
    status=0
    COIN_GLXGLUE_NO_PBUFFERS=1 COIN_GLX_PIXMAP_DIRECT_RENDERING=1 LIBGL_ALWAYS_SOFTWARE=1 \
      xvfb-run -a -s "$opts" ctest --test-dir "$build" -C Release -j1 -V -I 1,8 \
      --output-junit "$directory/tests.xml" > "$directory/ctest.log" 2>&1 || status=$?
    printf '%s\n' "$status" > "$directory/exit.txt"
  done
done

python3 "$harness/make-fixture.py" "$root/base" "$out"
c++ -O2 -std=c++17 "$out/TransitionFixture.cpp" -I"$harness" -I"$stage/include" \
  -L"$stage/lib" -Wl,-rpath,"$stage/lib" -lCoin -lGL -lX11 -o "$out/TransitionFixture" > "$out/fixture-build.log" 2>&1
c++ -O2 -std=c++11 "$harness/transition-probe.cpp" -lGL -lX11 -o "$out/TransitionProbe" > "$out/probe-build.log" 2>&1
ldd "$out/TransitionProbe" > "$out/probe-linked-libraries.log"
for shm in on off; do
  opts='-screen 0 1280x1024x24'
  if [[ "$shm" == off ]]; then opts+=' -extension MIT-SHM'; fi
  LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "$opts" bash -c 'xdpyinfo; glxinfo -B' > "$out/provider-$shm.log" 2>&1
  for rep in 1 2; do
    for visual in legacy matched; do
      for flush in ordinary explicit; do
        name="fixture-$shm-$visual-$flush-$rep"
        args=()
        if [[ "$visual" == matched ]]; then args+=(PROBE_MATCHED_VISUAL=1); fi
        if [[ "$flush" == explicit ]]; then args+=(PROBE_FLUSH=1); fi
        status=0
        env "${args[@]}" COIN_EGL=0 COIN_DONT_USE_FBO=1 COIN_GLERROR_DEBUGGING=0 COIN_DEBUG_GLGLUE=1 \
          COIN_GLXGLUE_NO_PBUFFERS=0 COIN_GLX_PIXMAP_DIRECT_RENDERING=1 COIN_OFFSCREEN_STENCIL_BITS=1 LIBGL_ALWAYS_SOFTWARE=1 \
          xvfb-run -a -s "$opts" timeout 30 "$out/TransitionFixture" pbuffer > "$out/$name.log" 2>&1 || status=$?
        printf '%s\n' "$status" > "$out/$name.exit"
      done
    done
    for consumer in legacy matched none; do
      for alpha in 8 0; do
        for operation in clear no-clear read-first; do
          name="raw-$shm-$consumer-alpha$alpha-$operation-$rep"
          status=0
          LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "$opts" timeout 30 "$out/TransitionProbe" "$consumer" "$alpha" "$operation" > "$out/$name.log" 2>&1 || status=$?
          printf '%s\n' "$status" > "$out/$name.exit"
        done
      done
    done
  done
done
git -C "$root/base" status --porcelain > "$out/source-after.txt"
cmp "$out/source-before.txt" "$out/source-after.txt"
git -C "$root/base" diff --check > "$out/diff-check.log"
python3 "$harness/transition-results.py" "$out"
