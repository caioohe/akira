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

## Proposed repair

An optional fragment shader replaces the existing generated-frame blit only:

- Require both real frames to agree at the same screen coordinate (smooth
  threshold from 3 to 10 levels in 8-bit RGB). Use max channel difference to
  include colored text.
- Require the generated pixel to disagree with **both** originals (5 to 22
  levels) and look for a contrast edge confirmed in both real images by
  testing up to four adjacent pixels. Smoothly blend toward the current
  real pixel only when these independent tests agree.
- Uniform backgrounds, large source changes, and near-identical generated
  pixels remain untouched. No hard-coded HUD location, OCR, CPU readback,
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
Three base texture reads per pixel, up to eight conditional neighbor reads.
No extra full-size render target, but GPU cost, texture cache behavior and
frame cadence on Tegra X1 are unknown. The shader is compiled at configure
time by the Switch builder's UAM as an additional syntax/backend smoke check.

Run `python3 tests/lsfg/test_hud_protection.py` on Linux with Mesa EGL/GL
(llvmpipe). It compiles and executes the actual GLSL against constructed
real/generated frames and checks glyph/halo recovery, motion, colored text,
compression-sized changes, negligible differences, cuts, screen borders
and unstable translucent UI. The synthetic generated inputs are NOT LSFG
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
