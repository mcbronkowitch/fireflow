<!--
  Body of the CURRENT release. `.github/workflows/build-plugin.yml` feeds this
  file to the GitHub Release via softprops/action-gh-release's `body_path`, so
  whatever stands here when a `v*` tag is pushed becomes that release's text.

  It describes one release, not a changelog: rewrite it in the same commit that
  bumps `host/vcv/plugin.json`, before tagging. Past texts stay in git history.
  Everything below the comment is public.
-->

## FireFlow 2.24.3

**Chords stay in the scale.** With COLOR adding notes and VARY moving the
melody, some chord notes landed outside the scale and progressions sounded out
of tune. On Synth, Wave and Feed decks every note of a chord now belongs to the
scale and to the note the chord stands on:

- in STEP, when the melody goes low (TUNE to the left);
- in FLOW with SMOOTH up, where a chord kept its old shape while its root moved
  on to the next note;
- in STEP with PULL up, or while you turn ROOT or SCALE, where a note could be
  struck halfway between two pitches. This one also hit single notes.

**PULL bends a chord note by note.** When the other deck changes its chord under
a held FLOW chord, each note now glides to its own new pitch.

With different ROOTs on the two decks, PULL still brings in notes from outside a
deck's own scale. That is what it is for.

This is a development alpha. Saved patches may break between releases.

## Install

Download the `.vcvplugin` for your platform, unpack it into Rack's user plugin
directory and restart Rack. Built against Rack SDK 2.6.6 for Windows x64, Apple
Silicon (mac-arm64) and Linux x64.
