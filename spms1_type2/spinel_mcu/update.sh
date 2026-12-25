#!/bin/sh
# Keeps the Spinel runtime in the sketch folder in step with a Spinel release.
#
# The runtime files (sp_*.[ch], re_*.[ch], the .inc files they include, unicase.[ch], spinel_rt.h,
# mruby_shim.h) are all of Spinel's lib (lib/*.[ch], lib/*.inc and the same in lib/regexp) as
# released, with lib/newlib/sp_newlib.c, the stand-ins of Spinel's newlib port for the calls a
# board leaves out (see Spinel's docs/newlib.md). The headers of that port (lib/newlib) are in
# the folder "spnl", and the regexp engine's shim headers (lib/regexp/shim) in "sprs". Spinel's
# Windows port (lib/win32, see Spinel's docs/windows.md), which the simulators are built with on
# Windows, is in sim_spinel/win32, as released.
#
# The sketch has them in its own form, which this script writes, as the Arduino build can be given
# no include path: a runtime file's #include <poll.h> of a header of the port is written
# #include "spnl/poll.h" (and <termios.h>, which the C library's own includes <sys/termios.h> from,
# "spnl/sys/termios.h"), its #include <mruby/string.h> of the shim #include "sprs/mruby/string.h",
# and its #include "NAME.inc" #include "NAME_inc.h", NAME_inc.h being NAME.inc under a name the
# Arduino build copies with the sketch (it leaves .inc files behind); the headers in the two
# folders name each other by relative paths the same way. The port's headers are in spnl/newlib;
# spnl/poll.h and the others read them on the device (where ARDUINO is defined, or PICO_ON_DEVICE by the Pico SDK) and the computer's
# own <poll.h> elsewhere, as the port's headers are newlib's and the simulators are not.
#
# Each file changed for the MCU beyond that sits next to its copy in that form, "NAME.orig", and the
# changes are kept as one patch, "spinel_mcu/spinel_mcu.patch". The MCU's own additions live in
# "spinel_rt_mcu_*.h", which spinel_rt.h includes, so the patch stays small.
#
#   sh spinel_mcu/update.sh update TAG [--repo OWNER/NAME] [--spinel DIR]
#       Takes release TAG (or a commit of Spinel, by its full hash): copies its runtime files in, applies the patch to them, and names the
#       release in the READMEs. A hunk that no longer applies is left in NAME.rej, to be carried
#       over by hand; then "save". Files the release adds to its lib are copied in too, and
#       listed. Files it no longer has are removed.
#   sh spinel_mcu/update.sh save
#       Writes the patch again from NAME.orig and NAME, after a change made by hand. To change a
#       file that has no NAME.orig yet, copy it to NAME.orig first.
#   sh spinel_mcu/update.sh check [--spinel DIR]
#       Checks that the runtime files are the release the README names, in the sketch's form, with
#       the patch applied, and nothing else.
#
# --spinel DIR takes Spinel from a checkout of the release, instead of cloning it from GitHub.
# --repo OWNER/NAME takes it from that repository on GitHub (a fork of Spinel) rather than the one
# the README links to (matz/spinel); the README then links to it, and check clones from there.
#
# Run from anywhere; it works in the sketch folder, spms1. Needs git (to clone), diff and GNU patch
# (Git Bash on Windows has both; on macOS, brew install gpatch).

set -eu

cd "$(dirname "$0")/../spms1"
HERE=$(pwd)
PATCH=../spinel_mcu/spinel_mcu.patch
# The folders of the headers of Spinel's newlib port and of the regexp engine's shim
NL_DIR=spnl
RS_DIR=sprs
# The folder of Spinel's Windows port, for the simulators on Windows: outside the sketch, which the
# Arduino build would otherwise compile it with
WIN_DIR=../sim_spinel/win32
# The port's code the simulators take: not the compiler driver's startup, nor crypt(3), which the
# simulators answer themselves
WIN_SOURCES="sp_win32.c sp_win32_net.c sp_win32_ctx.c"

die() { echo "update.sh: $*" >&2; exit 1; }

# GNU patch, as gpatch (Homebrew's, on macOS) or as patch. The patch of macOS and BSD lacks
# --no-backup-if-mismatch and the fuzz this relies on
gnu_patch() {
  for p in gpatch patch; do
    if "$p" --version 2>/dev/null | grep -q 'GNU patch'; then PATCH_CMD=$p; return; fi
  done
  die "needs GNU patch (on macOS: brew install gpatch)"
}

# The release the README names: a tag of matz/spinel, or a commit of it (its full hash), as for a
# branch that follows Spinel's master
readme_release() {
  grep -m1 -oE 'Release: ([0-9]{4}(\.[0-9]+){2,3}|[0-9a-f]{40})' ../README.md | cut -d' ' -f2
}
# The repository of that release, from its link (matz/spinel, or a fork's OWNER/spinel)
readme_repo() {
  grep -m1 -E 'Release: ' ../README.md | sed -nE 's|.*<https://github.com/([^/]+/[^/]+)/tree/.*|\1|p'
}

# The runtime files of the sketch folder itself, without the .orig copies and the .inc headers
vendored() {
  for f in sp_*.c sp_*.h re_*.c re_*.h *.inc unicase.c unicase.h spinel_rt.h spinel_rt_*.h mruby_shim.h; do
    [ -f "$f" ] || continue
    case $f in spinel_rt_mcu_*) continue ;; esac   # the MCU's own
    case $f in *_inc.h) continue ;; esac
    echo "$f"
  done
}

# The headers of folder $1 of Spinel's lib, as paths under it, one a line
headers_of() {
  (cd "$1" && find . -name '*.h' | sed 's|^\./||' | sort)
}

# The path from a file at path $1 (under some folder) up to that folder: "", "../", "../../"
up_of() {
  echo "$1" | sed -e 's|[^/]*$||' -e 's|[^/][^/]*/|../|g'
}

# Writes file $1 to $2 in the sketch's form. $3 is put before the name of a header of the port
# (spnl/...) and $4 before one of the shim (sprs/...) where the file includes it; $5 is "root" for
# a runtime file of the sketch folder, whose <termios.h> is the port's too.
in_form() {
  {
    printf '%s\n' 's|#include "\([A-Za-z0-9_]*\)\.inc"|#include "\1_inc.h"|'
    for h in $NL_HEADERS; do
      e=$(echo "$h" | sed 's/[.]/\\./g')
      printf '%s\n' "s|#include <$e>|#include \"$3$h\"|"
    done
    [ "$5" != root ] || printf '%s\n' "s|#include <termios\\.h>|#include \"${3}termios.h\"|"
    for h in $RS_HEADERS; do
      e=$(echo "$h" | sed 's/[.]/\\./g')
      printf '%s\n' "s|#include [<\"]$e[>\"]|#include \"$4$h\"|"
    done
  } > "$FORM_SED"
  sed -f "$FORM_SED" "$1" > "$2"
}

# Reads the header lists of the lib in $LIB
form_lists() {
  NL_HEADERS=$(headers_of "$LIB/newlib" | grep -v '^sp_newlib_config\.h$')
  RS_HEADERS=$(headers_of "$LIB/regexp/shim")
  FORM_SED=$(mktemp)
}

# The header the runtime includes for <$2> (a header of the port, or termios.h), in folder $1: on
# the device the port's ($3, from $NL_DIR/newlib), elsewhere the computer's own
port_header_text() {
  up=$(up_of "$2")
  echo "/* $NL_DIR/$2 -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)"
  echo "   Spinel's lib/newlib/$3, which reads the C library's own and adds what newlib leaves out;"
  echo "   elsewhere (the simulators) the computer's own <$2>. Do not edit. */"
  echo "#if defined(ARDUINO) || defined(PICO_ON_DEVICE)"
  echo "#include \"${up}newlib/$3\""
  echo "#else"
  echo "#include <$2>"
  echo "#endif"
}

# Writes the header folders $NL_DIR and $RS_DIR into $1 from $LIB, in the sketch's form
write_header_dirs() {
  rm -rf "$1/$NL_DIR" "$1/$RS_DIR"
  for h in $NL_HEADERS sp_newlib_config.h; do
    mkdir -p "$1/$NL_DIR/newlib/$(dirname "$h")"
    in_form "$LIB/newlib/$h" "$1/$NL_DIR/newlib/$h" "$(up_of "$h")" "" ""
  done
  for h in $NL_HEADERS; do
    mkdir -p "$1/$NL_DIR/$(dirname "$h")"
    port_header_text "$1/$NL_DIR" "$h" "$h" > "$1/$NL_DIR/$h"
  done
  port_header_text "$1/$NL_DIR" termios.h sys/termios.h > "$1/$NL_DIR/termios.h"
  for h in $RS_HEADERS; do
    mkdir -p "$1/$RS_DIR/$(dirname "$h")"
    up=$(up_of "$h")
    in_form "$LIB/regexp/shim/$h" "$1/$RS_DIR/$h" "../$up$NL_DIR/" "$up" ""
  done
}

# Writes $WIN_DIR into $1 (a folder in place of it) from $LIB: the headers of Spinel's Windows port
# (lib/win32) and the code behind them, as released
write_win_dir() {
  rm -rf "$1"
  for h in $(headers_of "$LIB/win32" | grep -v '^sp_win32_driver\.h$') $WIN_SOURCES; do
    mkdir -p "$1/$(dirname "$h")"
    cp "$LIB/win32/$h" "$1/$h"
  done
}

# The .inc header of NAME.inc: NAME_inc.h, the same text under a name the Arduino build copies with
# the sketch (it leaves .inc files behind). The runtime includes these in the sketch's form.
inc_header_text() {
  echo "/* ${1%.inc}_inc.h -- for the MCU: Spinel's $1 under a name the Arduino build copies with the"
  echo "   sketch (it leaves .inc files behind), made by spinel_mcu/update.sh. Do not edit. */"
  cat "$1"
}
make_inc_headers() {
  rm -f ./*_inc.h
  for f in *.inc; do
    [ -f "$f" ] && inc_header_text "$f" > "${f%.inc}_inc.h"
  done
  return 0
}

# The runtime files of Spinel's lib, one path a line
upstream_files() {
  for p in "$LIB"/*.[ch] "$LIB"/*.inc "$LIB"/regexp/*.[ch] "$LIB"/regexp/*.inc "$LIB"/newlib/*.c; do
    [ -f "$p" ] && echo "$p"
  done
}

# Where NAME is in Spinel's lib, or nothing
upstream_path() {
  for d in "$LIB" "$LIB/regexp" "$LIB/newlib"; do
    case $d/$1 in "$LIB/newlib/"*.h) continue ;; esac   # the port's headers are in $NL_DIR
    if [ -f "$d/$1" ]; then echo "$d/$1"; return; fi
  done
}

# Sets LIB to the lib folder of release $1, from --spinel DIR or a clone
fetch() {
  if [ -n "$SPINEL_DIR" ]; then
    LIB="$SPINEL_DIR/lib"
    [ -d "$LIB" ] || die "no lib folder in $SPINEL_DIR"
    case $1 in
      *.*) if have=$(git -C "$SPINEL_DIR" describe --tags --exact-match 2>/dev/null) && [ "$have" != "$1" ]; then
             die "$SPINEL_DIR is at $have, not $1"
           fi ;;
      *) if have=$(git -C "$SPINEL_DIR" rev-parse HEAD 2>/dev/null) && [ "$have" != "$1" ]; then
           die "$SPINEL_DIR is at $have, not $1"
         fi ;;
    esac
  else
    TMP=$(mktemp -d)
    trap 'rm -rf "$TMP"' EXIT
    echo "Cloning Spinel $1 from $REPO"
    # (fetched by name, so that a commit's hash does as well as a tag)
    { git init -q "$TMP/spinel" &&
      git -C "$TMP/spinel" fetch -q --depth 1 "https://github.com/$REPO.git" "$1" &&
      git -C "$TMP/spinel" checkout -q FETCH_HEAD; } 2>/dev/null ||
      die "cannot clone Spinel $1"
    LIB="$TMP/spinel/lib"
    # spinel_rt_responds_generated.h is made by Spinel's make, not kept in its git: made here the same way
    if [ ! -f "$LIB/spinel_rt_responds_generated.h" ] && [ -f "$TMP/spinel/tools/gen_respond_to_tables.rb" ]; then
      command -v ruby > /dev/null || die "ruby is needed to make spinel_rt_responds_generated.h"
      (cd "$TMP/spinel" && ruby tools/gen_respond_to_tables.rb > lib/spinel_rt_responds_generated.h) ||
        die "cannot make spinel_rt_responds_generated.h"
    fi
  fi
}

# Writes the patch from NAME.orig and NAME, labeled a/NAME and b/NAME for patch -p1
save() {
  make_inc_headers
  : > "$PATCH.tmp"
  for o in *.orig; do
    [ -f "$o" ] || continue
    f=${o%.orig}
    diff -u --label "a/$f" --label "b/$f" "$o" "$f" >> "$PATCH.tmp" || [ $? -eq 1 ] ||
      die "diff failed on $f"
  done
  mv "$PATCH.tmp" "$PATCH"
  echo "Wrote $PATCH ($(grep -c '^@@' "$PATCH") hunks in $(grep -c '^+++ ' "$PATCH") files)"
}

# Files of Spinel's lib that are not in the sketch
new_upstream() {
  for p in $(upstream_files); do
    f=$(basename "$p")
    [ -f "$f" ] || echo "$f"
  done
}

update() {
  tag=$1
  gnu_patch
  fetch "$tag"

  form_lists
  added=$(new_upstream)
  removed=
  for f in $(vendored); do
    p=$(upstream_path "$f")
    if [ -z "$p" ]; then removed="$removed $f"; rm -f "$f" "$f.orig"; continue; fi
    in_form "$p" "$f" "$NL_DIR/" "$RS_DIR/" root
    [ -f "$f.orig" ] && cp "$f" "$f.orig"
  done
  for f in $added; do in_form "$(upstream_path "$f")" "$f" "$NL_DIR/" "$RS_DIR/" root; done
  write_header_dirs .
  write_win_dir "$WIN_DIR"
  rm -f "$FORM_SED"
  make_inc_headers
  find . -maxdepth 1 -name '*.rej' -exec rm {} +

  status=0
  echo "Applying $PATCH"
  "$PATCH_CMD" -s -p1 --no-backup-if-mismatch < "$PATCH" || status=1

  old=$(readme_release)
  oldrepo=$(readme_repo)
  if [ "$oldrepo" != "$REPO" ]; then
    sed -i.bak "s|github.com/$oldrepo/tree/|github.com/$REPO/tree/|g" ../README.md ../README.ja.md && rm -f ../README.md.bak ../README.ja.md.bak
    echo "README.md and README.ja.md now name $REPO (was $oldrepo)"
  fi
  if [ "$old" != "$tag" ]; then
    sed -i.bak "s/$(echo "$old" | sed 's/\./\\./g')/$tag/g" ../README.md ../README.ja.md && rm -f ../README.md.bak ../README.ja.md.bak
    echo "README.md and README.ja.md now name $tag (was $old)"
  fi

  [ -z "$removed" ] || echo "Not in $tag any more, removed:$removed"
  [ -z "$added" ] || { echo "New in $tag, copied in:"; echo "$added" | sed 's/^/  /'; }

  if [ $status -ne 0 ]; then
    echo "Some hunks did not apply; they are in:"
    find . -maxdepth 1 -name '*.rej' | sed 's|^\./|  |'
    echo "Make the changes by hand, delete the .rej files, then: sh spinel_mcu/update.sh save"
    exit 1
  fi
  save
  echo "Next: regenerate spms1_main.c (sh sim_render/build.sh), compare with CRuby"
  echo "(sh sim_render/compare_with_cruby.sh), build for the device, and check .time_critical"
}

check() {
  tag=$(readme_release)
  REPO=$(readme_repo)
  gnu_patch
  fetch "$tag"
  bad=0

  # Each runtime file is the release, or the release with the patch applied
  WORK=$(mktemp -d)
  form_lists
  trap 'rm -rf "$WORK" "$FORM_SED" ${TMP:+"$TMP"}' EXIT
  for f in $(vendored); do
    p=$(upstream_path "$f")
    if [ -z "$p" ]; then echo "Not in Spinel $tag: $f"; bad=1; continue; fi
    in_form "$p" "$WORK/$f" "$NL_DIR/" "$RS_DIR/" root
    if [ -f "$f.orig" ]; then
      cmp -s "$WORK/$f" "$f.orig" || { echo "$f.orig is not Spinel $tag's in the sketch's form"; bad=1; }
    fi
  done
  if (cd "$WORK" && "$PATCH_CMD" -s -p1 --no-backup-if-mismatch -r - < "$HERE/$PATCH" > /dev/null); then
    for f in $(vendored); do
      cmp -s "$WORK/$f" "$f" || { echo "$f is not Spinel $tag's with $PATCH applied"; bad=1; }
    done
  else
    echo "$PATCH does not apply to Spinel $tag"; bad=1
  fi

  # The header folders are Spinel's, in the sketch's form, and nothing else
  mkdir -p "$WORK/dirs"
  write_header_dirs "$WORK/dirs"
  for dir in $NL_DIR $RS_DIR; do
    diff -r "$WORK/dirs/$dir" "$dir" > /dev/null 2>&1 || { echo "$dir is not Spinel $tag's in the sketch's form"; bad=1; }
  done
  write_win_dir "$WORK/win32"
  diff -r "$WORK/win32" "$WIN_DIR" > /dev/null 2>&1 || { echo "$WIN_DIR is not Spinel $tag's lib/win32"; bad=1; }

  # The patch and the .orig copies name the same files, so that "save" writes this patch again
  for f in $(sed -n 's|^+++ b/||p' "$PATCH"); do
    [ -f "$f.orig" ] || { echo "$PATCH changes $f, which has no $f.orig"; bad=1; }
  done
  for o in *.orig; do
    [ -f "${o%.orig}" ] || { echo "$o has no ${o%.orig}"; bad=1; }
  done

  # Each .inc file has its header, the same text, and no header is left over
  for f in *.inc; do
    [ -f "$f" ] || continue
    inc_header_text "$f" | cmp -s - "${f%.inc}_inc.h" || { echo "${f%.inc}_inc.h is not $f (sh spinel_mcu/update.sh save)"; bad=1; }
  done
  for h in *_inc.h; do
    [ -f "$h" ] || continue
    [ -f "${h%_inc.h}.inc" ] || { echo "$h has no ${h%_inc.h}.inc"; bad=1; }
  done

  added=$(new_upstream)
  [ -z "$added" ] || { echo "In Spinel $tag, not in the sketch:"; echo "$added" | sed 's/^/  /'; bad=1; }

  if [ $bad -ne 0 ]; then exit 1; fi
  echo "The runtime is Spinel $tag in the sketch's form with $PATCH applied"
}

cmd=${1:-}
[ $# -gt 0 ] && shift
TAG=
SPINEL_DIR=
REPO=
TMP=
while [ $# -gt 0 ]; do
  case "$1" in
    --spinel) [ $# -ge 2 ] || die "--spinel needs a folder"; SPINEL_DIR=$2; shift 2 ;;
    --repo) [ $# -ge 2 ] || die "--repo needs OWNER/NAME"; REPO=$2; shift 2 ;;
    -*) die "unknown option $1" ;;
    *) [ -z "$TAG" ] || die "one release only"; TAG=$1; shift ;;
  esac
done

case "$cmd" in
  update) [ -n "$TAG" ] || die "usage: update.sh update TAG [--repo OWNER/NAME] [--spinel DIR]"
          [ -n "$REPO" ] || REPO=$(readme_repo); update "$TAG" ;;
  save) save ;;
  check) check ;;
  *) die "usage: update.sh update TAG [--repo OWNER/NAME] [--spinel DIR] | save | check [--spinel DIR]" ;;
esac
