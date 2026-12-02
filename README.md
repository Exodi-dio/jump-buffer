# Jump Buffer

Timing forgiveness for Geometry Dash. You still make every click — this just stops the game from
throwing an early click away.

Geometry Dash already buffers a jump for about one frame. Jump Buffer remembers a click for a
configurable window (180 ms by default) and applies it the instant it becomes valid:

- **Landings** — click slightly before you land and the jump fires on the frame you touch down.
- **Orbs / rings / pads** — click just before you reach the orb and it triggers on contact.

It is *not* an auto-player: nothing happens unless you press.

## Why it is safe for gameplay

The mod only re-arms GD's own `m_jumpBuffered` flag, and only at the moment the game would consume
it (`m_isOnGround && m_jumpBuffered`, or `m_stateRingJump && m_jumpBuffered`). It never leaves the
flag set while airborne in a flight mode, where it would mean "button held" and add thrust. Level
data, collision and triggers are never touched.

## Settings

| Key | Default | Meaning |
| --- | ------- | ------- |
| `enabled` | on | Master switch. |
| `buffer-ms` | 180 | How long an early click is remembered. |
| `buffer-orbs` | on | Also buffer orb / ring / pad clicks (experimental). |
| `show-hud` | on | Corner readout showing the window and a `USED` flash. |

At 90 Hz, 180 ms is about 16 frames; at 60 Hz about 11 frames. Lower it if jumps feel like they
trigger after you have given up on them.

## Honest note

This is a cheat in the completion sense — it makes hard timings easier. It is fine for personal
play, but uploads/completions made with it are not legitimate for leaderboards or level
verification. It is deliberately a separate mod from ZeroLag so the performance mod stays clean.

## Build

Requires the [Geode SDK](https://docs.geode-sdk.org/) (v6.1) and GD 2.2091.

CI builds Android arm32 + arm64 on every push and publishes a universal `.geode` to
[Releases](https://github.com/Exodi-dio/jump-buffer/releases) for every `v*` tag.

```bash
export GEODE_SDK=/path/to/geode-sdk
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
