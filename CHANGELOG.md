# Changelog

## [0.4.25] - 2026-12-22

### <!-- 0 -->⛰️  Features

- Add NO_OSC44XXX env var

## [0.4.24] - 2026-12-21

### <!-- 0 -->⛰️  Features

- Emit clickable regions in layer-meta

### <!-- 3 -->📚 Documentation

- Clarify layer.uikit opt-in table
- Document layer overrides & zones

## [0.4.23] - 2026-12-19

### <!-- 1 -->🐛 Bug Fixes

- Default layers off without layer-meta

## [0.4.22] - 2026-12-18

### <!-- 0 -->⛰️  Features

- Expose ctx.layers boolean to Lua

## [0.4.21] - 2026-12-18

### <!-- 0 -->⛰️  Features

- Align 44xxx layers and pills protocol

## [0.4.20] - 2026-12-12

### <!-- 0 -->⛰️  Features

- Move custom OSCs to 44xxx blocks

## [0.4.19] - 2026-12-12

### <!-- 0 -->⛰️  Features

- Single-frame filmstrips and position

## [0.4.18] - 2026-12-12

### <!-- 2 -->🚜 Refactor

- Rename pokemon pack to pixy-pokemon

## [0.4.17] - 2026-12-12

### <!-- 0 -->⛰️  Features

- External packs and kitty animation

## [0.4.16] - 2026-12-10

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Migrate .muros.lua to .cast.lua

## [0.4.15] - 2026-12-09

### <!-- 0 -->⛰️  Features

- Add cmatrix float and more trek fx

## [0.4.14] - 2026-12-09

### <!-- 0 -->⛰️  Features

- Add trek explorer spark suite

## [0.4.13] - 2026-12-07

### <!-- 0 -->⛰️  Features

- Replace border rings with spinners

## [0.4.12] - 2026-12-06

### <!-- 0 -->⛰️  Features

- Add clear trail and oslo round 2

## [0.4.11] - 2026-12-06

### <!-- 0 -->⛰️  Features

- Add color1 focus-wake prompt spark

## [0.4.10] - 2026-12-06

### <!-- 0 -->⛰️  Features

- Flashier float and tab sparkle fx

## [0.4.9] - 2026-12-06

### <!-- 0 -->⛰️  Features

- Live lule palette and hexe UI fx

## [0.4.8] - 2026-12-06

### <!-- 0 -->⛰️  Features

- Add border modes, presets, and fx

## [0.4.7] - 2026-12-06

### <!-- 1 -->🐛 Bug Fixes

- Remove floating badges pills and bars

## [0.4.6] - 2026-12-06

### <!-- 1 -->🐛 Bug Fixes

- Remove top-row borders over prompt

## [0.4.5] - 2026-12-06

### <!-- 0 -->⛰️  Features

- Add 29 mux pane and shell effects

## [0.4.4] - 2026-12-05

### <!-- 0 -->⛰️  Features

- Add semantic command and env HUD

## [0.4.3] - 2026-12-05

### <!-- 1 -->🐛 Bug Fixes

- Limit effects to one row band

## [0.4.2] - 2026-12-05

### <!-- 0 -->⛰️  Features

- Mirror all effects symmetrically

## [0.4.1] - 2026-12-05

### <!-- 0 -->⛰️  Features

- Add 26 sparks, knobs, and Lua spark API

## [0.4.0] - 2026-12-05

### <!-- 0 -->⛰️  Features

- Add spark overlay engine with 37 effects

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Publish to cache.bresilla.com
- Retain five package revisions
- Retain only latest binaries

## [0.3.2] - 2026-10-04

### <!-- 1 -->🐛 Bug Fixes

- Free allocations after Lua errors

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Cache pixy tagged releases

## [0.3.1] - 2026-09-21

### <!-- 0 -->⛰️  Features

- Better lua conf

## [0.3.0] - 2026-09-02

### <!-- 0 -->⛰️  Features

- A view for hexe's keycast plugin
- Filmstrips, a cycle per request

### <!-- 1 -->🐛 Bug Fixes

- Rows end CRLF, not a bare LF
- Sweep cadence is a delay

### <!-- 2 -->🚜 Refactor

- Move pixy runtime to C
- [**breaking**] Drop the socket, stdio only

## [0.2.2] - 2026-08-28

### <!-- 0 -->⛰️  Features

- --stdio, and a cadence that is a delay

### <!-- 1 -->🐛 Bug Fixes

- Dim the padding with the title
- Correct transcript row and improve clock fallback
- Hold a run's label for the whole run

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Install the config with the binary

## [0.2.1] - 2026-08-25

### <!-- 7 -->⚙️ Miscellaneous Tasks

- A configs recipe for the config tree

## [0.2.0] - 2026-08-22

### <!-- 0 -->⛰️  Features

- Simplify direnv config and add install alias

### <!-- 1 -->🐛 Bug Fixes

- Build the static binary in the pinned shell
- Stage the static binary and rename it into place
- Bound a render by processor time, not wall time

### <!-- 2 -->🚜 Refactor

- Register zones by name and return nothing

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Cleanup
- Replace the Makefile with .make.lua recipes
- Cleanup

### Build

- Report the binary, and quiet the cache's line markers

## [0.1.7] - 2026-08-21

### <!-- 0 -->⛰️  Features

- Read the have reply on ask --wait
- Colour namespaces over OSC 1330

### <!-- 1 -->🐛 Bug Fixes

- Render frames with monochrome fonts only
- Read the time in process, not from date
- Carry declared colours with the claim
- Terminate bash prompt sequences with BEL
- Refuse a slot instead of half-applying it
- Size the frame cell to the font's own box

### <!-- 4 -->⚡ Performance

- Precompile modules and cache compiled configs

### <!-- 6 -->🧪 Testing

- Stop asserting the environment's timezones and terminal

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Add the clang-format the code was written in

### Build

- Keep the sanitized binary out of build/pixy
- Silence the noise and guard truncated paths
- Move to xmake, with make as a pass-through

## [0.1.6] - 2026-08-20

### <!-- 1 -->🐛 Bug Fixes

- Let cached providers expire on time

## [0.1.5] - 2026-08-20

## [0.1.5] - 2026-08-20

### <!-- 1 -->🐛 Bug Fixes

- Accept the joined --flag=value spelling

### <!-- 2 -->🚜 Refactor

- [**breaking**] Rewrite the host in C, keeping every config working

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Keep sprite art under docs
- Tidy the tree and keep the version in one line
- Link release binaries statically

## [0.1.4] - 2026-08-20

## [0.1.4] - 2026-08-20

### <!-- 0 -->⛰️  Features

- Draw host progress in the status bar
- Names, progress segments and a real cli

## [0.1.3] - 2026-08-20

### <!-- 3 -->📚 Documentation

- Add a preset gallery with uniform frames

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Widen bench budgets for shared runners
- Drop macos and pin HOME in compat fixtures

## [0.1.2] - 2026-08-20

### <!-- 0 -->⛰️  Features

- Add `pixy serve` command and `spacer` node
- Lua-powered terminal painter

### <!-- 1 -->🐛 Bug Fixes

- Stop keying the exec cache on ambient env
- Follow host active tab and pane
- Keep padding inside each badge
- Init

### <!-- 3 -->📚 Documentation

- Drop the fake terminal chrome from readme frames
- Show each readme claim with a rendered example
- Lead the readme with an animated demo
- Illustrate the readme with generated frames

### <!-- 7 -->⚙️ Miscellaneous Tasks

- Build macos releases with gnu make
- Release static musl linux artifacts

