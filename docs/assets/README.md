# External Pokémon sprite pack

`pokemon.pixypack` is built externally (not embedded in the `pixy` binary) using
`oslo make pokemon-pack` (`scripts/build-pokemon-pack.py`).

It packages regular and shiny animated `PIXYSPR1` pixel sprites normalized to a
uniform `64×64` canvas from:

- [PokeAPI/sprites](https://github.com/PokeAPI/sprites) (`versions/generation-v/black-white/animated`)
- [Smogon Sprite Project](https://www.smogon.com/)

Sprites are © Nintendo / Creatures Inc. / GAME FREAK Inc.
