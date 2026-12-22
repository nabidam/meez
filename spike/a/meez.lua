-- Spike A rule. Paste or require after your normal startup rules.
-- Replace DP-1 with the output from: hyprctl monitors -j | jq -r '.[0].name'
local monitor = "DP-1"

hl.window_rule({
    name = "meez-home",
    match = { class = "^(meez)$", title = "^Meez$" },
    workspace = "name:home silent",
    monitor = monitor,
    fullscreen = true,
    no_initial_focus = true,
    suppress_event = "activate activatefocus",
    no_blur = true, no_dim = true, no_shadow = true, no_border = true,
    decorate = false,
})

hl.workspace_rule({
    workspace = "name:home", persistent = true,
    gaps_in = 0, gaps_out = 0, no_border = true, no_rounding = true,
    no_shadow = true, decorate = false,
})

-- A free key. Do not take SUPER+1 (work workspace) or SUPER+D (launcher).
-- Put meez-spike-a on PATH, or replace it with the absolute path to build/meez-spike-a.
hl.bind("SUPER + B", hl.dsp.focus({ workspace = "name:home" }))
hl.bind("SUPER + SHIFT + B", hl.dsp.exec_cmd("meez-spike-a"))
