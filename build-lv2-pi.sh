#!/usr/bin/env bash
# Update the local checkout and build the Reflecticon reverbs as LV2 plugins on a
# Raspberry Pi 5 (aarch64, Debian trixie). Branch My_Adaptions of maarthome/reflecticon.
#
# By default only the 224 is built: its X11 GUI opens on a hardware-style front panel (SETUP shows
# the full editor), and the factory programs of your firmware set are its LV2 presets, which the
# Zynthian lists in its preset menu. The presets are read from the ROMs found at build time (the
# drop folder ~/.config/Reflexion224/roms; --roms copies them there first): rebuild after you
# change ROMs. Without ROMs on this Pi, --presets HASH picks the firmware set (see MY_ADAPTIONS.md).
#
# Usage (run from anywhere):
#   ./build-lv2-pi.sh              update, build the 224, install to ~/.lv2
#   ./build-lv2-pi.sh --no-update  skip git pull
#   ./build-lv2-pi.sh --clean      remove the build folders first
#   ./build-lv2-pi.sh --deps       apt-install the build dependencies (done automatically when missing)
#   ./build-lv2-pi.sh --no-swap    don't create the temporary swap file
#   ./build-lv2-pi.sh --deploy     also copy the plugins to the pi-Stomp (and restart mod-host/mod-ui)
#   ./build-lv2-pi.sh --zynthian   also copy the plugins to the Zynthian
#   ./build-lv2-pi.sh --deploy-only / --zynthian-only   only copy the last build (no update/build)
#   --machines "qrs sp2016 224"    build these (default: 224; "all" = every machine; MACHINES="...")
#                                  names: 224 dn780 rmx16 dmx1580 sg323 qrs sst282 sp2016
#   --roms DIR                     install your ROMs: DIR holds one subfolder per machine, named as
#                                  above (DIR/qrs/, DIR/224/, ...). They are copied to each plugin's
#                                  drop folder ~/.config/<plugin>/roms here, and on the pi-Stomp /
#                                  Zynthian with --deploy / --zynthian. (also settable as ROMS=DIR)
#   --presets HASH                 the 224's preset list from this firmware set's catalog when no ROMs
#                                  are found here (REFLECTICON224_PRESETS=HASH)
#   --lv2-dir DIR                  where the .lv2 folders go here (default ~/.lv2; LV2_DIR=DIR)
#   --no-progress                  show the raw compiler output instead of the progress bar
#   PISTOMP=pistomp@pistomp.local  pi-Stomp ssh target (this is the default)
#   ZYNTHIAN=root@zynthian.local   Zynthian ssh target (default); plugins go to /usr/local/lib/lv2
#   JOBS=4 ./build-lv2-pi.sh       parallel jobs (default: all cores)
#   SWAP_GB=4 ./build-lv2-pi.sh    temporary swap size (default 4)
#
# No ROM bytes are in this repository or in the plugins. Without ROMs a plugin loads but stays
# silent; the status line says which files it is missing.
#
# A temporary swap file is created for the build and always removed again when the script ends
# (also on error or Ctrl+C). Needs sudo.

set -euo pipefail

BRANCH="My_Adaptions"
REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$REPO_DIR/build-lv2"          # the seven kit machines
BUILD_DIR_224="$REPO_DIR/build-lv2-224"  # the 224 (its own CMake project)
JUCE_DIR="$BUILD_DIR/JUCE"               # one JUCE checkout for both
JUCE_TAG="8.0.14"
LV2_DIR="${LV2_DIR:-$HOME/.lv2}"
JOBS="${JOBS:-$(nproc)}"
SWAP_GB="${SWAP_GB:-4}"
SWAP_FILE="/var/swap-reflecticon-build"
SWAP_ACTIVE=0
PISTOMP="${PISTOMP:-pistomp@pistomp.local}"
ZYNTHIAN="${ZYNTHIAN:-root@zynthian.local}"
ZYNTHIAN_LV2="/usr/local/lib/lv2"
ROMS="${ROMS:-}"
ALL_MACHINES="224 dn780 rmx16 dmx1580 sg323 qrs sst282 sp2016"
MACHINES="${MACHINES:-224}"
PRESETS="${REFLECTICON224_PRESETS:-}"

DO_UPDATE=1
DO_CLEAN=0
DO_DEPS=0
DO_SWAP=1
DO_BUILD=1
DO_DEPLOY=0
DO_ZYNTHIAN=0
PROGRESS=1
while [[ $# -gt 0 ]]; do
  arg="$1"; shift
  case "$arg" in
    --no-update)     DO_UPDATE=0 ;;
    --clean)         DO_CLEAN=1 ;;
    --deps)          DO_DEPS=1 ;;
    --no-swap)       DO_SWAP=0 ;;
    --deploy)        DO_DEPLOY=1 ;;
    --zynthian)      DO_ZYNTHIAN=1 ;;
    --deploy-only)   DO_DEPLOY=1; DO_BUILD=0; DO_UPDATE=0; DO_SWAP=0 ;;
    --zynthian-only) DO_ZYNTHIAN=1; DO_BUILD=0; DO_UPDATE=0; DO_SWAP=0 ;;
    --no-progress)   PROGRESS=0 ;;
    --machines)      [[ $# -gt 0 ]] || { echo "--machines needs a list"; exit 1; }; MACHINES="$1"; shift ;;
    --machines=*)    MACHINES="${arg#--machines=}" ;;
    --roms)          [[ $# -gt 0 ]] || { echo "--roms needs a folder"; exit 1; }; ROMS="$1"; shift ;;
    --roms=*)        ROMS="${arg#--roms=}" ;;
    --presets)       [[ $# -gt 0 ]] || { echo "--presets needs a catalog hash"; exit 1; }; PRESETS="$1"; shift ;;
    --presets=*)     PRESETS="${arg#--presets=}" ;;
    --lv2-dir)       [[ $# -gt 0 ]] || { echo "--lv2-dir needs a folder"; exit 1; }; LV2_DIR="$1"; shift ;;
    --lv2-dir=*)     LV2_DIR="${arg#--lv2-dir=}" ;;
    -h|--help)       sed -n '2,/^$/p' "$0"; exit 0 ;;
    *) echo "Unknown option: $arg"; exit 1 ;;
  esac
done
LV2_DIR="${LV2_DIR/#\~/$HOME}"
ROMS="${ROMS/#\~/$HOME}"

# machine -> CMake target, bundle name, ROM settings folder (~/.config/<folder>/roms)
target_of()   { case "$1" in 224) echo Reflecticon224_LV2 ;; *) echo "${1}_LV2" ;; esac; }
product_of()  { case "$1" in 224) echo Reflecticon224 ;; dn780) echo ReflecticonDN780 ;; rmx16) echo ReflecticonRMX16 ;;
                  dmx1580) echo ReflecticonDMX1580 ;; sg323) echo ReflecticonSG323 ;; qrs) echo ReflecticonQRS ;;
                  sst282) echo ReflecticonSST282 ;; sp2016) echo ReflecticonSP2016 ;; esac; }
romdir_of()   { case "$1" in 224) echo Reflexion224 ;; *) product_of "$1" ;; esac; }
bundle_path() { case "$1" in 224) echo "$BUILD_DIR_224/Reflecticon224_artefacts/Release/LV2/Reflecticon224.lv2" ;;
                  *) echo "$BUILD_DIR/$1/${1}_artefacts/Release/LV2/$(product_of "$1").lv2" ;; esac; }

[[ "$MACHINES" == "all" ]] && MACHINES="$ALL_MACHINES"
KIT_TARGETS=()
WANT_224=0
for m in $MACHINES; do
  [[ " $ALL_MACHINES " == *" $m "* ]] || { echo "Unknown machine: $m (choose from: $ALL_MACHINES)"; exit 1; }
  if [[ "$m" == "224" ]]; then WANT_224=1; else KIT_TARGETS+=("$(target_of "$m")"); fi
done
echo "==> Machines: $MACHINES"

cd "$REPO_DIR"

DEPS=(build-essential cmake ninja-build git pkg-config libasound2-dev libjack-jackd2-dev
      libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev
      libxext-dev libxrender-dev libxcomposite-dev rsync)
if [[ $DO_BUILD -eq 1 && $DO_DEPS -eq 0 ]]; then
  if ! command -v ninja >/dev/null || ! pkg-config --exists alsa x11 xrandr xinerama xcursor freetype2 fontconfig 2>/dev/null; then
    echo "==> Some build dependencies are missing; installing them"
    DO_DEPS=1
  fi
fi
if [[ $DO_DEPS -eq 1 ]]; then
  echo "==> Installing build dependencies"
  sudo apt-get update
  sudo apt-get install -y "${DEPS[@]}"
fi

if [[ $DO_UPDATE -eq 1 ]]; then
  echo "==> Updating local checkout ($BRANCH)"
  if ! git diff --quiet || ! git diff --cached --quiet; then
    echo "Local uncommitted changes found; stashing them first."
    git stash push -m "build-lv2-pi autostash $(date +%F_%T)"
  fi
  git fetch origin
  git checkout "$BRANCH"
  git pull --ff-only origin "$BRANCH"
fi

if [[ $DO_CLEAN -eq 1 ]]; then
  echo "==> Removing the build folders (JUCE is kept)"
  [[ -d "$JUCE_DIR" ]] && mv "$JUCE_DIR" "$REPO_DIR/.juce-keep"
  rm -rf "$BUILD_DIR" "$BUILD_DIR_224"
  if [[ -d "$REPO_DIR/.juce-keep" ]]; then mkdir -p "$BUILD_DIR"; mv "$REPO_DIR/.juce-keep" "$JUCE_DIR"; fi
fi

build_with_progress() {
  # cmake --build with a progress bar (from ninja's [n/m] lines). The full output goes to
  # <build dir>/build.log; on failure the end of it is shown.
  local dir="$1"; shift
  local log="$dir/build.log" rc=0
  local cmd=(cmake --build "$dir" --target "$@" -j "$JOBS")
  if [[ $PROGRESS -eq 0 ]]; then "${cmd[@]}"; return; fi

  local start=$SECONDS is_tty=0 cols
  [[ -t 1 ]] && is_tty=1
  cols="$(tput cols 2>/dev/null || echo 80)"
  : > "$log"
  set +e
  "${cmd[@]}" 2>&1 | {
    local line p n m e msg bar i filled maxp=0 lastp=-1 width=30 room
    while IFS= read -r line; do
      printf '%s\n' "$line" >> "$log"
      p=-1
      if [[ $line =~ ^\[([0-9]+)/([0-9]+)\] ]]; then
        n=${BASH_REMATCH[1]}; m=${BASH_REMATCH[2]}
        (( m > 0 )) && p=$(( n * 100 / m ))
      fi
      if (( p >= 0 )); then
        (( p > maxp )) && maxp=$p
        e=$(( SECONDS - start ))
        msg="${line#*] }"
        if [[ $msg =~ ^Building\ [A-Za-z+]+\ object\ (.*) ]]; then
          msg="compiling ${BASH_REMATCH[1]##*/}"
        elif [[ $msg =~ ^Linking\ [A-Za-z+]+\ (shared\ library|shared\ module|static\ library|executable)\ (.*) ]]; then
          msg="linking ${BASH_REMATCH[2]##*/}"
        fi
        if (( is_tty )); then
          filled=$(( maxp * width / 100 )); bar=""
          for (( i = 0; i < width; i++ )); do (( i < filled )) && bar+="#" || bar+="."; done
          room=$(( cols - width - 18 )); (( room < 10 )) && room=10
          printf '\r\033[K[%s] %3d%%  %d:%02d  %s' "$bar" "$maxp" $(( e / 60 )) $(( e % 60 )) "${msg:0:room}"
        elif (( maxp / 10 > lastp / 10 || lastp < 0 )); then
          printf 'build %3d%%  elapsed %d:%02d\n' "$maxp" $(( e / 60 )) $(( e % 60 ))
        fi
        lastp=$maxp
      elif [[ $line =~ (error:|FAILED|undefined\ reference) ]]; then
        (( is_tty )) && printf '\r\033[K'
        printf '%s\n' "$line"
      fi
    done
    (( is_tty )) && printf '\n'
  }
  rc=${PIPESTATUS[0]}
  set -e
  if [[ $rc -ne 0 ]]; then
    echo "Build failed (exit code $rc). Last lines of $log:"
    tail -n 30 "$log"
    exit "$rc"
  fi
  echo "    full build output: $log"
}

# Copies DIR/<machine>/ to <base>/<rom folder>/roms/ (local when $1 is empty, else over ssh)
install_roms() {
  local host="$1" m src dst
  [[ -n "$ROMS" ]] || return 0
  [[ -d "$ROMS" ]] || { echo "ROM folder not found: $ROMS"; exit 1; }
  echo "==> Installing ROMs from $ROMS ${host:+on $host}"
  for m in $MACHINES; do
    src="$ROMS/$m"
    if [[ ! -d "$src" ]]; then echo "    $m: no $src, skipped"; continue; fi
    dst=".config/$(romdir_of "$m")/roms"
    if [[ -z "$host" ]]; then
      mkdir -p "$HOME/$dst"; cp -r "$src/." "$HOME/$dst/"
    else
      ssh "$host" "mkdir -p ~/'$dst'"; rsync -as "$src/" "$host:$dst/"
    fi
    echo "    $m -> ~/$dst"
  done
}

copy_bundles() {
  # $1 = ssh host, $2 = remote LV2 folder
  local host="$1" dir="$2" m b
  ssh "$host" "mkdir -p $dir"
  for m in $MACHINES; do
    b="$(bundle_path "$m")"
    if [[ -d "$b" ]]; then
      rsync -as --delete "$b/" "$host:$dir/$(basename "$b")/"
      echo "    copied $(basename "$b")"
    else
      echo "    WARNING: $b not found (build first)"
    fi
  done
}

if [[ $DO_BUILD -eq 1 ]]; then
  remove_swap() {
    if [[ $SWAP_ACTIVE -eq 1 ]]; then
      echo "==> Removing temporary swap file $SWAP_FILE"
      sudo swapoff "$SWAP_FILE" || true
      SWAP_ACTIVE=0
    fi
    [[ -e "$SWAP_FILE" ]] && sudo rm -f "$SWAP_FILE"
    return 0
  }
  if [[ $DO_SWAP -eq 1 ]]; then
    if swapon --show=NAME --noheadings | grep -qx "$SWAP_FILE"; then sudo swapoff "$SWAP_FILE"; fi
    sudo rm -f "$SWAP_FILE"
    free_gb=$(( $(df --output=avail -k "$(dirname "$SWAP_FILE")" | tail -1) / 1024 / 1024 ))
    if (( free_gb < SWAP_GB + 2 )); then
      echo "Not enough free disk space for ${SWAP_GB} GB swap (${free_gb} GB free). Use --no-swap or SWAP_GB=<smaller>."
      exit 1
    fi
    echo "==> Creating temporary ${SWAP_GB} GB swap file $SWAP_FILE"
    trap remove_swap EXIT
    trap "exit 130" INT TERM
    if ! sudo fallocate -l "${SWAP_GB}G" "$SWAP_FILE" 2>/dev/null; then
      sudo dd if=/dev/zero of="$SWAP_FILE" bs=1M count=$(( SWAP_GB * 1024 )) status=progress
    fi
    sudo chmod 600 "$SWAP_FILE"
    sudo mkswap "$SWAP_FILE" >/dev/null
    sudo swapon "$SWAP_FILE"
    SWAP_ACTIVE=1
    free -h
  fi

  # The ROMs first: the 224's preset list is read from them when its bundle is made.
  install_roms ""

  if [[ ! -d "$JUCE_DIR/modules" ]]; then
    echo "==> Fetching JUCE $JUCE_TAG"
    mkdir -p "$BUILD_DIR"
    git clone --depth 1 -b "$JUCE_TAG" https://github.com/juce-framework/JUCE.git "$JUCE_DIR"
  fi

  if [[ ${#KIT_TARGETS[@]} -gt 0 ]]; then
    echo "==> Configuring the kit machines (LV2 only)"
    cmake -S "$REPO_DIR" -B "$BUILD_DIR" -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DFETCHCONTENT_SOURCE_DIR_JUCE="$JUCE_DIR" \
      -DKIT_FORMATS=LV2 \
      -DKIT_EDITOR_SHOTS=OFF
    echo "==> Building ${KIT_TARGETS[*]} with $JOBS jobs (this takes a while on a Pi)"
    build_with_progress "$BUILD_DIR" "${KIT_TARGETS[@]}"
  fi

  if [[ $WANT_224 -eq 1 ]]; then
    echo "==> Configuring the 224 (LV2 only)"
    cmake -S "$REPO_DIR/224/juce-plugin" -B "$BUILD_DIR_224" -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DFETCHCONTENT_SOURCE_DIR_JUCE="$JUCE_DIR" \
      -DLEXPLUG_FORMATS=LV2
    echo "==> Building Reflecticon224_LV2 with $JOBS jobs"
    build_with_progress "$BUILD_DIR_224" Reflecticon224_LV2
    # The presets: manifest.ttl again, now (the build only writes it when the plugin is relinked).
    B224="$(bundle_path 224)"
    [[ -n "$PRESETS" ]] && export REFLECTICON224_PRESETS="$PRESETS"
    "$BUILD_DIR_224/juce_lv2_helper" "$B224/libReflecticon224.so" >/dev/null
    n=$(grep -c "a pset:Preset" "$B224/manifest.ttl" || true)
    if grep -q '"NO ROMS FOUND"' "$B224/manifest.ttl"; then
      echo "    WARNING: no 224 ROMs found, so no factory presets. Use --roms DIR (or --presets HASH) and build again."
    else
      echo "    $n presets: $(grep -m3 -o 'rdfs:label "[^"]*"' "$B224/manifest.ttl" | sed 's/rdfs:label //' | tr '\n' ' ')..."
    fi
  fi

  echo "==> Installing LV2 bundles to $LV2_DIR"
  SUDO=""
  if [[ -d "$LV2_DIR" ]]; then [[ -w "$LV2_DIR" ]] || SUDO="sudo"
  else [[ -w "$(dirname "$LV2_DIR")" ]] || SUDO="sudo"; fi
  $SUDO mkdir -p "$LV2_DIR"
  for m in $MACHINES; do
    b="$(bundle_path "$m")"
    if [[ -d "$b" ]]; then
      $SUDO rm -rf "$LV2_DIR/$(basename "$b")"
      $SUDO cp -r "$b" "$LV2_DIR/"
      echo "    installed $(basename "$b")"
    else
      echo "    WARNING: $b not found"
    fi
  done
fi

if [[ $DO_DEPLOY -eq 1 ]]; then
  echo "==> Deploying to pi-Stomp ($PISTOMP), ~/.lv2"
  copy_bundles "$PISTOMP" ".lv2"
  install_roms "$PISTOMP"
  echo "==> Restarting MOD on the pi-Stomp so it finds the new plugins"
  ssh -t "$PISTOMP" 'sudo systemctl restart mod-host mod-ui'
fi

if [[ $DO_ZYNTHIAN -eq 1 ]]; then
  echo "==> Deploying to Zynthian ($ZYNTHIAN), $ZYNTHIAN_LV2"
  copy_bundles "$ZYNTHIAN" "$ZYNTHIAN_LV2"
  install_roms "$ZYNTHIAN"
  echo "    Enable Reflecticon224 in the Zynthian web config (LV2 plugins), then restart the UI."
  echo "    The presets show in the Zynthian's preset list; the panel opens with the native GUI (VNC)."
fi

echo "==> Done. Commit: $(git -C "$REPO_DIR" rev-parse --short HEAD)"
