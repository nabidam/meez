# Source this in every walkthrough shell.
A=/mnt/data/projects/hyprboard/artifacts/m4-walkthrough-2026-12-25/live
T=$(cat "$A/tmp-root.txt")
P="$T/meez-0.1.0"
export A T P
export XDG_CONFIG_HOME="$T/config" XDG_DATA_HOME="$T/data" XDG_CACHE_HOME="$T/cache" XDG_STATE_HOME="$T/state"
export XDG_RUNTIME_DIR=/run/user/1000
export WAYLAND_DISPLAY=wayland-1
export HYPRLAND_INSTANCE_SIGNATURE=$(basename "$(ls -td /run/user/1000/hypr/*/ | head -1)")
export YDOTOOL_SOCKET=/run/user/1000/.ydotool_socket
export QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1
