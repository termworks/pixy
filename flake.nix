{
  description = "pixy: a Lua terminal painter in C";

  nixConfig = {
    extra-substituters = [ "https://cache.bresilla.com/bresilla" ];
    extra-trusted-public-keys = [ "bresilla:zsecaZYIrjCJQS4AuGPmEVU5PRkiMmB/Mds3KaCzTvE=" ];
  };

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs?rev=4c1018dae018162ec878d42fec712642d214fdfa";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs =
    { self, nixpkgs, flake-utils, ... }:
    flake-utils.lib.eachSystem [ "x86_64-linux" "aarch64-linux" ] (
      system:
      let
        pkgs = import nixpkgs { inherit system; };

        # A single-word compiler that links musl statically. xmake wants one
        # program, not "zig cc", and nixpkgs' glibc ships no static libraries,
        # so `-static` against it cannot link at all.
        muslcc = pkgs.writeShellScriptBin "pixy-musl-cc" ''
          exec ${pkgs.zig}/bin/zig cc -target ${
            if pkgs.stdenv.hostPlatform.isAarch64 then "aarch64" else "x86_64"
          }-linux-musl "$@"
        '';
        version = builtins.head (
          builtins.match ".*local PROJECT_VERSION = \"([0-9.]+)\".*" (builtins.readFile ./xmake.lua)
        );

        pokemonSpritesSrc = pkgs.fetchgit {
          url = "https://github.com/PokeAPI/sprites.git";
          rev = "d7b009d97244ac1454f6ef44ed808ad5b9f8edab";
          sparseCheckout = [ "sprites/pokemon/versions/generation-v/black-white/animated" ];
          hash = "sha256-UYj7RtvC0deDgHBo9CDi9XECtAxwoGW9qGDvWbpvbbI=";
        };

        pixyPkg = pkgs.stdenv.mkDerivation (finalAttrs: {
          pname = "pixy";
          inherit version;
          src = pkgs.lib.cleanSource ./.;
          nativeBuildInputs = [ pkgs.xmake ];
          buildPhase = ''
            export XDG_CACHE_HOME="$TMPDIR/xmake-cache"
            export XMAKE_ROOT=y
            # The source copy can carry a build directory from the working tree,
            # and the toolchain paths cached in it are this machine's, not the
            # sandbox's.
            rm -rf build .xmake
            # Absolute paths, not bare names: a bare `gcc` is resolved off PATH,
            # and picking up the host toolchain is how a build ends up linking
            # against a compiler that is not the one this derivation pins.
            export CC="${pkgs.stdenv.cc}/bin/cc"
            export CXX="${pkgs.stdenv.cc}/bin/c++"
            export AR="${pkgs.stdenv.cc.bintools.bintools}/bin/ar"
            xmake release-build
          '';
          installPhase = ''
            install -Dm755 build/pixy "$out/bin/pixy"
            mkdir -p "$out/share/pixy"
            cp -r config examples "$out/share/pixy/"
          '';

          doInstallCheck = true;
          installCheckPhase = ''
            runHook preInstallCheck
            test "$($out/bin/pixy --version)" = 'pixy ${finalAttrs.version}'
            $out/bin/pixy check --config "$out/share/pixy/config/init.lua"
            $out/bin/pixy render prompt.left.directory --config "$out/share/pixy/config/init.lua" \
              --target plain --set cwd=/tmp > "$TMPDIR/pixy-render"
            test -s "$TMPDIR/pixy-render"
            runHook postInstallCheck
          '';

          meta = {
            description = "Lua-configured terminal renderer";
            homepage = "https://github.com/termworks/pixy";
            license = pkgs.lib.licenses.mit;
            mainProgram = "pixy";
            platforms = pkgs.lib.platforms.linux;
          };
        });

        pokemonPackPkg = pkgs.stdenv.mkDerivation {
          pname = "pixy-pokemon-pack";
          inherit version;
          dontUnpack = true;
          nativeBuildInputs = [
            pixyPkg
            (pkgs.python3.withPackages (ps: [ ps.pillow ]))
          ];
          buildPhase = ''
            python3 ${./scripts/build-pokemon-pack.py} \
              --pixy ${pixyPkg}/bin/pixy \
              --sprites-dir ${pokemonSpritesSrc}/sprites/pokemon/versions/generation-v/black-white/animated \
              --species-file ${./scripts/pokemon-species.json} \
              --output "$TMPDIR/pokemon.pixypack"
          '';
          installPhase = ''
            install -Dm644 "$TMPDIR/pokemon.pixypack" "$out/share/pixy/packs/pokemon.pixypack"
          '';

          doInstallCheck = true;
          installCheckPhase = ''
            runHook preInstallCheck
            ${pixyPkg}/bin/pixy pack check "$out/share/pixy/packs/pokemon.pixypack"
            count=$(HOME="$TMPDIR" XDG_DATA_HOME="$TMPDIR/empty" XDG_DATA_DIRS="$out/share" \
              ${pixyPkg}/bin/pixy names pokemon | wc -l)
            test "$count" -eq 1024
            runHook postInstallCheck
          '';

          meta = {
            description = "Animated uniform-size Pokemon sprite pack for Pixy";
            homepage = "https://github.com/termworks/pixy";
            license = pkgs.lib.licenses.bsd3;
            platforms = pkgs.lib.platforms.linux;
          };
        };

        pixyFullPkg = pkgs.symlinkJoin {
          name = "pixy-full-${version}";
          paths = [
            pixyPkg
            pokemonPackPkg
          ];
          nativeBuildInputs = [ pkgs.makeWrapper ];
          postBuild = ''
            rm "$out/bin/pixy"
            makeWrapper ${pixyPkg}/bin/pixy "$out/bin/pixy" \
              --suffix XDG_DATA_DIRS : "$out/share"
          '';
          meta = pixyPkg.meta;
        };
      in
      {
        devShells.default = pkgs.mkShell {
          # zig is here for `zig cc`, which cross-compiles to musl and carries
          # its own libc, so a static build needs nothing else installed.
          packages = [
            muslcc
            pkgs.xmake
            pkgs.zig
            pkgs.clang
            pkgs.clang-tools
            pkgs.gnumake
            pkgs.pkg-config
            pkgs.git-cliff
            pkgs.valgrind
            pkgs.gdb
            pkgs.hyperfine
            pkgs.starship
          ];

          shellHook = ''
            export PIXY_MUSL_CC=${muslcc}/bin/pixy-musl-cc
            export PIXY_BENCH_HYPERFINE=${pkgs.hyperfine}/bin/hyperfine
            export PIXY_BENCH_STARSHIP=${pkgs.starship}/bin/starship
            # A binary built here links this glibc, whose compiled-in TZDIR
            # holds no zoneinfo, so every zone would resolve to UTC. The static
            # musl builds that ship look in the standard paths and are fine.
            export TZDIR=''${TZDIR:-/usr/share/zoneinfo}
            echo "pixy: xmake $(xmake --version | head -n 1), zig $(zig version)"
          '';
        };

        packages.default = pixyPkg;
        packages.pixy = pixyPkg;
        packages.pokemon-pack = pokemonPackPkg;
        packages.pixy-full = pixyFullPkg;

        apps.default = { type = "app"; program = "${pixyPkg}/bin/pixy"; };
        apps.pixy = { type = "app"; program = "${pixyPkg}/bin/pixy"; };
        apps.pixy-full = { type = "app"; program = "${pixyFullPkg}/bin/pixy"; };

        checks.pixy = pixyPkg;
        checks.pokemon-pack = pokemonPackPkg;
        checks.pixy-full = pixyFullPkg;
      }
    );
}
