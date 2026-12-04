# ccu

A broadcast camera's processing chain with every knob out, as an FFGL **effect**
(`CC01`, shown as `SW CCU`) for Resolume Arena/Avenue. C++/GLSL, CMake MODULE →
universal `.bundle` (macOS) + Windows `.dll`. MIT. The same chain is also an
**OpenFX** effect (`com.stoatworks.ccu`, shown as `CCU` in `Stoatworks`) for
Resolve/Vegas/Nuke/Natron: `CCU.ofx.bundle`, CPU render, macOS/Windows/Linux.

Read `AGENTS.md` before changing the chain (`Model.h`, the two shaders in
`Shaders.cpp`), the control laws, the defaults or the harness's tolerances.

## Commands (CMake)
- Configure: `cmake -B build -DCMAKE_BUILD_TYPE=Release`
- Fast dev build: add `-DCMAKE_OSX_ARCHITECTURES=arm64`
- Universal (what ships, and what `verify.sh` builds): `cmake -B build-universal -DCMAKE_BUILD_TYPE=Release`
- Build: `cmake --build build --parallel 4`
- Install into Arena: `cmake --install build` — **not run from a session**, it writes
  into `~/Documents/Resolume Arena/Extra Effects`
- OpenFX: built by default as `build/CCU.ofx.bundle` (`-DBUILD_OFX=OFF` skips it);
  `-DCCU_BUILD_FFGL=OFF` builds it alone with no FFGL SDK and no GLEW (the Linux job).
  Never copied into `/Library/OFX/Plugins` from a session.
- The OpenFX plugin in a host: `~/Projects/resolume/resolume-ofx-bridge/build/ofxprobe
  --no-system-dirs --dir build --render com.stoatworks.ccu --size 640x360 --out /tmp/o.bmp --set detailLevel=0.6`
  (OFX script names are camelCase: `masterGain`, `crispeningFreq`, `hvRatio`,
  `levelDependence`, `kneeOn`, `showDetail`, ...; Filter context, time 0, 8-bit only).
  `--no-system-dirs` keeps an installed CCU in `/Library/OFX/Plugins` from answering
  for the build
- Render a frame offline: `./build/cctest --out /tmp/f.png --size 1920x1080`
- Set anything by name: `--set "Detail Level=0.5" --set "Matrix=2" --set "Knee On=0"`
  (0..1 for sliders, the element index for Matrix, 0/1 for the booleans)
- List parameters, kinds, defaults and ranges: `./build/cctest --list`
- The exact GLSL the plugin compiles: `./build/cctest --dump-shaders DIR`
- Footage through the real shaders — **`--pipe`**, raw RGBA frames in, raw RGBA frames
  out, with `--size WxH`, `--fps N` (the synthetic clock the drift runs on) and an
  optional `--script` of `frame Parameter Name value` cues. Sliders ramp linearly
  between a name's cues; **Matrix, Knee On and Show Detail step** (each cue's value
  holds until the next cue's frame). Both hold before the first cue and after the
  last. A cue naming no parameter exits 2 before any frame; a partial frame at the end
  of stdin ends the stream with exit 0; a failed render or a closed stdout exits 1
  (SIGPIPE is ignored so a closed stdout is a failed write, not a 141):
  `ffmpeg … -f rawvideo -pix_fmt rgba - | ./build/cctest --pipe --size 1920x1080 [--script cues.txt] | ffmpeg …`

## Verify
- Everything: `tools/verify.sh` (fresh universal build + glslc + the offline checks,
  `--construct --laws --names` + every rendered check at 320x180 AND 1280x720,
  `--alpha --repeat --glstate` among them + the --pipe contract + the sweep + the
  bundle and oxbow + the OpenFX bundle + the Arena presets, ~3 min; ends `all checks
  passed` with 57 ok lines)
- Every stage at its null returns the input (a three-ramp picture, valid premultiplied
  input: alpha 0.25 to 1, rgb ≤ a), alpha bitwise, and after a resize: `./build/cctest --identity`
- A step's overshoot is Detail Level × h / 4 for exactly the spacing: `./build/cctest --detail`
- Below Coring no detail; above it the overshoot less the dead zone: `./build/cctest --coring`
- The knee's slope, continuity and per-channel action: `./build/cctest --knee`
- The OETF at three exponents; Black Gamma below its level only: `./build/cctest --gamma`
- WB before the knee, the knee before the clip: `./build/cctest --order`
- The skin window's gain inside, outside, and on a neutral: `./build/cctest --skin`
- Resolume's habits (v0.2.1), GL: `--alpha` (the card premultiplied: a uniform alpha is
  alpha × the opaque render, a key's transparent pixels stay exactly 0, its soft edge is
  the OpenFX arithmetic to 2e-5), `--repeat` (each instant drawn three times, and
  Resolume's ms from 88,113,550 through the vote, = the reel drawn once, byte for byte,
  at 60 and 50 fps), `--glstate` (a dirtied host, unpack buffer bound and not, through
  InitGL, 48 frames with a resize and DeInitGL: every item handed back, no frame fails,
  no GL error, the picture a clean context's)
- `--construct` (no GL): the process's FIRST constructor under 1 ms and no log folder;
  the first log line makes it, through a path with a quote in it. It sets `CCU_LOG_DIR`
  to a scratch folder, and `main()` runs it before anything else constructs a `Ccu`
- The checks can fail: `./build/cctest --negative` (11 controls, 10 `Perturb` bits);
  one perturbation verbosely: `./build/cctest --order --perturb 2` (bits in `Model.h`;
  128 the chain on premultiplied colour, 256 every draw counted and the switch a jump,
  512 the host's GL state left behind)
- The OpenFX build's CPU copy of the two passes against the GPU, with controls that
  must differ: `./build/cctest --cpu`; its cost, no GL: `./build/cctest --bench-cpu`
- The FFGL bundle against the OpenFX bundle through their entry points, byte for byte:
  `python3 tools/ofx_agree.py --build build` (needs ofxprobe; passes `--no-system-dirs`)
- No GL (what CI runs first): `./build/cctest --offline` = `--laws --names`. It does
  NOT include `--construct`, so CI doesn't run that; verify.sh does
- The Arena presets are current: verify.sh's "Arena presets" step runs the kit's
  `arena_presets.py build . --check` (kit path overridable with `ARENA_PRESETS_KIT`;
  skipped loudly without the backend checkout)
- Every rendered check takes `--size WxH`; CI runs them at 320x180 with `--allow-no-gl`
- Shaders through glslc: `tools/check-shaders.sh build/cctest`
- No dead controls: `python3 tools/sweep.py` (`--size WxH`, `--jobs N`)
- Render cost: `./build/cctest --bench` (720p, 1080p, 4K; best of three; the GPU is
  shared, so run it twice)
- What a host sees: `~/Projects/resolume/oxbow/build/oxbow probe build-universal/CCU.bundle`

## Arena presets
- SW CCU (`presets/arena/Video Effects/SW CCU/`) has six, all Arena-only (there is no
  Preset control): Clean Studio, Over-Sharpened, Blown Highlights, Film-like Soft,
  Vintage Tube Cam, Low-Light Gain Up. Ledger `CC01`
  (`arena_presets_embed(ccu_core … CC01)`).
- **`presets/arena.json` is hand-written.** Edit it, then
  `python3 ~/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py build <worktree>`
  for `presets/arena/**.xml`, compiled in by `cmake/ArenaPresets.cmake`. Commit both:
  the build only embeds the XML. Matrix is by option NAME, looked up in
  `presets/arena-schema.json`.
- `keep`: Skin Hue, Skin Width (they aim the window at this clip's faces), Show Detail,
  Mix, Opacity. R Gain and B Gain (this clip's white balance) are set only by Blown
  Highlights and Vintage Tube Cam; the other four name them in `leave`.
- `presets/arena-schema.json` is `arena_presets.py harvest <worktree>` against a
  running Arena; redo it when a control changes. `check` and `shots` need Arena
  restarted on the new build.
- `source/ArenaPresets.{h,cpp}` and `cmake/ArenaPresets.cmake` are vendored by the
  kit's `sync.sh`; edit the master. The constructor calls `installBundled`, which
  writes only inside Arena/Avenue, once per process, and never deletes: keep preset
  names stable once shipped.

## Notes
- **The shaders ARE the chain.** Each stage lives once, in GLSL (`Shaders.cpp`): the
  linear pass (linearise, master gain, white balance, matrix; luma in alpha) into an
  RGBA32F buffer, then the process pass (detail, knee, gamma, black gamma, pedestal,
  white clip, mix) into the host's framebuffer. The C++ converts sliders to uniforms
  (`Controls.cpp`) and computes the OETF's constants, the matrix and the drift's pull
  on the gains in double, rounding each to float once (`chain::Resolve` in
  `Chain.cpp`, which both builds call; `Model.h`). The harness restates every law and
  holds the shaders to it.
- **The one copy: `CpuChain.cpp`** restates `kLinear` and `kProcess` statement for
  statement in float, for the OpenFX build. **Edit a shader, edit it too** (`//=
  mirrored` marks each place); `cctest --cpu` fails if they drift. The pointer
  comments in `Shaders.cpp` sit OUTSIDE the GLSL strings on purpose: `demo/plugin.js`
  carries a character-for-character copy of each string.
- **Premultiplied input (v0.2.1).** An effect's input is premultiplied: `kLinear`
  divides the alpha out (not at alpha 1, so opaque renders are byte-identical to
  v0.2.0) and `kProcess` multiplies it back before the mix. **Those two statements are
  deliberately NOT mirrored in `CpuChain.cpp`**: the OpenFX marshaller does them
  (`gatherRow`, `scatterPixel`). `--alpha` holds the builds together on a keyed card.
  Test input must be valid premultiplied colour (rgb ≤ a), which is why the identity
  ramps are multiplied by their alpha.
- **`HostGLState` (`GLState.h`) wraps InitGL, ProcessOpenGL and DeInitGL**, and any GL
  entry point added later: `ffglex::Scoped*` bindings reset to 0, not to the host's
  state, `PassBuffer::Clear` overwrites the clear colour, and an FBO allocation reads
  its storage from a bound pixel-unpack buffer (so the linear buffer never existed and
  nothing rendered). It saves the host's state, sets blend/depth/scissor/cull off and
  no pixel buffer for the passes, and restores on every return. `--glstate` dirties it
  all first.
- **Repeat draws:** Resolume draws every instant 2+ times at one SetTime. In
  `Clock::Update`, before the vote, a step under `kRepeatSeconds` (0.0005; raw units
  until the unit is known) moves nothing, for up to `kMaxRepeats` (8) in a row; the
  frame the unit settles on steps by the host's own frame. The drift's walk steps only
  when the clock moved (`frameIndex == 0 || dt > 0`), so frame n draws normal n, as
  `DriftWalkAt` replays it. The harness's declared seconds never meet the vote:
  anything about it needs `--repeat` (Resolume's ms, `SetClockWallForTest`).
- **Never call `diag::init` from the constructor**: InitGL calls it, and the folder
  (mkdir(2), never a shell) and the file wait for the first line logged. The
  constructor touches no disk; the one exception is the preset installer inside
  Arena/Avenue, whose logger (`presetLog`) calls `diag::init` itself.
- **OpenFX drift** is `model::DriftWalkAt( frame, 1 / fps )`: DriftStep replayed up
  to the frame from at most 40 τ (800 s) back, bit-identical to the stepped walk
  (`--laws`), 0.54 ms a frame at 60 fps. Frames render alone and out of order there;
  nothing may carry state between renders.
- **Read every OFX host property as if it might be missing**: Resolve's Fusion page
  reports the frame rate on the effect but not on its clips, and an unguarded clip
  `getFrameRate()` failed every frame there. `framesPerSecond()` tries output, source,
  effect, each in its own `try`, then 24 fps; in Fusion the effect's answers.
- **Master Gain is head-end gain, in linear light, before white balance** — not a
  video gain after gamma. A CCU's dB gain is sensor gain, and putting it there is what
  lets the knee catch a gained-up highlight. AGENTS.md has the decision.
- **The OETF is a family with the exponent as the control**: a and k follow from it by
  continuity at 0.018, and at 0.45 they are BT.709's 1.099 / 4.5 to the standard's
  printed precision (the harness asserts it). The linearise uses the same family at
  0.45, so the round trip is exact in principle.
- **Every detail tap is `texelFetch`**, two per far tap with a hand lerp for a
  fractional spacing, clamped to the picture. Nothing rests on a texture unit's
  filtering, and a whole spacing is `( 1 - 0 ) a + 0 b`, which is `a` exactly.
- **The mix is written out** as `v * Mix + src * ( 1 - Mix )`, not `mix()`: the
  identity check needs `Mix = 1` to be exactly `v`.
- **Coring is in units of edge height** (an edge lower than Coring gets no detail), so
  the dead zone on the detail signal is Coring / 4.
- **The drift is an Ornstein–Uhlenbeck walk in double on the CPU** (τ 20 s, seeded
  through the PCG hash by frame), scaled by the Drift control at use, so a slider move
  never jumps the state. The clock is the fleet's (standards', from v0.2.1; clamp's
  before): unit voted, origin + offset in double, the repeat guard and the switch above.
- **Skin Hue's ends are the same hue**, so the sweep compares 0 with 180 degrees.
- **Parameter names must be unique and 16 characters or under** — hence `Crispening
  Freq` and `Level Dependence` (exactly 16).
- `SetParamInfo` clamps a STANDARD default into 0..1; `SetParamInfof` reads its default
  out of `params[]`, so fill `params[]` first. Matrix is mapped by index in
  `Model.h` (an option's range reads back 0..1).
- Override `SetTextParameter` to return FF_SUCCESS for the About block, or no host can
  instantiate the plugin at all.
- `ccu_core` is an OBJECT library, not STATIC — the plugin registers itself from a
  file-scope constructor nothing references by name.
- `ccu_dsp` (Controls, Chain, CpuChain — no GL, no SDK) is the OBJECT library the
  OpenFX build links; every final target names it directly, because an OBJECT
  library's objects do not travel through a second one (`ccu_core`).
- `FFGLScopedFBOBinding.h` is not in the umbrella header; include `<ffglex/FFGLScopedFBOBinding.h>`.
- `FFGLShader::Set` has no mat3 overload: the matrix goes in with `glUniformMatrix3fv`
  transposed (row-major on the CPU).
- macOS build must be universal. Verify with `lipo`, never the build log.
- FFGL id is `CC01`, display name `SW CCU`.
- Public at https://github.com/stoatworks-labs/ccu, released v0.2.0 (2026-10-04);
  v0.2.1 next (the Arena presets and the host fixes).

## Not done yet
- **In Resolume on macOS, only driven through REST**: v0.2.1 loaded in Arena 7.29, all
  six presets listed and recalled exactly (`arena_presets.py check`) and drawn as stills
  (`shots`), never checked moving. Everything numeric is measured offline on macOS,
  plus an `oxbow` load. Footage seen through `--pipe` (all 33 of Resolume's demo clips
  at the defaults, and the release video), judged by eye.
- **Windows**: v0.1.0 gated in Resolume Arena 7.27.1 on win-lab (Mesa llvmpipe, no GPU): 9/9, all 24 valued controls live. Never run on a Windows GPU. v0.2.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 6 presets exactly; the gate passed 9 checks and failed none.
- **The OpenFX build has rendered in one real host, Resolve Studio 21.1 on macOS, as a
  Fusion tool** (2026-10-04, matching the test host to within 1/255) after the first
  push failed every frame on Resolve's Fusion page (no frame rate on its clips). Never
  Vegas, Nuke or Natron, nor Resolve's Edit or Color page. Otherwise only `ofxprobe`, stock (Filter, time 0, 8-bit) and an
  extended build (any frame, float, General, batches, `--quirks fusion`), where it
  renders the FFGL build's pictures byte for byte, drift included. The Windows `.ofx` is CI-built and never run; the Linux one is only
  dlopened on Rocky 8 in CI. Ships from v0.2.0.
- No Preset control (the six presets are Arena-only), no luma knee (the knee is per
  channel only), no audio input. The browser demo (`demo/`) is a port of the shaders,
  not the plugin; v0.2.1's repeat guard and switch are not ported (the page's clock is
  seconds with no vote), its frame counter is.
- `atan( 0, 0 )` in `hueDegrees` runs on every neutral pixel and is undefined in GLSL:
  fine on this GPU, but a NaN would survive the zero chroma gate. Open (AGENTS.md).
- `StoatworksAbout.h` and `ATTRIBUTIONS.md` are generated by the backend's syncs now the
  project is registered; never edit them by hand.

## Browser demo

`demo/` is the page at **ccu-demo.stoatworks-labs.com**, deployed from
`wrangler.toml` with `cf-run npx wrangler deploy` and by `deploy.yml` on a push to
main — no build step; what is committed is what is served. The host is a Worker
route plus a proxied `AAAA 100::` record (the zone is at its custom-domain limit).
`demo/vendor/` is copied in by
`~/Projects/infrastructure/stoatworks-backend/resolume-demo/sync.sh ccu` and is not
a place to edit. The shaders in `demo/plugin.js` must stay the plugin's:
`python3 demo/tools/check_shaders.py` (run by `tools/verify.sh`). The CPU half
(`Controls.cpp`, `Model.h`'s OETF, matrices and drift, the two draws) is a hand
port in `demo/plugin.js` that nothing checks: change one, change the other. Serve
it locally with `python3 -m http.server` in `demo/`. See AGENTS.md, *The browser
demo*.

## Diagnostics

`source/Diag.{h,cpp}` — log file only, no crash handler (this runs inside Resolume).
The folder and file are made on the first line logged (InitGL's, or the preset
installer's inside Resolume), never by the constructor. `CCU_LOG_DIR` overrides the
folder.

    ~/Library/Logs/ccu/ccu.YYYY-MM-DD.log        (macOS)
    %LOCALAPPDATA%\ccu\logs\ccu.YYYY-MM-DD.log   (Windows)
