#!/usr/bin/env bash
set -uo pipefail

pixy=${PIXY:-build/pixy}
# Stretching is on by default and detected from the environment, so a run inside
# a hexe pane would otherwise answer differently from one outside it. Tests that
# want it say so.
unset HEXE_STRETCH TERM_EXT_OSC NO_OSC44XXX
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
pass=0
fail=0

ok() { pass=$((pass + 1)); }
bad() { printf 'FAIL %s\n  expected: %s\n  actual:   %s\n' "$1" "$2" "$3"; fail=$((fail + 1)); }
equals() { if [ "$2" = "$3" ]; then ok; else bad "$1" "$2" "$3"; fi; }
exits() {
  local label=$1 expected=$2
  shift 2
  "$pixy" "$@" >/dev/null 2>&1
  equals "$label" "$expected" "$?"
}

cat >"$tmp/init.lua" <<'LUA'
local p = require("pixy")
local progress = p.progress
local system = p.system

p.zone("line", {
  p.segment("left", function(ctx)
    return p.text(" " .. tostring(ctx.values.name or "pixy") .. " ", {fg = 15, bg = 24, bold = true})
  end, {priority = 1}),
  p.segment("status", function(ctx)
    return p.when((ctx.values.status or 0) ~= 0,
      p.text(" " .. tostring(ctx.values.status) .. " ", {fg = "white", bg = "red"}))
  end, {priority = 5}),
})

p.zone("layout", {
  p.segment("content", function()
    return p.row({p.text("left"), p.spacer(), p.style("right", {fg = {1, 2, 3}})})
  end),
})

p.zone("fill", {
  p.segment("content", function()
    return p.row({p.text("L"), p.spacer({fill = "-="}), p.text("R")})
  end),
})

p.zone("widefill", {
  p.segment("content", function()
    return p.row({p.text("L"), p.spacer({fill = "漢"}), p.text("R")})
  end),
})

p.zone("animation", {
  p.segment("spinner", function(ctx)
    return p.spinner({frames = {"a", "b", "c"}, interval_ms = 50,
      started_at_ms = ctx.values.started_at_ms})
  end),
})

p.zone("surface", {
  p.segment("sprite", function()
    return p.sprite({frames = {" x \nyy "}, transparent = true})
  end),
})

p.zone("host", {
  p.segment("exec", function()
    local result = p.host.exec({"printf", "native"}, {timeout_ms = 100})
    return result.stdout
  end),
})

p.zone("builtin", {
  p.segment("directory", p.renderers.directory),
  p.segment("git", p.renderers.git),
  p.segment("status", p.renderers.status),
  p.segment("spinner", p.renderers.spinner),
})

p.zone("pokemon", {
  p.segment("sprite", p.renderers.pokemon),
})

p.zone("pokemon_topright", {
  p.segment("sprite", function()
    return p.sprite({
      pack = "pokemon",
      name = "regular/pikachu",
      position = "topright",
      graphics = "kitty",
    })
  end),
})

p.zone("progress", {
  p.segment("bar", function(ctx) return progress.segment({width = 5}, ctx) end),
})

p.zone("system", {
  p.segment("uptime", function(ctx) return tostring(math.floor(system.uptime(ctx))) end),
})

p.zone("providers", {
  p.segment("providers", function(ctx)
    local battery = system.battery(ctx)
    return tostring(system.sudo(ctx)) .. ":" .. tostring(battery.percent)
      .. ":" .. tostring(battery.status) .. ":" .. system.clock(ctx, "!%S")
  end),
})

p.palette({slot = 2, [1] = "#cc241d", bg = "#282828"})
LUA

export PIXY_CACHE_DIR="$tmp/cache"
config=(--config "$tmp/init.lua")

equals "check" 0 "$("$pixy" check "${config[@]}" >/dev/null; echo $?)"
equals "line plain" " pixy " "$("$pixy" render line "${config[@]}" --target plain)"
equals "context" " nova  7 " \
  "$("$pixy" render line "${config[@]}" --target plain --set name=nova --set status=7)"
equals "segment" " 7 " \
  "$("$pixy" render line.status "${config[@]}" --target plain --set status=7)"
equals "width pruning" " nova " \
  "$("$pixy" render line "${config[@]}" --target plain --width 6 --set name=nova --set status=7)"
equals "spacer" "left           right" \
  "$("$pixy" render layout "${config[@]}" --target plain --width 20)"
equals "spacer fill" "L-=-=-=-=R" \
  "$("$pixy" render fill "${config[@]}" --target plain --width 10)"
equals "spacer fill ansi" "L-=-=-=-=R" \
  "$("$pixy" render fill "${config[@]}" --target ansi --width 10)"
# Nothing is asked for: the pane answers. $HEXE_STRETCH is set by a frontend
# that draws OSC 44102, and by nothing else.
stretched=$'\e]44102;begin\e\\L\e]44102;fill;-=\e\\R\e]44102;end\e\\'
equals "stretch under hexe" "$stretched" \
  "$(HEXE_STRETCH=44102 "$pixy" render fill "${config[@]}" --target ansi --width 10)"
equals "stretch under term_ext_osc" "$stretched" \
  "$(TERM_EXT_OSC=44000:1,44102:1,44500:1 "$pixy" render fill "${config[@]}" --target ansi --width 10)"
equals "stretch without hexe or term_ext_osc" "L-=-=-=-=R" \
  "$(env -u HEXE_STRETCH -u TERM_EXT_OSC "$pixy" render fill "${config[@]}" --target ansi --width 10)"
equals "stretch stays off the plain target" "L-=-=-=-=R" \
  "$(HEXE_STRETCH=44102 "$pixy" render fill "${config[@]}" --target plain --width 10)"
exits "no stretch flag to reject" 2 render fill "${config[@]}" --stretch always
exits "wide spacer fill" 4 render widefill "${config[@]}" --target plain
equals "spinner frame zero" a \
  "$("$pixy" render animation "${config[@]}" --target plain --now-ms 0)"
equals "spinner frame one" b \
  "$("$pixy" render animation "${config[@]}" --target plain --now-ms 50)"
equals "host exec" native "$("$pixy" render host "${config[@]}" --target plain)"
equals "builtin renderers" " /tmp  main  7 ⠋" \
  "$("$pixy" render builtin "${config[@]}" --target plain --set cwd=/tmp --set git_branch=main --set status=7 --now-ms 0)"
equals "native progress" "██▓░░ 50%" \
  "$("$pixy" render progress "${config[@]}" --target plain --set progress_state=in_progress --set progress_pct=50)"
case $("$pixy" render system "${config[@]}" --target plain) in
  ''|*[!0-9]*) bad "native system provider" "uptime seconds" "invalid" ;;
  *) ok ;;
esac

printf '73\n' >"$tmp/capacity"
printf 'Charging\n' >"$tmp/status"
equals "native providers" "true:73:Charging:00" \
  "$("$pixy" render providers "${config[@]}" --target plain --now-ms 50 \
     --context-json "{\"values\":{\"sudo\":true,\"battery_capacity_path\":\"$tmp/capacity\",\"battery_status_path\":\"$tmp/status\"}}")"

ansi=$("$pixy" render line.left "${config[@]}" --target ansi)
case $ansi in *$'\e[38;5;15;48;5;24;1m'*) ok ;; *) bad "ANSI style" "styled" "$(printf %q "$ansi")" ;; esac
bash_prompt=$("$pixy" render line.left "${config[@]}" --target bash)
case $bash_prompt in *'\['*) ok ;; *) bad "bash escape" "wrapped" "$bash_prompt" ;; esac
zsh_prompt=$("$pixy" render line.left "${config[@]}" --target zsh)
case $zsh_prompt in *'%{'*) ok ;; *) bad "zsh escape" "wrapped" "$zsh_prompt" ;; esac

run=$("$pixy" render line.left "${config[@]}" --mode run)
case $run in *'"style":"fg:15 bg:24 bold"'*) ok ;; *) bad "run style" "style descriptor" "$run" ;; esac
surface=$("$pixy" render surface "${config[@]}" --mode surface --width 5 --height 2)
case $surface in *$'\e[1C'*$'\r\n'*) ok ;; *) bad "surface" "two rows with transparency" "$surface" ;; esac

names=$("$pixy" list "${config[@]}")
case $names in *line.left*pokemon.sprite*) ok ;; *) bad "inventory" "zone and segment names" "$names" ;; esac

palette=$("$pixy" palette set "${config[@]}")
case $palette in *'cc241d'*'282828'*) ok ;; *) bad "config palette" "configured colours" "$(printf %q "$palette")" ;; esac

"$pixy" init bash >"$tmp/bash"
"$pixy" init zsh >"$tmp/zsh"
"$pixy" init fish >"$tmp/fish"
grep -q -- '--target bash' "$tmp/bash" && ok || bad "bash init" "bash target" "missing"
grep -q -- '--target zsh' "$tmp/zsh" && ok || bad "zsh init" "zsh target" "missing"
grep -q -- '--target ansi' "$tmp/fish" && ok || bad "fish init" "ansi target" "missing"
exits "unsupported shell" 2 init unknown

mkdir -p "$tmp/poke_src/regular" "$tmp/poke_src/shiny" "$tmp/data"
# Minimal 2x2 2-frame PIXYSPR1 pixel sprites (frame 0 red/blue, frame 1 green/yellow).
printf 'PIXYSPR1\x00\x02\x00\x02\x00\x02\x00\x04\xff\x00\x00\x00\x00\xff\x00\xff\x00\xff\xff\x00\x00\x64\x00\x64\x01\x00\x00\x02\x03\x00\x00\x04' >"$tmp/poke_src/regular/pikachu"
printf 'PIXYSPR1\x00\x02\x00\x02\x00\x02\x00\x04\xff\xff\x00\x00\xff\xff\xff\x00\xff\xff\x80\x00\x00\x64\x00\x64\x01\x00\x00\x02\x03\x00\x00\x04' >"$tmp/poke_src/shiny/pikachu"
"$pixy" pack build "$tmp/poke_src" --output "$tmp/data/pokemon.pixypack" \
  --source tests --license MIT --attribution Pixy
"$pixy" pack check "$tmp/data/pokemon.pixypack" >/dev/null && ok || bad "pixel pack check" 0 "$?"
equals "installed pack names" "pikachu" "$(PIXY_DATA_DIR="$tmp/data" "$pixy" names pokemon)"
PIXY_DATA_DIR="$tmp/data" "$pixy" pack list | grep -q $'^pokemon\t2\ttests$' && ok || bad "pack list" "pokemon 2" "missing"

PIXY_DATA_DIR="$tmp/data" "$pixy" render pokemon "${config[@]}" --mode surface \
  --graphics blocks --width 80 --height 40 --now-ms 0 >"$tmp/poke0"
PIXY_DATA_DIR="$tmp/data" "$pixy" render pokemon "${config[@]}" --mode surface \
  --graphics blocks --width 80 --height 40 --now-ms 100 >"$tmp/poke1"
grep -Fq $'\e[38;2;255;0;0m' "$tmp/poke0" && ok || bad "pixel sprite blocks frame 0" "red block" "missing"
grep -Fq $'\e[38;2;0;255;0m' "$tmp/poke1" && ok || bad "pixel sprite blocks frame 1" "green block" "missing"
equals "pixel sprite uniform rows" 12 "$(awk 'END{print NR}' "$tmp/poke0")"
PIXY_DATA_DIR="$tmp/data" "$pixy" render pokemon "${config[@]}" --mode surface \
  --graphics blocks --set sprite_cols=2 --set sprite_rows=1 --width 80 --height 40 --now-ms 0 >"$tmp/poke_hb"
grep -Fq $'\e[38;2;255;0;0m▀' "$tmp/poke_hb" && ok || bad "pixel sprite half-block" "red upper half-block" "missing"

PIXY_DATA_DIR="$tmp/data" "$pixy" render pokemon "${config[@]}" --mode surface \
  --graphics kitty --width 80 --height 40 >"$tmp/poke_kitty"
grep -Fq $'\e_Ga=T,f=32,o=z,s=2,v=2,c=24,r=12,' "$tmp/poke_kitty" && ok || bad "kitty transmit" "a=T c=24,r=12" "missing"
grep -Fq $'\e_Ga=f,' "$tmp/poke_kitty" && ok || bad "kitty anim frame" "a=f" "missing"
grep -Fq ',s=3,v=1,q=2;' "$tmp/poke_kitty" && ok || bad "kitty anim loop" "a=a s=3,v=1" "missing"

PIXY_DATA_DIR="$tmp/data" "$pixy" render pokemon "${config[@]}" --mode surface \
  --graphics kitty --set sprite_cols=16 --set sprite_rows=8 --width 80 --height 40 >"$tmp/poke_small"
grep -Fq ',c=16,r=8,' "$tmp/poke_small" && ok || bad "kitty custom box" "c=16,r=8" "missing"

# Filmstrip Kitty mode emits single-frame C=1 placements with next_frame_ms (used by hexe).
PIXY_DATA_DIR="$tmp/data" "$pixy" render pokemon "${config[@]}" --mode surface \
  --graphics kitty --frames-ms 250 --now-ms 0 --width 80 --height 40 >"$tmp/poke_strip"
grep -Fq 'C=1,q=2' "$tmp/poke_strip" && ok || bad "kitty filmstrip C=1" "C=1,q=2" "missing"
grep -Fq '"next_frame_ms":100' "$tmp/poke_strip" && ok || bad "kitty filmstrip cadence" "next_frame_ms:100" "missing"
equals "kitty filmstrip frame count" 2 "$(grep -ao 'a=T,f=32,o=z' "$tmp/poke_strip" | wc -l)"

# Sprite corner positioning (`topright`) shifts right by (width - cols) = 56 cells.
PIXY_DATA_DIR="$tmp/data" "$pixy" render pokemon_topright "${config[@]}" --mode surface \
  --width 80 --height 40 >"$tmp/poke_pos"
grep -Fq $'\e[56C\e_Ga=T,' "$tmp/poke_pos" && ok || bad "kitty topright position" "56C skip before Kitty" "missing"

# XDG_DATA_DIRS discovery, XDG_DATA_HOME precedence, and PIXY_DATA_DIR isolation.
mkdir -p "$tmp/xdg_sys/pixy/packs" "$tmp/xdg_home/pixy/packs" "$tmp/xdg_empty"
cp "$tmp/data/pokemon.pixypack" "$tmp/xdg_sys/pixy/packs/pokemon.pixypack"
equals "xdg data dirs names" "pikachu" \
  "$(env -u PIXY_DATA_DIR XDG_DATA_HOME="$tmp/xdg_empty" XDG_DATA_DIRS="$tmp/xdg_sys" "$pixy" names pokemon)"
env -u PIXY_DATA_DIR XDG_DATA_HOME="$tmp/xdg_empty" XDG_DATA_DIRS="$tmp/xdg_sys" "$pixy" pack list \
  | grep -q $'^pokemon\t2\ttests$' && ok || bad "xdg data dirs pack list" "pokemon 2" "missing"
mkdir -p "$tmp/override_src/regular"
printf 'PIXYSPR1\x00\x02\x00\x02\x00\x01\x00\x01\x11\x22\x33\x00\x64\x01\x01\x01\x01' >"$tmp/override_src/regular/bulbasaur"
"$pixy" pack build "$tmp/override_src" --output "$tmp/xdg_home/pixy/packs/pokemon.pixypack" \
  --source home-override --license MIT --attribution Pixy
equals "xdg data home overrides data dirs" "bulbasaur" \
  "$(env -u PIXY_DATA_DIR XDG_DATA_HOME="$tmp/xdg_home" XDG_DATA_DIRS="$tmp/xdg_sys" "$pixy" names pokemon)"
env -u PIXY_DATA_DIR XDG_DATA_HOME="$tmp/xdg_home" XDG_DATA_DIRS="$tmp/xdg_sys" "$pixy" pack list \
  | grep -q $'^pokemon\t1\thome-override$' && ok || bad "xdg data home pack list dedupe" "home-override" "missing"
PIXY_DATA_DIR="$tmp/xdg_empty" XDG_DATA_DIRS="$tmp/xdg_sys" "$pixy" names pokemon >/dev/null 2>&1
equals "PIXY_DATA_DIR stays isolated" 2 "$?"

mkdir "$tmp/pack"
printf cat >"$tmp/pack/cat.txt"
"$pixy" pack build "$tmp/pack" --output "$tmp/example.pixypack" \
  --source tests --license MIT --attribution Pixy
"$pixy" pack check "$tmp/example.pixypack" >/dev/null && ok || bad "pack check" 0 "$?"

exits "missing config" 3 render line --config "$tmp/missing.lua" --target plain
exits "unknown selector" 4 render missing "${config[@]}" --target plain

for legacy in \
  'require("pixy.animate")' \
  'require("pixy.segments.git")' \
  'local p=require("pixy"); p.config({zones={}})' \
  'local p=require("pixy"); p.zone({})' \
  'local p=require("pixy"); p.zone("x", {p.segment("s", function() return "x" end)}); return {}'; do
  printf '%s\n' "$legacy" >"$tmp/legacy.lua"
  exits "legacy Lua API rejected" 3 check --config "$tmp/legacy.lua"
done

cat >"$tmp/runaway.lua" <<'LUA'
local p=require("pixy")
p.zone("x", {p.segment("loop", function() while true do end end)})
LUA
exits "render deadline" 4 render x --config "$tmp/runaway.lua" --target plain

cat >"$tmp/render-errors.lua" <<'LUA'
local p=require("pixy")
p.zone("good", {p.segment("first", function() return p.text("ok") end, {id="first"})})
p.zone("callback", {
  p.segment("first", function() return p.text("allocated") end, {id="first"}),
  p.segment("error", function() error("deliberate") end),
})
p.zone("nested", {p.segment("error", function()
  return p.row({p.text("allocated"), p.spacer({fill="漢"})})
end)})
p.zone("sprite", {p.segment("error", function()
  return p.sprite({frames={"valid\n\27]bad"}})
end)})
p.zone("loop", {p.segment("error", function() while true do end end)})
LUA
for zone in callback nested sprite loop; do
  exits "render cleanup: $zone" 4 render "good,$zone" \
    --config "$tmp/render-errors.lua" --target plain
done

frame() {
  local payload=$1 length=${#1}
  printf -v prefix '\\0%03o\\0%03o\\0%03o\\0%03o' \
    "$((length >> 24 & 255))" "$((length >> 16 & 255))" \
    "$((length >> 8 & 255))" "$((length & 255))"
  printf '%b%s' "$prefix" "$payload"
}
for iteration in 1 2 3; do
  for zone in good callback nested sprite loop good; do
    frame "{\"select\":[\"$zone\"]}"
  done
done >"$tmp/requests"
"$pixy" serve --stdio --config "$tmp/render-errors.lua" \
  <"$tmp/requests" >"$tmp/responses" 2>"$tmp/serve-errors"
equals "render cleanup: server exit" 0 "$?"
equals "render cleanup: recovered renders" 6 "$(grep -ao '"ok":true' "$tmp/responses" | wc -l)"
equals "render cleanup: failed renders" 12 "$(grep -ao '"ok":false' "$tmp/responses" | wc -l)"

if strings "$pixy" | grep -Eq 'lua/pixy/(layout|style|nodes)\.lua'; then
  bad "no bundled Lua implementation" "no internal module paths" "found"
else
  ok
fi

# Spark overlay protocol and all 75 built-in + custom Lua effects over serve --stdio.
test_spark_effect() {
  local eff=$1 ev1=$2 ev2=$3 ev3=$4 tick_ms=$5
  cat >"$tmp/spark-one.lua" <<LUA
local p = require("pixy")
p.zone("z", {p.segment("s", function() return p.text("ok") end)})
p.spark({ enabled = true, fps = 60, intensity = 1.3, scale = 1.2, speed = 1.0, effects = {
  ["scope"] = false, ["chevron"] = false, ["comet"] = false, ["shadow"] = false,
  ["grapple"] = false, ["overprint"] = false, ["hard-drop"] = false, ["vortex"] = false,
  ["shatter"] = false, ["slash"] = false, ["rejoin"] = false, ["ripples"] = false,
  ["tape-seek"] = false, ["etching"] = false, ["hard-cut"] = false, ["cube-turn"] = false,
  ["launch-flare"] = false, ["abort-crackle"] = false,
  ["exit-burst"] = false, ["error-glitch"] = false, ["focus-frame"] = false,
  ["unknown-flash"] = false, ["valid-ping"] = false, ["macro-peek"] = false,
  ["missing-path"] = false, ["clobber-warn"] = false, ["unclosed-mark"] = false,
  ["sudo-aura"] = false, ["danger-pulse"] = false, ["branch-guard"] = false,
  ["secret-shield"] = false, ["context-frame"] = false, ["jobs-badge"] = false,
  ["direnv-pulse"] = false, ["long-done"] = false, ["exit-cue"] = false,
  ["pane-status"] = false, ["progress-bar"] = false, ["sync-broadcast"] = false,
  ["password-shield"] = false, ["zoom-burst"] = false, ["copy-mode"] = false,
  ["search-mode"] = false, ["tab-sweep"] = false, ["chip-slide"] = false,
  ["bell-ripple"] = false, ["scroll-edge"] = false, ["share-badge"] = false,
  ["running-pulse"] = false, ["vi-mode"] = false, ["lang-toggle"] = false,
  ["pair-glimmer"] = false, ["glob-nomatch"] = false, ["glob-expand"] = false,
  ["coord-ping"] = false, ["abbr-sweep"] = false, ["hint-glide"] = false,
  ["repair-flash"] = false, ["chain-stopped"] = false, ["job-notify"] = false,
  ["cd-sweep"] = false, ["veto-flash"] = false, ["secret-pulse"] = false,
  ["sync-pulse"] = false, ["copy-flash"] = false,
  ["clear-trail"] = false, ["trash-whoosh"] = false, ["job-stash"] = false,
  ["finder-lens"] = false, ["menu-fan"] = false, ["scratch-portal"] = false,
  ["mark-pin"] = false, ["make-forge"] = false, ["nav-warp"] = false,
  ["ssh-tunnel"] = false, ["rewrite-wink"] = false, ["idle-drift"] = false,
  ["user-spark"] = false,
  ["float-matrix"] = false, ["split-matrix"] = false, ["zoom-shockwave"] = false,
  ["trek-boot"] = false, ["trek-dialog"] = false, ["trek-type"] = false,
  ["trek-click"] = false, ["trek-scroll"] = false, ["trek-graph"] = false,
  ["$eff"] = true,
}})
LUA
  {
    frame "$ev1"
    if [ -n "$ev2" ]; then frame "$ev2"; fi
    if [ -n "$ev3" ]; then frame "$ev3"; fi
    frame "{\"op\":\"tick\",\"now_ms\":$tick_ms}"
    frame '{"op":"tick","now_ms":5000}'
  } >"$tmp/spark-req"
  "$pixy" serve --stdio --config "$tmp/spark-one.lua" <"$tmp/spark-req" >"$tmp/spark-res" 2>"$tmp/spark-err"
  equals "spark $eff: exit" 0 "$?"
  if grep -aEq '"name":"spark".*("border":"#|"cells":\[\[)' "$tmp/spark-res"; then
    ok
  else
    bad "spark $eff: emitted overlay" 'non-empty cells or border' "$(tr -dc '[:print:]\n' <"$tmp/spark-res")"
  fi
  if grep -aEq '"active":false.*"layers":\[\]' "$tmp/spark-res"; then
    ok
  else
    bad "spark $eff: settled to idle" 'active:false + empty layers' "$(tr -dc '[:print:]\n' <"$tmp/spark-res")"
  fi
}

PANE='0123456789abcdef0123456789abcdef'
ev() { printf '{"op":"event","pane":"%s","topic":"edit","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }

test_spark_effect "scope"          "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "" "" 160
test_spark_effect "ember"          "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "" "" 160
test_spark_effect "fountain"       "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "" "" 160
test_spark_effect "relay"          "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "$(ev 140 11 5 '{"action":"type","ch":"b"}')" "$(ev 180 12 5 '{"action":"type","ch":"c"}')" 220
test_spark_effect "chevron"        "$(ev 100 11 5 '{"action":"move","from_dx":-1,"from_dy":0,"dir":1}')" "" "" 150
test_spark_effect "comet"          "$(ev 100 20 5 '{"action":"jump","from_dx":-12,"from_dy":0,"wrapped":false}')" "" "" 180
test_spark_effect "shadow"         "$(ev 100 20 5 '{"action":"jump","from_dx":-12,"from_dy":0,"wrapped":false}')" "" "" 180
test_spark_effect "grapple"        "$(ev 100 20 5 '{"action":"jump","from_dx":-12,"from_dy":0,"wrapped":false}')" "" "" 180
test_spark_effect "portals"        "$(ev 100 10 6 '{"action":"jump","from_dx":12,"from_dy":-1,"wrapped":true}')" "" "" 200
test_spark_effect "lightcycle"     "$(ev 100 10 6 '{"action":"jump","from_dx":12,"from_dy":-1,"wrapped":true}')" "" "" 200
test_spark_effect "comic-panels"   "$(ev 100 10 6 '{"action":"jump","from_dx":12,"from_dy":-1,"wrapped":true}')" "" "" 200
test_spark_effect "overprint"      "$(ev 100 16 5 '{"action":"complete","from_dx":-8,"from_dy":0,"len":8,"text":"src/main"}')" "" "" 180
test_spark_effect "hard-drop"      "$(ev 100 16 5 '{"action":"complete","from_dx":-8,"from_dy":0,"len":8,"text":"src/main"}')" "" "" 180
test_spark_effect "flipboard"      "$(ev 100 16 5 '{"action":"complete","from_dx":-8,"from_dy":0,"len":8,"text":"src/main"}')" "" "" 180
test_spark_effect "zipper"         "$(ev 100 16 5 '{"action":"complete","from_dx":-8,"from_dy":0,"len":8,"text":"src/main"}')" "" "" 180
test_spark_effect "inkbrush"       "$(ev 100 16 5 '{"action":"complete","from_dx":-8,"from_dy":0,"len":8,"text":"src/main"}')" "" "" 180
test_spark_effect "terrain-scan"   "$(ev 100 16 5 '{"action":"complete","from_dx":-8,"from_dy":0,"len":8,"text":"src/main"}')" "" "" 220
test_spark_effect "vortex"         "$(ev 100 10 5 '{"action":"backspace","ch":"x"}')" "" "" 160
test_spark_effect "chomp"          "$(ev 100 11 5 '{"action":"backspace","ch":"y"}')" "$(ev 160 10 5 '{"action":"backspace","ch":"x"}')" "" 220
test_spark_effect "shatter"        "$(ev 100 10 5 '{"action":"delete","ch":"z"}')" "" "" 180
test_spark_effect "slash"          "$(ev 100 10 5 '{"action":"cut","from_dx":5,"from_dy":0,"len":5,"text":"spark"}')" "" "" 180
test_spark_effect "swallow"        "$(ev 100 10 5 '{"action":"cut","from_dx":5,"from_dy":0,"len":5,"text":"spark"}')" "" "" 180
test_spark_effect "gravity-well"   "$(ev 100 10 5 '{"action":"cut","from_dx":5,"from_dy":0,"len":5,"text":"spark"}')" "" "" 180
test_spark_effect "rollup"         "$(ev 100 10 5 '{"action":"cut","from_dx":5,"from_dy":0,"len":5,"text":"spark"}')" "" "" 180
test_spark_effect "rejoin"         "$(ev 100 15 5 '{"action":"yank","from_dx":-5,"from_dy":0,"len":5,"source":"yank","text":"spark"}')" "" "" 180
test_spark_effect "release"        "$(ev 100 15 5 '{"action":"yank","from_dx":-5,"from_dy":0,"len":5,"source":"yank","text":"spark"}')" "" "" 180
test_spark_effect "gravity-return" "$(ev 100 15 5 '{"action":"yank","from_dx":-5,"from_dy":0,"len":5,"source":"yank","text":"spark"}')" "" "" 180
test_spark_effect "unroll"         "$(ev 100 15 5 '{"action":"yank","from_dx":-5,"from_dy":0,"len":5,"source":"yank","text":"spark"}')" "" "" 180
test_spark_effect "ripples"        "$(ev 100 12 5 '{"action":"space","word_len":3}')" "" "" 180
test_spark_effect "seismic"        "$(ev 100 12 5 '{"action":"space","word_len":6}')" "" "" 380
test_spark_effect "tape-seek"      "$(ev 100 16 5 '{"action":"history","dir":-1,"prefix":4,"start_dx":-10,"start_dy":0,"old":"git status","new":"git commit"}')" "" "" 180
test_spark_effect "etching"        "$(ev 100 16 5 '{"action":"history","dir":-1,"prefix":4,"start_dx":-10,"start_dy":0,"old":"git status","new":"git commit"}')" "" "" 200
test_spark_effect "hard-cut"       "$(ev 100 16 5 '{"action":"history","dir":1,"prefix":4,"start_dx":-10,"start_dy":0,"old":"git status","new":"git commit"}')" "" "" 180
test_spark_effect "pages"          "$(ev 100 16 5 '{"action":"history","dir":-1,"prefix":4,"start_dx":-10,"start_dy":0,"old":"git status","new":"git commit"}')" "" "" 220
test_spark_effect "dither-drift"   "$(ev 100 16 5 '{"action":"history","dir":1,"prefix":4,"start_dx":-10,"start_dy":0,"old":"git status","new":"git commit"}')" "" "" 180
test_spark_effect "cube-turn"      "$(ev 100 12 5 '{"action":"transpose","a":"b","b":"a"}')" "" "" 180
test_spark_effect "crossing"       "$(ev 100 12 5 '{"action":"transpose","a":"b","b":"a"}')" "" "" 180
test_spark_effect "orbit"          "$(ev 100 12 5 '{"action":"transpose","a":"b","b":"a"}')" "" "" 180
test_spark_effect "fireflies"      "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "" "" 180
test_spark_effect "prism"          "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "" "" 180
test_spark_effect "typewriter"     "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "" "" 160
test_spark_effect "plasma"         "$(ev 100 10 5 '{"action":"type","ch":"a"}')" "" "" 180
test_spark_effect "afterimage"     "$(ev 100 11 5 '{"action":"move","from_dx":-1,"from_dy":0,"dir":1}')" "" "" 150
test_spark_effect "lightning"      "$(ev 100 20 5 '{"action":"jump","from_dx":-12,"from_dy":0,"wrapped":false}')" "" "" 180
test_spark_effect "warp"           "$(ev 100 20 5 '{"action":"jump","from_dx":-12,"from_dy":0,"wrapped":false}')" "" "" 180
test_spark_effect "laser"          "$(ev 100 20 5 '{"action":"jump","from_dx":-12,"from_dy":0,"wrapped":false}')" "" "" 180
test_spark_effect "neon-sweep"     "$(ev 100 16 5 '{"action":"complete","from_dx":-8,"from_dy":0,"len":8,"text":"src/main"}')" "" "" 200
test_spark_effect "implode"        "$(ev 100 10 5 '{"action":"backspace","ch":"x"}')" "" "" 160
test_spark_effect "vaporize"       "$(ev 100 10 5 '{"action":"backspace","ch":"x"}')" "" "" 180
test_spark_effect "supernova"      "$(ev 100 10 5 '{"action":"delete","ch":"z"}')" "" "" 180
test_spark_effect "glitch"         "$(ev 100 10 5 '{"action":"delete","ch":"z"}')" "" "" 160
test_spark_effect "blackhole"      "$(ev 100 10 5 '{"action":"cut","from_dx":5,"from_dy":0,"len":5,"text":"spark"}')" "" "" 200
test_spark_effect "materialize"    "$(ev 100 15 5 '{"action":"yank","from_dx":-5,"from_dy":0,"len":5,"source":"yank","text":"spark"}')" "" "" 200
test_spark_effect "timewarp"       "$(ev 100 16 5 '{"action":"history","dir":-1,"prefix":4,"start_dx":-10,"start_dy":0,"old":"git status","new":"git commit"}')" "" "" 200
test_spark_effect "launch-flare"   "$(ev 100 16 5 '{"action":"accept","line_len":14}')" "" "" 180
test_spark_effect "shockwave"      "$(ev 100 16 5 '{"action":"accept","line_len":14}')" "" "" 180
test_spark_effect "abort-crackle"  "$(ev 100 12 5 '{"action":"interrupt"}')" "" "" 180
test_spark_effect "exit-burst"     "$(ev 100 10 5 '{"action":"command_end","status":0,"duration_ms":25}')" "" "" 180
test_spark_effect "error-glitch"   "$(ev 100 10 5 '{"action":"command_end","status":1,"duration_ms":25}')" "" "" 180
ev_pane() { printf '{"op":"event","pane":"%s","topic":"pane","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }
test_spark_effect "focus-frame"    "$(ev_pane 100 10 5 '{"action":"focus"}')" "" "" 180

ev_cmd() { printf '{"op":"event","pane":"%s","topic":"cmd","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }
ev_env() { printf '{"op":"event","pane":"%s","topic":"env","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }
ev_unfocused() { printf '{"op":"event","pane":"%s","topic":"edit","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":false,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }

# Timed semantic effects
test_spark_effect "unknown-flash"  "$(ev_cmd 100 10 5 '{"action":"unknown","from_dx":-4,"from_dy":0,"len":3,"word":"gti","suggestion":"git"}')" "" "" 200
test_spark_effect "valid-ping"     "$(ev_cmd 100 10 5 '{"action":"valid","from_dx":-4,"from_dy":0,"len":3,"word":"git","kind":"command","expand":""}')" "" "" 160
test_spark_effect "macro-peek"     "$(ev_cmd 100 10 5 '{"action":"valid","from_dx":-3,"from_dy":0,"len":2,"word":"ll","kind":"alias","expand":"ls -la"}')" "" "" 180
test_spark_effect "missing-path"   "$(ev_cmd 100 18 5 '{"action":"missing_path","from_dx":-10,"from_dy":0,"len":9,"path":"./bad.txt"}')" "" "" 200
test_spark_effect "clobber-warn"   "$(ev_cmd 100 18 5 '{"action":"clobber","from_dx":-8,"from_dy":0,"len":7,"path":"out.txt"}')" "" "" 200
test_spark_effect "direnv-pulse"   "$(ev_env 100 10 5 '{"action":"direnv","state":"loaded","dir":"/tmp/proj"}')" "" "" 220
test_spark_effect "long-done"      "$(ev_unfocused 100 10 5 '{"action":"command_end","status":0,"duration_ms":9500}')" "" "" 300
test_spark_effect "exit-cue"       "$(ev 100 10 5 '{"action":"command_end","status":127,"duration_ms":15}')" "" "" 200

# Persistent semantic HUD effects (arm -> verify cells/border -> disarm -> idle)
test_spark_persistent() {
  local eff=$1 ev_on=$2 ev_off=$3 expect_pat=$4
  cat >"$tmp/spark-pers.lua" <<LUA
local p = require("pixy")
p.zone("z", {p.segment("s", function() return p.text("ok") end)})
p.spark({ enabled = true, fps = 60, effects = {
  ["scope"] = false, ["chevron"] = false, ["comet"] = false, ["shadow"] = false,
  ["grapple"] = false, ["overprint"] = false, ["hard-drop"] = false, ["vortex"] = false,
  ["shatter"] = false, ["slash"] = false, ["rejoin"] = false, ["ripples"] = false,
  ["tape-seek"] = false, ["etching"] = false, ["hard-cut"] = false, ["cube-turn"] = false,
  ["launch-flare"] = false, ["abort-crackle"] = false,
  ["exit-burst"] = false, ["error-glitch"] = false, ["focus-frame"] = false,
  ["unknown-flash"] = false, ["valid-ping"] = false, ["macro-peek"] = false,
  ["missing-path"] = false, ["clobber-warn"] = false, ["unclosed-mark"] = false,
  ["sudo-aura"] = false, ["danger-pulse"] = false, ["branch-guard"] = false,
  ["secret-shield"] = false, ["context-frame"] = false, ["jobs-badge"] = false,
  ["direnv-pulse"] = false, ["long-done"] = false, ["exit-cue"] = false,
  ["pane-status"] = false, ["progress-bar"] = false, ["sync-broadcast"] = false,
  ["password-shield"] = false, ["zoom-burst"] = false, ["copy-mode"] = false,
  ["search-mode"] = false, ["tab-sweep"] = false, ["chip-slide"] = false,
  ["bell-ripple"] = false, ["scroll-edge"] = false, ["share-badge"] = false,
  ["running-pulse"] = false, ["vi-mode"] = false, ["lang-toggle"] = false,
  ["pair-glimmer"] = false, ["glob-nomatch"] = false, ["glob-expand"] = false,
  ["coord-ping"] = false, ["abbr-sweep"] = false, ["hint-glide"] = false,
  ["repair-flash"] = false, ["chain-stopped"] = false, ["job-notify"] = false,
  ["cd-sweep"] = false, ["veto-flash"] = false, ["secret-pulse"] = false,
  ["sync-pulse"] = false, ["copy-flash"] = false,
  ["clear-trail"] = false, ["trash-whoosh"] = false, ["job-stash"] = false,
  ["finder-lens"] = false, ["menu-fan"] = false, ["scratch-portal"] = false,
  ["mark-pin"] = false, ["make-forge"] = false, ["nav-warp"] = false,
  ["ssh-tunnel"] = false, ["rewrite-wink"] = false, ["idle-drift"] = false,
  ["user-spark"] = false,
  ["float-matrix"] = false, ["split-matrix"] = false, ["zoom-shockwave"] = false,
  ["trek-boot"] = false, ["trek-dialog"] = false, ["trek-type"] = false,
  ["trek-click"] = false, ["trek-scroll"] = false, ["trek-graph"] = false,
  ["$eff"] = true,
}})
LUA
  {
    frame "$ev_on"
    frame '{"op":"tick","now_ms":200}'
    frame "$ev_off"
  } >"$tmp/spark-pers-req"
  "$pixy" serve --stdio --config "$tmp/spark-pers.lua" <"$tmp/spark-pers-req" >"$tmp/spark-pers-res" 2>"$tmp/spark-pers-err"
  equals "spark $eff: exit" 0 "$?"
  if grep -aEq "$expect_pat" "$tmp/spark-pers-res"; then
    ok
  else
    bad "spark $eff: armed overlay" "$expect_pat" "$(tr -dc '[:print:]\n' <"$tmp/spark-pers-res")"
  fi
  if grep -aEq '"active":false.*"layers":\[\]' "$tmp/spark-pers-res"; then
    ok
  else
    bad "spark $eff: disarmed cleanly" 'active:false + empty layers' "$(tr -dc '[:print:]\n' <"$tmp/spark-pers-res")"
  fi
}

test_spark_persistent "sudo-aura"     "$(ev_cmd 100 10 5 '{"action":"elevated","active":true,"from_dx":-5,"from_dy":0,"len":4,"word":"sudo"}')" "$(ev_cmd 300 10 5 '{"action":"elevated","active":false}')" '"border":"#.*"cells":\[\['
test_spark_persistent "danger-pulse"  "$(ev_cmd 100 15 5 '{"action":"danger","active":true,"kind":"rm_rf","severity":"critical","from_dx":-6,"from_dy":0,"len":6,"text":"rm -rf"}')" "$(ev_cmd 300 15 5 '{"action":"danger","active":false}')" '"cells":\[\['
test_spark_persistent "unclosed-mark" "$(ev_cmd 100 12 5 '{"action":"unclosed","active":true,"from_dx":-4,"from_dy":0,"kind":"\""}')" "$(ev_cmd 300 12 5 '{"action":"unclosed","active":false}')" '"cells":\[\[8,5,""'
test_spark_persistent "branch-guard"  "$(ev_cmd 100 12 5 '{"action":"branch_guard","active":true,"branch":"main","cmd":"git push"}')" "$(ev_cmd 300 12 5 '{"action":"branch_guard","active":false}')" '"cells":\[\['
test_spark_persistent "secret-shield" "$(ev_cmd 100 12 5 '{"action":"secret","active":true}')" "$(ev_cmd 300 12 5 '{"action":"secret","active":false}')" '"cells":\[\['
test_spark_persistent "context-frame" "$(ev_env 100 10 5 '{"action":"context","root":false,"ssh":true,"ssh_host":"box","prod":false,"nix":false,"label":"SSH:box"}')" "$(ev_env 300 10 5 '{"action":"context","root":false,"ssh":false,"ssh_host":"","prod":false,"nix":false,"label":""}')" '"cells":\[\['
test_spark_persistent "jobs-badge"    "$(ev_env 100 10 5 '{"action":"jobs","running":1,"stopped":1}')" "$(ev_env 300 10 5 '{"action":"jobs","running":0,"stopped":0}')" '"cells":\[\['

ev_mux() { printf '{"op":"event","pane":"%s","topic":"mux","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }
ev_mode() { printf '{"op":"event","pane":"%s","topic":"mode","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }
ev_job() { printf '{"op":"event","pane":"%s","topic":"job","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":false,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }
ev_mux_alt() { printf '{"op":"event","pane":"%s","topic":"mux","now_ms":%s,"pane_w":80,"pane_h":24,"cursor_x":%s,"cursor_y":%s,"alt_screen":true,"focused":true,"data":%s}' "$PANE" "$1" "$2" "$3" "$4"; }

# Timed mux, pane, and extended shell effects
test_spark_effect "tab-sweep"      "$(ev_mux 100 10 5 '{"action":"tab","dir":1,"tab":2,"count":4}')" "" "" 180
test_spark_effect "chip-slide"     "$(ev_mux 100 10 5 '{"action":"chip","dir":1,"index":2}')" "" "" 180
test_spark_effect "zoom-burst"     "$(ev_pane 100 10 5 '{"action":"zoom","active":true}')" "$(ev_pane 120 10 5 '{"action":"zoom","active":false}')" "" 200
test_spark_effect "zoom-shockwave" "$(ev_pane 100 10 5 '{"action":"zoom","active":true}')" "$(ev_pane 120 10 5 '{"action":"zoom","active":false}')" "" 200
test_spark_effect "float-matrix"   "$(ev_pane 100 10 5 '{"action":"float_show","fx":10,"fy":4,"fw":40,"fh":14,"screen_w":80,"screen_h":24}')" "" "" 240
test_spark_effect "split-matrix"   "$(ev_pane 100 10 5 '{"action":"split","axis":"v","div_x":2,"div_y":12,"div_len":70,"screen_w":80,"screen_h":24}')" "" "" 240
test_spark_effect "bell-ripple"    "$(ev_pane 100 10 5 '{"action":"bell"}')" "" "" 200
test_spark_effect "copy-flash"     "$(ev_pane 100 10 5 '{"action":"yank","bytes":42}')" "" "" 200
test_spark_effect "lang-toggle"    "$(ev_mode 100 10 5 '{"action":"lang","lang":"shell"}')" "" "" 200
test_spark_effect "pair-glimmer"   "$(ev_cmd 100 14 5 '{"action":"pair_match","open_dx":-5,"open_dy":0,"close_dx":-1,"close_dy":0,"kind":"paren"}')" "" "" 200
test_spark_effect "glob-nomatch"   "$(ev_cmd 100 18 5 '{"action":"glob_nomatch","from_dx":-7,"from_dy":0,"len":6,"pattern":"*.nope"}')" "" "" 200
test_spark_effect "glob-expand"    "$(ev 100 22 5 '{"action":"glob_expand","from_dx":-10,"from_dy":0,"len":10,"text":"a.rs b.rs"}')" "" "" 200
test_spark_effect "coord-ping"     "$(ev_cmd 100 15 5 '{"action":"coord","from_dx":-6,"from_dy":0,"len":5,"text":"{0:1}"}')" "" "" 200
test_spark_effect "abbr-sweep"     "$(ev 100 20 5 '{"action":"abbr","from_dx":-10,"from_dy":0,"len":10,"text":"git status"}')" "" "" 200
test_spark_effect "hint-glide"     "$(ev 100 24 5 '{"action":"hint_accept","from_dx":-12,"from_dy":0,"len":12,"text":"--all --stat"}')" "" "" 200
test_spark_effect "repair-flash"   "$(ev 100 18 5 '{"action":"repair_accept","from_dx":-10,"from_dy":0,"len":10,"text":"git status"}')" "" "" 200
test_spark_effect "chain-stopped"  "$(ev_cmd 100 10 5 '{"action":"chain_stopped","from":"make test"}')" "" "" 250
test_spark_effect "job-notify"     "$(ev_job 100 10 5 '{"action":"finish","id":1,"status":0,"text":"sleep 5"}')" "" "" 250
test_spark_effect "cd-sweep"       "$(ev_env 100 10 5 '{"action":"cd","dir":"/tmp/repo","git":true}')" "" "" 180
test_spark_effect "veto-flash"     "$(ev_cmd 100 10 5 '{"action":"veto","kind":"pre_cmd"}')" "" "" 220
test_spark_effect "secret-pulse"   "$(ev_env 100 10 5 '{"action":"secret_access","store":"vault","how":"get","ok":true}')" "" "" 220
test_spark_effect "sync-pulse"     "$(ev_env 100 10 5 '{"action":"sync","kind":"universal"}')" "" "" 220
test_spark_effect "split-flash"    "$(ev_pane 100 10 5 '{"action":"split","axis":"h"}')" "" "" 180
test_spark_effect "resize-edge"    "$(ev_pane 100 10 5 '{"action":"resize","edge":"right"}')" "" "" 180
test_spark_effect "prompt-jump"    "$(ev_pane 100 10 5 '{"action":"prompt_jump","dir":-1}')" "" "" 180
test_spark_effect "config-reload"  "$(ev_mux 100 10 5 '{"action":"config_reload","ok":true}')" "" "" 200
test_spark_effect "unset-var"      "$(ev_cmd 100 18 5 '{"action":"unset_var","from_dx":-8,"from_dy":0,"len":8,"name":"MISSING"}')" "" "" 200
test_spark_effect "operator-glint" "$(ev_cmd 100 14 5 '{"action":"operator","from_dx":-3,"from_dy":0,"len":2,"op":"&&"}')" "" "" 180
test_spark_effect "recall-arg"     "$(ev 100 20 5 '{"action":"recall_arg","from_dx":-8,"from_dy":0,"len":8,"text":"main.rs"}')" "" "" 200
test_spark_effect "undo-wave"      "$(ev 100 18 5 '{"action":"undo","from_dx":-6,"from_dy":0,"len":6,"text":"status"}')" "" "" 200
test_spark_effect "case-flip"      "$(ev 100 18 5 '{"action":"case_word","from_dx":-5,"from_dy":0,"len":5,"text":"HELLO"}')" "" "" 180
test_spark_effect "search-accept"  "$(ev 100 22 5 '{"action":"search_accept","from_dx":-10,"from_dy":0,"len":10,"text":"git status"}')" "" "" 200
test_spark_effect "clear-trail"    "$(ev 100 10 18 '{"action":"clear"}')" "" "" 240
test_spark_effect "trash-whoosh"   "$(ev_cmd 100 10 5 '{"action":"trash","mode":"trash","count":2}')" "" "" 240
test_spark_effect "job-stash"      "$(ev_job 100 10 5 '{"action":"stash","kind":"suspend"}')" "" "" 240
test_spark_effect "finder-lens"    "$(ev 100 10 5 '{"action":"finder","state":"open"}')" "" "" 200
test_spark_effect "menu-fan"       "$(ev 100 10 5 '{"action":"menu","state":"open"}')" "" "" 200
test_spark_effect "scratch-portal" "$(ev_env 100 10 5 '{"action":"scratch","kind":"enter"}')" "" "" 240
test_spark_effect "mark-pin"       "$(ev_env 100 10 5 '{"action":"mark","kind":"set"}')" "" "" 200
test_spark_effect "make-forge"     "$(ev_cmd 100 10 5 '{"action":"make","phase":"done","ok":true}')" "" "" 240
test_spark_effect "nav-warp"       "$(ev_env 100 10 5 '{"action":"nav","kind":"jump"}')" "" "" 220
test_spark_effect "ssh-tunnel"     "$(ev_env 100 10 5 '{"action":"ssh","secrets":true}')" "" "" 240
test_spark_effect "rewrite-wink"   "$(ev_cmd 100 10 5 '{"action":"rewrite"}')" "" "" 200
test_spark_effect "idle-drift"     "$(ev_env 100 10 5 '{"action":"idle","seconds":60}')" "" "" 400
test_spark_effect "user-spark"     '{"op":"event","topic":"user","pane":"0123456789abcdef0123456789abcdef","cursor_x":10,"cursor_y":5,"pane_w":80,"pane_h":24,"alt_screen":false,"focused":true,"now_ms":100,"data":{"action":"spark","text":"gold"}}' "" "" 240

# Persistent mux, pane, and modal HUDs (corner/inline cells, zero split borders)
test_spark_persistent "pane-status"     "$(ev_pane 100 10 5 '{"action":"status","status":"blocked","attention":true,"note":"approval"}')" "$(ev_pane 300 10 5 '{"action":"status","status":"idle","attention":false,"note":""}')" '"cells":\[\['
test_spark_persistent "progress-bar"    "$(ev_pane 100 10 5 '{"action":"progress","state":"in_progress","percent":65}')" "$(ev_pane 300 10 5 '{"action":"progress","state":"clear","percent":0}')" '"cells":\[\['
test_spark_persistent "sync-broadcast"  "$(ev_mux_alt 100 10 5 '{"action":"sync","active":true}')" "$(ev_mux_alt 300 10 5 '{"action":"sync","active":false}')" '"cells":\[\['
test_spark_persistent "password-shield" "$(ev_pane 100 10 5 '{"action":"password","active":true}')" "$(ev_pane 300 10 5 '{"action":"password","active":false}')" '"cells":\[\['
test_spark_persistent "copy-mode"       "$(ev_mode 100 10 5 '{"action":"copy","active":true,"selecting":true}')" "$(ev_mode 300 10 5 '{"action":"copy","active":false,"selecting":false}')" '"cells":\[\['
test_spark_persistent "search-mode"     "$(ev_mode 100 10 5 '{"action":"search","active":true,"matches":5,"current":2}')" "$(ev_mode 300 10 5 '{"action":"search","active":false,"matches":0,"current":0}')" '"cells":\[\['
test_spark_persistent "vi-mode"         "$(ev_mode 100 10 5 '{"action":"vi","mode":"normal"}')" "$(ev_mode 300 10 5 '{"action":"vi","mode":"insert"}')" '"cells":\[\['
test_spark_persistent "vi-op"           "$(ev_mode 100 10 5 '{"action":"vi_op","op":"d"}')" "$(ev_mode 300 10 5 '{"action":"vi_op","op":""}')" '"cells":\[\[10,5,""'
test_spark_persistent "capture-pulse"   "$(ev_pane 100 10 5 '{"action":"capture","active":true}')" "$(ev_pane 300 10 5 '{"action":"capture","active":false}')" '"cells":\[\['
test_spark_persistent "scroll-edge"     "$(ev_pane 100 10 5 '{"action":"scrolled","active":true}')" "$(ev_pane 300 10 5 '{"action":"scrolled","active":false}')" '"cells":\[\['
test_spark_persistent "share-badge"     "$(ev_pane 100 10 5 '{"action":"observers","count":2,"blocked":false}')" "$(ev_pane 300 10 5 '{"action":"observers","count":0,"blocked":false}')" '"cells":\[\['

# Delayed running-pulse (silent < 2.5s, corner spinner >= 2.5s, no border, clears on running:false)
{
  frame "$(ev_pane 100 10 5 '{"action":"running","active":true}')"
  frame '{"op":"tick","now_ms":3000}'
  frame "$(ev_pane 3500 10 5 '{"action":"running","active":false,"status":0}')"
} >"$tmp/spark-run-req"
cat >"$tmp/spark-run.lua" <<'LUA'
local p = require("pixy")
p.zone("z", {p.segment("s", function() return p.text("ok") end)})
p.spark({ enabled = true, fps = 60, effects = { ["running-pulse"] = true } })
LUA
"$pixy" serve --stdio --config "$tmp/spark-run.lua" <"$tmp/spark-run-req" >"$tmp/spark-run-res" 2>"$tmp/spark-run-err"
equals "spark running-pulse: exit" 0 "$?"
if grep -aEq '"cells":\[\[' "$tmp/spark-run-res" && ! grep -aEq '"border":"#' "$tmp/spark-run-res" && grep -aEq '"active":false.*"layers":\[\]' "$tmp/spark-run-res"; then
  ok
else
  bad "spark running-pulse: delayed corner spinner + clear" 'spinner cells without border then idle' "$(tr -dc '[:print:]\n' <"$tmp/spark-run-res")"
fi

# Presets, cadence, dampen, palette auto-accent, and inline resize-edge sparks.
cat >"$tmp/spark-preset.lua" <<'LUA'
local p = require("pixy")
p.zone("z", {p.segment("s", function() return p.text("ok") end)})
p.palette({ [6] = "#ff88cc" })
p.spark({ enabled = true, preset = "minimal", cadence = true, dampen = true, palette = "auto" })
LUA
{
  frame "$(ev 100 10 5 '{"action":"type","ch":"a"}')"
  frame '{"op":"tick","now_ms":140}'
  frame "$(ev_pane 200 10 5 '{"action":"resize","edge":"left"}')"
  frame '{"op":"tick","now_ms":240}'
} >"$tmp/spark-preset-req"
"$pixy" serve --stdio --config "$tmp/spark-preset.lua" <"$tmp/spark-preset-req" >"$tmp/spark-preset-res" 2>"$tmp/spark-preset-err"
equals "spark preset minimal: exit" 0 "$?"
if grep -aEq '"cells":\[\[' "$tmp/spark-preset-res" && ! grep -aEq '"border":"#' "$tmp/spark-preset-res"; then
  ok
else
  bad "spark preset minimal: resize-edge inline cells" 'inline cells without border' "$(tr -dc '[:print:]\n' <"$tmp/spark-preset-res")"
fi

# Custom Lua spark_effect() API test (including cv:tint and cv:border with border_mode).
cat >"$tmp/spark-lua.lua" <<'LUA'
local p = require("pixy")
p.zone("z", {p.segment("s", function() return p.text("ok") end)})
p.spark({ enabled = true, fps = 60, effects = "none" })
p.spark_effect("lua_star", {
  on = { "type", "space" },
  duration_ms = 300,
  render = function(cv, ev, t)
    cv:ring(ev.x0 * 2 + 1, ev.y0 * 4 + 2, 2 + t * 4, 2 + t * 3, "#ffaa00", 90, 16)
    cv:glyph(ev.x0, ev.y0, "*", "#ffffff", 100)
    cv:tint(ev.x0 + 1, ev.y0, "#ff5566", 80, "#220011")
    cv:border("#33ccff", 70, "chase", 250, 200, 1)
  end,
})
LUA
{
  frame "$(ev 100 10 5 '{"action":"type","ch":"x"}')"
  frame '{"op":"tick","now_ms":160}'
  frame '{"op":"tick","now_ms":5000}'
} >"$tmp/spark-lua-req"
"$pixy" serve --stdio --config "$tmp/spark-lua.lua" <"$tmp/spark-lua-req" >"$tmp/spark-lua-res" 2>"$tmp/spark-lua-err"
equals "spark custom lua: exit" 0 "$?"
if grep -aEq '"name":"spark".*"border_mode":"chase","border_pos":250.*"cells":\[\[.*"#ffaa00"' "$tmp/spark-lua-res"; then
  ok
else
  bad "spark custom lua: emitted cells + chase border" 'chase border + cells with #ffaa00' "$(tr -dc '[:print:]\n' <"$tmp/spark-lua-res")"
fi
if grep -aEq '"active":false.*"layers":\[\]' "$tmp/spark-lua-res"; then
  ok
else
  bad "spark custom lua: settled" 'active:false + empty layers' "$(tr -dc '[:print:]\n' <"$tmp/spark-lua-res")"
fi

# Live 256-color lule/terminal palette sync + screen-space hexe UI sparks.
cat >"$tmp/spark-lule.lua" <<'LUA'
local p = require("pixy")
p.zone("z", {p.segment("s", function() return p.text("ok") end)})
p.spark({
  enabled = true,
  fps = 60,
  palette = "term",
  effects = {
    scope = true,
    ["tab-spark"] = true,
    ["split-zip"] = true,
    ["focus-hop"] = true,
    ["float-pop"] = true,
    ["chip-spark"] = true,
    ["bar-click"] = true,
    ["focus-wake"] = true,
  },
})
LUA
{
  frame '{"op":"palette","fg":"#e8f2e6","bg":"#101610","colors":{"0":"#101610","1":"#93e189","2":"#7ac872","3":"#64b56a","37":"#ff5454","38":"#f4af6f","252":"#d4f2cf"}}'
  frame "$(ev 100 10 5 '{"action":"type","ch":"a"}')"
  frame '{"op":"tick","now_ms":160}'
  frame "$(ev_mux 200 10 5 '{"action":"tab","kind":"switch","dir":1,"tab":2,"count":3,"tab_x":30,"tab_w":8,"tab_y":22,"screen_w":80,"screen_h":24}')"
  frame '{"op":"tick","now_ms":260}'
  frame "$(ev_pane 300 10 5 '{"action":"split","axis":"h","div_x":40,"div_y":1,"div_len":20,"screen_w":80,"screen_h":24}')"
  frame '{"op":"tick","now_ms":360}'
  frame "$(ev_pane 400 10 5 '{"action":"focus","prev_x":2,"prev_y":1,"prev_w":38,"prev_h":20,"next_x":41,"next_y":1,"next_w":37,"next_h":20,"screen_w":80,"screen_h":24}')"
  frame '{"op":"tick","now_ms":460}'
  frame "$(ev_pane 500 10 5 '{"action":"float_show","fx":10,"fy":4,"fw":40,"fh":14,"screen_w":80,"screen_h":24}')"
  frame '{"op":"tick","now_ms":560}'
  frame "$(ev_pane 570 10 5 '{"action":"float_hide","fx":10,"fy":4,"fw":40,"fh":14,"screen_w":80,"screen_h":24}')"
  frame '{"op":"tick","now_ms":610}'
  frame "$(ev_mux 600 10 5 '{"action":"chip","dir":1,"index":1,"fx":10,"fy":4,"fw":40,"fh":14,"screen_w":80,"screen_h":24}')"
  frame '{"op":"tick","now_ms":660}'
  frame "$(ev_mux 700 10 5 '{"action":"bar_click","x":34,"y":22,"screen_w":80,"screen_h":24}')"
  frame '{"op":"tick","now_ms":760}'
  frame "$(ev 770 24 5 '{"action":"focus_wake","left_w":20,"right_w":16,"from_dy":0}')"
  frame '{"op":"tick","now_ms":795}'
  frame '{"op":"palette","fg":"#f2e6ee","bg":"#161014","colors":{"0":"#161014","1":"#e066aa","2":"#cc5599","3":"#aa4488","37":"#ff5454","38":"#f4af6f","252":"#f2cfe4"}}'
  frame "$(ev 800 10 5 '{"action":"type","ch":"b"}')"
  frame '{"op":"tick","now_ms":860}'
  frame '{"op":"tick","now_ms":5000}'
} >"$tmp/spark-lule-req"
"$pixy" serve --stdio --config "$tmp/spark-lule.lua" <"$tmp/spark-lule-req" >"$tmp/spark-lule-res" 2>"$tmp/spark-lule-err"
equals "spark lule palette + ui fx: exit" 0 "$?"
if grep -aEq '"name":"spark","cells":\[\[' "$tmp/spark-lule-res" && grep -aEq '#(93e189|89d780|7ac872|86d47d|8ed984|85d37c)' "$tmp/spark-lule-res"; then
  ok
else
  bad "spark lule palette: screen layer + lule green" 'screen layer + lule green palette' "$(tr -dc '[:print:]\n' <"$tmp/spark-lule-res")"
fi
if grep -aEq '#(e066aa|d65ea2|cc5599|d960a4|d35ba0)' "$tmp/spark-lule-res"; then
  ok
else
  bad "spark lule palette: live theme switch to magenta" 'remapped to live magenta palette' "$(tr -dc '[:print:]\n' <"$tmp/spark-lule-res")"
fi
if grep -aEq '"active":false.*"layers":\[\]' "$tmp/spark-lule-res"; then
  ok
else
  bad "spark lule palette: settled" 'active:false + empty layers' "$(tr -dc '[:print:]\n' <"$tmp/spark-lule-res")"
fi

# Trek alt-screen sparks: native effects + persistent danger HUD + alt_screen layer flag.
cat >"$tmp/spark-trek.lua" <<'LUA'
local p = require("pixy")
p.spark({ enabled = true, fps = 60, dampen = true })
LUA
ev_trek() {
  printf '{"op":"event","pane":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb","topic":"trek","now_ms":%s,"pane_w":60,"pane_h":24,"cursor_x":5,"cursor_y":4,"alt_screen":true,"focused":true,"data":%s}' "$1" "$2"
}
{
  frame "$(ev_trek 50 '{"action":"enter"}')"
  frame '{"op":"tick","now_ms":120}'
  frame "$(ev_trek 100 '{"action":"move","y":5,"from_y":4,"is_dir":true,"kind":"video"}')"
  frame '{"op":"tick","now_ms":140}'
  frame "$(ev_trek 200 '{"action":"cd","dir":"in","y":5}')"
  frame '{"op":"tick","now_ms":250}'
  frame "$(ev_trek 300 '{"action":"toggle","what":"preview","on":true,"y":5,"kind":"video"}')"
  frame '{"op":"tick","now_ms":350}'
  frame "$(ev_trek 360 '{"action":"dialog","open":true,"kind":"prompt","x":10,"y":6,"w":30,"h":8}')"
  frame '{"op":"tick","now_ms":385}'
  frame "$(ev_trek 388 '{"action":"type","x":14,"y":9}')"
  frame '{"op":"tick","now_ms":405}'
  frame "$(ev_trek 410 '{"action":"click","x":12,"y":7}')"
  frame '{"op":"tick","now_ms":430}'
  frame "$(ev_trek 435 '{"action":"scroll","dir":"down","y":10}')"
  frame '{"op":"tick","now_ms":455}'
  frame "$(ev_trek 460 '{"action":"commit_pick","y":6,"text":"abc1234"}')"
  frame '{"op":"tick","now_ms":485}'
  frame "$(ev_trek 500 '{"action":"danger","active":true,"kind":"delete"}')"
  frame '{"op":"tick","now_ms":540}'
  frame "$(ev_trek 560 '{"action":"delete","y":5,"kind":"file"}')"
  frame '{"op":"tick","now_ms":600}'
  frame "$(ev_trek 620 '{"action":"commit","ok":true,"y":3}')"
  frame '{"op":"tick","now_ms":660}'
  frame "$(ev_trek 700 '{"action":"exit"}')"
  frame '{"op":"tick","now_ms":720}'
} >"$tmp/spark-trek-req"
"$pixy" serve --stdio --config "$tmp/spark-trek.lua" <"$tmp/spark-trek-req" >"$tmp/spark-trek-res" 2>"$tmp/spark-trek-err"
equals "spark trek: exit" 0 "$?"
if grep -aEq '"pane":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb","alt_screen":true,"cells":\[\[' "$tmp/spark-trek-res"; then
  ok
else
  bad "spark trek: alt_screen layer + cells" 'alt_screen:true with cells' "$(tr -dc '[:print:]\n' <"$tmp/spark-trek-res")"
fi
if grep -aEq '"active":false.*"layers":\[\]' "$tmp/spark-trek-res"; then
  ok
else
  bad "spark trek: cleared on exit" 'active:false + empty layers' "$(tr -dc '[:print:]\n' <"$tmp/spark-trek-res")"
fi

# Phase 2: OSC 44200/44300 layer chrome & pill DSL (auto-detect via TERM_EXT_OSC + graceful fallback).
cat >"$tmp/layer.lua" <<'LUA'
local p = require("pixy")
p.zone("glass", {
  p.segment("left", function()
    return p.row({
      p.text(" ~ ", { fg = "#cdd6f4" }),
      p.pill(p.text(" main ", { fg = "#1e1e2e", bold = true }), {
        fill = "#89b4fa",
        r = 6,
        a = 90,
      }),
    })
  end),
}, {
  layer = {
    name = "oslo.prompt",
    z = -15,
    pin = false,
    panel_bg = "#1e1e2e",
    panel_bg2 = "#181825",
    panel_grad = "v",
    panel_a = 72,
    backdrop_blur = 14,
    radius = 10,
  },
})
LUA
# Without TERM_EXT_OSC, pill degrades to SGR bg and no layer/pills JSON is emitted.
layer_fb=$(env -u TERM_EXT_OSC "$pixy" render glass --config "$tmp/layer.lua" --target ansi --layer-meta)
if printf '%s' "$layer_fb" | grep -q '48;2;137;180;250' && ! printf '%s' "$layer_fb" | grep -q '"layer":'; then
  ok
else
  bad "layer fallback without TERM_EXT_OSC" 'SGR bg without layer metadata' "$layer_fb"
fi
# With TERM_EXT_OSC=44200:1,44300:1, layer & pills JSON are emitted and pill SGR bg stays transparent.
layer_on=$(TERM_EXT_OSC=44000:1,44200:1,44300:1 "$pixy" render glass --config "$tmp/layer.lua" --target ansi --layer-meta)
if printf '%s' "$layer_on" | grep -q '"layer":{"backdrop_blur":14' \
   && printf '%s' "$layer_on" | grep -q '"pills":\[{"a":90,"fill":"#89b4fa","height":1,"r":6,"width":6,"x":3,"y":0}\]' \
   && ! printf '%s' "$layer_on" | grep -q '48;2;137;180;250'; then
  ok
else
  bad "layer + pill metadata under TERM_EXT_OSC" 'layer+pills JSON without opaque SGR bg' "$layer_on"
fi
# serve --stdio honors "layer":true and mode:"line" + "run".
{
  frame '{"select":["glass"],"mode":"run","layer":true,"width":40}'
  frame '{"select":["glass"],"mode":"line","target":"ansi","layer":true,"width":40}'
} >"$tmp/layer-req"
"$pixy" serve --stdio --config "$tmp/layer.lua" <"$tmp/layer-req" >"$tmp/layer-res" 2>"$tmp/layer-err"
equals "serve layer+pills: exit" 0 "$?"
if grep -aEq '"mode":"run".*"layer":\{.*"pills":\[\{' "$tmp/layer-res" \
   && grep -aEq '"mode":"line".*"layer":\{.*"pills":\[\{' "$tmp/layer-res"; then
  ok
else
  bad "serve layer+pills: run & line JSON" 'both run and line frames with layer+pills' "$(tr -dc '[:print:]\n' <"$tmp/layer-res")"
fi

# ctx.layers reflects per-request layer mode independent of TERM_EXT_OSC.
cat >"$tmp/ctx_layers.lua" <<'LUA'
local p = require("pixy")
p.zone("probe", {
  p.segment("flag", function(ctx)
    return p.text(ctx.layers and "GLASS" or "PLAIN")
  end),
})
LUA
ctx_on=$(env -u TERM_EXT_OSC "$pixy" render probe --config "$tmp/ctx_layers.lua" --target ansi --layer on)
equals "ctx.layers true with --layer on without TERM_EXT_OSC" "GLASS" "$ctx_on"
ctx_off=$(TERM_EXT_OSC=44200:1 "$pixy" render probe --config "$tmp/ctx_layers.lua" --target ansi --layer off)
equals "ctx.layers false with --layer off despite TERM_EXT_OSC" "PLAIN" "$ctx_off"

# NO_OSC44XXX=1 disables layer metadata, ctx.layers, and stretch marks even with TERM_EXT_OSC/--layer on/HEXE_STRETCH.
noosc_ctx=$(NO_OSC44XXX=1 TERM_EXT_OSC=44000:1,44102:1,44200:1,44300:1,44600:1 "$pixy" render probe --config "$tmp/ctx_layers.lua" --target ansi --layer on)
equals "NO_OSC44XXX=1 forces ctx.layers false even with --layer on" "PLAIN" "$noosc_ctx"
noosc_layer=$(NO_OSC44XXX=1 TERM_EXT_OSC=44000:1,44102:1,44200:1,44300:1,44600:1 HEXE_STRETCH=44102 "$pixy" render glass --config "$tmp/layer.lua" --target ansi --layer-meta --layer on)
if printf '%s' "$noosc_layer" | grep -q '48;2;137;180;250' \
   && ! printf '%s' "$noosc_layer" | grep -q '"layer":' \
   && ! printf '%s' "$noosc_layer" | grep -q '44102'; then
  ok
else
  bad "NO_OSC44XXX=1 disables layers and stretch" 'SGR bg without layer metadata or 44102' "$noosc_layer"
fi

printf '%d passed, %d failed\n' "$pass" "$fail"
test "$fail" -eq 0
