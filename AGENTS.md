# AGENTS.md — CCU

Onboarding for whoever (or whatever) picks this up next. `CLAUDE.md` is the short
command reference; this is the *why*. Read "What is actually verified" before you
tell anybody this works.

---

## What the plugin is

A broadcast camera's processing chain with every knob out, as an FFGL 2.1 effect
(`CC01`, shown as `SW CCU`) for Resolume Arena and Avenue. C++17 + GLSL 4.10, CMake,
universal macOS `.bundle` and a Windows `.dll`. MIT, public at
`github.com/stoatworks-labs/ccu`.

Since 2026-10-03 the same chain is also an OpenFX effect (`com.stoatworks.ccu`,
`CCU` in the `Stoatworks` group) for Resolve, Vegas, Nuke and Natron: a CPU render,
`CCU.ofx.bundle` for macOS (universal), Windows and Linux. See *The OpenFX build*.

Released at **v0.1.0** (2026-09-24) and **v0.2.0** (2026-10-04, the OpenFX build).
**v0.2.1** fixes four of Resolume's habits in the FFGL build (premultiplied input,
repeated draws, the host's GL state, a slow constructor; *Resolume's habits, found for
v0.2.1* in the traps) and adds six Arena-native presets (*Arena-native presets*,
below). The OpenFX build is unchanged. On macOS Resolume has only driven it through
its REST API (the presets); v0.2.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 6 presets exactly; the gate passed 9 checks and failed none.

Built 2026-09-24 in one session from the fleet's templates and `specs/SPEC-ccu.md`
(with `BRIEF.md` and `BRIEF-ADDENDUM.md`, tranche four): toner (by way of slope and
clamp) for the harness, the verify script, the `--pipe` contract, the negative-control
pattern, `--offline` and the GL-less CI; clamp for the clock; plumbicon for the plugin
shape, the Diag logger and the About block; tinsel for `PassBuffer` and the trap list;
graticule for the notes and the provisional About. Plumbicon is the tube in front of
this chain; this is the processing behind it.

---

## The one idea

**The "video" look of a studio or OB camera is not a filter. It is a processing chain
in a fixed order, each stage a known circuit with the knob a shader on the CCU panel
turned.**

Put the stages in the right order, in linear light, label the knobs as a CCU labels
them, and the badly set-up camera looks fall out rather than being drawn:

| stage | what it does | where |
| --- | --- | --- |
| linearise | the inverse BT.709 OETF: the clip stands in for scene light (an assumption, stated) | `kLinear` |
| master gain | head-end gain in dB, in linear light (below) | `kLinear` |
| white balance | R and B gains about G, plus a slow seeded drift in mireds | `kLinear`, `Chain.cpp` |
| matrix | Saturation( 2p ) · a preset 3×3, in linear light; the luma of the result into alpha | `kLinear`, `Model.h` |
| detail | the ( −¼, ½, −¼ ) kernel on the luma at ±spacing, horizontally from pixel delays and vertically from line delays; cored; reduced below a luma level; suppressed in a hue window; added to all three channels | `kProcess` |
| knee | above the point a gentler slope, continuous at the point, per channel | `kProcess` |
| gamma | the OETF with the exponent as the control, a and k following by continuity | `kProcess` |
| black gamma | a smooth lift below 0.25 video, zero at and above it | `kProcess` |
| pedestal, white clip | Master Black added on video; min( V, White Clip ); floor at 0 | `kProcess` |
| mix | written out as `v · Mix + src · ( 1 − Mix )` | `kProcess` |

| what the chain does | what comes out |
| --- | --- |
| a high-passed copy from delays, added back | **halos** the width of the delay, not of the edge: a step overshoots by Level × h / 4 for exactly the spacing, each side |
| a dead zone on the detail signal | **coring**: below it the grain is left alone; a low setting sharpens the noise, a high one plastic-coats the picture |
| a hue window on the detail gain | **skin detail**: faces go soft while the jacket stays sharp |
| the knee after white balance | **a warm white compresses in R** instead of clipping; with the knee off it **clips in R first** |
| an Ornstein–Uhlenbeck walk on the R and B gains | **drifting white balance**, as a warming-up camera did |

### What does not fall out, and is the honest limit

- **The clip stands in for scene light.** An 8-bit clip's white is the top of what the
  chain ever sees; a real camera's knee has a scene two or three stops brighter than
  white to compress. Master Gain and the R/B gains are what push anything above 1.0,
  and the knee's whole character on footage comes from them.
- **The knee is per channel only.** The spec offered a luma knee with chroma preserved
  as an option; it is not here. A per-channel knee is what most cameras call "knee",
  and it is the one whose colour behaviour `--order` measures.
- **The skin window is on the linear colour's hue**, not on a camera's (R−Y, B−Y)
  chroma vector after the matrix and gamma. The window is flat inside ¾ of its width,
  smoothstepped to 0 at the width, and gated on chroma so a neutral is never skin.
- **The vertical detail uses the same spacing as the horizontal.** A real camera's
  line delays are whole lines; here a fractional spacing lerps between lines too.
- **The drift's mired-to-gain law is a judged constant** (0.4% of R/B ratio per
  mired), not a Planckian locus.

---

## The shape of the code

| File | What it is |
| --- | --- |
| `source/Model.h` | The chain, described; the constants; the `Perturb` bits; the OETF family; the matrices and their derivations; the drift's step; the option table. |
| `source/Controls.{h,cpp}` | Every slider to its physical unit, written so the nulls are exact. |
| `source/Shaders.{h,cpp}` | The vertex shader and the two passes. **The shaders are the chain.** |
| `source/Chain.{h,cpp}` | One frame's settings: the controls as the host holds them (and their defaults, for both builds) to every uniform, worked in double and rounded to float once. `chain::Resolve` is called by both builds. No GL. |
| `source/CpuChain.{h,cpp}` | **The one copy**: the two passes restated statement for statement in float, for the OpenFX build. Edit a shader, edit this; `cctest --cpu` holds them together. No GL. The one exception, from v0.2.1: the shaders' divide and multiply by alpha are not here (the OpenFX marshaller does them; see the traps). |
| `source/Ccu.{h,cpp}` | The FFGL plugin: parameters, the clock and the drift's step, the buffer, the uniform uploads, the two passes, the test hooks; from v0.2.1 a `HostGLState` around each GL entry point and the preset install at the end of the constructor. |
| `source/GLState.h` | `HostGLState` (v0.2.1): the host's GL state saved on entry to InitGL, ProcessOpenGL and DeInitGL and put back on every return; blend, depth, scissor and cull off, every colour channel written, no pixel buffer bound and rows packed tight for the passes meanwhile. |
| `source/ArenaPresets.{h,cpp}` | The fleet kit's installer, vendored: Resolume's preset folder, once per process, only inside Arena or Avenue. |
| `presets/arena.json` | The six Arena presets, written by hand (there is no Preset control to generate them from). |
| `presets/arena/` | The preset XML, built by the kit from `arena.json`, committed, compiled in by `cmake/ArenaPresets.cmake` (`arena_presets_embed(ccu_core … CC01)`). |
| `presets/arena-schema.json` | Arena's own names, ranges and stored choice values for every control, harvested from a running Arena by the kit. |
| `source/ofx/CcuOFX.cpp` | The OpenFX plugin: parameters, the drift replayed from the frame number, pixel marshalling, the two passes across the host's threads. |
| `source/ofx/StoatworksAboutOFX.h` | The OpenFX About block, generated by the backend's `sync-about.py`. Never edit by hand. |
| `external/openfx/` | The OFX SDK subset (C headers + the C++ Support library, BSD-3), vendored as every OFX port in the fleet has it. |
| `source/Clock.{h,cpp}` | The fleet clock (standards'): unit voting, origin + offset in double, no per-frame clamp, a jump steps one nominal frame; from v0.2.1 the repeat guard (`kRepeatSeconds` 0.0005, `kMaxRepeats` 8), and the frame the unit settles on steps by the host's own frame. `SetWallForTest` paces the vote's wall clock for `cctest --repeat`. |
| `source/PassBuffer.*` | tinsel's FFGLFBO with the leak fixed. |
| `source/Diag.{h,cpp}` | A log file, for the shader that will not compile. From v0.2.1 the folder is made (mkdir(2)) and the file named by the first line logged, InitGL's or the preset installer's, never by the constructor. `CCU_LOG_DIR` overrides the folder. |
| `tools/cctest/` | The offline harness: renders, measures, benchmarks, pipes, dumps shaders. |
| `tools/check-shaders.sh` | glslc on the dumped shaders; verify.sh and CI both call it. |
| `tools/sweep.py` | No control is silently dead. |
| `tools/verify.sh` | All of it, at two rasters, plus the release-time checks done locally. |
| `tools/ofx_agree.py` | The FFGL bundle (`cctest --pipe`) against the OpenFX bundle (`ofxprobe`), byte for byte, with a control that must differ. |

One buffer: the linear picture, RGBA32F at picture size (32 MB at 1080p, 127 MB at
4K), Nearest, read with `texelFetch`. Nothing else carries across a pass and nothing
on the GPU carries across a frame.

CMake: `ccu_dsp` (Controls, Chain, CpuChain) is an OBJECT library with no GL and no
SDK; `ccu_core` (everything FFGL) and the OpenFX target both link it, and every final
target names it directly. `CCU_BUILD_FFGL=OFF` configures without the FFGL SDK or
GLEW at all and builds only the OpenFX plugin.

---

## Traps

Roughly in the order they will bite.

### The "last lifted column" of a curve that goes to zero smoothly is raster-dependent

`--gamma`'s black-gamma assertion first said "the last column below 0.25 is lifted and
the first at 0.25 is not". At 320 wide that held; at 1280 wide column 319 sits so close
to the level that its predicted lift, which goes as ( 1 − u )², is 9e-7 — under the
3.6e-6 tolerance — and the assertion failed on a correct plugin. The check now compares
the measured last-lifted column with the *predicted* last column whose lift exceeds the
tolerance. This is exactly the addendum's class of failure and it was found by running
at two rasters, which is why verify.sh does.

### A flat grey cannot tell Show Detail on from off

The first `--pipe` step test cued Show Detail on a flat grey frame and compared frame
hashes. On a flat grey the detail signal is zero, so the view is 0.5 and the picture is
0.502, both 128 in 8 bits: frames 0, 4 and 8 were identical whether the boolean stepped
or ramped, and the test could not fail. It now uses a frame with an edge, holds the
slider by `--set`, and has a second script proving a slider *does* ramp.

### The mirror's pointer comment cannot go inside a shader string

`Shaders.cpp` points at `CpuChain.cpp` from a comment ABOVE each `kLinear` /
`kProcess`, not inside the GLSL: `demo/plugin.js` carries a character-for-character
copy of every string and `demo/tools/check_shaders.py` (run by verify.sh) fails on any
difference, comments included. Put a note in the string and the demo check goes red
for a change that touched no arithmetic.

### ofxprobe scans the system folders too, and only the Filter context

`ofxprobe --dir build` ADDS a scan path: `/Library/OFX/Plugins` and
`~/Library/OFX/Plugins` are scanned too, and with two bundles declaring
`com.stoatworks.ccu` it warns and reports using the last one it scanned (verify.sh's
comment says the first wins; the probe's own report says otherwise). Either way an
installed copy can be probed in place of the build and every number would describe
it, so verify.sh checks that the bundle ofxprobe reports is `$BUILD/CCU.ofx.bundle`.
**`tools/ofx_agree.py` needs `--no-system-dirs`** (from v0.2.1, and the quirks step
has it too): on a Mac with a released CCU installed, its refusal of ofxprobe's
duplicate warning failed every run without it. The stock probe also only ever instantiates the Filter
context, hands the plugin its own 8-bit ramp with alpha 255, and renders at time 0 —
frame 0, where the drift is exactly zero — so `tools/ofx_agree.py` cannot see the
drift at all. The drift at a later frame was checked with an extended probe (below)
and is checked in the harness by `--cpu`.

### Resolume's habits, found for v0.2.1

Each was a real defect in v0.2.0's FFGL build, and each has a check that fails on
v0.2.0's code (its negative control puts that code back).

**An effect's input is premultiplied, and the chain is not linear in it.** The OETF,
the knee, Black Gamma, the pedestal and the clip all acted on the alpha as well as the
picture: a pedestal or the detail view painted colour into pixels a key had made
transparent, which Resolume then ADDS over the layers underneath, and a soft edge came
out a different colour from the clip inside it. The README and the guide said the
chain worked on straight colour "in both builds"; until v0.2.1 that was true of the
OpenFX build only. Now `kLinear` divides the alpha out (`src.a >= 1.0 ? src.rgb : …`,
so at alpha 1 nothing is divided and an opaque clip renders byte-identical to v0.2.0;
a transparent pixel is black) and `kProcess` multiplies it back before the mix.
**The divide and the multiply are deliberately not mirrored in `CpuChain.cpp`**: the
OpenFX marshaller does them (`gatherRow` divides, `scatterPixel` multiplies), so
`LinearRows` is handed straight colour already. Mirror them and the OpenFX build
divides twice. `--cpu` runs on the opaque card, where neither happens; `--alpha`
holds the two builds together on a keyed card by doing the marshaller's divide and
multiply around `cpuRender`. Negative control `kPerturbPremultiplied` (128).

**So the identity check's input must be valid premultiplied colour (rgb ≤ a).** The
old three-ramp picture carried straight ramps under an alpha of 0.25 to 1, which no
effect is handed; divided by its alpha it is past white. The ramps are now multiplied
by the alpha, and the bound is the round trip's at the straight colour, scaled back:
`premultipliedTolerance( c, a )` = a × `tolerance( c / a )` + 6 kU × c (the divide's
2.5 ULP, the multiply's rounding); at alpha 1, `tolerance( c )` as before.

**Resolume draws each instant more than once** (preview, output, thumbnails), with
SetTime repeating the same time. The drift's walk stepped, and its frame counter
counted, on every draw, so the walk's normals were keyed to how many places the clip
was showing: `--repeat` saw 89 of 90 frames differ from the reel drawn once. Until the
unit was voted the clock ran on the wall, which moves between the draws of one
instant, and the frame the unit settled on was a jump across the two clocks. **`Clock`
is now the fleet clock (standards')**: in `Clock::Update`, before the vote, a step
under `kRepeatSeconds` (0.0005, in raw units until the unit is known) moves nothing,
not the clock and not the vote's baseline, for up to `kMaxRepeats` (8) in a row; more
is a stopped host clock and every draw counts again. On the settling frame the clock
steps by the host's own frame, the step the vote has just measured. **And the walk
steps only when the clock moved** (`frameIndex == 0 || dt > 0`), so frame n still
draws normal n, as `DriftWalkAt` replays it for the OpenFX build. The harness's
declared seconds never meet the vote, so `--repeat` also sends Resolume's
milliseconds from 88,113,550, its wall clock paced with the frames by
`SetClockWallForTest`. Negative control `kPerturbClockPerDraw` (256): the clock and
the walk as they were.

**The host's GL state.** Every `ffglex::Scoped*` binding resets to 0 on exit, not to
what the host had, and `PassBuffer::Clear` overwrites the clear colour, so a frame
left Resolume with no program, no vertex array, units 0 and 1 unbound, the active unit
moved, its read framebuffer replaced by its draw framebuffer and, on any frame that
allocated the linear buffer, a clear colour of transparent black; InitGL left no
vertex array or array buffer bound. The other way, a host's blend mixed the output
into its framebuffer, a scissor clipped both passes, and **an FBO allocation reads
its storage from a bound pixel-unpack buffer**, which fails, so the linear buffer
never existed and nothing rendered (`--glstate` on v0.2.0: 24 GL errors, 874,130
bytes off). **So every GL entry point needs `HostGLState`** (`GLState.h`): InitGL,
ProcessOpenGL and DeInitGL each open with one, which saves all of it, sets what the
passes assume and puts the host's back on every return. Add a GL entry point and it
needs one too. `--glstate` dirties everything first, twice (with and without an
unpack buffer bound); negative control `kPerturbLeaveGLState` (512) skips the
restore, and 15 items come back changed after a draw.

**The constructor must not touch the disk.** It ran `diag::init`, which made the log
folder with `std::system( "mkdir -p '…'" )`: a fork and an exec of a shell, 4,902 µs,
and a quote in the path ended the shell's quoting, so no folder and no log. Arena 7.29
instantiates the next plugin while it deinitialises the last on another thread, and
deletes the SDK's prototype mid-instantiateGL behind a slow constructor. **Never call
`diag::init` from the constructor**: InitGL calls it, under its `HostGLState`, and the
folder is made by mkdir(2) and the file named by the first line written. The one thing
the constructor does that may touch the disk is `installBundled` (the presets), only
inside Arena or Avenue, and its logger (`presetLog`) calls `diag::init` itself so the
line is not lost. `--construct` (no GL) times the process's FIRST `Ccu`, so `main()`
runs it before any other check; it points `CCU_LOG_DIR` at a scratch folder, and its
second half points it through a path with a quote and a space. **It is not part of
`--offline`**, which is still `--laws --names`, so CI does not run it; verify.sh runs it
in its offline step.

### Inherited from the fleet, and all still true here

`ScopedFBOBinding` does not restore the viewport (`HostGLState` captures the host's
first and it is restored before the process pass, with the host's FBO bound
explicitly); every `ffglex::Scoped*` clears to 0 on exit, so the one `Ensure()`
happens before anything binds a texture; `FFGLFBO::Release()` leaks the colour texture (`PassBuffer::Destroy()`
deletes it first); `SetParamInfo` clamps a STANDARD default into 0..1 and
`SetParamInfof` reads its default out of `params[]`; an option's range reads back 0..1
whatever its element count; the core is an **OBJECT** library; `SetTextParameter` must
return `FF_SUCCESS` for the About block; `FFGLShader::Set` has no mat3 overload
(`glUniformMatrix3fv`, transposed); `nm | grep -q` fails under pipefail when grep
succeeds; a closed stdout must be a failed write, so `--pipe` ignores SIGPIPE; zsh has
no `PIPESTATUS`, so `verify.sh` is bash; Resolume's clock overflows a float, so the
drift only ever sees a dt from `Clock` (clamp's until v0.2.1, the fleet's now); `mix( x, y, 1 )` and `pow( 1, 1 )` are
not relied on to be exact anywhere — the mix is written out, and the identity check's
bound *includes* the round trip's pow.

---

## Would this hold on another rasteriser, at another raster?

One line per check. Every tolerance is derived, not fitted, except `--cpu`'s and
`--alpha`'s (below); every rendered check ran at 320×180 and 1280×720 in `verify.sh`.

What makes them rasteriser-proof by construction: **every detail tap is `texelFetch`
at an integer coordinate** (`ivec2( gl_FragCoord.xy )`, and the far taps lerped by hand
from two fetches), so nothing rests on a texture unit's filtering or an interpolated
uv except the read of the host's picture at a texel centre; **every constant is computed
on the CPU in double** and handed over as a float uniform, and the harness's statement
of each law is rounded through the same float; **the only GPU transcendentals in a
checked path are the two `pow`s of the round trip** (and one `atan` whose value the
skin check never sits near the edge of); **nothing sums over pixels**.

The tolerance, `tolerance( V )`, is derived in `cctest` from GLSL 4.10 §8.2: `pow` is
`exp2( y · log2( x ) )`, `log2` has 3 ULP outside [0.5, 2] and an absolute 2⁻²¹ inside,
`exp2` 3 ULP, each multiply and add ½ ULP, and the linear intermediate is stored as a
float. That is walked through the decode, the store and the encode per sample, doubled,
plus 4 kU (kU = 2⁻²⁴). It comes to **3.57e-6 at white**, and the check asserts it never
exceeds 2e-5 so nobody can quietly loosen it.

| check | what it measures | tolerance and where it comes from | raster dependence |
| --- | --- | --- | --- |
| `--identity` | every rgb sample of a three-ramp picture against itself, premultiplied from v0.2.1 (alpha 0.25 to 1, rgb ≤ a); alpha bitwise; a grey ramp through Saturation 1.8 + High Saturation; the same instance resized | `tolerance( V )` above at the straight colour c / a, scaled by a, plus 6 kU × c for the divide (2.5 ULP) and the multiply back; at alpha 1, `tolerance( V )`. Largest 3.93e-6. For the grey through a matrix, plus the OETF slope × 8 kU (the luma weights summing to 1 in three roundings) | none; the resize adds 33×11 to the raster |
| `--detail` | the Show Detail view against the stated kernel per pixel; the peak against Level × h / 4; the run length against ceil( spacing ); the fractional pixel against f × that; the output against OETF( L + D ) | view: 32 kU (14 roundings of values ≤ 1: the luma dot, two lerps, the kernel, the level, the 0.5); output: `tolerance( V )` + OETF slope × ( level × 16 kU + 4 kU ) + 4 kU | none; the edge is at W/2 and the window ±( 2s + 4 ) |
| `--coring` | the view per pixel with the dead zone; the peak against Level × ( h − Coring ) / 4; below Coring, zero both sides | 32 kU as above (the dead zone is one subtract and one max) | none |
| `--knee` | the output per column against OETF( knee( L ) ); the slope in recovered linear light between columns W/4 apart; the slope below 1; no column-to-column step beyond the ramp's own; a colour patch per channel; knee off is the identity | `tolerance( V )` + slope × 6 kU per column; the measured slope's tolerance is the two columns' linear tolerances over their separation (3.5e-5 at 320, 8.6e-6 at 1280) | the slope tolerance shrinks with W; the continuity test compares each step with the ramp's own step at that W |
| `--gamma` | the output per column against OETF( g L ) at +6 dB (both segments); against OETF₀.₃₅ and OETF₀.₅₅; Black Gamma 1 against the stated lift; the last lifted column against the predicted last; nothing lifted at or above 0.25 | `tolerance( V, g )` / `tolerance( V, 1, o )`; the lift adds 12 kU (6 roundings) | the last-lifted column is compared with the prediction at this W (the trap above) |
| `--order` | R at +6 dB through the knee against WB-then-knee; the knee-then-WB prediction ≥ 20 tolerances away and the plugin ≥ 10 from it; G through the knee alone; knee off, R exactly 1.0 and G, B at their OETF | `tolerance( V, gR )` + slope × 6 kU; the clip's exactness is `min()` returning its operand, asserted to kU | none (a flat field) |
| `--skin` | the view per pixel at gain 0.25 inside the window, 1 outside, 1 on a neutral; the peaks | 48 kU: the coloured luma, three lerps, the window products; the window's 1 and 0 are exact because `smoothstep` clamps and the hue sits at the centre or 90° away | none |
| `--laws` | 22 laws at 21 points; the exact nulls; the OETF at 0.45 against BT.709's printed constants; the round trip in double; both segments meeting; Saturation( 1 ) exactly I; white preserved by every preset; the Standard matrix against Poynton's to 2e-3; HueRotate orthonormal; the drift's variance | 1e-12 relative; exact; 5e-4 on a, 0.01 on k | none (no GL) |
| `--alpha` (v0.2.1) | the card premultiplied at four settings (defaults; Master Black and Black Gamma at 1; everything moved; the detail view): at a uniform alpha of 0.5 and 0.3 against that alpha × the opaque render; a disc keyed on transparency with a 12 px soft edge: every transparent pixel exactly 0, and the whole picture against the OpenFX arithmetic (`cpuRender` between the marshaller's divide and multiply); alpha bitwise | `kCpuTolerance` (2e-5), as `--cpu`'s and for its reason: the straight colour the GPU recovers by a divide is a few ULP off, and pow and atan move it more. The transparent pixels are exact (0 × anything finite). Measured worst 1.07e-6; what the check is for moves a half-alpha pixel by 1e-2 and up | the disc scales with the raster (radius 0.32 × the short side, edge 12 px); at both rasters its transparent field is wider than the kernel reaches |
| `--repeat` (v0.2.1) | 90 frames at 60 and 50 fps, Drift 1 and 0.15: drawn once in seconds; three times an instant in seconds; three times an instant in Resolume's ms from 88,113,550 through the vote (draws 1 ms of wall apart) | **byte for byte** at 8 bits against the reel drawn once, and every draw of an instant the same; the walk exactly equal in seconds, to 1e-9 in ms (the day-old clock's own rounding, ~1e-11 s, is in every dt; measured 9.3e-11); the unit settled on ms | its own `--size`; the guard is on host time, not pixels |
| `--glstate` (v0.2.1) | a dirtied host state (blend, scissor, depth, cull, program, VAO, array buffer, three texture units and the active one, draw and read framebuffers, viewport, clear colour, pack and unpack buffers, pixel store), twice (unpack buffer bound and not), through InitGL, 24 frames each with a width doubling at frame 12, and DeInitGL | **exact**: every item read back as handed over after each call; no frame fails; no GL error; 0 bytes different from a clean context's picture | the picture is compared at the raster given; state restoration is API, not raster |
| `--construct` (v0.2.1) | the process's first constructor; the next ten, best of; the first log line | under 1 ms (a shell's fork and exec is several ms; the parameter table is µs), no log folder made; the first line makes the folder through a path with a quote and a space | none (no GL); must be the first `Ccu` the process makes |

Deliberately NOT relied on: `mix( a, b, 1 ) == b` (the mix is written out); `pow( 1, 1 )
== 1` (the identity bound includes the pow); exact cancellation anywhere; a texture
unit's filtering (all taps `texelFetch`); interpolated varyings (only the host read);
the 8-bit readback (the harness reads floats); GLSL integer division of a negative
operand (none occurs; the taps are clamped before the fetch).

What might still differ on another rasteriser: a driver whose `pow` is worse than the
spec's 3 + 3 ULP would eat into the identity margin (the measured worst is 0.08 of the
tolerance here, so there is room for one that is twelve times worse); `atan` has no
accuracy promise in GLSL 4.10, which is why the skin check never puts a hue near the
window's edge; `check-shaders.sh` covers the syntax on a second compiler and the
rendered checks run with `--allow-no-gl` so a runner without a context skips loudly.

### The negative controls

`cctest --negative` runs eleven against the rendered checks (eight before v0.2.1; ten
`Perturb` bits, the first caught by two checks); `--perturb BITS` runs any check
verbosely against one. Each perturbs the *plugin* — its shaders, its uniforms, and
from v0.2.1 its clock and its GL-state guard, a `Perturb` bitmask the shipped plugin
carries at zero — never the harness's expectation.

| perturbation | what fails, measured at 320×180 and 1280×720 |
| --- | --- |
| the linearise a plain 2.2 power (the chain in gamma space) | `--identity`: all 3 (worst 0.2 against 3.6e-6); `--order`: 3 |
| the knee before white balance | `--order`: 2 — the plugin lands on the knee-then-WB prediction |
| coring's dead zone removed | `--coring`: 5 — the 0.02 edge overshoots by 0.005 |
| the detail kernel doubled | `--detail`: 14 — every peak twice its prediction |
| the knee slope 10% steeper | `--knee`: 3 — the per-column match, the slope, the patch |
| the skin window ignored | `--skin`: 2 — the inside patch at full gain |
| the OETF exponent 0.05 high | `--gamma`: 6 at both rasters on v0.2.1's run (v0.2.0's record: 5 at 320) |
| the chain run on premultiplied colour, as it was (v0.2.1, `kPerturbPremultiplied`, 128) | `--alpha`: 15 — a uniform alpha lands up to 0.25 off alpha × the opaque render; with the pedestal up, everything moved or the detail view, all 42,364 transparent pixels (320×180) carry colour; the keyed edge is up to 0.5 off the OpenFX arithmetic. Only the defaults keep the transparent field black |
| every draw counted, and the unit's switch a jump (v0.2.1, `kPerturbClockPerDraw`, 256) | `--repeat`: 2 — at 60 fps, Drift 1, 89 of 90 frames differ from the reel drawn once (the walk 0.62 apart), in seconds and in ms; quiet, it stops after the first setting that fails |
| the host's GL state left as the passes left it (v0.2.1, `kPerturbLeaveGLState`, 512) | `--glstate`: 3 — InitGL, every draw (15 items changed after one) and DeInitGL hand back a changed state |

### The mutation

One character of the shipped GLSL, on a clean committed tree (`5c6c60c` +
`verify.sh`): in the process pass's `encode`, `OetfA * pow( l, OetfGamma ) - OetfC` →
`+ OetfC`, so every encoded value above the break is 0.198 too high. Caught at 320×180
and 1280×720 by **`--identity`** (3 of 7: worst error 0.198, 153 000 tolerances),
**`--detail`** (4 of 18: the four through-the-chain output assertions; the Show Detail
view has no OETF in it and stayed right), **`--knee`** (6 of 7), **`--gamma`** (6 of 7)
and **`--order`** (4 of 6). **`--coring` and `--skin` did not catch it**, and should
not: both read the Show Detail view, which is the detail signal about mid grey with no
encode in its path. Reverted with `git checkout source/Shaders.cpp`; the tree was clean
before and after; `--identity --gamma` passed again on the rebuilt binary (14 checks,
0 failed).

---

## Decisions taken without asking

- **Master Gain is head-end gain, in linear light, before white balance.** The spec's
  step 7 lists it with the pedestal and the clip; a CCU's dB gain is sensor gain and a
  gained-up highlight is what the knee exists to catch, so it is applied first. Range
  −6 .. +18 dB, exactly 0 dB at slider 0.25.
- **The OETF is a family in its exponent.** Gamma sets the exponent (0.35 .. 0.55,
  exactly 0.45 at the middle) and a, k follow by continuity at 0.018. At 0.45 that is
  1.0991 / 4.5068 against the standard's printed 1.099 / 4.5 (`--laws` asserts the
  agreement); the linearise uses the same family at 0.45 so the round trip is exact in
  principle. Chosen over "BT.709's constants plus a power trim" because a trim's pow of
  1.0 is not the identity and a CCU's gamma knob really does set the exponent.
- **Black gamma is a polynomial bump on video**, V + BG × 1.5 × 0.25 × u( 1 − u )²
  below 0.25, exactly zero at the control's null and at the level, with zero slope at
  the level. No pow, so nothing rests on `pow( x, 1 )`.
- **Coring is in units of edge height** (0 .. 0.25 linear, squared for resolution at
  the bottom): an edge lower than Coring gets no detail, because a step of h peaks at
  h / 4. The dead zone on the signal is Coring / 4.
- **Detail Level is 3p**; the kernel's step peak is ¼, so an edge of h overshoots by
  3p × h / 4. Crispening Freq is 1 + 8p pixels, whole at every eighth of the slider.
- **H/V Ratio is one control**: H = min( 1, 2p ), V = min( 1, 2( 1 − p ) ), both
  exactly 1 at the middle.
- **Level Dependence** scales detail by 1 − LD ( 1 − min( 1, Y / 0.2 ) ).
- **The skin window** is a hue half-width of 5 .. 60° about Skin Hue, flat inside ¾ of
  it, smoothstepped to the edge, gated by a chroma smoothstep 0.05 .. 0.15. Hue is the
  angle of the linear chroma vector, 0 at red, 60 at yellow; skin is about 16°.
- **The knee is per channel, in linear light**: point 0.4 .. 1.0, slope 0.05 .. 1
  (exactly 1 at the top). No luma knee.
- **Matrix presets are derivations with generic names**: Identity; Standard = SMPTE
  170M primaries → BT.709 primaries from the chromaticities (checked against Poynton's
  published matrix to 4e-5); High Saturation = Saturation( 1.35 ); Film-like =
  Saturation( 0.82 ) · HueRotate( +4° ) about the grey axis. The last two numbers are
  judged. The list is in enum order, not alphabetical.
- **The drift is an Ornstein–Uhlenbeck walk**, unit variance, τ = 20 s, driven by
  Box–Muller on the PCG hash of ( seed, frame ), stepped by the clock's dt in double.
  The Drift control scales the walk at use (60 mireds RMS at 1), and a mired moves the
  R and B gains by e^( ±0.004 × mired ). The default 0.15 is 9 mireds RMS: visible over
  a minute, never a jump.
- **Master Black** is 0.2( p − 0.25 ): −0.05 .. +0.15 video, exactly 0 at 0.25. **White
  Clip** is 1 + 0.3( p − 0.5 ): 0.85 .. 1.15, exactly 1 at 0.5.
- **The defaults** are a camera somebody set up in a hurry: Detail Level 0.9 at a 2 px
  delay, Coring at an edge of 0.0225, Level Dependence 0.5, Skin Detail 0.4 at 20° ±20°,
  the knee on at 0.7 linear with a 0.29 slope (so white lands at 0.90 video and the top
  of the picture goes milky), Black Gamma 0.2, the Standard matrix, Drift 0.15. Judged
  on nine of Resolume's demo clips (below): halos on the bright edges, hot spots
  compressed to a milky grey, the noise floor kept by the coring. Not a flood and not a
  blank.
- **Options and booleans step between `--pipe` cues; sliders ramp.** `valueAt` takes a
  `steps` flag from the parameter's type, and `verify.sh` proves both.
- **`--fps` sets the synthetic clock's rate** for `--out` and `--pipe`, so a reel
  filmed at 50 fps drifts at 50 fps.
- **`--fail-render-at N`** is a harness-only hook so `verify.sh` can prove `--pipe`
  exits 1 on a failed render.
- **The hero is the test card at the defaults**, rendered by the harness, not a demo
  clip: Resolume's media is theirs.
- **About and attributions are generated** (`StoatworksAbout.h`, `ATTRIBUTIONS.md`):
  hand copies adapted from toner's until the release registered the project, then the
  backend's `sync-about.py` and `sync-attributions.py` wrote them, adding the User guide
  button (28 parameters, four of them About). Never edit them by hand.
- **pi is `kPi` in `Model.h`**, spelt out: MSVC has no `M_PI` without
  `_USE_MATH_DEFINES`, and two siblings' first Windows CI runs failed on it.
- **The FFGL submodule was dissociated from the reference clone** (`repack -a -d`, the
  alternates file removed) so this repo does not depend on a path in `~/Projects`.

---

## The OpenFX build

Added 2026-10-03, after v0.1.0, following the fleet's OFX ports (macroblock's
marshalling and CMake, afterglow's and flenser's rule that OFX renders frames out of
order, alone and concurrently).

**What is shared, not copied.** `chain::Resolve` (`Chain.cpp`) is everything the FFGL
plugin used to work out inline between reading `params[]` and setting uniforms — the
control laws, the OETF's constants, the matrix preset composed with Saturation, the
drift's pull on the R and B gains, and the rounding of every one of them to float —
moved out of `Ccu.cpp` so both builds call it. The move changed nothing: every
`cctest` check's output at both rasters, `--list`, and three `--out` renders were
byte-identical before and after it. `chain::HostValues`' member initialisers are the
defaults for both builds; the FFGL constructor fills `params[]` from them.

**What is written twice.** The two passes. `CpuChain.cpp` restates `kLinear` and
`kProcess` statement for statement in float, with GLSL's `smoothstep`, `mod`, `sign`
and `degrees` spelt out by their specification definitions, the negative-control
perturbations included, so a perturbed chain can be compared with its perturbed copy.
`cctest --cpu` renders the test card through the real plugin class on the GPU and
through the copy, per channel in float. The tolerance (2e-5) is the one tolerance in
the harness that is not derived: the two sides evaluate the same expressions in the
same precision, but `pow`, `atan` and division are the driver's on one side and libm's
on the other and the driver may fuse and reassociate — so how far apart they land is
the renderer's. The worst seen is 1.6e-6 on the M4 Max's GPU and 6.8e-6 on a GitHub
macos-14 runner (whose renderer CI's rendered step turns out to get; it ran all 77
checks rather than skipping). 2e-5 is three times the larger and 1/200 of an 8-bit
step; the controls it must catch move pixels by 1e-2. The first push had 1e-5, which
the runner passed at 0.68 of it: too close to call a margin.

**The drift is replayed, not carried.** The FFGL plugin steps its Ornstein–Uhlenbeck
walk once per frame it is handed. OFX hands frames in any order, so
`model::DriftWalkAt( frame, dt )` replays `DriftStep` — the same function, the same hash
— from u = 0 up to the frame, with dt = 1 / the clip's frame rate. A full replay from
frame 0 grows with the timecode (2.4 ms an hour in at 60 fps, and Resolve timelines
start at 01:00:00:00), so it starts at most `kDriftReplayTaus` = 40 time constants
(800 s) back: a step that far back weighs e^−40 = 4e-18, under half an ulp of any u the
hash can make. Measured, not argued: `--laws` probes 22 frames at 24 and 60 fps up to an
hour in, and the bounded replay is **bit-identical** to the stepped walk at every one
(a replay from one time constant back is 0.33 out, so the probe can fail). It costs
0.54 ms a frame at 60 fps and 0.22 ms at 24, wherever the timeline starts. **Resolve's
Fusion page reports the frame rate on the effect but not on its clips; Drift reads the
effect's, and assumes 24 fps only where a host reports none** (below). And `--cpu`
renders frame 300 of a 60 fps run on the GPU — the walk stepped frame by frame through
the real clock — against the CPU copy at `DriftWalkAt( 300, 1/60 )`: the walks are 0.0
apart and the pictures 1.8e-7. A sub-frame time belongs to the nearest frame.

**Marshalling** follows macroblock: UByte, UShort and Float, RGBA and RGB, the host's
pixels divided to float exactly as a GL unorm texture reads them (c / 255, not
c × (1/255)). The chain works on straight colour in both builds, so a premultiplied
clip is divided out on the way in (`gatherRow`) and multiplied back on the way out
(`scatterPixel`); exact at alpha 1. Until v0.2.1 that was true of this build only: the
FFGL shaders ran the chain on Resolume's premultiplied colour (see the traps). The
FFGL build now does the same divide and multiply in its shaders, which is why
`CpuChain.cpp` doesn't mirror those two statements.
Integer outputs clamp to 0..1 and round; float outputs are left alone. Two passes,
each across the host's multithread suite through an `OFX::ImageProcessor`: the first
gathers the source and runs the linear pass over whole rows of the frame, and finishes
before the second runs the process pass over the render window, because detail reads
neighbours. `setSupportsTiles( false )` (the kernel reaches 10 px), no temporal access,
fully thread-safe, factories leaked in `getPluginIDs` (the teardown trap).

**Identity** (permanent: saved projects refer to it): `com.stoatworks.ccu`, label `CCU`
(no `SW ` prefix — that is a Resolume-browser convention), grouping `Stoatworks`,
bundle id `com.stoatworks.ccu.ofx`. Script names are the FFGL labels in camelCase —
`masterGain`, `masterBlack`, `whiteClip`, `rGain`, `bGain`, `drift`, `matrix`,
`saturation`, `detailLevel`, `crispeningFreq`, `hvRatio`, `coring`, `levelDependence`,
`skinDetail`, `skinHue`, `skinWidth`, `kneeOn`, `kneePoint`, `kneeSlope`, `gamma`,
`blackGamma`, `mix`, `showDetail` — in groups `exposureGroup` … `outputGroup` labelled
as the FFGL groups are. Never rename one.

**Nothing is FFGL-only.** No audio, no host-beat control, no event buttons, no Preset
control: every control carries over, and the plugin description says that only Drift
behaves differently. The six Arena-native presets (v0.2.1) are Resolume's menu, not a
control, and have no OpenFX counterpart.

**Every host property is read as if it might be missing**, because in Resolve's Fusion
page some are. The lead loaded the first push into Resolve Studio 21.1 as a Fusion tool
and every frame failed: Fusion reports `kOfxImageEffectPropFrameRate` on the effect but
on neither clip, the Support library turns the host's `kOfxStatErrUnknown` into a C++
exception, and the unguarded clip read in `framesPerSecond()` let it escape `render` as
`kOfxStatErrMissingHostFeature`. Now each read (output clip, then source, then effect)
is its own `try`, a value is believed only if it is positive and finite, and the
fallback is 24 fps (Resolve's default timeline rate; nothing about a camera prefers
another). In Fusion the effect's read answers, with the timeline's rate (24 or 25 on a
24 or 25 fps timeline, measured 2026-10-04); only a host that reports no rate anywhere
gets the fallback. The source's premultiplication state is guarded the same way and
treated as premultiplied when unknown. The plugin reads no frame range, no unmapped rate
or range and neither render-status property, and fetches only the current frame.
Resolve's Edit page does report a frame rate.

**Render scale is ignored**, as in every other OFX port in the fleet: the delay is in
pixels of the image the host renders, so a half-resolution proxy shows halos twice as
wide relative to the frame — what a camera of half the resolution would do.

### Declare the output frame-varying, or Fusion repeats a generator's first frame

`getClipPreferences` calls `setOutputFrameVarying( true )`. The drift walks with the
frame's time. Without that declaration a host may treat the output as fixed while
the inputs and parameters hold still. Measured 2026-10-04 in Resolve Studio 21.1's
Fusion page: every fleet generator rendered frames 20-22 byte-identical, none having
declared it, and with the declaration they animate.

A tool fed by a MediaIn is re-rendered every frame either way, so in Fusion this
changes nothing visible; the declaration is still the correct one, and other hosts
(Nuke, Natron) cache by it.

The flag changes no pixels: `ofxprobe` renders byte-identical with and without it,
on a moving sequence, on a still and under `--quirks fusion`.

---

## What is actually verified, and what is assumed

### Verified by measurement, on an M4 Max running macOS 26.4 (2026-09-24)

Every number is `tools/verify.sh` on this machine against a fresh universal Release
build, at 320×180 and 1280×720 (identical at both unless said).

- **Identity.** Worst error **1.19e-7** over a three-ramp picture, 0.06–0.07 of its
  derived tolerance (largest 3.57e-6); alpha bitwise; a grey ramp through Saturation
  1.8 and High Saturation to 1.79e-7; the same after a resize to 353×191 / 1313×731.
  (v0.2.1 made the picture valid premultiplied input; its figures are below.)
- **Detail.** Four cases (2 px H, 2.5 px H, 3 px V, 1.5 px V): the view matches the
  kernel to 1.49e-8 (0.01 of tolerance); overshoot and undershoot **0.096795** against
  Level × h / 4 = 0.096795 (h = 0.3872); the run lasts exactly ceil( spacing ) pixels
  (2, 3, 3, 2); the fractional pixel carries f × the peak (0.048397); the output through
  the chain to 6.61e-8.
- **Coring.** An edge of 0.02 below Coring 0.04: exactly zero both sides (uncored it
  would be 0.005). An edge of 0.20: overshoot **0.040000** against Level × ( h − c ) / 4.
- **Knee.** Point 0.40, slope 0.2400: per column worst 1.26e-7; measured slope
  **0.24000** above and **1.00000** below; no column steps more than the ramp; R at 0.8
  linear compressed to 0.70257 with G and B untouched to 6e-8; knee off is the identity.
- **Gamma.** +6 dB per column worst 1.67e-7 with 13 (320) / 52 (1280) columns on the
  linear segment; exponents 0.35 (a 1.1895, k 5.669) and 0.55 (a 1.0520, k 3.528) to
  1.7e-7; Black Gamma 1 to 1.19e-7, lifting up to column 79 / 318 and not from 80 / 320,
  largest lift 0.0556.
- **Order.** R at +6 dB through the knee **0.831815** against WB-then-knee 0.831815;
  knee-then-WB would be 0.997004, **34 605 tolerances** away; G 0.704139 as predicted;
  knee off, R **exactly 1.0000000** while G and B stay at 0.9000.
- **Skin.** Gain **0.25** inside (overshoot 0.012127 against 0.012127), **1.00** with the
  window 90° away (0.048507), **1.00** on a neutral (0.062500); worst 2.7e-8.
- **Negative controls.** All eight fail their check, at both rasters (eleven from
  v0.2.1, below).
- **Mutation.** Caught by five checks at both rasters (above).
- **No dead controls**, all 23, with the four About entries skipped.
- **Every shader compiles** through `glslc`, all 3, as the plugin hands them to the
  driver.
- **`--pipe`** returns exactly two frames for two and a half, refuses an unknown cue
  with 2, exits 1 on a failed render and on a closed stdout (`| head -c 1`), steps a
  boolean cue and ramps a slider cue.
- **The bundle** is universal (`x86_64 arm64`), exports `_plugMain`, carries
  `com.stoatworks.ffgl.ccu`, ad-hoc signs, and `oxbow` reports `SW CCU` / `CC01` /
  `effect`, 27 parameters in eight groups, and renders 120 frames through `plugMain`.
- **Render cost**, best of three runs of 60 frames after a warm-up, `glFinish` both
  sides, on a shared GPU, default controls, two runs:

  | | ms/frame | % of a 60fps frame |
  | --- | --- | --- |
  | 1280×720 | 0.06 | 0.3 |
  | 1920×1080 | 0.17 | 1.0 |
  | 3840×2160 | 0.68 – 0.70 | 4.1 |

  Two passes, eight texel fetches a pixel; it is cheap.
- **On footage, by eye only:** nine of Resolume's bundled demo clips (Beat 001, Bass
  003, Synth 004, Trinity_09, IntoTheGlow_02, OrganicMotions_06, FogAndDust_3,
  NeonRoom2_32, Metalive 01) through `--pipe` at the defaults, one frame each at
  960×540, viewed beside the source and in 1:1 crops. Bright edges carry a halo of the
  delay's width; hot spots and white backgrounds compress to a milky 90%; fine dark
  texture is left alone by the coring. It reads as a hot broadcast camera, not a broken
  one. BattleWeapon_Tank_09 is shorter than the 3 s seek and was not rendered.

### The OpenFX build, verified on the same machine (2026-10-03)

- **`--cpu`**, at 320×180 and 1280×720: the CPU copy against the GPU on the test card,
  worst **1.6e-6** across the defaults (2.7e-7), the null chain (1.2e-7), every stage
  moved (1.2e-6), the skin window and detail view (3.0e-7), the knee off at +18 dB
  (1.6e-6), a float picture 1.4× past white (9.2e-7) and frame 300 of a drifting run
  (1.8e-7); no channel differs at 8 bits; alpha bitwise. The seven perturbed chains
  agree with their perturbed copies to 9.5e-7. Controls: Detail Level 0.30 against
  0.31 differs by 1.7e-2, a knee 10% steeper on the GPU only by 1.1e-2, frame 300
  against frame 0 by 1.9e-2.
- **The walk replayed** is bit-identical to the walk stepped (`--laws`, above).
- **Through the bundles** (`tools/ofx_agree.py`): the FFGL bundle via `cctest --pipe`
  against `CCU.ofx.bundle` via `ofxprobe`, 8-bit both sides, on ofxprobe's ramp at time
  0: **0 pixels differ** at the defaults and at four settings that move every stage
  (22 of the 23 controls between them; Drift does nothing at frame 0), at 320×180 and
  at 1280×720; the control case
  (Detail Level 0.30 against 0.40) differs at 9 208 of 57 600 pixels, by up to 32/255.
- **The bundle**: universal (`x86_64 arm64`), exports `_OfxGetPlugin`,
  `CFBundleExecutable` is `CCU.ofx` and on disk, ad-hoc signs; `ofxprobe` resolves the
  identifier to this build and reports 37 parameters (the page, seven groups, 23
  controls, the About group, its credit and four links).
- **`CCU_BUILD_FFGL=OFF`** configures and builds with no FFGL SDK and no GLEW.
- **In CI** (a dispatch of both workflows on the branch, 2026-10-03): the macOS
  universal and Windows x64 `.ofx` build and zip as `ccu-ofx-<platform>.zip`; the
  macOS one is `x86_64 arm64`, exports `_OfxGetPlugin` and ad-hoc signs. The Linux one
  builds on AlmaLinux 8 with its highest glibc requirement at 2.27 and NEEDED only
  `libc`, `libm`, `libpthread` and the loader, and on a stock Rocky 8 it dlopens and
  answers `OfxGetNumberOfPlugins -> 1`, `com.stoatworks.ccu`. ci.yml's rendered step
  ran `--cpu` on the macos-14 runner rather than skipping it: worst 6.8e-6, controls
  differing as locally. None of that is a render in a commercial host.
- **In a host, at any frame** — an extended `ofxprobe` built for this round in scratch
  space (`--in`, `--time`, `--frame-rate`, `--depth float`, `--batch` in one instance,
  `--context general`, `--key`; on resolume-ofx-bridge `main` since its v0.10.0, aa7a1d3):
  - A CCU test card (the shape of `buildCard`) through `cctest --pipe` and through the
    bundle: **0 of 57 600 pixels differ** at the defaults and four settings (one aimed
    at the card's skin disc), in 8-bit and in `--depth float`; the control (Detail
    Level 0.30 against 0.40) differs at 15 464, by up to 40/255.
  - **The drift through a host:** Drift 1 at 60 fps, frame 300 rendered alone, against
    the FFGL plugin's frame 300 after 300 stepped frames: **0 pixels differ**. Frame 0
    against frame 300 differs at 52 411 pixels (up to 5/255), and 24 fps against 60 at
    17 752, so the comparison can fail.
  - **Determinism:** frame 300 alone is byte-identical to frame 300 rendered after
    0..299 in one instance, and after 299, 5, 1000, 300, 0, 300.
  - The General context renders what the Filter context does, byte for byte; a
    keyframed Detail Level and Knee On at t = 5 render what constants at their t = 5
    values do.
  - **Premultiplied alpha:** the card with alpha 255 → 0 as a PNG (handed over
    premultiplied): alpha passes bitwise, and colour lands within 2/255 of the FFGL
    plugin's straight-colour render premultiplied by hand (0 at alpha 255) — the slack
    is 8-bit premultiplied input divided back out. It was done by hand because v0.2.0's
    FFGL plugin could not take premultiplied input itself. From v0.2.1 it can, and
    `cctest --alpha` is that comparison, in the harness: the FFGL plugin on a keyed card
    against the OpenFX arithmetic at 1e-6 in float (worst 1.07e-6), 0 channels
    differing at 8 bits.
- **A host with no frame rate** (the test host's `--quirks fusion`, 2026-10-04, which is
  stricter than Resolve's Fusion page: no FrameRate on any clip, as in Fusion, nor on
  the effect, where Fusion reports one; clip FrameRange [0, 0], no Unmapped pair, no
  render-status props). The build before the guard fails every render under it with
  `kOfxStatErrMissingHostFeature`, as Resolve's Fusion page did. The guarded build
  renders, and equals the normal host at `--frame-rate 24` byte for byte at eight
  cases — Drift 1 at frames 0, 1, 300 and 86 400, the defaults at 300, everything moved,
  float, the General context; under the quirk `--frame-rate 30` changes nothing (the
  fallback is what is used) while the normal host's 30 and 24 differ; frame 300 under
  the quirk is byte-identical alone, after 0..299, and after an out-of-order batch. In
  the normal host the guarded build's output hashes equal the unguarded build's at six
  cases (8-bit, float, 24 and 60 fps, an hour in), and every result above was re-run
  unchanged. `verify.sh` runs the quirk when `OFXHOST` names a host that has it.
- **In DaVinci Resolve Studio 21.1** (macOS, 2026-10-04, by the lead): the guarded
  build, added as a Fusion tool on the Fusion page, renders, and its output matches
  the test host's to within 1/255. The Edit and Color pages were not tried.
- **Cost on the CPU** (`--bench-cpu`, both passes, best of three runs of 20 frames,
  default controls): 1080p **66–71 ms** on 1 thread, **10 ms** on 8, **8.5–8.9 ms** on
  16; 720p 29 / 4.5 / 3.8 ms; 4K 274 / 39 / 33 ms. In the extended host, which lends 8
  threads, the whole render action at 1080p (marshalling, the drift replayed an hour
  into a 60 fps timeline, both passes) is **14.8 ms** in 8-bit and 14.4 ms in float,
  best of five.

### Added for v0.2.1 (2026-11-29, same machine)

`tools/verify.sh` green against a fresh universal build, the oxbow step and the
Arena presets step included: it ends `all checks passed` with 57 ok lines. The
OpenFX build's code did not change; every number in the section above stands.

- **Identity**, now on valid premultiplied input (alpha 0.25 to 1): worst **2.38e-7**,
  0.08 of its derived tolerance (largest 3.93e-6; 1.79e-7 and 3.92e-6 at 320×180); alpha
  bitwise; the grey ramp through Saturation 1.8 and High Saturation 1.79e-7; the same
  after the resize.
- **Alpha.** At the defaults, with Master Black and Black Gamma at 1, with everything
  moved and in the detail view: a uniform alpha of 0.5 or 0.3 gives that alpha × the
  opaque render (0 at 0.5, to 2.1e-7 at 0.3); a keyed disc's transparent pixels, 42,364
  at 320×180 and 737,044 at 1280×720, all exactly 0; the keyed card against the OpenFX
  arithmetic worst **1.07e-6**, 0 channels differing at 8 bits; alpha bitwise. On
  v0.2.0's arithmetic (the negative control) every transparent pixel carried colour
  with the pedestal up or the detail view on, and the worst was 0.5. Opaque renders
  are byte-identical to v0.2.0.
- **Repeats.** 90 frames at 60 and 50 fps, Drift 1 and 0.15: drawn three times an
  instant, and in Resolume's milliseconds through the vote, byte for byte the reel drawn
  once; the walk equal in seconds and 9.3e-11 (60 fps) / 7.4e-11 (50 fps) apart in ms;
  the vote settles on milliseconds. v0.2.0's clock and walk: 89 of 90 frames differed.
- **GL state.** InitGL, 48 frames with a resize and DeInitGL under a dirtied host hand
  every item back; no frame fails, no GL error, 0 bytes of the picture differ from a
  clean context's, at both rasters (v0.2.0: 24 GL errors, 874,130 bytes off).
- **Construct.** The first constructor 13–30 µs (v0.2.0: 4,902 µs), no log folder; the
  first line makes it through a path with a quote and a space.
- **Negative controls.** All eleven fail their check, at both rasters.
- **Through the bundles** (`tools/ofx_agree.py`, now with `--no-system-dirs`): 0 pixels
  differ, as before.
- **Arena presets.** verify.sh's "Arena presets" step: the compiled-in XML is what
  `presets/arena.json` says.
- **In Arena 7.29 on macOS**, through its REST API: the plugin loaded, all six presets
  are listed and each recalls exactly (`arena_presets.py check`), and each was drawn
  there as a still on a test picture (`arena_presets.py shots`). None was checked
  moving.

### Assumed, or not done

- ☠️ **In Resolume on macOS, only driven through REST.** v0.2.1's presets were
  checked in Arena 7.29 (above); the alpha fix, the repeat guard and the switch,
  `HostGLState` and the quiet constructor are proven by the harness against what
  Arena does, not watched in Arena. Everything else was compiled, rendered and
  measured offline against the real plugin class in a headless CGL context, plus an
  `oxbow` load.
- **Windows: run once, in Resolume Arena 7.27.1 on win-lab** (Mesa llvmpipe, no GPU, 2026-09-24): the CI DLL loads, registers as `SW CCU` / `CC01` / effect, all 29 host controls match the declaration, it renders, all 24 valued controls move the picture, Arena's log is clean, 9/9 (`plugin-bench/arena/expect/ccu.json`). Never on a Windows GPU, and nothing timed there. That was v0.1.0's build; v0.2.1 on Windows: Arena 7.27.1 on win-lab (Mesa llvmpipe) loaded it with every control as declared and listed and recalled all 6 presets exactly; the gate passed 9 checks and failed none.
- **Footage judged by eye**, not measured: all 33 demo clips at the defaults, and the
  release video.
- **Not verified at 4K**, only benchmarked there.
- **The drift has never been watched over a minute** in a host; its statistics are
  checked (`--laws`) and its effect at 60 frames is swept, and that is all.
- **The OpenFX build has rendered in one real host: DaVinci Resolve Studio 21.1 on
  macOS, as a Fusion tool.** The lead loaded the first push into Resolve as a Fusion
  tool and every frame failed (no clip frame rate there; see *The OpenFX build*). The
  guarded build renders in the test host's `--quirks fusion` mode, and on 2026-10-04
  the lead loaded it into Resolve again as a Fusion tool: it renders and matches the
  test host to within 1/255. Only the Fusion page has been tried; ☠️ never Vegas,
  Nuke or Natron. Otherwise it has run in `ofxprobe` only, stock and extended: full frames at
  render scale 1, 8-bit and float RGBA. Never a 16-bit clip, an RGB-only clip, a tile or a proxy
  render scale; what a real host's colour management does to the clip, and how the
  controls read in a real inspector, are unknown. The Windows `.ofx` is built by CI and never run; the Linux
  `.ofx` is built on AlmaLinux 8 and dlopened on Rocky 8 in CI, never rendered. It
  ships from v0.2.0.
- **The browser demo** is a port of the shaders with the CPU half re-implemented in
  JavaScript; nothing checks that port but a reader.
- **Nothing has been through a show.**

### Found filming the release video (2026-09-24)

The video is `cctest --pipe` over Resolume's bundled demo clips
(`stoatworks-backend/video/projects/ccu/render.py`). Every one of the 33 clips was put
through the defaults first: nothing floods or blanks, the dark clips (Bass, Synth,
Ethnik2, SpaceUniverse) stay dark because the chain is the identity at black, and the
defaults stood. Two things the footage taught:

- **A warm white with the knee off does not give cyan edges.** The first draft of the
  guide said so, from reasoning about "red clips first". What the picture does: red
  reaches the ceiling first, so the *core* of each highlight loses its warmth and goes
  white inside a warm surround. With the knee on, red is compressed instead and the
  highlight stays warm all the way up. The guide, README and the video's caption say
  the second thing now.
- **A clip whose own colour moves confounds a matrix step.** Metalive's gold ball goes
  white and back through its loop, so the presets read as the clip changing. The matrix
  beat uses Galactucity's dancers, whose orange and blue hold still.

---

## Open questions

- **Should the knee point be stated in video percent** (85–100%, as a CCU labels it)
  rather than in linear light? The harness would convert through the OETF in double
  either way; the operator's number would change.
- **Should there be a luma knee with chroma preserved**, as a second Knee mode? The
  spec offered it; the per-channel knee is what `--order` is about.
- **Should Master Gain sit where the spec listed it** (after gamma, as a video gain)?
  It is head-end gain here, and the reason is written above; a proc-amp gain is a
  different knob and could be added as one.
- **Should the vertical detail delay be whole lines only?** A camera's is; the shared
  spacing keeps one control.
- **Should the skin window be on the post-gamma chroma vector** rather than the linear
  hue? That is where a camera's skin detector lives; the linear hue is where the detail
  is computed.
- **Should the drift be per-instance seeded** so two layers do not drift together?
- **`atan( 0, 0 )` in `hueDegrees`** (`kProcess`) runs on every neutral pixel, and GLSL
  leaves it undefined. It is fine on this GPU, and the chroma gate zeroes the skin
  window there, but a driver that returned NaN would carry it through the gate (NaN × 0
  is NaN) and into the detail gain. Not fixed in v0.2.1: guard the call on chroma, or
  show no driver does it?

---

## The browser demo

`demo/` is the page at **ccu-demo.stoatworks-labs.com**, a static-assets Worker
deployed from `wrangler.toml` with `cf-run npx wrangler deploy` and by
`.github/workflows/deploy.yml` on every push to main (no build step; what is
committed is what is served). `demo/vendor/` is the shared kit from
`stoatworks-backend/resolume-demo/` and is not edited here. The host is a Worker
**route** plus a proxied `AAAA 100::` DNS record, not a custom domain: the zone
hit Cloudflare's 100-custom-domain limit on 2026-09-24. Delete that record and
the page goes dark while deploys stay green.

The page runs the plugin's three shaders (`kVertex`, `kLinear`, `kProcess`),
copied across unedited: `demo/tools/check_shaders.py` compares them with
`source/Shaders.cpp` character for character and `tools/verify.sh` fails if one
drifts. **What is a port** is everything the C++ computes on the way to a
uniform, written out again in JavaScript doubles in `demo/plugin.js`:
`Controls.cpp` function for function; `Model.h`'s closed forms — the OETF's a
and k from the exponent by continuity at 0.018 (and the inverse at exactly
0.45), the 3×3 per preset as a derivation (Saturation, Rodrigues' hue rotation
about grey, SMPTE 170M to BT.709 primaries through `PrimariesToXYZ` and the
inverse) times the Saturation control, and the drift's PCG hash, Box–Muller
normal and Ornstein–Uhlenbeck step; and `Ccu::ProcessOpenGL`'s two draws with
their uniforms. **Nothing checks that port but a reader**: `cctest` proves the
C++ and the GLSL and has never heard of the page. Change any of those and change
`demo/plugin.js` by hand to match. `pow`, `exp`, `log`, `cos` and `sqrt` are the
JavaScript engine's rather than libm's and may differ in the last bit.

What the page does differently, all of it said on the page:

- **The clock is the kit's**, not `Clock.cpp`'s: seconds accumulated from the
  page's frame deltas (clamped to 0.1 s), paused and stepped by the transport.
  The drift's dt is the difference of two readings; a backwards reading (Restart)
  is treated as the plugin's jump, one nominal frame of 1/60 s. The walk starts
  at zero with the plugin's own seed, so a reload replays the same walk. From
  v0.2.1 the walk's frame counter counts the frames the clock moved on (and the
  first), as `Ccu::ProcessOpenGL` does, so a redraw at a stopped clock draws no
  new normal; the page's info text says so. v0.2.1's repeat guard and unit switch
  are not ported: the page's clock is in seconds from the start, with no vote,
  and a redraw at the same reading already has dt = 0.
- **The linear buffer is RGBA32F**, as in the plugin, through
  `EXT_color_buffer_float`; the kit refuses to start without it rather than
  running the chain on 8-bit linear light. Sampled NEAREST with `texelFetch`.
- `MaxUV` is `( 1, 1 )` (the kit's clips are never padded) and the host's
  viewport is the whole canvas at the clip's size, which the process pass's
  `texelFetch` at `gl_FragCoord` assumes.
- The 3×3 goes to the GPU column-major with transpose false, where the C++ hands
  `glUniformMatrix3fv` a row-major array with `GL_TRUE`. Same nine slots.
- `Perturb` is held at 0, what the shipped plugin carries: the negative controls
  are not on the page (the shaders' `Perturb` branches, the premultiplied one
  included, are copied with the rest and never taken). The shaders were re-copied
  for v0.2.1's divide and multiply by alpha. The About block is absent, as on every page in
  the suite. No audio caveat: CCU has no audio path. The clips carry no face, so
  the skin window acts on whatever hue falls inside it.

Decided without asking, for the page: the synthetic scene leads the clip list
(a hot sun for the knee, hard edges for the detail, warm colours for the skin
window), bars and the ramps read the knee and the OETF as numbers; the presets
are the page's own (the plugin has no Preset control, and its v0.2.1 Arena presets
are Resolume's menu, not on the page), expressed entirely in its parameters;
a line under the canvas reports the drift as the port is stepping it; and the
docs sections landed after v0.1.0 was tagged, because the demo is not in the
binary and needs no tag. Verified 2026-09-24 headlessly (SwiftShader): the page
loads with no console errors, all 23 controls in seven groups, and the picture
changes with Show Detail and with Detail Level. The only console error on the
live page is Cloudflare's injected `/cdn-cgi/challenge-platform` script refused
by the page's `script-src 'self'`, known fleet-wide and not the page's.

---

## Arena-native presets (v0.2.1)

Six presets in Resolume's own preset menu, written by the fleet kit
(`~/Projects/infrastructure/stoatworks-backend/resolume-presets/`): Clean Studio,
Over-Sharpened, Blown Highlights, Film-like Soft, Vintage Tube Cam and Low-Light Gain
Up, one line each in the README and the guide. Ledger keyed `CC01`.

- **There is no Preset control, so every preset is Arena-only and
  `presets/arena.json` is written by hand.** Edit it, then run
  `python3 ~/Projects/infrastructure/stoatworks-backend/resolume-presets/arena_presets.py build <worktree>`,
  which writes `presets/arena/**.xml`. `cmake/ArenaPresets.cmake`
  (`arena_presets_embed(ccu_core … CC01)`) compiles that in, so commit both: the
  build needs nothing but CMake. verify.sh's "Arena presets" step runs the kit's
  `build . --check` and fails if the XML is stale; it is skipped loudly when the kit
  is missing (`ARENA_PRESETS_KIT` overrides the path).
- **Matrix is written by option NAME** ("Standard", "Film-like"), looked up in
  `presets/arena-schema.json`'s stored values, never by position.
- **`keep` (no preset touches them):** Skin Hue and Skin Width (they aim the window at
  this clip's faces), Show Detail (a setting-up view, not a look), Mix and Arena's
  Opacity. The About block is text and buttons: never carried.
- **`leave`, per preset:** R Gain and B Gain are this clip's white balance. Only
  Blown Highlights (a warm bias) and Vintage Tube Cam (a warm cast) set them; the
  other four name them in `leave`. Every other control a preset does not name is
  written at its default (Blown Highlights writes Knee Point and Knee Slope at theirs,
  with the knee off).
- **Against a running Arena:** `arena_presets.py harvest <worktree>` re-reads the
  control list into `presets/arena-schema.json` (redo it when a control changes);
  `check` and `shots` need Arena restarted on the new build, because it reads the
  preset folder once, at startup.
- **The install:** the constructor calls `installBundled` once per process, only
  inside Arena or Avenue, with `presetLog` as its logger (which opens the log itself,
  since InitGL hasn't yet). It replaces only a preset it wrote and the user hasn't
  edited, and never deletes one, so a renamed or dropped preset stays on users' disks:
  keep the names stable. `STOATWORKS_ARENA_PRESETS=off` stops it.
  `source/ArenaPresets.{h,cpp}` and `cmake/ArenaPresets.cmake` are vendored by the
  kit's `sync.sh`: fix the master, never here.
- Names are file names: Arena drops commas from a listed name, and the kit's `build`
  refuses one.
- In Arena 7.29 on macOS all six were listed, recalled exactly and drawn as stills on
  a test picture, never watched moving.

---

## Siblings

- **toner**, by way of **slope** and **clamp** — the harness, verify, CI and `--pipe`
  shapes, the negative controls, `--offline`, the AGENTS.md shape.
- **clamp** — the clock, until v0.2.1.
- **standards** — from v0.2.1 the clock (its repeat guard and unit switch),
  `HostGLState` and the `--glstate` check.
- **plumbicon** — the plugin shape, Diag, the About block, and the tube this chain
  sits behind.
- **old-cathode** — a long signal path with grouped controls; the display this chain
  feeds.
- **tinsel** — `PassBuffer`, `sweep.py`, and the fleet's trap list.
- **graticule** — the notes, and the provisional About.
- **oxbow** — `oxbow probe` and `oxbow selftest` are what load this bundle as a host.
