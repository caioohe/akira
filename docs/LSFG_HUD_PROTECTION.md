# LSFG HUD protection — experimental (1.0.9 integration)

## Diagnosis

The PS5's game HUD, subtitle text and menus are already composited into the
Remote Play video. Akira cannot obtain the original UI layer, alpha, depth or
engine motion vectors from that video. Akira's own overlay is rendered after
the LSFG video pass and is not interpolated.

The upstream LSFG graph uses two real RGB images and a generated output.
The previous optimization (prepared descriptor bindings and pacing recovery)
does not change the generated pixels. Higher motion-estimation resolution may
help but cannot guarantee separation of screen-space UI from moving scenery.

## In-stream adjustments and cadence recovery

Capture → LSFG / FX is available for console streams. With LSFG active,
the HUD and third-person position changes take effect on resume. Adaptive
trigger effects can also be disabled independently of analog input on the FX
backend. Generation, Performance, flow and bridge edits are staged until
Apply and reconnect. Closing without applying discards those staged edits.
720p30 is still required and the profile is never changed automatically.

A repaint can race with the next decoded frame. It must leave that new frame
for its own presentation callback. When a real followup is still outstanding,
a burst arrives within 16.667 ms, or a gap reaches 50 ms, favor the latest
real image over another interpolated output. This can reduce the displayed
frame rate during jitter. Timing is based on local arrival, not source PTS.

The optional third-person setting uses the current real image in an ellipse
at 36%, 50% or 64% of the width and 49% of the height. Inside it, motion
is limited to source cadence. A feathered ring blends into the generated
background. This does not track the character and can affect scenery or
look uneven if the camera changes. Off by default. Test panning in third
person with the same stream, comparing Off / Center / Left, with HUD off
first. Check fast camera motion and pause/resume as well as menu use.

## HUD repair

An optional fragment shader replaces the existing generated-frame blit only:

- Require both real frames to agree at the same screen coordinate (smooth
  threshold from 3 to 10 levels in 8-bit RGB). Use max channel difference to
  include colored text.
- Require the generated pixel to disagree with **both** originals (5 to 22
  levels) and look for a contrast edge confirmed in both real images by
  testing up to four adjacent pixels. Require reciprocal color leakage across the
  edge. Blend toward the mean real color, capped at 50% and 32 RGB levels.
- Uniform backgrounds, large source changes, and near-identical generated
  pixels remain untouched. No OCR, CPU readback,
  extra video image, extra frame buffering, change to LSFG DLL or change
  to the original-frame path.
- Build a separate three-image/one-sampler descriptor set once per session.
  The history pointer returned by LSFG selects the right current/previous
  textures even when the runtime phase advances. Restore the host descriptor
  set after the draw. On shader/descriptor initialization failure, retain the
  ordinary LSFG path.
- The setting is **off by default**, persisted as
  `picture.lsfg_hud_protection`; changes take effect on reconnect as for
  other LSFG settings.

This is a heuristic, not UI segmentation. It can also repair real static
scene edges, or mistakenly suppress legitimate motion crossing a static
edge when both endpoint pixels happen to agree. Animated/scrolled menus,
translucent UI over moving scenery, compression artifacts and ghosting
that covers non-stationary pixels may remain. No claim of full removal.

## Cost and validation

It replaces a copy/blit with a full-screen draw for generated frames only.
Two base reads for third-person only. HUD uses three base reads and up to twelve conditional neighbor reads.
No extra full-size render target, but GPU cost, texture cache behavior and
frame cadence on Tegra X1 are unknown. The shader is compiled at configure
time by the Switch builder's UAM as an additional syntax/backend smoke check.

Run `python3 tests/lsfg/test_hud_protection.py` on Linux with Mesa EGL/GL
(llvmpipe). It compiles and executes the actual GLSL against constructed
real/generated frames and checks glyph/halo recovery, motion, colored text,
compression-sized changes, negligible differences, cuts, screen borders
unstable translucent UI, moving foreground beside a line, phase-inverted stripes and synthetic silhouette dropout at all three camera anchors. The synthetic generated inputs are NOT LSFG
output: the test demonstrates behavior, not measured game-quality gains.

Physical A/B test on Switch OLED:

1. Same game/scene, stream 720p30; use the same bitrate and performance/flow
   settings. Compare without and with the toggle (reconnect each time).
2. Pan a camera behind fixed subtitles, health bar or minimap. Watch thin
   outlines, duplicated labels and nearby halos.
3. Scroll a menu, move a cursor, open a map and show translucent elements.
   Look for freezing, loss of motion, flicker or false correction on scenery.
4. Compare frame pacing, render FPS, input delay, temperature and stability.
   Repeat for Performance 1/4 and 1/2; Quality is a separate comparison.
5. Leave the setting disabled if artifacts or frame pacing worsen. Do not
   promote the experimental NRO to stable without a successful hardware test.

No physical test or real-game ghosting/performance measurement was available
when writing this proposal.

## Experimental asynchronous preparation and adaptive repair

During startup the session can show real frames while one CPU worker reads
or builds the profile cache. GPU setup remains serialized with video recording.
A failed preparation or GPU setup retries Performance 1/4 once if that is a
different profile. This does not change the saved settings. After 60 seconds
of pending preparation the session keeps native video. The compiler is not
forcibly terminated and can finish the cache for another session. A stuck
compiler can still delay process exit. The timeout does not cover GPU calls.
The render log reports generated frames, real followups, direct frames and
missed originals. These are recorded commands, not physical display timings.

The optional Auto camera mode checks local color agreement in the real frames,
vertical support, contrast and missing nearby detail in the generated frame.
It can recover some lost contours without a fixed full-strength ellipse. It
does not track people or use undocumented flow channels. Fast motion, highly
textured backgrounds and low contrast remain challenging. Fixed modes retain
their original behavior. Extra texture reads in Auto need hardware profiling.

Hardware checks should compare native 720p30 with Performance 1/4, then 1/2,
then Quality at each flow size, both on a cold cache and on reconnect. Check
a camera pan, a moving silhouette, scrolling text and a pause/resume. Save
the [LSFG] and [PRESENT] counters, noting whether GPU ready was logged.
