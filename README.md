# PM90 – Auto Roll, Build-ups That Land On The Drop

by PIANOMAN · Pianoman Productions · Est. 1991

An instrument: put it on a MIDI track, pick a style, type in your drop bar – it writes the snare roll / build-up and lands the kick and crash exactly on the drop.

- **14 styles:** Tech House, House, Speed Garage, UK Garage, Big Room, Hard Dance, Bassline, Trance, Hard House, Techno, Jungle / DnB, Breaks, Afro House, Deep / Minimal
- **5 parts:** Roll, Clap, Kick, Crash, Riser – mute / solo / lock / dice, level / tune / pan / drive / space
- **DROP AT BAR** or **MIDI NOTE** trigger; follows Ableton's position, so it lands even if you start mid-roll
- Start / end rate (1/2 to 1/64, triplets), steps or smooth, curve, velocity, swing, end fills, bar fills
- Pitch rise, filter sweep, noise riser, space, width; safety limiter at -1 dBFS
- 22 built-in roll sounds, your own samples, Drum Finder (Splice)
- Editable grid, presets, **DRAG AUDIO / DRAG MIDI** into Ableton

## Building
Pushing this folder to GitHub builds it automatically (`.github/workflows/build.yml`):
- **PM90-Windows**: VST3 (64-bit)
- **PM90-Mac**: VST3 + AU (Apple Silicon + Intel)

Local: `cmake -B build && cmake --build build --config Release` (JUCE 8 is downloaded automatically).
