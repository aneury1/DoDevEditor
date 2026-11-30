#!/usr/bin/env python3
"""Optional GTK3 runtime regression; run under Xvfb or a desktop session.

Uses the installed runtime rather than compiling against GTK headers. The
separate native wx test exercises the actual AUI drawing providers.
"""
import ctypes as C
import re
import subprocess
import sys

P = C.c_void_p
I = C.c_int
S = C.c_char_p
class RGBA(C.Structure):
    _fields_ = [(name, C.c_double) for name in ('red', 'green', 'blue', 'alpha')]

lib = C.CDLL('libgtk-3.so.0')
gobject = C.CDLL('libgobject-2.0.so.0')
def bind(lib, name, args, result=None):
    fn = getattr(lib, name)
    fn.argtypes, fn.restype = args, result
    return fn

init = bind(lib, 'gtk_init_check', [P, P], I)
assert init(None, None), 'GTK needs a display (use xvfb-run -a)'
provider_new = bind(lib, 'gtk_css_provider_new', [], P)
load = bind(lib, 'gtk_css_provider_load_from_data', [P, S, C.c_ssize_t, C.POINTER(P)], I)
screen = bind(lib, 'gdk_screen_get_default', [], P)()
add = bind(lib, 'gtk_style_context_add_provider_for_screen', [P, P, C.c_uint])
remove = bind(lib, 'gtk_style_context_remove_provider_for_screen', [P, P])
unref = bind(gobject, 'g_object_unref', [P])
context = bind(lib, 'gtk_widget_get_style_context', [P], P)
get_bg = bind(lib, 'gtk_style_context_get_background_color', [P, I, C.POINTER(RGBA)])
get_fg = bind(lib, 'gtk_style_context_get_color', [P, I, C.POINTER(RGBA)])
window = bind(lib, 'gtk_window_new', [I], P)(0)
box = bind(lib, 'gtk_box_new', [I, I], P)(1, 0)
bind(lib, 'gtk_container_add', [P, P])(window, box)
pack = bind(lib, 'gtk_box_pack_start', [P, P, I, I, C.c_uint])
widgets = {'window': window, 'box': box}
for name, factory in [('entry', 'gtk_entry_new'), ('button', 'gtk_button_new'), ('treeview', 'gtk_tree_view_new'), ('notebook', 'gtk_notebook_new'), ('textview', 'gtk_text_view_new')]:
    w = bind(lib, factory, [], P)()
    pack(box, w, False, False, 0)
    widgets[name] = w
bind(lib, 'gtk_widget_show_all', [P])(window)
pending = bind(lib, 'gtk_events_pending', [], I)
iteration = bind(lib, 'gtk_main_iteration', [], I)

def flush():
    while pending(): iteration()

def rgb(hex_value):
    return tuple(int(hex_value[i:i+2],16) for i in (1,3,5))

def actual(fn, widget):
    color = RGBA()
    fn(context(widget), 0, C.byref(color))
    return tuple(round(c*255) for c in (color.red, color.green, color.blue)), color.alpha

palettes = subprocess.check_output([sys.argv[1], '--list'], text=True).splitlines()
assert len(palettes) == 28
old = None
for palette in palettes:
    css = subprocess.check_output([sys.argv[1], palette])
    provider = provider_new()
    error = P()
    assert load(provider, css, len(css), C.byref(error)) and not error.value, f'CSS parsing failed: {palette}'
    if old:
        assert load(old, css, len(css), C.byref(error)) and not error.value
        unref(provider)
    else:
        add(screen, provider, 801)
        old = provider
    flush()
    # The five generated rules are ordered by semantic surface type.
    rules = re.findall(rb'background-color: (#[0-9A-F]{6}); color: (#[0-9A-F]{6})', css)
    assert len(rules) == 5
    roles = {'window': 0, 'box': 1, 'notebook': 1, 'button': 2, 'entry': 3, 'treeview': 3, 'textview': 3}
    for name, role in roles.items():
        bg, fg = (rgb(v.decode()) for v in rules[role])
        actual_bg, alpha = actual(get_bg, widgets[name])
        actual_fg, _ = actual(get_fg, widgets[name])
        assert alpha > .99 and actual_bg == bg, (palette, name, 'background', actual_bg, alpha, bg)
        assert actual_fg == fg, (palette, name, 'foreground', actual_fg, fg)
if old:
    remove(screen, old)
    unref(old)
bind(lib, 'gtk_widget_destroy', [P])(window)
print(f'GTK3: parsed {len(palettes)} palettes and verified foreground/background on {len(widgets)} native widget types.')
