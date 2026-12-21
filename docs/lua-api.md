# Lua API

Lua is Pixy's required configuration and extension interface. The `pixy` module
is registered by the executable and implemented in C.

## Configuration

```lua
local pixy = require("pixy")

pixy.zone("prompt.left", {
  pixy.segment("directory", function(ctx)
    return pixy.text(ctx.values.cwd or "?", {fg = 14})
  end, {priority = 1}),
})
```

`pixy.zone(name, segments)` registers a zone. Registering the same name again
replaces it.

`pixy.segment(name, callback, options)` constructs a segment. A callback receives
the render context and returns a string, number, node, or `nil`.

Configurations register zones and an optional palette, then return nothing.

Zone names may contain letters, numbers, `_`, `-`, and `.`. Segment names use
the same characters except `.`. `zone.segment` selects one segment while `zone`
renders all segments in order.

## Context

```lua
function(ctx)
  return ctx.values.label
end
```

The context contains:

- `ctx.width` and `ctx.height`
- `ctx.now_ms`
- `ctx.values`, populated by `--set` and request context
- `ctx.env`, populated by request context

Pixy does not assign application meaning to custom values.

## Nodes

The native constructors are:

- `text(value, style)`
- `row(children)` and `column(children)`
- `segments(children)`
- `regions({left = ..., center = ..., right = ...})`
- `surface(lines)`
- `pad(value, padding)`
- `style(value, style)`
- `truncate(value, width, marker)`
- `priority(value, number)`
- `when(condition, value)`
- `spacer(weight)`
- `transparent(width)`
- `region(value, options)`
- `spinner(options)`
- `animate(callback, interval_ms)`
- `sprite(options)`

Styles accept `fg`, `bg`, `bold`, `dim`, `italic`, `underline`, and `reverse`.
A color is an index from 0 through 255, one of the eight basic color names,
`"default"`, or an RGB triple such as `{244, 63, 94}`.

`spacer` absorbs remaining horizontal width. `segments` and configuration zones
remove higher-priority-numbered items first when width is insufficient.

`spacer({weight = 1, fill = "-", style = {fg = 8}})` draws its width as a
repeated pattern of one to eight one-cell glyphs (`"-"`, `"─╌"`, `"-="`)
instead of blanks, in `style`. ANSI line output writes each fill as an OSC 44102
stretch point instead wherever `$HEXE_STRETCH` is set, so a terminal that speaks
it keeps the line full width when it is resized. Nothing asks for this and no
field turns it on or off: the environment says whether the marks can be read.

## Animation

```lua
pixy.spinner({
  frames = {"⠋", "⠙", "⠹", "⠸"},
  interval_ms = 80,
  started_at_ms = ctx.values.started_at_ms,
})
```

Spinners and animated nodes return a relative `next_frame_ms`. Filmstrip and
stream callers use it to schedule the next distinct frame.

## Sprites

```lua
pixy.sprite({
  pack = "pokemon",
  name = "regular/pikachu",
  fallback_name = "regular/pikachu",
  cols = 24,
  rows = 12,
  graphics = "auto", -- "auto" | "kitty" | "blocks"
  format = "ansi",
  transparent = true,
})
```

`frames` may replace `pack` and `name` for inline animation. `PIXYSPR1` pixel
sprites in `.pixypack` archives emit native Kitty animations when supported in
surface mode, falling back to animated 24-bit half-blocks in the same `cols × rows`
cell box. Plain and SGR ANSI frames are parsed by C. Spaces can remain transparent
in surface output.

## Native render functions

`pixy.renderers` contains C callbacks usable directly as segment callbacks:

- `directory`
- `git`
- `status`
- `spinner`
- `pokemon`

The starter configuration uses these functions, keeping its Lua limited to
composition.

## Providers

`pixy.git.branch(ctx)` and `pixy.git.status(ctx)` are native providers.

`pixy.shell.directory(ctx)`, `status(ctx)`, and `character(ctx)` are also native.

`pixy.progress` provides `state`, `percent`, `bar`, `sweep`, and `segment`.

`pixy.system` provides native clock, identity, uptime, memory, battery, sudo,
parsing, and stable-choice helpers.

## Host

`pixy.host` exposes bounded native operations:

- `env(name)`
- `read(path)`
- `exec(argv, options)`
- `cell_width(text)`
- `asset(pack, name)`

`exec` accepts `cwd`, `env`, `timeout_ms`, and `ttl_ms`. It never invokes a
shell. Reads and module loading are restricted to trusted roots.

## Palette

A configuration may register a palette:

```lua
pixy.palette({slot = 2, [1] = "#cc241d", bg = "#282828"})
```

Keys are indexes 0-255 or `fg`, `bg`, and `cursor`. Slots 2-31 are claimable.

## Layer Chrome & UIKit Overrides

`pixy.zone(name, segments, { layer = { ... } })` attaches optional terminal
compositor chrome to a zone. Top-level `layer` keys (`panel_bg`, `panel_a`,
`backdrop_blur`, `border`, `radius`, `pad_x`, `pad_y`, `shadow`) are used on
`OSC 44200` fallback terminals without `OSC 44600` themes.

To override `OSC 44600` theme defaults on terminals that support `44600`, set
the opt-in `layer.uikit = { ... }` subtable (omitted keys inherit the terminal's
active Halo theme preset):

Supported `layer.uikit` keys:

- `role` — semantic UIKit role (`"prompt"`, `"bar"`, `"float"`, `"pill"`, `"modal"`, `"toast"`)
- `pad`, `pad_x`, `pad_y` — pixel padding around the layer's cell rect (`0..64`)
- `radius` (or `r`) — corner radius in pixels (`0..64`)
- `panel_bg`, `panel_a` — background `#RRGGBB` and opacity (`0..100`)
- `blur` (or `backdrop_blur`) — frosted backdrop blur radius (`0..48`)
- `border`, `border_w`, `border_a` — border `#RRGGBB`, width (`0..16`), and opacity (`0..100`)
- `shadow`, `shadow_a` — shadow blur (`0..64`) and opacity (`0..100`)
- `decor` — theme decoration bitmask override (`"none"`, `"brackets"`, `"rail"`, `"cluster"`, ...)

Optional `hexe` overlay zones (used automatically when defined; otherwise `hexe`
uses its built-in fallback):

- `hexe.float.card` — chrome-only `layer` overrides for floating pane frames (`ctx.values.title`, `focused`)
- `hexe.float.title` — runs + `layer` overrides for float title pills (`title`, `focused`, `chip_index`, `chip_count`)
- `hexe.notif` — runs + `layer` overrides for notifications (`message`, `realm`)
- `hexe.popup` — chrome-only `layer` overrides for popups/menus
