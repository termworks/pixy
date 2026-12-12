# Sprites

Sprites are rendered by the C core from inline frames or installed `.pixypack`
archives under `$PIXY_DATA_DIR` (or `~/.local/share/pixy/packs`).

```lua
return pixy.sprite({
  pack = "pokemon",
  name = "regular/pikachu",
  cols = 24,
  rows = 12,
  transparent = true,
})
```

The external `pokemon.pixypack` archive contains `regular/<name>` and
`shiny/<name>` animated `PIXYSPR1` pixel sprites normalized to a uniform canvas.
Build and install it with `oslo make pokemon-pack`, and list its names with
`pixy names pokemon`. Pixy seeks directly to and inflates only the requested
member at runtime.

## Graphics backends

For `PIXYSPR1` pixel sprites in `--mode surface`:

- **Kitty graphics (`--graphics auto` / `--graphics kitty`)**: Pixy probes the
  terminal for Kitty graphics protocol support and, when available, transmits
  all animation frames (`a=T`, `a=f`, `a=a`) at a fixed uniform cell box
  (`cols × rows`, default `24×12`). The terminal loops the animation natively.
- **Half-block fallback (`--graphics blocks`)**: When Kitty graphics is
  unavailable (or forced off via `--graphics blocks` / `PIXY_GRAPHICS=blocks`),
  Pixy renders the current frame as 24-bit Unicode half-blocks (`▀`/`▄`) in the
  same uniform cell box and reports `next_frame_ms` for `pixy stream`.

Custom packs are built and checked with:

```sh
pixy pack build ./sprites --output custom.pixypack \
  --source project --license MIT --attribution author
pixy pack check custom.pixypack
pixy pack list custom.pixypack
```

`frames = {...}` creates an inline animated sprite. `interval_ms` and
`started_at_ms` determine the current frame and next deadline.

Plain frames are split into terminal lines. ANSI frames accept SGR styling and
reject unrelated control sequences. With `transparent = true`, runs of spaces
become cursor-forward operations in surface mode.
