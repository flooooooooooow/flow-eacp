# eacp for Flow

Flow bindings for [eacp](https://github.com/eyalamirmusic/eacp), Eyal Amir's
C++20 framework for windows, widgets, 2D drawing, GPU work, networking and web
views.

```flow
import eacp.types { EacpComponent, EacpGraphics }
import eacp.app { app_run }
import eacp.component { component_new, component_on_paint }
import eacp.geometry { hex, point }
import eacp.graphics { g_fill_all, g_fill_circle, g_set_colour }
import eacp.window { window_new, window_options }

function paint(g: ptr<EacpGraphics>) -> void {
    g_fill_all(g, hex(0x1B1D23))
    g_set_colour(g, hex(0x2A9D8F))
    g_fill_circle(g, point(180.0, 120.0), 60.0)
}

function start() -> void {
    let root: ptr<EacpComponent> = component_new()
    component_on_paint(root, paint)
    window_new(window_options("Circle", 360, 240), root)
}

function main() -> i32 {
    return app_run(start)
}
```

## Build

You need macOS, Xcode's command line tools, CMake, Ninja, Python 3 and
[Flow](https://github.com/flooooooooooow/flow).

```sh
tools/build.sh
flow run examples/counter.flow
```

The first build downloads eacp at the commit pinned in
`native/CMakeLists.txt`. The result is `build/lib/libeacp_flow.dylib`.

eacp also runs on other systems. The bindings have only been built on macOS, and
the CMake file stops with an error elsewhere.

## Examples

Run them from the root of this package, because `flow.toml` finds the library by
a relative path.

| Program | Shows |
| --- | --- |
| `examples/counter.flow` | A label, two buttons and a layout |
| `examples/gallery.flow` | The stock widgets on one page |
| `examples/sketch.flow` | Mouse, keyboard and GPU paths |
| `examples/triangle.flow` | A Metal shader, a vertex buffer and a uniform |
| `examples/web_chat.flow` | An HTTP server, a WebSocket server and a web view |

## Modules

| Module | Holds |
| --- | --- |
| `eacp.types` | Structs, handles, key codes and modifiers |
| `eacp.app` | The event loop, timers, dialogs, clipboard, display, text helpers |
| `eacp.window` | Windows, and hosts that draw a tree with no window |
| `eacp.component` | The component tree, input callbacks and gestures |
| `eacp.graphics` | Painting, paths, shapes, gradients and images |
| `eacp.widgets` | Buttons, sliders, text editors, lists, tabs, scrolling, SVG |
| `eacp.menu` | Menus, menu bars, popups and the tray |
| `eacp.net` | HTTP and WebSocket, client and server |
| `eacp.web` | Web views |
| `eacp.input` | Polled keyboard, mouse and gamepads |
| `eacp.gpu` | Shaders, buffers, textures, render and compute passes |
| `eacp.geometry` | Points, rectangles, colours and layout by cutting. Written in Flow |

`native/include/eacp_flow.h` documents every function. A Flow name is the C name
with `eacp_` removed.

## Rules

Call everything from the main thread.

Handles are checked. A null, freed or wrong handle prints a message, sets
`last_error()`, and the call does nothing.

`app_run` frees what is left when it returns. Before that, free what you make
often. Freeing a component leaves its children alive. Anything may be freed from
inside a callback, including the component that called it.

A string returned by a function is yours to free with `text_free`. A string,
event, request, response or frame handed to a callback is good until the callback
returns. Copy a string you want to keep with `text_join(words, "")`.

### Callbacks

A callback is a named function or a lambda. flowc has some faults in how lambdas
capture variables, so keep a lambda to one call of a function in the same file,
with one captured variable as the first argument:

```flow
button_on_click(up, | | -> void { change(state, 1) })
```

For anything larger, use a named function and keep its state in a module level
`let mut`.

flowc also puts a program's functions in one C namespace. Two modules that each
have a `paint` passed as a callback will clash, so give callbacks their own
names, such as `gallery_paint`.

### Shaders

Shaders are Metal source in a Flow string. Vertex attributes arrive through
`[[stage_in]]`. The other slots are offset:

| Slot `n` of | Metal attribute |
| --- | --- |
| `pass_set_uniforms`, `compute_set_uniforms` | `[[buffer(16 + n)]]` |
| `pass_set_storage_buffer` | `[[buffer(24 + n)]]` |
| `compute_set_input`, `compute_set_output` | `[[buffer(n)]]` |
| Textures and their samplers | `[[texture(n)]]`, `[[sampler(n)]]` |

A compute dispatch is rounded up to whole thread groups. Check the index in the
kernel.

## Use it from another project

Link or copy this package into the project and build it there. Paths in
`[paths]` have to be relative.

```toml
[paths]
eacp = "vendor/flow-eacp/src/eacp"

[native]
ldflags = ["vendor/flow-eacp/build/lib/libeacp_flow.dylib"]
```

## Test

```sh
tools/test.sh
tools/smoke.sh
```

`test.sh` checks that the Flow modules match the header, then runs the tests with
no windows on screen. `smoke.sh` starts each example and watches for errors. Set
`EACP_HEADLESS=1` to run any program this way.

These calls are bound and compiled, and no test runs them. Most would change the
desktop of whoever runs the tests, or need hardware:

- alerts, file choosers, the tray, hotkeys and the clipboard
- the Dock icon, badge, launch at login, keep awake and opening a URL
- the callbacks for quitting, reopening, dark mode and a window becoming active
- showing, raising, minimising, maximising, full screen and mouse lock
- pinch and rotate gestures, touch only gestures, magnify and key up
- dragging files in or out
- mouse buttons and mouse movement read through `eacp.input`

## Change the bindings

1. Declare the function in `native/include/eacp_flow.h`.
2. Define it in `native/src`.
3. Run `python3 tools/gen_bindings.py`, then `tools/build.sh`.

## What is left out

eacp's C++ shader language, camera, video, machine learning, vision, ray tracing
and hot reload have no bindings.

## Licence

MIT. eacp is MIT, copyright Eyal Amir. Its licence is in `LICENSE.eacp`.
`native/cmake/CPM.cmake` carries its own notice.
