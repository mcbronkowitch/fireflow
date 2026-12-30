<!--
  Body of the CURRENT release. `.github/workflows/build-plugin.yml` feeds this
  file to the GitHub Release via softprops/action-gh-release's `body_path`, so
  whatever stands here when a `v*` tag is pushed becomes that release's text.

  It describes one release, not a changelog: rewrite it in the same commit that
  bumps `host/vcv/plugin.json`, before tagging. Past texts stay in git history.
  Everything below the comment is public.
-->

## FireFlow 2.24.2

**An external clock lands on the beat.** Every pulse at CLOCK is now a whole
beat, and the steps start on it. Before, two things could leave FireFlow in
tempo but beside the beat until the next RESET:

- turning PACE, or loading a patch with another PACE, while it ran;
- turning STPS while a deck was still being pulled onto the clock.

After such a turn the deck now slides back onto the clock within a few pulses.
With PACE below x1 several pulses make one beat, as before. Which pulse is the
one is still up to RESET, and with COUPLE in its free half the decks follow no
clock at all.

This is a development alpha. Saved patches may break between releases.

## Install

Download the `.vcvplugin` for your platform, unpack it into Rack's user plugin
directory and restart Rack. Built against Rack SDK 2.6.6 for Windows x64, Apple
Silicon (mac-arm64) and Linux x64.
