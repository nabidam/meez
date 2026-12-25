#!/usr/bin/env python3
"""Dump the live AT-SPI tree under the meez application.

Usage: atspi_dump.py [--focused] [--json OUT]
Prints role | name | extents | actions for every descendant.
"""
import json
import sys

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi  # noqa: E402


def walk(node, depth, out):
    try:
        role = node.get_role_name()
        name = node.get_name() or ""
        try:
            ext = node.get_extents(Atspi.CoordType.SCREEN)
            extents = [ext.x, ext.y, ext.width, ext.height]
        except Exception:
            extents = None
        actions = []
        try:
            action = node.get_action_iface()
            if action:
                actions = [action.get_action_name(i)
                           for i in range(action.get_n_actions())]
        except Exception:
            pass
        states = []
        try:
            s = node.get_state_set()
            for st in (Atspi.StateType.FOCUSED, Atspi.StateType.FOCUSABLE,
                       Atspi.StateType.SELECTED, Atspi.StateType.SHOWING,
                       Atspi.StateType.VISIBLE):
                if s.contains(st):
                    states.append(st.value_nick)
        except Exception:
            pass
        out.append({
            "depth": depth,
            "role": role,
            "name": name,
            "extents": extents,
            "actions": actions,
            "states": states,
            "description": (node.get_description() or ""),
        })
        for i in range(node.get_child_count()):
            child = node.get_child_at_index(i)
            if child is not None:
                walk(child, depth + 1, out)
    except Exception as exc:  # a dying window can drop a node mid-walk
        out.append({"depth": depth, "role": "error", "name": str(exc)})


def main():
    desktop = Atspi.get_desktop(0)
    apps = []
    for i in range(desktop.get_child_count()):
        app = desktop.get_child_at_index(i)
        if app is None:
            continue
        try:
            name = app.get_name() or ""
        except Exception:
            continue
        apps.append((name, app))
    wanted = [a for a in apps if "meez" in a[0].lower()]
    if not wanted:
        print("no meez application on the accessibility bus; apps: %s"
              % ", ".join(n for n, _ in apps), file=sys.stderr)
        return 2
    out = []
    for name, app in wanted:
        out.append({"app": name})
        walk(app, 0, out)
    print(json.dumps(out, indent=1, ensure_ascii=False))


if __name__ == "__main__":
    sys.exit(main())
