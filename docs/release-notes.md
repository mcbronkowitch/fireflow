<!--
  Body of the CURRENT release. `.github/workflows/build-plugin.yml` feeds this
  file to the GitHub Release via softprops/action-gh-release's `body_path`, so
  whatever stands here when a `v*` tag is pushed becomes that release's text.

  It describes one release, not a changelog: rewrite it in the same commit that
  bumps `host/vcv/plugin.json`, before tagging. Past texts stay in git history.
  Everything below the comment is public.
-->

## FireFlow 2.24.1

**ZAP: rhythms that develop.** On a ZAP deck VARY now moves the rhythm instead
of the pitches. At the end of a pass one hit may move to a neighbouring step,
change its sound or become a roll.

- Centre holds the rhythm still. Right develops it on and on, faster the
  further you turn. Left wanders for three passes and is home again on the
  fourth.
- The kick on the one stays, and DENS keeps the number of hits.
- REC is HOLD on a ZAP deck: it keeps the rhythm that plays now and makes it
  home. "Back to the held rhythm" in the context menu returns there at the end
  of the pass. The held rhythm is not saved with the patch.

**ZAP: GLTCH plays figures.** Besides rolls it now plays the deck's last hits
back as cross-rhythms, bounces, runs and cascades, as quiet shadows between the
hits, and as repeats that climb or fall. From a quarter of the knob on, some of
them jump left and right.

**ROOT names the note you hear.** The knob's C used to sound an A. The names are
right now, and the knob runs from E at the left stop to D# at the right, rising
all the way. **Patches you saved need their ROOT set once more.**

**Tuning.** Right-click TUNE on a Synth, Wave, Body or Feed deck to put it on a
root of its key and hear that root for two seconds; right-click ROOT to pick a
note the same way. "Hold the root" keeps it sounding while you turn.

**Clear one modulation.** Right-click a knob and choose "Clear modulation": its
depth goes back to rest, the knob stays where it is.

This is a development alpha. Saved patches may break between releases.

## Install

Download the `.vcvplugin` for your platform, unpack it into Rack's user plugin
directory and restart Rack. Built against Rack SDK 2.6.6 for Windows x64, Apple
Silicon (mac-arm64) and Linux x64.
