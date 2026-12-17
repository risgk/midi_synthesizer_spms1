#!/bin/sh
# Keeps the Spinel runtime in the sketch folder in step with a Spinel release.
#
# The runtime files (sp_*.[ch], re_*.[ch], the .inc files they include, unicase.[ch], spinel_rt.h,
# mruby_shim.h) are all of Spinel's lib (lib/*.[ch], lib/*.inc and the same in lib/regexp) as
# released. Each one changed for the MCU sits next to its released copy, "NAME.orig", and the
# changes are kept as one patch, "spinel_mcu/spinel_mcu.patch".
# The MCU's own additions live in "spinel_rt_mcu_*.h", which spinel_rt.h includes, so the patch
# stays small. The files that need POSIX are left out whole with SPINEL_BARE_METAL (sp_types.h).
#
# A derived file is a released file with a patch of its own, kept apart from the released one
# rather than in it: "sp_cold_bare_metal.c" is "sp_cold.c" with
# "spinel_mcu/sp_cold_bare_metal.patch" applied, built instead of it for the MCU. update and check
# make and check it as they do the runtime files, and save writes its patch too.
#
#   sh spinel_mcu/update.sh update TAG [--repo OWNER/NAME] [--spinel DIR]
#       Takes release TAG (or a commit of Spinel, by its full hash): copies its runtime files in, applies the patch to them, and names the
#       release in the READMEs. A hunk that no longer applies is left in NAME.rej, to be carried
#       over by hand; then "save". Files the release adds to its lib are copied in too, and
#       listed: one that needs POSIX is to be left out with SPINEL_BARE_METAL, as sp_net.c is
#       (copy it to NAME.orig first, then "save"). Files it no longer has are removed.
#   sh spinel_mcu/update.sh save
#       Writes the patch again from NAME.orig and NAME, after a change made by hand. To change a
#       file that has no NAME.orig yet, copy it to NAME.orig first.
#   sh spinel_mcu/update.sh check [--spinel DIR]
#       Checks that the runtime files are the release the README names with the patch applied,
#       and nothing else.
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
# Derived files, DERIVED=RELEASED a pair, each with the patch ../spinel_mcu/DERIVED-without-extension.patch
DERIVED="sp_cold_bare_metal.c=sp_cold.c"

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
  grep -m1 -oE 'Release: ([0-9]{4}\.[0-9]{2}\.[0-9]{2}|[0-9a-f]{40})' ../README.md | cut -d' ' -f2
}
# The repository of that release, from its link (matz/spinel, or a fork's OWNER/spinel)
readme_repo() {
  grep -m1 -E 'Release: ' ../README.md | sed -nE 's|.*<https://github.com/([^/]+/[^/]+)/tree/.*|\1|p'
}

# The runtime files of the sketch, without the .orig copies, the derived files and the .inc headers
vendored() {
  for f in sp_*.c sp_*.h re_*.c re_*.h *.inc unicase.c unicase.h spinel_rt.h spinel_rt_*.h mruby_shim.h; do
    [ -f "$f" ] || continue
    case $f in spinel_rt_mcu_*) continue ;; esac   # the MCU's own
    case " $DERIVED " in *" $f="*) continue ;; esac
    case $f in *_inc.h) continue ;; esac
    echo "$f"
  done
}

# The .inc header of NAME.inc: NAME_inc.h, the same text under a name the Arduino build copies with
# the sketch (it leaves .inc files behind). spinel_mcu.patch makes the runtime include these.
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

# The patch of a derived file
derived_patch() {
  echo "../spinel_mcu/${1%.*}.patch"
}

# Makes derived file $1 in folder $3 from the released file $2 there; fails if a hunk does not apply
derive() {
  cp "$3/$2" "$3/$1"
  (cd "$3" && "$PATCH_CMD" -s --no-backup-if-mismatch "$1" < "$HERE/$(derived_patch "$1")")
}

# The runtime files of Spinel's lib, one path a line
upstream_files() {
  for p in "$LIB"/*.[ch] "$LIB"/*.inc "$LIB"/regexp/*.[ch] "$LIB"/regexp/*.inc; do
    [ -f "$p" ] && echo "$p"
  done
}

# Where NAME is in Spinel's lib, or nothing
upstream_path() {
  for d in "$LIB" "$LIB/regexp"; do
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
    f=${o%.orig}
    diff -u --label "a/$f" --label "b/$f" "$o" "$f" >> "$PATCH.tmp" || [ $? -eq 1 ] ||
      die "diff failed on $f"
  done
  mv "$PATCH.tmp" "$PATCH"
  echo "Wrote $PATCH ($(grep -c '^@@' "$PATCH") hunks in $(grep -c '^+++ ' "$PATCH") files)"
  for pair in $DERIVED; do
    d=${pair%%=*}; base=${pair#*=}
    released=$base; [ -f "$base.orig" ] && released=$base.orig
    p=$(derived_patch "$d")
    diff -u --label "a/$d" --label "b/$d" "$released" "$d" > "$p" || [ $? -eq 1 ] ||
      die "diff failed on $d"
    echo "Wrote $p ($(grep -c '^@@' "$p") hunks)"
  done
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

  added=$(new_upstream)
  removed=
  for f in $(vendored); do
    p=$(upstream_path "$f")
    if [ -z "$p" ]; then removed="$removed $f"; rm -f "$f" "$f.orig"; continue; fi
    cp "$p" "$f"
    [ -f "$f.orig" ] && cp "$p" "$f.orig"
  done
  for f in $added; do cp "$(upstream_path "$f")" "$f"; done
  make_inc_headers
  find . -maxdepth 1 -name '*.rej' -exec rm {} +

  status=0
  echo "Applying $PATCH"
  "$PATCH_CMD" -s -p1 --no-backup-if-mismatch < "$PATCH" || status=1
  for pair in $DERIVED; do
    d=${pair%%=*}; base=${pair#*=}
    p=$(upstream_path "$base")
    [ -n "$p" ] || { echo "$base is not in $tag any more: $d left as it was"; continue; }
    echo "Making $d from $base and $(derived_patch "$d")"
    WORKD=$(mktemp -d); cp "$p" "$WORKD/$base"
    if derive "$d" "$base" "$WORKD"; then cp "$WORKD/$d" "$d"; else cp "$WORKD/$d" "$d"; cp "$WORKD/$d.rej" . 2>/dev/null; status=1; fi
    rm -rf "$WORKD"
  done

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
  [ -z "$added" ] || { echo "New in $tag, copied in (one that needs POSIX is to be left out with SPINEL_BARE_METAL):"; echo "$added" | sed 's/^/  /'; }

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
  trap 'rm -rf "$WORK" ${TMP:+"$TMP"}' EXIT
  for f in $(vendored); do
    p=$(upstream_path "$f")
    if [ -z "$p" ]; then echo "Not in Spinel $tag: $f"; bad=1; continue; fi
    if [ -f "$f.orig" ]; then
      cmp -s "$p" "$f.orig" || { echo "$f.orig is not Spinel $tag's"; bad=1; }
    fi
    cp "$p" "$WORK/$f"
  done
  if (cd "$WORK" && "$PATCH_CMD" -s -p1 --no-backup-if-mismatch -r - < "$HERE/$PATCH" > /dev/null); then
    for f in $(vendored); do
      cmp -s "$WORK/$f" "$f" || { echo "$f is not Spinel $tag's with $PATCH applied"; bad=1; }
    done
  else
    echo "$PATCH does not apply to Spinel $tag"; bad=1
  fi

  # Each derived file is its released file with its patch applied
  for pair in $DERIVED; do
    d=${pair%%=*}; base=${pair#*=}
    p=$(upstream_path "$base")
    [ -n "$p" ] || { echo "Not in Spinel $tag: $base, from which $d is made"; bad=1; continue; }
    mkdir -p "$WORK/derived"; cp "$p" "$WORK/derived/$base"
    if derive "$d" "$base" "$WORK/derived" > /dev/null 2>&1; then
      cmp -s "$WORK/derived/$d" "$d" || { echo "$d is not Spinel $tag's $base with $(derived_patch "$d") applied"; bad=1; }
    else
      echo "$(derived_patch "$d") does not apply to Spinel $tag's $base"; bad=1
    fi
  done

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
  echo "The runtime is Spinel $tag with $PATCH applied, and its derived files with theirs"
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
