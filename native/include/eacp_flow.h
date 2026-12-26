// C ABI over eacp, and the single source of truth for the Flow modules.
//
// tools/gen_bindings.py reads this file and writes src/eacp/*.flow, so it keeps
// to a small dialect: one declaration per statement, `//` comments directly
// above what they describe, and `// @module name` to open a Flow module.
//
// Strings passed in are borrowed for the call. Strings returned are malloc'd
// copies the caller owns (text_free). Strings handed to a callback, and any
// pointer to an event, request or frame, are valid until that callback returns.
//
// Handles are checked. A null, freed or wrong-kind handle reports through
// eacp_last_error and stderr, and the call does nothing.
//
// Anything can be freed from inside a callback, its own included. The handle
// stops working at once and the object goes when the callback has returned.
//
// Everything is main thread only.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define EACP_API __attribute__((visibility("default")))

#ifdef __cplusplus
extern "C" {
#endif

// @module types

typedef struct EacpPoint
{
    float x;
    float y;
} EacpPoint;

typedef struct EacpRect
{
    float x;
    float y;
    float w;
    float h;
} EacpRect;

typedef struct EacpColor
{
    float r;
    float g;
    float b;
    float a;
} EacpColor;

// A pointer event in the receiving component's space. For wheel events `wheel`
// is in points when `precise_wheel`, in lines otherwise.
typedef struct EacpMouseEvent
{
    EacpPoint position;
    EacpPoint down_position;
    EacpPoint delta;
    EacpPoint raw_delta;
    EacpPoint wheel;
    float pressure;
    float magnify;
    int32_t button;
    int32_t clicks;
    bool precise_wheel;
    bool from_touch;
    bool shift;
    bool control;
    bool alt;
    bool command;
    double time;
} EacpMouseEvent;

typedef struct EacpKeyEvent
{
    const char* text;
    const char* text_plain;
    int32_t code;
    bool is_repeat;
    bool shift;
    bool control;
    bool alt;
    bool command;
    double time;
} EacpKeyEvent;

// One gesture report. `phase` is EACP_GESTURE_*. A pan fills translation, delta
// and velocity. A pinch puts its scale in `value` and the step in `step`. A
// rotation puts radians there. A tap puts its count in `count`.
typedef struct EacpGestureEvent
{
    int32_t phase;
    int32_t count;
    EacpPoint position;
    EacpPoint translation;
    EacpPoint delta;
    EacpPoint velocity;
    float value;
    float step;
} EacpGestureEvent;

typedef struct EacpFontMetrics
{
    float ascent;
    float descent;
    float leading;
    float line_height;
} EacpFontMetrics;

// Any element of a tree: a custom component or a stock widget.
typedef struct EacpComponent EacpComponent;
// The drawing context of one paint call.
typedef struct EacpGraphics EacpGraphics;
typedef struct EacpWindow EacpWindow;
// The view a component tree lives in. A window has one; host_new makes one
// with no window, for snapshots and tests.
typedef struct EacpHost EacpHost;
typedef struct EacpImage EacpImage;
typedef struct EacpPath EacpPath;
typedef struct EacpShape EacpShape;
typedef struct EacpGradient EacpGradient;
typedef struct EacpGesture EacpGesture;
typedef struct EacpMenu EacpMenu;
typedef struct EacpMenuBar EacpMenuBar;
typedef struct EacpTray EacpTray;
typedef struct EacpHotKey EacpHotKey;
typedef struct EacpTimer EacpTimer;
typedef struct EacpStrings EacpStrings;
typedef struct EacpRequest EacpRequest;
typedef struct EacpResponse EacpResponse;
typedef struct EacpServer EacpServer;
typedef struct EacpSocket EacpSocket;
typedef struct EacpSocketServer EacpSocketServer;
typedef struct EacpWebView EacpWebView;
typedef struct EacpInput EacpInput;
typedef struct EacpShader EacpShader;
typedef struct EacpBuffer EacpBuffer;
typedef struct EacpTexture EacpTexture;
typedef struct EacpVertexLayout EacpVertexLayout;
typedef struct EacpPipeline EacpPipeline;
typedef struct EacpFrame EacpFrame;
typedef struct EacpRenderPass EacpRenderPass;
typedef struct EacpComputePass EacpComputePass;
typedef struct EacpCommands EacpCommands;

typedef struct EacpAction { void (*fn)(void* env); void* env; } EacpAction;
typedef struct EacpBoolFn { void (*fn)(void* env, bool value); void* env; } EacpBoolFn;
typedef struct EacpIntFn { void (*fn)(void* env, int32_t value); void* env; } EacpIntFn;
typedef struct EacpFloatFn { void (*fn)(void* env, float value); void* env; } EacpFloatFn;
typedef struct EacpTextFn { void (*fn)(void* env, const char* text); void* env; } EacpTextFn;
typedef struct EacpPointFn { void (*fn)(void* env, EacpPoint point); void* env; } EacpPointFn;
typedef struct EacpSizeFn { void (*fn)(void* env, int32_t width, int32_t height); void* env; } EacpSizeFn;
typedef struct EacpTestFn { bool (*fn)(void* env); void* env; } EacpTestFn;
typedef struct EacpCountFn { int32_t (*fn)(void* env); void* env; } EacpCountFn;
typedef struct EacpPaintFn { void (*fn)(void* env, EacpGraphics* g); void* env; } EacpPaintFn;
typedef struct EacpMouseFn { void (*fn)(void* env, EacpMouseEvent* event); void* env; } EacpMouseFn;
typedef struct EacpMouseTestFn { bool (*fn)(void* env, EacpMouseEvent* event); void* env; } EacpMouseTestFn;
typedef struct EacpKeyFn { bool (*fn)(void* env, EacpKeyEvent* event); void* env; } EacpKeyFn;
typedef struct EacpHitFn { bool (*fn)(void* env, EacpPoint point); void* env; } EacpHitFn;
typedef struct EacpStepFn { bool (*fn)(void* env, double seconds); void* env; } EacpStepFn;
typedef struct EacpFilesFn { void (*fn)(void* env, EacpStrings* files); void* env; } EacpFilesFn;
typedef struct EacpDropFn { void (*fn)(void* env, EacpStrings* files, EacpPoint point); void* env; } EacpDropFn;
typedef struct EacpFilesTestFn { bool (*fn)(void* env, EacpStrings* files); void* env; } EacpFilesTestFn;
typedef struct EacpRowFn { void (*fn)(void* env, EacpGraphics* g, int32_t row, EacpRect area, bool selected); void* env; } EacpRowFn;
typedef struct EacpCellFn { void (*fn)(void* env, EacpGraphics* g, int32_t row, int32_t column, EacpRect area, bool selected); void* env; } EacpCellFn;
typedef struct EacpGestureFn { void (*fn)(void* env, EacpGestureEvent* event); void* env; } EacpGestureFn;
typedef struct EacpResponseFn { void (*fn)(void* env, EacpResponse* response); void* env; } EacpResponseFn;
typedef struct EacpRouteFn { void (*fn)(void* env, EacpRequest* request, EacpResponse* response); void* env; } EacpRouteFn;
typedef struct EacpMessageFn { void (*fn)(void* env, void* data, int64_t bytes, bool binary); void* env; } EacpMessageFn;
typedef struct EacpClientFn { void (*fn)(void* env, int64_t client); void* env; } EacpClientFn;
typedef struct EacpClientMessageFn { void (*fn)(void* env, int64_t client, void* data, int64_t bytes, bool binary); void* env; } EacpClientMessageFn;
typedef struct EacpCloseFn { void (*fn)(void* env, int32_t code, const char* reason); void* env; } EacpCloseFn;
typedef struct EacpResultFn { void (*fn)(void* env, const char* result, const char* error); void* env; } EacpResultFn;
typedef struct EacpFrameFn { void (*fn)(void* env, EacpFrame* frame); void* env; } EacpFrameFn;
typedef struct EacpTickFn { void (*fn)(void* env, double time, double delta); void* env; } EacpTickFn;

enum
{
    EACP_BUTTON_LEFT = 0,
    EACP_BUTTON_RIGHT = 1,
    EACP_BUTTON_MIDDLE = 2
};

enum
{
    EACP_MOD_NONE = 0,
    EACP_MOD_SHIFT = 1,
    EACP_MOD_CONTROL = 2,
    EACP_MOD_ALT = 4,
    EACP_MOD_COMMAND = 8
};

enum
{
    EACP_GESTURE_BEGAN = 0,
    EACP_GESTURE_CHANGED = 1,
    EACP_GESTURE_ENDED = 2,
    EACP_GESTURE_CANCELLED = 3
};

// Key codes, by position on a US layout, the same on every platform.
enum
{
    EACP_KEY_A = 0x00,
    EACP_KEY_S = 0x01,
    EACP_KEY_D = 0x02,
    EACP_KEY_F = 0x03,
    EACP_KEY_H = 0x04,
    EACP_KEY_G = 0x05,
    EACP_KEY_Z = 0x06,
    EACP_KEY_X = 0x07,
    EACP_KEY_C = 0x08,
    EACP_KEY_V = 0x09,
    EACP_KEY_B = 0x0B,
    EACP_KEY_Q = 0x0C,
    EACP_KEY_W = 0x0D,
    EACP_KEY_E = 0x0E,
    EACP_KEY_R = 0x0F,
    EACP_KEY_Y = 0x10,
    EACP_KEY_T = 0x11,
    EACP_KEY_O = 0x1F,
    EACP_KEY_U = 0x20,
    EACP_KEY_I = 0x22,
    EACP_KEY_P = 0x23,
    EACP_KEY_L = 0x25,
    EACP_KEY_J = 0x26,
    EACP_KEY_K = 0x28,
    EACP_KEY_N = 0x2D,
    EACP_KEY_M = 0x2E,
    EACP_KEY_0 = 0x1D,
    EACP_KEY_1 = 0x12,
    EACP_KEY_2 = 0x13,
    EACP_KEY_3 = 0x14,
    EACP_KEY_4 = 0x15,
    EACP_KEY_5 = 0x17,
    EACP_KEY_6 = 0x16,
    EACP_KEY_7 = 0x1A,
    EACP_KEY_8 = 0x1C,
    EACP_KEY_9 = 0x19,
    EACP_KEY_SPACE = 0x31,
    EACP_KEY_RETURN = 0x24,
    EACP_KEY_TAB = 0x30,
    EACP_KEY_DELETE = 0x33,
    EACP_KEY_FORWARD_DELETE = 0x75,
    EACP_KEY_ESCAPE = 0x35,
    EACP_KEY_LEFT = 0x7B,
    EACP_KEY_RIGHT = 0x7C,
    EACP_KEY_DOWN = 0x7D,
    EACP_KEY_UP = 0x7E,
    EACP_KEY_HOME = 0x73,
    EACP_KEY_END = 0x77,
    EACP_KEY_PAGE_UP = 0x74,
    EACP_KEY_PAGE_DOWN = 0x79,
    EACP_KEY_SHIFT = 0x38,
    EACP_KEY_CONTROL = 0x3B,
    EACP_KEY_OPTION = 0x3A,
    EACP_KEY_COMMAND = 0x37,
    EACP_KEY_F1 = 0x7A,
    EACP_KEY_F2 = 0x78,
    EACP_KEY_F3 = 0x63,
    EACP_KEY_F4 = 0x76,
    EACP_KEY_F5 = 0x60,
    EACP_KEY_F6 = 0x61,
    EACP_KEY_F7 = 0x62,
    EACP_KEY_F8 = 0x64,
    EACP_KEY_F9 = 0x65,
    EACP_KEY_F10 = 0x6D,
    EACP_KEY_F11 = 0x67,
    EACP_KEY_F12 = 0x6F,
    EACP_KEY_MINUS = 0x1B,
    EACP_KEY_EQUALS = 0x18,
    EACP_KEY_LEFT_BRACKET = 0x21,
    EACP_KEY_RIGHT_BRACKET = 0x1E,
    EACP_KEY_BACKSLASH = 0x2A,
    EACP_KEY_SEMICOLON = 0x29,
    EACP_KEY_QUOTE = 0x27,
    EACP_KEY_COMMA = 0x2B,
    EACP_KEY_PERIOD = 0x2F,
    EACP_KEY_SLASH = 0x2C,
    EACP_KEY_GRAVE = 0x32
};

// @module app

// Runs the event loop until app_quit, calling `setup` once it is up. Every
// handle still alive when it ends is freed, newest first. Returns the exit code.
EACP_API int32_t eacp_app_run(EacpAction setup);
EACP_API void eacp_app_quit(int32_t exit_code);
// Whether windows stay off the screen. Also set by EACP_HEADLESS=1.
EACP_API void eacp_app_set_headless(bool headless);
EACP_API bool eacp_app_is_headless(void);
// Asked before the app quits on the user's behalf; return false to refuse.
EACP_API void eacp_app_on_quit_requested(EacpTestFn allow);
// The app was reopened, such as by a click on its Dock icon.
EACP_API void eacp_app_on_reopen(EacpAction handler);
EACP_API void eacp_app_set_dock_icon_visible(bool visible);
EACP_API void eacp_app_set_badge(const char* text);
EACP_API void eacp_app_open_url(const char* url);
EACP_API void eacp_app_set_launch_at_login(bool enabled);
EACP_API bool eacp_app_launches_at_login(void);
// Holds the screen awake until turned off.
EACP_API void eacp_app_keep_awake(bool awake);

// Frees every live handle, newest first. app_run does this itself; a program
// that never calls app_run can do it before it exits.
EACP_API void eacp_free_all(void);
EACP_API int32_t eacp_live_handles(void);
// The last misuse or failure reported, or an empty string.
EACP_API const char* eacp_last_error(void);
EACP_API void eacp_clear_error(void);
EACP_API void eacp_text_free(const char* text);
// New strings, to be freed like any other.
EACP_API const char* eacp_text_int(int64_t value);
EACP_API const char* eacp_text_float(double value, int32_t decimals);
EACP_API const char* eacp_text_join(const char* a, const char* b);
EACP_API bool eacp_text_equals(const char* a, const char* b);
EACP_API bool eacp_text_contains(const char* text, const char* part);

EACP_API void eacp_call_async(EacpAction action);
EACP_API void eacp_call_after(int32_t milliseconds, EacpAction action);
EACP_API EacpTimer* eacp_timer_new(int32_t milliseconds, EacpAction action);
EACP_API void eacp_timer_free(EacpTimer* timer);
// Runs the event loop for a while without app_run. For tests and tools.
EACP_API void eacp_pump_events(int32_t milliseconds);
// The same until `ready` says so. False when the time ran out first.
EACP_API bool eacp_pump_until(EacpTestFn ready, int32_t milliseconds);

EACP_API bool eacp_clipboard_set_text(const char* text);
EACP_API const char* eacp_clipboard_text(void);
EACP_API bool eacp_clipboard_set_image(EacpImage* image);
// The clipboard's image, or null.
EACP_API EacpImage* eacp_clipboard_image(void);

EACP_API EacpStrings* eacp_strings_new(void);
EACP_API void eacp_strings_free(EacpStrings* strings);
EACP_API void eacp_strings_add(EacpStrings* strings, const char* text);
EACP_API int32_t eacp_strings_count(EacpStrings* strings);
EACP_API const char* eacp_strings_get(EacpStrings* strings, int32_t index);

enum
{
    EACP_ALERT_INFO = 0,
    EACP_ALERT_WARNING = 1,
    EACP_ALERT_ERROR = 2
};

// A native alert. `buttons` may be null for a lone OK. The answer is the index
// of the button pressed.
EACP_API void eacp_alert(const char* title, const char* message, int32_t icon, EacpStrings* buttons, EacpIntFn answered);
// The choosers answer with an empty list when the user cancels. `extensions`
// is comma separated without dots, or empty for any file.
EACP_API void eacp_choose_files(const char* title, const char* extensions, bool allow_multiple, EacpFilesFn chosen);
EACP_API void eacp_choose_save_file(const char* title, const char* suggested_name, const char* extensions, EacpFilesFn chosen);
EACP_API void eacp_choose_directory(const char* title, EacpFilesFn chosen);

EACP_API bool eacp_is_dark_mode(void);
EACP_API void eacp_on_dark_mode_changed(EacpBoolFn handler);
EACP_API EacpRect eacp_display_frame(void);
EACP_API EacpRect eacp_display_work_area(void);
EACP_API float eacp_display_scale(void);

// A shortcut that fires whichever app is in front. `modifiers` is a sum of
// EACP_MOD_*, `key` an EACP_KEY_* code.
EACP_API EacpHotKey* eacp_hotkey_new(int32_t modifiers, int32_t key, EacpAction pressed);
EACP_API void eacp_hotkey_free(EacpHotKey* hotkey);

// Writes a timestamped line to eacp's log.
EACP_API void eacp_log_line(const char* text);

enum
{
    EACP_DIR_HOME = 0,
    EACP_DIR_DOCUMENTS = 1,
    EACP_DIR_DOWNLOADS = 2,
    EACP_DIR_DESKTOP = 3,
    EACP_DIR_TEMP = 4,
    EACP_DIR_APP_SUPPORT = 5,
    EACP_DIR_APP_CACHE = 6,
    EACP_DIR_RESOURCES = 7
};

EACP_API const char* eacp_directory(int32_t which);

// @module window

// Start from window_options and change what differs. A zero `min_width`,
// `aspect_width` or `font_size`, and a negative `corner_radius`, mean unset.
typedef struct EacpWindowOptions
{
    const char* title;
    int32_t width;
    int32_t height;
    int32_t min_width;
    int32_t min_height;
    float aspect_width;
    float aspect_height;
    float corner_radius;
    float font_size;
    float x;
    float y;
    EacpColor background;
    bool has_position;
    bool has_background;
    bool transparent;
    bool borderless;
    bool resizable;
    bool closable;
    bool miniaturizable;
    bool always_on_top;
    bool on_all_workspaces;
    bool primary;
    bool hides_on_close;
    bool show_inactive;
    bool ignores_mouse;
    bool show_title;
    bool titlebar_transparent;
    bool full_size_content;
    bool focus_root;
} EacpWindowOptions;

// The defaults: a titled, resizable primary window. Closing a primary window
// quits the app.
EACP_API EacpWindowOptions eacp_window_options(const char* title, int32_t width, int32_t height);
// A window showing `root`, which must outlive it.
EACP_API EacpWindow* eacp_window_new(EacpWindowOptions options, EacpComponent* root);
EACP_API EacpWindow* eacp_window_new_web(EacpWindowOptions options, EacpWebView* web);
EACP_API void eacp_window_free(EacpWindow* window);
// The host of the window's tree. Null for a web window.
EACP_API EacpHost* eacp_window_host(EacpWindow* window);
EACP_API void eacp_window_set_title(EacpWindow* window, const char* title);
EACP_API void eacp_window_to_front(EacpWindow* window);
EACP_API void eacp_window_set_visible(EacpWindow* window, bool visible);
EACP_API bool eacp_window_is_visible(EacpWindow* window);
EACP_API EacpPoint eacp_window_position(EacpWindow* window);
EACP_API void eacp_window_set_position(EacpWindow* window, EacpPoint position);
EACP_API EacpPoint eacp_window_size(EacpWindow* window);
EACP_API void eacp_window_set_size(EacpWindow* window, EacpPoint size);
EACP_API void eacp_window_minimize(EacpWindow* window);
EACP_API void eacp_window_toggle_maximize(EacpWindow* window);
EACP_API void eacp_window_set_full_screen(EacpWindow* window, bool full_screen);
EACP_API bool eacp_window_is_full_screen(EacpWindow* window);
// Hides the pointer and reports movement only, for a first-person camera.
EACP_API void eacp_window_set_mouse_locked(EacpWindow* window, bool locked);
EACP_API bool eacp_window_is_key_down(EacpWindow* window, int32_t key);
// Replaces what closing the window does.
EACP_API void eacp_window_on_close(EacpWindow* window, EacpAction handler);
EACP_API void eacp_window_on_resize(EacpWindow* window, EacpSizeFn handler);
EACP_API void eacp_window_on_active(EacpWindow* window, EacpBoolFn handler);
EACP_API void eacp_window_on_moved(EacpWindow* window, EacpPointFn handler);

EACP_API EacpHost* eacp_host_new(EacpComponent* root, float width, float height);
EACP_API void eacp_host_free(EacpHost* host);
EACP_API void eacp_host_set_size(EacpHost* host, float width, float height);
EACP_API void eacp_host_set_background(EacpHost* host, EacpColor colour);
EACP_API void eacp_host_set_font(EacpHost* host, const char* family, float size);
// Theme entries by name, such as "accent", "panel" or "button.cornerRadius".
EACP_API void eacp_host_set_theme_colour(EacpHost* host, const char* name, EacpColor colour);
EACP_API void eacp_host_set_theme_number(EacpHost* host, const char* name, float value);
EACP_API EacpColor eacp_host_theme_colour(EacpHost* host, const char* name);
EACP_API void eacp_host_set_max_fps(EacpHost* host, int32_t fps);
// Null when nothing has the keyboard.
EACP_API EacpComponent* eacp_host_focused(EacpHost* host);
// How many components painted in the last frame. A still tree paints none.
EACP_API int32_t eacp_host_last_painted(EacpHost* host);
// The tree rendered off screen at `scale` pixels per point.
EACP_API EacpImage* eacp_host_snapshot(EacpHost* host, float scale);

enum
{
    EACP_MOUSE_DOWN = 0,
    EACP_MOUSE_UP = 1,
    EACP_MOUSE_DRAG = 2,
    EACP_MOUSE_MOVE = 3,
    EACP_MOUSE_EXIT = 4,
    EACP_MOUSE_WHEEL = 5
};

// Feeds input to the tree as a window would, to drive an interface in a test.
// Keys go to the focused component, or to the root when nothing has focus.
// `down` is where the button went down, `wheel` the scroll of a wheel event.
EACP_API void eacp_host_send_mouse(EacpHost* host, int32_t kind, EacpPoint position, EacpPoint down, EacpPoint wheel, int32_t clicks, int32_t modifiers);
EACP_API void eacp_host_send_key(EacpHost* host, int32_t key, const char* text, int32_t modifiers);

// @module component

// A custom component. It draws and reacts through the callbacks set on it.
EACP_API EacpComponent* eacp_component_new(void);
// Frees one component, with its shapes and gestures. Its children live on,
// without a parent.
EACP_API void eacp_component_free(EacpComponent* component);
// Frees a component and everything below it.
EACP_API void eacp_component_free_tree(EacpComponent* component);

// Adds a visible child on top. The child is not owned.
EACP_API void eacp_component_add(EacpComponent* parent, EacpComponent* child);
EACP_API void eacp_component_remove(EacpComponent* parent, EacpComponent* child);
EACP_API EacpComponent* eacp_component_parent(EacpComponent* component);
EACP_API int32_t eacp_component_child_count(EacpComponent* component);
EACP_API EacpComponent* eacp_component_child(EacpComponent* component, int32_t index);
EACP_API void eacp_component_to_front(EacpComponent* component);
EACP_API void eacp_component_to_back(EacpComponent* component);

// Bounds are in the parent's space, in points.
EACP_API void eacp_component_set_bounds(EacpComponent* component, EacpRect bounds);
// Bounds as fractions of the parent's size.
EACP_API void eacp_component_set_relative(EacpComponent* component, EacpRect ratio);
EACP_API EacpRect eacp_component_bounds(EacpComponent* component);
// The same size at the origin: the space paint draws in.
EACP_API EacpRect eacp_component_local_bounds(EacpComponent* component);
EACP_API EacpPoint eacp_component_to_root(EacpComponent* component, EacpPoint point);
EACP_API EacpPoint eacp_component_from_root(EacpComponent* component, EacpPoint point);

EACP_API void eacp_component_set_visible(EacpComponent* component, bool visible);
EACP_API bool eacp_component_is_visible(EacpComponent* component);
EACP_API void eacp_component_repaint(EacpComponent* component);
// Whether the component takes the mouse. Setting a mouse callback turns it on.
EACP_API void eacp_component_set_takes_mouse(EacpComponent* component, bool takes);
EACP_API bool eacp_component_is_mouse_over(EacpComponent* component);

enum
{
    EACP_CURSOR_DEFAULT = 0,
    EACP_CURSOR_IBEAM = 1,
    EACP_CURSOR_HAND = 2,
    EACP_CURSOR_RESIZE_X = 3,
    EACP_CURSOR_RESIZE_Y = 4,
    EACP_CURSOR_CROSSHAIR = 5
};

EACP_API void eacp_component_set_cursor(EacpComponent* component, int32_t cursor);

EACP_API void eacp_component_set_wants_focus(EacpComponent* component, bool wants);
EACP_API void eacp_component_focus(EacpComponent* component);
EACP_API void eacp_component_unfocus(EacpComponent* component);
EACP_API bool eacp_component_has_focus(EacpComponent* component);

// Runs on_animate once a frame until it returns false or this is turned off.
EACP_API void eacp_component_set_animating(EacpComponent* component, bool animating);
EACP_API bool eacp_component_is_animating(EacpComponent* component);

// Starts dragging files out of the app. Call it from a mouse callback.
EACP_API bool eacp_component_drag_files(EacpComponent* component, EacpStrings* paths);

// The callbacks below are for components made with component_new. One made with
// gpu_component_new takes them too, except for paint and animate.
EACP_API void eacp_component_on_paint(EacpComponent* component, EacpPaintFn handler);
EACP_API void eacp_component_on_paint_over(EacpComponent* component, EacpPaintFn handler);
EACP_API void eacp_component_on_resized(EacpComponent* component, EacpAction handler);
EACP_API void eacp_component_on_hit_test(EacpComponent* component, EacpHitFn handler);
EACP_API void eacp_component_on_mouse_enter(EacpComponent* component, EacpMouseFn handler);
EACP_API void eacp_component_on_mouse_exit(EacpComponent* component, EacpMouseFn handler);
EACP_API void eacp_component_on_mouse_down(EacpComponent* component, EacpMouseFn handler);
EACP_API void eacp_component_on_mouse_drag(EacpComponent* component, EacpMouseFn handler);
EACP_API void eacp_component_on_mouse_up(EacpComponent* component, EacpMouseFn handler);
EACP_API void eacp_component_on_mouse_move(EacpComponent* component, EacpMouseFn handler);
EACP_API void eacp_component_on_double_click(EacpComponent* component, EacpMouseFn handler);
// Return true when the event was used; otherwise the parent is offered it.
EACP_API void eacp_component_on_wheel(EacpComponent* component, EacpMouseTestFn handler);
EACP_API void eacp_component_on_magnify(EacpComponent* component, EacpMouseTestFn handler);
EACP_API void eacp_component_on_key_down(EacpComponent* component, EacpKeyFn handler);
EACP_API void eacp_component_on_key_up(EacpComponent* component, EacpKeyFn handler);
EACP_API void eacp_component_on_focus(EacpComponent* component, EacpBoolFn handler);
EACP_API void eacp_component_on_animate(EacpComponent* component, EacpStepFn handler);
// Files dropped from outside the app. `accepts` is asked as they hover.
EACP_API void eacp_component_on_files(EacpComponent* component, EacpFilesTestFn accepts, EacpDropFn dropped);

// Gestures attach to any component and are freed with it.
EACP_API EacpGesture* eacp_gesture_tap(EacpComponent* component, int32_t taps, EacpGestureFn handler);
EACP_API EacpGesture* eacp_gesture_long_press(EacpComponent* component, double seconds, EacpGestureFn handler);
EACP_API EacpGesture* eacp_gesture_pan(EacpComponent* component, EacpGestureFn handler);
EACP_API EacpGesture* eacp_gesture_pinch(EacpComponent* component, EacpGestureFn handler);
EACP_API EacpGesture* eacp_gesture_rotate(EacpComponent* component, EacpGestureFn handler);
EACP_API void eacp_gesture_set_enabled(EacpGesture* gesture, bool enabled);
EACP_API void eacp_gesture_set_touch_only(EacpGesture* gesture, bool touch_only);

// @module graphics

enum
{
    EACP_ALIGN_LEFT = 0,
    EACP_ALIGN_CENTRE = 1,
    EACP_ALIGN_RIGHT = 2
};

enum
{
    EACP_FONT_REGULAR = 0,
    EACP_FONT_BOLD = 1,
    EACP_FONT_ITALIC = 2,
    EACP_FONT_BOLD_ITALIC = 3
};

enum
{
    EACP_CAP_BUTT = 0,
    EACP_CAP_ROUND = 1,
    EACP_CAP_SQUARE = 2
};

enum
{
    EACP_JOIN_MITER = 0,
    EACP_JOIN_ROUND = 1,
    EACP_JOIN_BEVEL = 2
};

// The g_ functions draw in the painting component's own space.
EACP_API void eacp_g_set_colour(EacpGraphics* g, EacpColor colour);
EACP_API void eacp_g_fill_all(EacpGraphics* g, EacpColor colour);
EACP_API void eacp_g_fill_rect(EacpGraphics* g, EacpRect area);
EACP_API void eacp_g_fill_rounded_rect(EacpGraphics* g, EacpRect area, float radius);
EACP_API void eacp_g_draw_rect(EacpGraphics* g, EacpRect area, float thickness);
EACP_API void eacp_g_draw_rounded_rect(EacpGraphics* g, EacpRect area, float radius, float thickness);
EACP_API void eacp_g_fill_circle(EacpGraphics* g, EacpPoint centre, float radius);
EACP_API void eacp_g_draw_line(EacpGraphics* g, EacpPoint a, EacpPoint b, float thickness);
// A shadow around a box in the current colour. The box itself is left clear.
EACP_API void eacp_g_draw_shadow(EacpGraphics* g, EacpRect area, float radius, EacpPoint offset, float blur, float spread);
EACP_API void eacp_g_draw_text(EacpGraphics* g, const char* text, EacpRect area, int32_t align);
// Draws from a baseline and returns the width drawn.
EACP_API float eacp_g_draw_text_at(EacpGraphics* g, const char* text, EacpPoint baseline);
EACP_API float eacp_g_measure_text(EacpGraphics* g, const char* text);
EACP_API EacpFontMetrics eacp_g_font_metrics(EacpGraphics* g);
// An empty family keeps the current one. `weight` runs 100 to 900, or 0 for
// what `style` says.
EACP_API void eacp_g_set_font(EacpGraphics* g, const char* family, float size, int32_t style, int32_t weight);
EACP_API void eacp_g_set_font_size(EacpGraphics* g, float size);
EACP_API void eacp_g_set_font_style(EacpGraphics* g, int32_t style);
EACP_API void eacp_g_set_letter_spacing(EacpGraphics* g, float spacing);
EACP_API void eacp_g_translate(EacpGraphics* g, float x, float y);
EACP_API void eacp_g_clip_rect(EacpGraphics* g, EacpRect area);
EACP_API void eacp_g_clip_rounded_rect(EacpGraphics* g, EacpRect area, float radius);
EACP_API void eacp_g_clip_shape(EacpGraphics* g, EacpShape* shape);
EACP_API EacpRect eacp_g_clip_bounds(EacpGraphics* g);
// Colour, font, gradient, origin and clip.
EACP_API void eacp_g_save(EacpGraphics* g);
EACP_API void eacp_g_restore(EacpGraphics* g);
// Fills use the gradient until g_clear_gradient.
EACP_API void eacp_g_set_gradient(EacpGraphics* g, EacpGradient* gradient);
EACP_API void eacp_g_set_linear_gradient(EacpGraphics* g, EacpPoint start, EacpColor start_colour, EacpPoint end, EacpColor end_colour);
EACP_API void eacp_g_clear_gradient(EacpGraphics* g);
EACP_API void eacp_g_fill_shape(EacpGraphics* g, EacpShape* shape);
EACP_API void eacp_g_draw_image(EacpGraphics* g, EacpImage* image, EacpRect dest, float opacity);
// `source` is in the image's pixels.
EACP_API void eacp_g_draw_image_part(EacpGraphics* g, EacpImage* image, EacpRect source, EacpRect dest, float opacity);

EACP_API EacpGradient* eacp_gradient_linear(EacpPoint start, EacpPoint end);
EACP_API EacpGradient* eacp_gradient_radial(EacpPoint centre, float radius);
EACP_API void eacp_gradient_add_stop(EacpGradient* gradient, float position, EacpColor colour);
EACP_API void eacp_gradient_free(EacpGradient* gradient);

EACP_API EacpPath* eacp_path_new(void);
EACP_API void eacp_path_free(EacpPath* path);
EACP_API void eacp_path_clear(EacpPath* path);
EACP_API void eacp_path_move_to(EacpPath* path, EacpPoint point);
EACP_API void eacp_path_line_to(EacpPath* path, EacpPoint point);
EACP_API void eacp_path_quad_to(EacpPath* path, EacpPoint control, EacpPoint point);
EACP_API void eacp_path_cubic_to(EacpPath* path, EacpPoint control_a, EacpPoint control_b, EacpPoint point);
EACP_API void eacp_path_close(EacpPath* path);
EACP_API void eacp_path_add_rect(EacpPath* path, EacpRect area);
EACP_API void eacp_path_add_rounded_rect(EacpPath* path, EacpRect area, float radius);
EACP_API void eacp_path_add_ellipse(EacpPath* path, EacpRect area);
// Angles are in radians, clockwise from twelve o'clock.
EACP_API void eacp_path_add_arc(EacpPath* path, EacpRect area, float from_angle, float to_angle, bool new_sub_path);
EACP_API EacpRect eacp_path_bounds(EacpPath* path);

// A path rasterized on the GPU and kept between frames. It belongs to the
// component that draws it and is freed with it.
EACP_API EacpShape* eacp_shape_new(EacpComponent* owner);
EACP_API void eacp_shape_set_fill(EacpShape* shape, EacpPath* path, bool even_odd);
EACP_API void eacp_shape_set_stroke(EacpShape* shape, EacpPath* path, float width, int32_t cap, int32_t join);
EACP_API void eacp_shape_clear(EacpShape* shape);

// RGBA, 8 bits a channel, straight alpha.
EACP_API EacpImage* eacp_image_new(int32_t width, int32_t height);
EACP_API EacpImage* eacp_image_from_rgba(int32_t width, int32_t height, const void* pixels);
// Decodes a PNG or JPEG. Null on failure, with the reason in last_error.
EACP_API EacpImage* eacp_image_load(const char* path);
EACP_API EacpImage* eacp_image_decode(const void* data, int64_t bytes);
EACP_API EacpImage* eacp_image_from_svg(const char* markup, int32_t width, int32_t height);
EACP_API void eacp_image_free(EacpImage* image);
// Writes PNG or JPEG by the path's extension.
EACP_API bool eacp_image_save(EacpImage* image, const char* path);
EACP_API int32_t eacp_image_width(EacpImage* image);
EACP_API int32_t eacp_image_height(EacpImage* image);
EACP_API EacpColor eacp_image_pixel(EacpImage* image, int32_t x, int32_t y);
EACP_API void eacp_image_set_pixel(EacpImage* image, int32_t x, int32_t y, EacpColor colour);
// Copies the pixels out. Returns the bytes copied, 0 if `capacity` is short.
EACP_API int64_t eacp_image_read(EacpImage* image, void* destination, int64_t capacity);
EACP_API void eacp_image_write(EacpImage* image, const void* pixels, int64_t bytes);

EACP_API EacpColor eacp_colour_hsv(float hue_degrees, float saturation, float value, float alpha);
EACP_API EacpColor eacp_colour_mix(EacpColor a, EacpColor b, float amount);
EACP_API EacpColor eacp_colour_brighter(EacpColor colour, float amount);
EACP_API EacpColor eacp_colour_darker(EacpColor colour, float amount);

// @module widgets

// Every widget is an EacpComponent, so the component functions work on it.
// A widget function given the wrong kind of component reports and does nothing.
// Setting a value from code does not call the change callback.

// The colour a widget uses for its active parts. Works on any widget with one.
EACP_API void eacp_widget_set_accent(EacpComponent* widget, EacpColor colour);
// Labels, buttons, checkboxes and text editors.
EACP_API void eacp_widget_set_text(EacpComponent* widget, const char* text);
// The same but for buttons, plus the chosen text of a combo box.
EACP_API const char* eacp_widget_text(EacpComponent* widget);

EACP_API EacpComponent* eacp_label_new(const char* text);
EACP_API void eacp_label_set_colour(EacpComponent* label, EacpColor colour);
EACP_API void eacp_label_set_align(EacpComponent* label, int32_t align);
EACP_API void eacp_label_set_font_size(EacpComponent* label, float size);
EACP_API void eacp_label_set_font_style(EacpComponent* label, int32_t style);

EACP_API EacpComponent* eacp_button_new(const char* text);
EACP_API void eacp_button_on_click(EacpComponent* button, EacpAction handler);
EACP_API void eacp_button_set_toggleable(EacpComponent* button, bool toggleable);
EACP_API void eacp_button_set_on(EacpComponent* button, bool on);
EACP_API bool eacp_button_is_on(EacpComponent* button);

EACP_API EacpComponent* eacp_checkbox_new(const char* text);
EACP_API void eacp_checkbox_on_change(EacpComponent* checkbox, EacpBoolFn handler);
EACP_API void eacp_checkbox_set_checked(EacpComponent* checkbox, bool checked);
EACP_API bool eacp_checkbox_is_checked(EacpComponent* checkbox);

// Sliders and knobs run from 0 to 1. A double click returns to the default.
EACP_API EacpComponent* eacp_slider_new(bool vertical);
EACP_API EacpComponent* eacp_knob_new(void);
EACP_API void eacp_slider_set_value(EacpComponent* slider, float value);
EACP_API float eacp_slider_value(EacpComponent* slider);
EACP_API void eacp_slider_set_default(EacpComponent* slider, float value);
EACP_API void eacp_slider_on_change(EacpComponent* slider, EacpFloatFn handler);
EACP_API void eacp_slider_on_drag(EacpComponent* slider, EacpAction started, EacpAction ended);

EACP_API EacpComponent* eacp_text_editor_new(const char* text);
EACP_API void eacp_text_editor_set_multi_line(EacpComponent* editor, bool multi_line);
EACP_API void eacp_text_editor_set_placeholder(EacpComponent* editor, const char* text);
EACP_API void eacp_text_editor_set_read_only(EacpComponent* editor, bool read_only);
// Masks what is typed. An empty string shows it again.
EACP_API void eacp_text_editor_set_password(EacpComponent* editor, const char* mask);
EACP_API void eacp_text_editor_set_font(EacpComponent* editor, const char* family, float size);
EACP_API void eacp_text_editor_set_colour(EacpComponent* editor, EacpColor colour);
EACP_API void eacp_text_editor_select(EacpComponent* editor, int32_t anchor, int32_t caret);
EACP_API void eacp_text_editor_select_all(EacpComponent* editor);
EACP_API int32_t eacp_text_editor_caret(EacpComponent* editor);
EACP_API const char* eacp_text_editor_selected_text(EacpComponent* editor);
EACP_API void eacp_text_editor_undo(EacpComponent* editor);
EACP_API void eacp_text_editor_redo(EacpComponent* editor);
EACP_API void eacp_text_editor_on_change(EacpComponent* editor, EacpTextFn handler);
EACP_API void eacp_text_editor_on_return(EacpComponent* editor, EacpTextFn handler);
EACP_API void eacp_text_editor_on_escape(EacpComponent* editor, EacpAction handler);
EACP_API void eacp_text_editor_on_focus(EacpComponent* editor, EacpBoolFn handler);

EACP_API EacpComponent* eacp_combo_box_new(const char* placeholder);
EACP_API void eacp_combo_box_add(EacpComponent* combo, const char* text);
EACP_API void eacp_combo_box_clear(EacpComponent* combo);
EACP_API int32_t eacp_combo_box_count(EacpComponent* combo);
// -1 selects nothing.
EACP_API void eacp_combo_box_select(EacpComponent* combo, int32_t index);
EACP_API int32_t eacp_combo_box_selected(EacpComponent* combo);
EACP_API void eacp_combo_box_on_change(EacpComponent* combo, EacpIntFn handler);

// A list asks how many rows there are and paints only the ones in view.
EACP_API EacpComponent* eacp_list_box_new(EacpCountFn count, EacpRowFn paint_row);
// Call after the number of rows changes.
EACP_API void eacp_list_box_update(EacpComponent* list);
EACP_API void eacp_list_box_set_row_height(EacpComponent* list, float height);
EACP_API void eacp_list_box_select(EacpComponent* list, int32_t row);
EACP_API int32_t eacp_list_box_selected(EacpComponent* list);
EACP_API void eacp_list_box_scroll_to(EacpComponent* list, int32_t row);
// With columns, each cell is painted by `paint_cell` over its row.
EACP_API void eacp_list_box_add_column(EacpComponent* list, const char* name, float width);
EACP_API void eacp_list_box_on_paint_cell(EacpComponent* list, EacpCellFn paint_cell);
EACP_API void eacp_list_box_on_select(EacpComponent* list, EacpIntFn handler);
EACP_API void eacp_list_box_on_double_click(EacpComponent* list, EacpIntFn handler);

EACP_API EacpComponent* eacp_tab_bar_new(void);
EACP_API void eacp_tab_bar_add(EacpComponent* tabs, const char* name);
// Tabs with a page each. The pages are not owned.
EACP_API EacpComponent* eacp_tabs_new(void);
EACP_API void eacp_tabs_add(EacpComponent* tabs, const char* name, EacpComponent* page);
// These three take either kind.
EACP_API void eacp_tabs_select(EacpComponent* tabs, int32_t index);
EACP_API int32_t eacp_tabs_selected(EacpComponent* tabs);
EACP_API void eacp_tabs_on_change(EacpComponent* tabs, EacpIntFn handler);

// Scrolls content taller than itself. Give the content its height first, and
// keep it alive as long as the panel. The same goes for tabs and viewports.
EACP_API EacpComponent* eacp_scroll_panel_new(EacpComponent* content);
EACP_API void eacp_scroll_panel_set_position(EacpComponent* panel, float offset);
EACP_API float eacp_scroll_panel_position(EacpComponent* panel);
// Scrolls both ways, with scrollbars.
EACP_API EacpComponent* eacp_viewport_new(EacpComponent* content);
EACP_API void eacp_viewport_set_content_size(EacpComponent* viewport, float width, float height);
EACP_API void eacp_viewport_set_position(EacpComponent* viewport, EacpPoint position);
EACP_API EacpPoint eacp_viewport_position(EacpComponent* viewport);
EACP_API void eacp_viewport_on_moved(EacpComponent* viewport, EacpPointFn handler);

// An SVG document fitted to the component. Null when the markup does not parse.
EACP_API EacpComponent* eacp_svg_new(const char* markup);
EACP_API bool eacp_svg_set_markup(EacpComponent* svg, const char* markup);

// @module menu

EACP_API EacpMenu* eacp_menu_new(const char* title);
// The app menu with About, Hide and Quit, and the Edit menu with the clipboard
// commands.
EACP_API EacpMenu* eacp_menu_standard_app(const char* app_name);
EACP_API EacpMenu* eacp_menu_standard_edit(void);
EACP_API void eacp_menu_free(EacpMenu* menu);
EACP_API void eacp_menu_add(EacpMenu* menu, const char* title, EacpAction action);
// `key` is the character, such as "s". `modifiers` is a sum of EACP_MOD_*.
EACP_API void eacp_menu_add_shortcut(EacpMenu* menu, const char* title, const char* key, int32_t modifiers, EacpAction action);
EACP_API void eacp_menu_add_checkable(EacpMenu* menu, const char* title, EacpTestFn checked, EacpAction action);
EACP_API void eacp_menu_add_separator(EacpMenu* menu);
// Copies `submenu` in.
EACP_API void eacp_menu_add_submenu(EacpMenu* menu, EacpMenu* submenu);
EACP_API int32_t eacp_menu_count(EacpMenu* menu);
// Shows the menu over a component's tree at a point in its space.
EACP_API bool eacp_menu_popup(EacpMenu* menu, EacpComponent* component, EacpPoint point);

EACP_API EacpMenuBar* eacp_menu_bar_new(void);
EACP_API void eacp_menu_bar_free(EacpMenuBar* bar);
EACP_API void eacp_menu_bar_add(EacpMenuBar* bar, EacpMenu* menu);
// Installs the bar as the application's, or the window's off macOS.
EACP_API void eacp_menu_bar_install(EacpMenuBar* bar, EacpWindow* window);
// The bar as a component, drawn inside the tree.
EACP_API EacpComponent* eacp_menu_bar_component(EacpMenuBar* bar);

EACP_API EacpTray* eacp_tray_new(EacpImage* icon, const char* tooltip);
EACP_API void eacp_tray_free(EacpTray* tray);
EACP_API void eacp_tray_set_icon(EacpTray* tray, EacpImage* icon);
// Draws the icon as a mask in the menu bar's own colour.
EACP_API void eacp_tray_set_template(EacpTray* tray, bool is_template);
EACP_API void eacp_tray_set_menu(EacpTray* tray, EacpMenu* menu);
EACP_API void eacp_tray_on_click(EacpTray* tray, EacpAction handler);

// @module net

EACP_API EacpRequest* eacp_request_new(const char* method, const char* url);
EACP_API void eacp_request_free(EacpRequest* request);
EACP_API void eacp_request_set_header(EacpRequest* request, const char* name, const char* value);
EACP_API void eacp_request_set_body(EacpRequest* request, const char* body);
EACP_API void eacp_request_set_body_bytes(EacpRequest* request, const void* data, int64_t bytes);
EACP_API void eacp_request_set_timeout(EacpRequest* request, int32_t milliseconds);
EACP_API void eacp_request_add_form_field(EacpRequest* request, const char* name, const char* value);
EACP_API void eacp_request_add_form_file(EacpRequest* request, const char* name, const char* path);
// Sends without blocking; the answer arrives on the event loop. The request
// can be freed straight away.
EACP_API void eacp_request_send(EacpRequest* request, EacpResponseFn received);
EACP_API void eacp_request_download(EacpRequest* request, const char* path, EacpResponseFn received);
// Blocks until answered. The response is the caller's to free.
EACP_API EacpResponse* eacp_request_perform(EacpRequest* request);
// What a server's route reads.
EACP_API const char* eacp_request_method(EacpRequest* request);
EACP_API const char* eacp_request_path(EacpRequest* request);
EACP_API const char* eacp_request_body(EacpRequest* request);
EACP_API const char* eacp_request_header(EacpRequest* request, const char* name);
EACP_API const char* eacp_request_param(EacpRequest* request, const char* name);

// 0 when no answer came; response_error says why.
EACP_API int32_t eacp_response_status(EacpResponse* response);
EACP_API const char* eacp_response_error(EacpResponse* response);
EACP_API const char* eacp_response_body(EacpResponse* response);
EACP_API int64_t eacp_response_size(EacpResponse* response);
EACP_API int64_t eacp_response_read(EacpResponse* response, void* destination, int64_t capacity);
EACP_API const char* eacp_response_header(EacpResponse* response, const char* name);
EACP_API void eacp_response_free(EacpResponse* response);
// What a server's route writes. The status starts at 200.
EACP_API void eacp_response_set_status(EacpResponse* response, int32_t status);
EACP_API void eacp_response_set_header(EacpResponse* response, const char* name, const char* value);
EACP_API void eacp_response_set_body(EacpResponse* response, const char* body, const char* content_type);

// An HTTP server on the event loop, bound to the loopback interface unless
// `all_interfaces`.
EACP_API EacpServer* eacp_server_new(bool all_interfaces);
EACP_API void eacp_server_free(EacpServer* server);
// A path ending in * matches by prefix.
EACP_API void eacp_server_route(EacpServer* server, const char* method, const char* path, EacpRouteFn handler);
// Port 0 picks a free one; server_port says which.
EACP_API bool eacp_server_listen(EacpServer* server, int32_t port);
EACP_API int32_t eacp_server_port(EacpServer* server);
EACP_API void eacp_server_stop(EacpServer* server);

// A WebSocket client. The callbacks run on the event loop.
EACP_API EacpSocket* eacp_socket_open(const char* url, EacpAction opened, EacpMessageFn received, EacpCloseFn closed, EacpTextFn failed);
EACP_API void eacp_socket_free(EacpSocket* socket);
EACP_API void eacp_socket_send(EacpSocket* socket, const char* text);
EACP_API void eacp_socket_send_bytes(EacpSocket* socket, const void* data, int64_t bytes);
EACP_API void eacp_socket_close(EacpSocket* socket);
EACP_API bool eacp_socket_is_open(EacpSocket* socket);

// A WebSocket server on the event loop. A client's number is good from
// `connected` to `disconnected`.
EACP_API EacpSocketServer* eacp_socket_server_new(bool all_interfaces, EacpClientFn connected, EacpClientMessageFn received, EacpClientFn disconnected);
EACP_API void eacp_socket_server_free(EacpSocketServer* server);
// Port 0 picks a free one; socket_server_port says which.
EACP_API bool eacp_socket_server_listen(EacpSocketServer* server, int32_t port);
EACP_API int32_t eacp_socket_server_port(EacpSocketServer* server);
EACP_API int32_t eacp_socket_server_count(EacpSocketServer* server);
EACP_API void eacp_socket_server_send(EacpSocketServer* server, int64_t client, const char* text);
EACP_API void eacp_socket_server_send_bytes(EacpSocketServer* server, int64_t client, const void* data, int64_t bytes);
EACP_API void eacp_socket_server_broadcast(EacpSocketServer* server, const char* text);
EACP_API void eacp_socket_server_disconnect(EacpSocketServer* server, int64_t client);

// @module web

// The system web view. `debug` turns on the inspector.
EACP_API EacpWebView* eacp_web_new(bool debug);
EACP_API void eacp_web_free(EacpWebView* web);
EACP_API void eacp_web_load_url(EacpWebView* web, const char* url);
EACP_API void eacp_web_load_html(EacpWebView* web, const char* html, const char* base_url);
EACP_API void eacp_web_eval(EacpWebView* web, const char* script, EacpResultFn done);
// Receives window.webkit.messageHandlers.<name>.postMessage(text).
EACP_API void eacp_web_on_message(EacpWebView* web, const char* name, EacpTextFn handler);
EACP_API void eacp_web_add_script(EacpWebView* web, const char* source, bool at_document_start);
EACP_API void eacp_web_on_loaded(EacpWebView* web, EacpTextFn handler);
EACP_API void eacp_web_on_failed(EacpWebView* web, EacpTextFn handler);
EACP_API void eacp_web_on_title(EacpWebView* web, EacpTextFn handler);
EACP_API void eacp_web_back(EacpWebView* web);
EACP_API void eacp_web_forward(EacpWebView* web);
EACP_API void eacp_web_reload(EacpWebView* web);
EACP_API const char* eacp_web_url(EacpWebView* web);
EACP_API const char* eacp_web_title(EacpWebView* web);
EACP_API void eacp_web_set_zoom(EacpWebView* web, double level);

// @module input

enum
{
    EACP_PAD_SOUTH = 0,
    EACP_PAD_EAST = 1,
    EACP_PAD_WEST = 2,
    EACP_PAD_NORTH = 3,
    EACP_PAD_LEFT_SHOULDER = 4,
    EACP_PAD_RIGHT_SHOULDER = 5,
    EACP_PAD_LEFT_STICK = 6,
    EACP_PAD_RIGHT_STICK = 7,
    EACP_PAD_START = 8,
    EACP_PAD_BACK = 9,
    EACP_PAD_HOME = 10,
    EACP_PAD_DPAD_UP = 11,
    EACP_PAD_DPAD_DOWN = 12,
    EACP_PAD_DPAD_LEFT = 13,
    EACP_PAD_DPAD_RIGHT = 14
};

enum
{
    EACP_AXIS_LEFT_X = 0,
    EACP_AXIS_LEFT_Y = 1,
    EACP_AXIS_RIGHT_X = 2,
    EACP_AXIS_RIGHT_Y = 3,
    EACP_AXIS_LEFT_TRIGGER = 4,
    EACP_AXIS_RIGHT_TRIGGER = 5
};

// Keyboard, mouse and gamepad state for a game loop. Call input_poll once a
// frame, then ask.
EACP_API EacpInput* eacp_input_new(EacpWindow* window);
EACP_API void eacp_input_free(EacpInput* input);
EACP_API void eacp_input_poll(EacpInput* input);
EACP_API bool eacp_input_is_down(EacpInput* input, int32_t key);
EACP_API bool eacp_input_was_pressed(EacpInput* input, int32_t key);
EACP_API bool eacp_input_was_released(EacpInput* input, int32_t key);
EACP_API bool eacp_input_is_mouse_down(EacpInput* input, int32_t button);
EACP_API EacpPoint eacp_input_mouse_delta(EacpInput* input);
EACP_API int32_t eacp_input_pad_count(EacpInput* input);
EACP_API bool eacp_input_pad_is_down(EacpInput* input, int32_t pad, int32_t button);
EACP_API bool eacp_input_pad_was_pressed(EacpInput* input, int32_t pad, int32_t button);
EACP_API float eacp_input_pad_axis(EacpInput* input, int32_t pad, int32_t axis);

// @module gpu

// Shaders are source text in the backend's own language. A Metal shader finds
// vertex and storage buffer n at [[buffer(n)]] in a kernel, storage buffer n of
// a draw at [[buffer(24 + n)]], and uniform block n at [[buffer(16 + n)]].

enum
{
    EACP_BUFFER_VERTEX = 0,
    EACP_BUFFER_INDEX = 1,
    EACP_BUFFER_STORAGE = 2
};

enum
{
    EACP_TEXTURE_RGBA8 = 0,
    EACP_TEXTURE_BGRA8 = 1,
    EACP_TEXTURE_R8 = 2,
    EACP_TEXTURE_RGBA16F = 4,
    EACP_TEXTURE_RGBA32F = 5,
    EACP_TEXTURE_R32F = 6
};

enum
{
    EACP_VERTEX_FLOAT = 0,
    EACP_VERTEX_FLOAT2 = 1,
    EACP_VERTEX_FLOAT3 = 2,
    EACP_VERTEX_FLOAT4 = 3,
    EACP_VERTEX_UBYTE4_NORM = 4
};

enum
{
    EACP_TOPOLOGY_TRIANGLES = 0,
    EACP_TOPOLOGY_TRIANGLE_STRIP = 1,
    EACP_TOPOLOGY_LINES = 2,
    EACP_TOPOLOGY_LINE_STRIP = 3,
    EACP_TOPOLOGY_POINTS = 4
};

enum
{
    EACP_BLEND_NONE = 0,
    EACP_BLEND_ALPHA = 1,
    EACP_BLEND_ALPHA_ONTO_TRANSPARENT = 2,
    EACP_BLEND_ADDITIVE = 3
};

enum
{
    EACP_CULL_NONE = 0,
    EACP_CULL_FRONT = 1,
    EACP_CULL_BACK = 2
};

EACP_API bool eacp_gpu_is_available(void);
EACP_API const char* eacp_gpu_name(void);

// A component drawn by GPU passes, composited with the widgets around it.
// `render` runs when it needs a frame.
EACP_API EacpComponent* eacp_gpu_component_new(EacpFrameFn render);
// Renders every refresh, calling `update` first.
EACP_API void eacp_gpu_component_on_update(EacpComponent* component, EacpTickFn update);
EACP_API void eacp_gpu_component_set_continuous(EacpComponent* component, bool continuous);
EACP_API void eacp_gpu_component_set_samples(EacpComponent* component, int32_t samples);
EACP_API void eacp_gpu_component_set_depth(EacpComponent* component, bool depth);
EACP_API void eacp_gpu_component_set_transparent(EacpComponent* component, bool transparent);

// A vertex and fragment shader. Leave the languages you do not target empty.
// Check gpu_shader_error for what the compiler said.
EACP_API EacpShader* eacp_gpu_shader_new(const char* msl, const char* hlsl, const char* glsl, const char* wgsl, const char* vertex_entry, const char* fragment_entry);
// A kernel, with its threads per group on each axis.
EACP_API EacpShader* eacp_gpu_kernel_new(const char* msl, const char* hlsl, const char* glsl, const char* wgsl, const char* entry, int32_t group_x, int32_t group_y, int32_t group_z);
EACP_API void eacp_gpu_shader_free(EacpShader* shader);
EACP_API bool eacp_gpu_shader_is_valid(EacpShader* shader);
EACP_API const char* eacp_gpu_shader_error(EacpShader* shader);

// `data` may be null for a buffer the GPU fills.
EACP_API EacpBuffer* eacp_gpu_buffer_new(const void* data, int64_t bytes, int32_t usage);
EACP_API void eacp_gpu_buffer_free(EacpBuffer* buffer);
EACP_API void eacp_gpu_buffer_update(EacpBuffer* buffer, const void* data, int64_t bytes, int64_t offset);
EACP_API void eacp_gpu_buffer_read(EacpBuffer* buffer, void* destination, int64_t bytes, int64_t offset);
EACP_API int64_t eacp_gpu_buffer_size(EacpBuffer* buffer);

EACP_API EacpTexture* eacp_gpu_texture_new(int32_t width, int32_t height, int32_t format, bool render_target, bool compute_write, const void* pixels);
EACP_API EacpTexture* eacp_gpu_texture_from_image(EacpImage* image);
EACP_API void eacp_gpu_texture_free(EacpTexture* texture);
EACP_API void eacp_gpu_texture_update(EacpTexture* texture, const void* pixels);
// Copies the pixels out, tightly packed.
EACP_API void eacp_gpu_texture_read(EacpTexture* texture, void* destination);

EACP_API EacpVertexLayout* eacp_gpu_layout_new(int32_t stride);
EACP_API void eacp_gpu_layout_free(EacpVertexLayout* layout);
EACP_API void eacp_gpu_layout_add(EacpVertexLayout* layout, int32_t format, int32_t offset);

typedef struct EacpPipelineOptions
{
    int32_t format;
    int32_t topology;
    int32_t blend;
    int32_t cull;
    int32_t samples;
    bool depth;
    bool depth_write;
} EacpPipelineOptions;

// The defaults: opaque triangles into a component's own BGRA8 target.
EACP_API EacpPipelineOptions eacp_gpu_pipeline_options(void);
// `layout` may be null when the vertex shader makes its own positions.
EACP_API EacpPipeline* eacp_gpu_pipeline_new(EacpShader* shader, EacpVertexLayout* layout, EacpPipelineOptions options);
EACP_API EacpPipeline* eacp_gpu_compute_pipeline_new(EacpShader* kernel);
EACP_API void eacp_gpu_pipeline_free(EacpPipeline* pipeline);
EACP_API bool eacp_gpu_pipeline_is_valid(EacpPipeline* pipeline);

// The frame's size in pixels.
EACP_API EacpPoint eacp_frame_pixel_size(EacpFrame* frame);
// Passes run in order. End one before beginning the next; one left open is
// ended when the render callback returns.
EACP_API EacpRenderPass* eacp_frame_begin_pass(EacpFrame* frame, EacpColor clear);
EACP_API EacpRenderPass* eacp_frame_begin_texture_pass(EacpFrame* frame, EacpTexture* target, EacpColor clear);
EACP_API EacpComputePass* eacp_frame_begin_compute(EacpFrame* frame);

EACP_API void eacp_pass_end(EacpRenderPass* pass);
EACP_API void eacp_pass_set_pipeline(EacpRenderPass* pass, EacpPipeline* pipeline);
EACP_API void eacp_pass_set_vertex_buffer(EacpRenderPass* pass, EacpBuffer* buffer, int32_t index);
EACP_API void eacp_pass_set_storage_buffer(EacpRenderPass* pass, EacpBuffer* buffer, int32_t slot);
EACP_API void eacp_pass_set_texture(EacpRenderPass* pass, EacpTexture* texture, int32_t slot, bool linear, bool repeat);
// Uniform bytes for both stages.
EACP_API void eacp_pass_set_uniforms(EacpRenderPass* pass, const void* data, int32_t bytes, int32_t slot);
EACP_API void eacp_pass_set_viewport(EacpRenderPass* pass, EacpRect area);
EACP_API void eacp_pass_set_scissor(EacpRenderPass* pass, EacpRect area);
EACP_API void eacp_pass_draw(EacpRenderPass* pass, int32_t vertices, int32_t first);
EACP_API void eacp_pass_draw_instanced(EacpRenderPass* pass, int32_t vertices, int32_t instances);
// Indices are 32 bit.
EACP_API void eacp_pass_draw_indexed(EacpRenderPass* pass, EacpBuffer* indices, int32_t count, int32_t instances);

EACP_API void eacp_compute_end(EacpComputePass* pass);
EACP_API void eacp_compute_set_pipeline(EacpComputePass* pass, EacpPipeline* pipeline);
EACP_API void eacp_compute_set_input(EacpComputePass* pass, EacpBuffer* buffer, int32_t slot);
EACP_API void eacp_compute_set_output(EacpComputePass* pass, EacpBuffer* buffer, int32_t slot);
EACP_API void eacp_compute_set_input_texture(EacpComputePass* pass, EacpTexture* texture, int32_t slot);
EACP_API void eacp_compute_set_output_texture(EacpComputePass* pass, EacpTexture* texture, int32_t slot);
EACP_API void eacp_compute_set_uniforms(EacpComputePass* pass, const void* data, int32_t bytes, int32_t slot);
// Counts are in threads, rounded up to whole groups, so a kernel has to check
// its index against the real count.
EACP_API void eacp_compute_dispatch(EacpComputePass* pass, int32_t count);
EACP_API void eacp_compute_dispatch_2d(EacpComputePass* pass, int32_t width, int32_t height);

// GPU work outside a frame. commands_run submits and waits.
EACP_API EacpCommands* eacp_commands_new(void);
EACP_API EacpComputePass* eacp_commands_begin_compute(EacpCommands* commands);
EACP_API void eacp_commands_run(EacpCommands* commands);
EACP_API void eacp_commands_free(EacpCommands* commands);

#ifdef __cplusplus
}
#endif
