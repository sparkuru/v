#!/usr/bin/env bash
# Run in a fresh local directory. The remote path is relative to the dev home.
set -eo pipefail
remote=${1:?Expected AppData/Local/Temp/hywMovie-...}
[[ $remote =~ ^AppData/Local/Temp/hywMovie-[a-zA-Z0-9_-]+$ ]] || exit 2
here=$(cd "$(dirname "$0")" && pwd)
SKILL_DIR=${SKILL_DIR:-$HOME/.codex/skills/remote-server-task}
source "$SKILL_DIR/references/sshx.sh"
PROFILE=${PROFILE:-/tmp/tmp/ssh.json}
count=$(python3 -c 'import json,sys; print(len(json.load(open(sys.argv[1],encoding="utf8"))))' "$here/expressions.json")
sshx put "$PROFILE" "$here/splitfilm.ps1" "$remote/splitfilm.ps1" scp
for ((i=0;i<count;i++)); do
    len=$(sshx connect "$PROFILE" "powershell -NoProfile -ExecutionPolicy Bypass -File $remote/splitfilm.ps1 $i" | tr -d '\r')
    [[ $len =~ ^[0-9]+$ && $len -gt 1024 ]] || exit 1
    echo "clip$i.mp4 ($len bytes)"
    : > "clip$i.partial"
    for ((j=0;j*200000<len;j++)); do
        sshx get "$PROFILE" "chunk$i-$j" "$remote/chunk$i-$j" scp
        cat "chunk$i-$j" >> "clip$i.partial"
    done
    test "$(stat -c %s "clip$i.partial")" = "$len"
    mv "clip$i.partial" "clip$i.mp4"
    sshx get "$PROFILE" "pts$i.csv" "$remote/pts$i.csv" scp
    ffprobe -v error -show_entries stream=nb_frames -of csv=p=0 "clip$i.mp4"
done
