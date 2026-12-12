# Pixy

Pixy is a terminal renderer implemented in C and configured through Lua.

Lua is the only configuration interface. A configuration declares zones,
segments, styles, layout, animation, and sprites through `require("pixy")`.
The module itself, every node constructor, the layout engine, encoders,
providers, animation, sprite handling, and asset loading are native C.

## Build

The repository uses Xmake. Its development recipes live in `.make.lua`:

```sh
oslo make build
oslo make test
oslo make verify
oslo make release-musl
```

Xmake may also be called directly:

```sh
xmake pixy-build
xmake pixy-test
xmake release-musl
```

The release build is a static Linux executable. `oslo make package-check`
checks the binary and the example sprite pack.

### Nix binary cache

Each package and architecture uses one stable pin, such as
`pixy-x86_64-linux`, with `--keep-revisions 5`. The five newest pin revisions
are protected from cache cleanup; each binary retains its actual package version.
Older revisions become eligible for garbage collection and may need rebuilding.

Tagged releases are cached for `x86_64-linux` and `aarch64-linux`:

```sh
nix build --accept-flake-config github:termworks/pixy/v0.3.2
nix run --accept-flake-config github:termworks/pixy/v0.3.2 -- --version
```

The cache is `https://cache.bresilla.com/bresilla`, with public signing key
`bresilla:zsecaZYIrjCJQS4AuGPmEVU5PRkiMmB/Mds3KaCzTvE=`.
Only pushed `v*` tags publish to it; branch revisions may need compilation.
Use `oslo make nix-build` and `oslo make nix-check` for local package checks.
The Nix flake exports three packages:

- `pixy` (`default`) — the lean binary plus starter configuration and examples under `share/pixy`
- `pokemon-pack` — the external animated `pokemon.pixypack` under `share/pixy/packs` (discovered automatically via `XDG_DATA_DIRS` when installed alongside `pixy`)
- `pixy-full` — `pixy` wrapped with `pokemon-pack` included

From another flake, set `inputs.pixy.url = "github:termworks/pixy/v0.4.16"` and
add `pixy.packages.${system}.default` (plus `pixy.packages.${system}.pokemon-pack`,
or `pixy.packages.${system}.pixy-full` for both together). Enable the cache on the
consuming machine by adding `extra-substituters` and `extra-trusted-public-keys`
with the values above to `/etc/nix/nix.conf`; input flakes do not apply their
`nixConfig` automatically.

## Configuration

Pixy loads Lua from the first available source:

1. `--config PATH`
2. `PIXY_CONFIG`
3. `$XDG_CONFIG_HOME/pixy/init.lua`
4. `$HOME/.config/pixy/init.lua`

There is no internal fallback configuration. Install the small starter config
with:

```sh
oslo make configs
```

The source installed by that recipe is [`config/init.lua`](config/init.lua).

```lua
local pixy = require("pixy")

pixy.zone("prompt.left", {
  pixy.segment("directory", pixy.renderers.directory),
  pixy.segment("git", pixy.renderers.git),
  pixy.segment("status", pixy.renderers.status),
})
```

Lua decides what to compose. The three render functions above are C functions
exposed through the API. User callbacks may also construct arbitrary node trees.

## Commands

```text
pixy render <zone[.segment][,...]> [options]
pixy stream <zone[.segment][,...]> [options]
pixy list [--config PATH]
pixy check [--config PATH]
pixy serve --stdio [--config PATH]
pixy init bash|zsh|fish
pixy names [pack]
pixy pack build|check|list
pixy palette set|use|end|reset|ask
```

Rendering supports plain text, ANSI, Bash prompt escaping, Zsh prompt escaping,
styled runs as JSON, and multi-line terminal surfaces.

## Assets

Sprite packs are installed externally as `.pixypack` archives under
`$PIXY_DATA_DIR` (or `~/.local/share/pixy/packs`). Pixy reads only the requested item
from the sorted pack index at runtime.

Build and install the animated Pokémon pack (`1,024` regular + `1,024` shiny
uniform `64×64` animated pixel sprites from PokeAPI Gen 5 animated sprites):

```sh
oslo make pokemon-pack
pixy names pokemon
pixy render pokemon --mode surface --set pokemon_name=pikachu
pixy render pokemon --mode surface --set pokemon_name=pikachu --set sprite_shiny=true
pixy stream pokemon --mode surface --graphics blocks --duration 5000
```

When the terminal supports the Kitty graphics protocol, Pixy emits a native
looping Kitty animation at a uniform cell box (default `24×12`, override with
`--set sprite_cols=N --set sprite_rows=N`). Otherwise it falls back
automatically to animated 24-bit Unicode half-blocks (`--graphics auto|kitty|blocks`).

The installed pack format is also available for custom sprites:

```sh
pixy pack build ./sprites --output custom.pixypack \
  --source project --license MIT --attribution author
pixy pack check custom.pixypack
```

## Documentation

- [`docs/architecture.md`](docs/architecture.md) — C core and Lua boundary
- [`docs/lua-api.md`](docs/lua-api.md) — configuration API
- [`docs/cli.md`](docs/cli.md) — command and output protocol
- [`docs/shell.md`](docs/shell.md) — Bash, Zsh, and Fish integration
- [`docs/sprites.md`](docs/sprites.md) — installed sprite packs and Kitty graphics
- [`docs/performance.md`](docs/performance.md) — limits and benchmarks

## License

Pixy is distributed under the [MIT License](LICENSE). Vendored dependency and
asset notices are recorded in [`vendor/THIRD_PARTY.md`](vendor/THIRD_PARTY.md)
and [`docs/assets/README.md`](docs/assets/README.md).
