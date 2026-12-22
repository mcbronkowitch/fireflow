<!--
  Body of the CURRENT release. `.github/workflows/build-plugin.yml` feeds this
  file to the GitHub Release via softprops/action-gh-release's `body_path`, so
  whatever stands here when a `v*` tag is pushed becomes that release's text.

  It describes one release, not a changelog: rewrite it in the same commit that
  bumps `host/vcv/plugin.json`, before tagging. Past texts stay in git history.
  Everything below the comment is public.
-->

## FireFlow 2.24.0

**New engine: ZAP.** A deck can now be a rhythm machine made of clicks, blips
and a real low kick. Turn ENG to Zap (fifth position).

- Twelve sounds per bank in four families: kick, snare, hat, blip. The beat
  proposes the family, the phrase may swap it, and RANGE sets how often. The
  kick is always on the one; DENS turned down leaves almost only the kick.
- Eight banks on the BANK knob, each with its own character: reference, dust,
  rubber, chip, bell, laser, ratchet, wreck.
- RAND lets every hit stray a little from its stored sound.
- GLTCH (the LINK knob) cuts the deck into stutters, skips, reversed slices,
  tape stops and buzzes.
- SQSH (the LVL knob) is the level up to 60 % of its travel and a hard squash
  compressor above that.

**ENG has a new order:** Synth, Wave, Body, Feed, Zap, BBD, Sampler. Saved
patches may open with a different engine.

**Timing.**

- RATE plays one step per beat at noon. Slower and faster rates sit left and
  right of it.
- PACE moves in powers of two, from x1/32 to x4, so the echo stays on the notes'
  grid.
- TIDE reaches x1/8 at the left stop.

**Sampler.** A new menu option, "REC snaps to bar", starts and stops a recording
on the bar line. While a deck records the other deck, its monitor plays only the
audio input, so the other deck is no longer heard twice.

**FireflowHW.** MOD1 to MOD4 of each deck are CV inputs for FILT, TIMB, DEC and
LVL; 5 V is the knob's whole travel.

**Also.** "Clear MOD layer" in the context menu resets all modulation depths.
With PULL up, a long note glides to a new chord instead of jumping. Several
engines need less CPU.

This is a development alpha. Saved patches may break between releases.

## Install

Download the `.vcvplugin` for your platform, unpack it into Rack's user plugin
directory and restart Rack. Built against Rack SDK 2.6.6 for Windows x64, Apple
Silicon (mac-arm64) and Linux x64.
