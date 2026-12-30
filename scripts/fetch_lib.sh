# Shared by fetch_sdl2.sh, fetch_wgpu.sh and fetch_dxc.sh (sourced; the caller sets $here to the repo root).
# Two things on top of a plain curl call (docs/fetch-retry.md):
#  1. A download is tried again several times with a pause, because GitHub's release servers time out now and then
#     (HTTP 504) for some players.
#  2. A file that the player saved by hand into <repo>/downloads/ (under the exact name from the URL) is used instead of
#     downloading, when its SHA-256 is the expected one.

# Everything is loaded and unpacked in a folder of its own, third_party/.<name>-new-<number>, and gets its real name only when it
# is complete. setup.sh asks for one file in the real folder: a setup that was closed while unpacking left half a library there,
# and every later setup took it for finished.
fetch_begin() { # <name>: sets $final and $target
  final="$here/third_party/$1"
  # Only discard a staging directory whose owner has gone away.
  for fd_stage in "$here/third_party/.$1-new-"*; do
    [ -d "$fd_stage" ] && [ ! -L "$fd_stage" ] || continue
    fd_pid=${fd_stage##*-}
    case "$fd_pid" in ''|*[!0-9]*) continue ;; esac
    if [ "$fd_pid" = "$$" ] || ! kill -0 "$fd_pid" 2>/dev/null; then
      rm -rf "$fd_stage" 2>/dev/null || true
    fi
  done
  target="$here/third_party/.$1-new-$$"
  mkdir -p "$here/third_party"
  mkdir "$target"
}
fetch_finish() (
  # A second setup may have finished the same download in the meantime.
  # Use a rename, never mv into an existing directory. The lock is released
  # by the operating system even if setup is interrupted.
  cd "$here/third_party" || exit 1
  for candidate in python3 python "py -3"; do
    if $candidate -I -c 'import sys; sys.exit(sys.version_info < (3,))' >/dev/null 2>&1; then
      $candidate -I - "${target##*/}" "${final##*/}" <<'PY'
import os, shutil, sys, time
from pathlib import Path
stage, dest = map(Path, sys.argv[1:])
with open("." + dest.name + ".install.lock", "a+b") as lock:
    if os.name == "nt":
        import msvcrt
        lock.seek(0)
        msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
    else:
        import fcntl
        fcntl.flock(lock, fcntl.LOCK_EX)
    if dest.is_symlink() or getattr(dest, "is_junction", lambda: False)():
        raise SystemExit("Refusing to replace a linked library folder: " + dest.name)
    # A virus scanner can hold new files for a moment.
    for attempt in range(10):
        try:
            if dest.exists():
                shutil.rmtree(dest)
            stage.rename(dest)
            break
        except PermissionError:
            if attempt == 9:
                raise
            time.sleep(1)
PY
      exit $?
    fi
  done
  echo "Python 3 is needed to install $final" >&2
  exit 1
)

# SHA-256 of a file: sha256sum on Linux, Git Bash and BusyBox, shasum on macOS, Python as the last resort.
# The hash runs inside the file's folder with the plain file name: Git Bash does not turn a path that holds an apostrophe
# ("D:/Sam's Games/...") into a Windows path for a program that is not a bash one, so BusyBox's sha256sum could not open it
# (a player's build stopped at "wrong SHA-256").
fetch_sha256() {
  fs_dir=$(dirname "$1"); fs_name=$(basename "$1")
  if command -v sha256sum > /dev/null; then (cd "$fs_dir" && sha256sum "$fs_name") | cut -d' ' -f1
  elif command -v shasum > /dev/null; then (cd "$fs_dir" && shasum -a 256 "$fs_name") | cut -d' ' -f1
  else (cd "$fs_dir" && python -I -c "import hashlib,sys;print(hashlib.sha256(open(sys.argv[1],'rb').read()).hexdigest())" "$fs_name"); fi
}

# Keeps a complete download for the next version. That it cannot be kept is no fault.
fetch_keep() {
  [ "${PS2_KEEP_DOWNLOADS:-}" = 1 ] && [ "$(fetch_sha256 "$fd_dir/$fd_out")" = "$fd_sha" ] || return 0
  { mkdir -p "$here/../downloads" && cp "$fd_dir/$fd_out" "$here/../downloads/$fd_name.part-$$" &&
    mv -f "$here/../downloads/$fd_name.part-$$" "$here/../downloads/$fd_name"; } 2> /dev/null || true
}

# fetch_step <number 0 to 1> <words>: a line for a launcher that shows the progress of the setup (PS2_PROGRESS=1)
fetch_step() { [ "${PS2_PROGRESS:-}" != 1 ] || printf 'progress %s %s\n' "$1" "$2"; }

# fetch_download <label> <folder> <file name to write there> <url> <expected sha256>
# Returns 0 when <folder>/<file name> exists afterwards, 1 (after a message that says what to do by hand) when not.
# curl runs inside <folder> with a plain file name: curl from Git for Windows reads its command line in the ANSI code page
# and cannot open a folder with letters outside it (fetch_wgpu.sh).
fetch_download() {
  fd_label=$1; fd_dir=$2; fd_out=$3; fd_url=$4; fd_sha=$5
  fd_name=${fd_url##*/}
  fd_hand="$here/downloads/$fd_name"
  # A launcher that keeps the sources of each version in a folder of its own asks for the downloads to stay beside them.
  if [ "${PS2_KEEP_DOWNLOADS:-}" = 1 ] && [ ! -f "$fd_hand" ]; then
    fd_kept="$here/../downloads/$fd_name"
    if [ -f "$fd_kept" ] && [ "$(fetch_sha256 "$fd_kept")" = "$fd_sha" ] && cp "$fd_kept" "$fd_dir/$fd_out"; then
      echo "$fd_label: already downloaded"
      return 0
    fi
  fi
  if [ -f "$fd_hand" ]; then
    if [ "$(fetch_sha256 "$fd_hand")" = "$fd_sha" ] && cp "$fd_hand" "$fd_dir/$fd_out"; then
      echo "$fd_label: using the file you saved by hand: $fd_hand"
      return 0
    fi
    echo "$fd_label: ignoring $fd_hand (it is not the expected file); downloading instead" >&2
  fi
  # --retry-all-errors needs curl 7.71 (2020); an older curl (Windows 10's own) still retries timeouts and HTTP 5xx with --retry.
  fd_flags="--retry 5 --retry-delay 5 --connect-timeout 30 --speed-limit 1000 --speed-time 60"
  if { curl --help all 2> /dev/null || curl --help 2> /dev/null; } | grep -q -e '--retry-all-errors'; then
    fd_flags="$fd_flags --retry-all-errors"
  fi
  # shellcheck disable=SC2086
  if (cd "$fd_dir" && curl -fL $fd_flags -o "$fd_out" "$fd_url"); then fetch_keep; return 0; fi
  rm -f "$fd_dir/$fd_out"
  fd_show="$here/downloads"
  if command -v cygpath > /dev/null; then fd_show=$(cygpath -w "$fd_show"); fi
  echo "$fd_label: download failed: $fd_url" >&2
  echo "  To get it by hand: open that link in a browser, save the file as $fd_name, put it into $fd_show, then run this again (in the app: press Try again)." >&2
  return 1
}

# fetch_unzip <folder> <zip in it> [<folder in it to unpack into>]
# MinGit has no unzip. Windows' own tar.exe reads zip files, but Git Bash finds its GNU tar first, which does not, so tar.exe is named by its
# place. It runs inside the folder with plain file names (see fetch_download).
# -m: some drives (exFAT, SD cards) cannot set a file's time, and tar then ends with an error. GNU's and BSD's tar both know it.
fetch_unzip() {
  fu_into=${3:-.}
  mkdir -p "$1/$fu_into" || return 1
  if command -v unzip > /dev/null; then (cd "$1" && unzip -o -q "$2" -d "$fu_into"); return; fi
  fu_tar=${SYSTEMROOT:-${WINDIR:-}}/System32/tar.exe
  [ -f "$fu_tar" ] || fu_tar=tar
  (cd "$1" && "$fu_tar" -xmf "$2" -C "$fu_into")
}
