#!/usr/xpg4/bin/sh
# Exercise the actual packaged binary on a local, private test tree.
set -eu
LD_PRELOAD=
LD_LIBRARY_PATH=
unset LD_PRELOAD LD_LIBRARY_PATH
rsync=${SST_PREFIX:-/opt/sst}/bin/rsync
version=$("$rsync" --version)
case "$version" in *"version 3.5.2 "*|*"version  3.5.2 "*) ;; *) exit 1 ;; esac
umask 077
base=${TMPDIR:-/var/tmp}/rsync-check.$$
case "$base" in /*) ;; *) exit 1 ;; esac
mkdir "$base"
trap 'rm -rf "$base"' 0
mkdir "$base/src" "$base/src/sub" "$base/dst"
cd "$base"
printf '%s\n' 'first' >src/sub/data
chmod 640 src/sub/data
touch -t 202001020304.00 src/sub/data
ln -s sub/data src/alias
ln src/sub/data src/hard
"$rsync" -rltpH src/ dst/
cmp src/sub/data dst/sub/data
test -f dst/hard
test ! -L dst/hard
test "$(ls -di dst/sub/data | awk '{print $1}')" = "$(ls -di dst/hard | awk '{print $1}')"
test -L dst/alias
cmp src/sub/data dst/alias
test "$(LC_ALL=C ls -ld dst/sub/data | cut -c1-10)" = '-rw-r-----'
newer=$(find src/sub/data -newer dst/sub/data -print)
test -z "$newer"
newer=$(find dst/sub/data -newer src/sub/data -print)
test -z "$newer"
printf '%s\n' 'updated data' >src/sub/data
printf '%s\n' 'obsolete' >dst/removed
"$rsync" -rltpH --delete src/ dst/
cmp src/sub/data dst/sub/data
test -f dst/hard
test ! -L dst/hard
test "$(ls -di dst/sub/data | awk '{print $1}')" = "$(ls -di dst/hard | awk '{print $1}')"
test ! -f dst/removed
test -L dst/alias
cd /
echo "PASS: rsync local recursion, hard links, symlinks, permissions, timestamps, updates and deletion"
