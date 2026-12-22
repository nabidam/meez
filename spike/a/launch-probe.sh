#!/usr/bin/env bash
# Probe the old "launch on emptyn, then focus emptyn" primitive against an app that
# may already be running. This script does not implement ADR-010; it shows why the
# naive flow is unsafe. Run it on a live Hyprland session with the target app already
# open, for example: ./launch-probe.sh firefox
set -euo pipefail

if [[ $# -eq 0 ]]; then
    echo "usage: $0 <command> [args...]" >&2
    exit 2
fi

command -v hyprctl >/dev/null || { echo "hyprctl missing" >&2; exit 1; }
command -v jq >/dev/null || { echo "jq missing" >&2; exit 1; }

cmd="$*"

echo "active workspace before: $(hyprctl activeworkspace -j | jq -r '.name')"
echo "active window before:"
hyprctl activewindow -j | jq -r 'if .address then [.class, .title, .workspace.name] | @tsv else "(none)" end'

hyprctl dispatch exec "[workspace emptyn silent] $cmd" >/dev/null
sleep 3

echo
echo "active workspace after: $(hyprctl activeworkspace -j | jq -r '.name')"
echo "clients after (class, workspace, title):"
hyprctl clients -j | jq -r '.[] | [.class, .workspace.name, .title] | @tsv' | sort
