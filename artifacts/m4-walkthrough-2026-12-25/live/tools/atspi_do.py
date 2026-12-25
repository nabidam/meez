#!/usr/bin/env python3
"""Drive the live meez window over AT-SPI.

Commands:
  list [ROLE] [SUBSTR]          print matching nodes (role, name, actions, extents)
  press ROLE NAME [INDEX]       invoke the Press action on a matching node
  focus ROLE NAME [INDEX]       give a matching node keyboard focus
  type ROLE NAME TEXT           replace a matching editable/text field's content
  text ROLE NAME                print a matching node's text value
  focused                       print role/name/states of the focused node
  mark ROLE NAME                print SELECTED state of matching nodes

ROLE is case-insensitive. NAME matches exactly first, then as a substring.
"""
import sys

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi  # noqa: E402


def app_root():
    desktop = Atspi.get_desktop(0)
    for i in range(desktop.get_child_count()):
        a = desktop.get_child_at_index(i)
        if a is not None and "meez" in (a.get_name() or "").lower():
            return a
    raise SystemExit("meez is not on the accessibility bus")


def nodes():
    out = []

    def walk(n):
        out.append(n)
        for i in range(n.get_child_count()):
            c = n.get_child_at_index(i)
            if c is not None:
                walk(c)

    walk(app_root())
    return out


def info(n):
    try:
        role = n.get_role_name() or ""
    except Exception:
        role = "?"
    try:
        name = n.get_name() or ""
    except Exception:
        name = ""
    try:
        a = n.get_action_iface()
        acts = [a.get_action_name(i) for i in range(a.get_n_actions())] if a else []
    except Exception:
        acts = []
    try:
        e = n.get_extents(Atspi.CoordType.SCREEN)
        ext = (e.x, e.y, e.width, e.height)
    except Exception:
        ext = None
    try:
        s = n.get_state_set()
        st = [x.value_nick for x in (Atspi.StateType.SHOWING, Atspi.StateType.VISIBLE,
                                     Atspi.StateType.FOCUSED, Atspi.StateType.SELECTED)
              if s.contains(x)]
    except Exception:
        st = []
    return role, name, acts, ext, st


def match(role, name, want_show=True):
    role = role.lower()
    exact, part = [], []
    for n in nodes():
        r, nm, _, _, st = info(n)
        if r.lower() != role:
            continue
        if nm == name:
            exact.append((n, st))
        elif name and name in nm:
            part.append((n, st))
    found = exact or part
    if want_show:
        shown = [x for x in found if "showing" in x[1]]
        if shown:
            found = shown
    return found


def main(argv):
    cmd = argv[1]
    if cmd == "list":
        role = argv[2].lower() if len(argv) > 2 else None
        sub = argv[3] if len(argv) > 3 else None
        for n in nodes():
            r, nm, acts, ext, st = info(n)
            if role and r.lower() != role:
                continue
            if sub and sub not in nm:
                continue
            print(r, "|", nm, "|", ",".join(acts), "|", ext, "|", ",".join(st))
        return 0
    if cmd in ("press", "focus", "type", "text", "mark"):
        role, name = argv[2], argv[3]
        idx = 0
        if cmd in ("press", "focus") and len(argv) > 4 and argv[4].isdigit():
            idx = int(argv[4])
        found = match(role, name)
        if not found:
            print("no match for", role, name, file=sys.stderr)
            return 2
        n, st = found[idx]
        if cmd == "press":
            a = n.get_action_iface()
            for i in range(a.get_n_actions()):
                if a.get_action_name(i) == "Press":
                    a.do_action(i)
                    print("pressed", name)
                    return 0
            print("no Press action on", name, "actions:", file=sys.stderr)
            return 3
        if cmd == "focus":
            n.get_component_iface().grab_focus()
            print("focused", name)
            return 0
        if cmd == "mark":
            print(name, "selected" if "selected" in st else "not-selected")
            return 0
        if cmd == "type":
            text = argv[4]
            et = n.get_editable_text_iface()
            if et:
                et.set_text_contents(text)
            else:
                print("node has no editable text; use wtype", file=sys.stderr)
                return 3
            print("typed", text)
            return 0
        if cmd == "text":
            t = n.get_text_iface()
            print(t.get_text(0, t.get_character_count()) if t else "")
            return 0
    if cmd == "focused":
        for n in nodes():
            r, nm, acts, ext, st = info(n)
            if "focused" in st:
                print(r, "|", nm, "|", ext)
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
