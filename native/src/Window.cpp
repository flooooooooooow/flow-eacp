#include "Window.h"

#include <eacp/Core/Threads/Timer.h>
#include <eacp/WebView/WebView.h>

#include <chrono>

namespace flow
{
namespace
{
double now()
{
    auto time = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration<double>(time).count();
}

EA::Vector<Graphics::WindowFlags> flagsFrom(const EacpWindowOptions& options)
{
    using Graphics::WindowFlags;

    auto flags = EA::Vector<WindowFlags> {};
    flags.push_back(options.borderless ? WindowFlags::Borderless
                                       : WindowFlags::Titled);

    if (options.closable)
        flags.push_back(WindowFlags::Closable);
    if (options.miniaturizable)
        flags.push_back(WindowFlags::Miniaturizable);
    if (options.resizable)
        flags.push_back(WindowFlags::Resizable);
    if (options.full_size_content)
        flags.push_back(WindowFlags::FullSizeContentView);

    return flags;
}

Graphics::WindowOptions optionsFrom(const EacpWindowOptions& options)
{
    auto result = Graphics::WindowOptions {};
    result.title = text(options.title);
    result.width = options.width;
    result.height = options.height;
    result.minWidth = options.min_width;
    result.minHeight = options.min_height;
    result.flags = flagsFrom(options);
    result.isPrimary = options.primary;
    result.hidesOnClose = options.hides_on_close;
    result.showTitle = options.show_title;
    result.titlebarTransparent = options.titlebar_transparent;
    result.transparentBackground = options.transparent;
    result.alwaysOnTop = options.always_on_top;
    result.visibleOnAllWorkspaces = options.on_all_workspaces;
    result.showInactive = options.show_inactive;
    result.ignoresMouseEvents = options.ignores_mouse;

    if (options.has_background)
        result.backgroundColor = from(options.background);
    if (options.corner_radius >= 0.f)
        result.cornerRadius = options.corner_radius;
    if (options.has_position)
        result.initialPosition = Graphics::Point {options.x, options.y};
    if (options.aspect_width > 0.f && options.aspect_height > 0.f)
        result.aspectRatio =
            Graphics::Point {options.aspect_width, options.aspect_height};

    return result;
}
} // namespace

void Host::send(int32_t kind,
                Graphics::Point position,
                Graphics::Point down,
                Graphics::Point wheel,
                int clicks,
                Graphics::ModifierKeys modifiers)
{
    auto event = Graphics::MouseEvent {};
    event.pos = position;
    event.downPos = down;
    event.delta = {position.x - lastPosition.x, position.y - lastPosition.y};
    event.rawDelta = event.delta;
    event.modifiers = modifiers;
    event.clickCount = clicks;
    event.timestamp = now();
    lastPosition = position;

    switch (kind)
    {
        case EACP_MOUSE_DOWN:
            event.type = Graphics::MouseEventType::Down;
            return view.mouseDown(event);
        case EACP_MOUSE_UP:
            event.type = Graphics::MouseEventType::Up;
            return view.mouseUp(event);
        case EACP_MOUSE_DRAG:
            event.type = Graphics::MouseEventType::Dragged;
            return view.mouseDragged(event);
        case EACP_MOUSE_MOVE:
            event.type = Graphics::MouseEventType::Moved;
            return view.mouseMoved(event);
        case EACP_MOUSE_EXIT:
            event.type = Graphics::MouseEventType::Exited;
            return view.mouseExited(event);
        case EACP_MOUSE_WHEEL:
            event.type = Graphics::MouseEventType::Wheel;
            event.delta = wheel;
            event.preciseScrolling = true;
            return view.mouseWheel(event);
        default:
            report("eacp_host_send_mouse", "no such kind of event");
    }
}

Window::Window(const EacpWindowOptions& options, UI::Component& root)
    : host(std::make_unique<Host>())
{
    if (options.has_background)
        host->view.setBackgroundColour(from(options.background));
    if (options.font_size > 0.f)
        host->view.setFontPointSize(options.font_size);

    host->view.setRootComponent(root);

    if (options.focus_root)
        root.grabKeyboardFocus();

    open(options, host->view);
}

Window::Window(const EacpWindowOptions& options, Graphics::View& view)
{
    open(options, view);
}

void Window::open(const EacpWindowOptions& options, Graphics::View& view)
{
    auto native = optionsFrom(options);
    auto standard = native.effectiveOnQuit();

    native.onQuit = [this, standard]
    {
        if (closed.fn != nullptr)
            call(closed);
        else
            standard();
    };
    native.onResize = [this](int width, int height)
    {
        if (resized.fn != nullptr)
            call(resized, width, height);
    };

    window = std::make_unique<Graphics::Window>(view, native);

    // The system tells the view its size on the next layout. Callers read the
    // root's bounds straight after this, so settle it now.
    auto size = window->getSize();
    view.setBounds({0.f, 0.f, size.x, size.y});
    view.resized();
}
} // namespace flow

using namespace flow;

namespace
{
EacpWindow* openWindow(std::unique_ptr<flow::Window> window)
{
    auto* raw = own(std::move(window));

    if (auto* host = raw->host.get())
    {
        handles().add(host, typeid(Host), [] {});
        handles().attach(raw, [host] { handles().forget(host); });
    }

    return reinterpret_cast<EacpWindow*>(raw);
}

UI::ColourKey colourKey(const std::string& name)
{
    return UI::ColourKey {name};
}
} // namespace

#define EACP_WINDOW(name, handle, ...)                                              \
    EACP_FIND(flow::Window, name##Owner, handle, __VA_ARGS__);                      \
    auto* name = name##Owner->window.get()

#define EACP_HOST(name, handle, ...)                                                \
    EACP_FIND(flow::Host, name##Owner, handle, __VA_ARGS__);                        \
    auto* name = &name##Owner->view

EacpWindowOptions eacp_window_options(const char* title, int32_t width, int32_t height)
{
    return {.title = title,
            .width = width,
            .height = height,
            .corner_radius = -1.f,
            .resizable = true,
            .closable = true,
            .miniaturizable = true,
            .primary = true,
            .show_title = true};
}

EacpWindow* eacp_window_new(EacpWindowOptions options, EacpComponent* root)
{
    EACP_COMPONENT(component, root, nullptr);
    return guarded(
        __func__,
        [&]
        { return openWindow(std::make_unique<flow::Window>(options, *component)); });
}

EacpWindow* eacp_window_new_web(EacpWindowOptions options, EacpWebView* web)
{
    EACP_FIND(Graphics::WebView, view, web, nullptr);
    return guarded(
        __func__,
        [&]
        {
            return openWindow(std::make_unique<flow::Window>(
                options, static_cast<Graphics::View&>(*view)));
        });
}

void eacp_window_free(EacpWindow* window)
{
    release<flow::Window>(window, __func__, When::whenIdle);
}

EacpHost* eacp_window_host(EacpWindow* window)
{
    EACP_FIND(flow::Window, target, window, nullptr);
    return reinterpret_cast<EacpHost*>(target->host.get());
}

void eacp_window_set_title(EacpWindow* window, const char* title)
{
    EACP_WINDOW(target, window);
    target->setTitle(text(title));
}

void eacp_window_to_front(EacpWindow* window)
{
    EACP_WINDOW(target, window);
    target->toFront();
}

void eacp_window_set_visible(EacpWindow* window, bool visible)
{
    EACP_WINDOW(target, window);
    target->setVisible(visible);
}

bool eacp_window_is_visible(EacpWindow* window)
{
    EACP_WINDOW(target, window, false);
    return target->isVisible();
}

EacpPoint eacp_window_position(EacpWindow* window)
{
    EACP_WINDOW(target, window, {});
    return to(target->getPosition());
}

void eacp_window_set_position(EacpWindow* window, EacpPoint position)
{
    EACP_WINDOW(target, window);
    target->setPosition(from(position));
}

EacpPoint eacp_window_size(EacpWindow* window)
{
    EACP_WINDOW(target, window, {});
    return to(target->getSize());
}

void eacp_window_set_size(EacpWindow* window, EacpPoint size)
{
    EACP_WINDOW(target, window);
    target->setSize(from(size));
}

void eacp_window_minimize(EacpWindow* window)
{
    EACP_WINDOW(target, window);
    target->minimize();
}

void eacp_window_toggle_maximize(EacpWindow* window)
{
    EACP_WINDOW(target, window);
    target->toggleMaximize();
}

void eacp_window_set_full_screen(EacpWindow* window, bool full_screen)
{
    EACP_WINDOW(target, window);
    target->setFullScreen(full_screen);
}

bool eacp_window_is_full_screen(EacpWindow* window)
{
    EACP_WINDOW(target, window, false);
    return target->isFullScreen();
}

void eacp_window_set_mouse_locked(EacpWindow* window, bool locked)
{
    EACP_WINDOW(target, window);
    target->setMouseLocked(locked);
}

bool eacp_window_is_key_down(EacpWindow* window, int32_t key)
{
    EACP_WINDOW(target, window, false);
    return target->isKeyPressed(static_cast<uint16_t>(key));
}

void eacp_window_on_close(EacpWindow* window, EacpAction handler)
{
    EACP_FIND(flow::Window, target, window);
    target->closed = handler;
}

void eacp_window_on_resize(EacpWindow* window, EacpSizeFn handler)
{
    EACP_FIND(flow::Window, target, window);
    target->resized = handler;
}

void eacp_window_on_active(EacpWindow* window, EacpBoolFn handler)
{
    EACP_WINDOW(target, window);
    target->events.onActivationChanged = [handler](bool active)
    { call(handler, active); };
}

void eacp_window_on_moved(EacpWindow* window, EacpPointFn handler)
{
    EACP_WINDOW(target, window);
    target->events.onMoved = [handler](Graphics::Point p) { call(handler, to(p)); };
}

EacpHost* eacp_host_new(EacpComponent* root, float width, float height)
{
    EACP_COMPONENT(component, root, nullptr);
    return guarded(__func__,
                   [&]
                   {
                       auto host = std::make_unique<Host>();
                       host->view.setBounds({0.f, 0.f, width, height});
                       host->view.resized();
                       host->view.setRootComponent(*component);
                       return reinterpret_cast<EacpHost*>(own(std::move(host)));
                   });
}

void eacp_host_free(EacpHost* host)
{
    release<Host>(host, __func__, When::whenIdle);
}

void eacp_host_set_size(EacpHost* host, float width, float height)
{
    EACP_HOST(view, host);
    view->setBounds({0.f, 0.f, width, height});
    view->resized();
}

void eacp_host_set_background(EacpHost* host, EacpColor colour)
{
    EACP_HOST(view, host);
    view->setBackgroundColour(from(colour));
}

void eacp_host_set_font(EacpHost* host, const char* family, float size)
{
    EACP_HOST(view, host);
    auto font = view->getFont();

    if (auto name = text(family); !name.empty())
        font.family = name;
    if (size > 0.f)
        font.pointSize = size;

    view->setFont(font);
}

void eacp_host_set_theme_colour(EacpHost* host, const char* name, EacpColor colour)
{
    EACP_HOST(view, host);
    auto key = text(name);
    auto theme = view->getTheme();
    theme.set(colourKey(key), from(colour));
    view->setTheme(theme);
}

void eacp_host_set_theme_number(EacpHost* host, const char* name, float value)
{
    EACP_HOST(view, host);
    auto key = text(name);
    auto theme = view->getTheme();
    theme.set(UI::NumberKey {key}, value);
    view->setTheme(theme);
}

EacpColor eacp_host_theme_colour(EacpHost* host, const char* name)
{
    EACP_HOST(view, host, {});
    auto key = text(name);
    return to(view->getTheme().get(colourKey(key)));
}

void eacp_host_set_max_fps(EacpHost* host, int32_t fps)
{
    EACP_HOST(view, host);
    view->setAnimationMaxFps(fps);
}

EacpComponent* eacp_host_focused(EacpHost* host)
{
    EACP_HOST(view, host, nullptr);
    return handleOf(view->getFocusedComponent());
}

int32_t eacp_host_last_painted(EacpHost* host)
{
    EACP_HOST(view, host, 0);
    return view->getLastPaintedComponentCount();
}

EacpImage* eacp_host_snapshot(EacpHost* host, float scale)
{
    EACP_HOST(view, host, nullptr);
    return guarded(__func__,
                   [&]() -> EacpImage*
                   {
                       auto image = view->renderToImage(scale);

                       if (!image.isValid())
                       {
                           report("eacp_host_snapshot", "nothing was rendered");
                           return nullptr;
                       }

                       return reinterpret_cast<EacpImage*>(own(
                           std::make_unique<Graphics::Image>(std::move(image))));
                   });
}

void eacp_host_send_mouse(EacpHost* host,
                          int32_t kind,
                          EacpPoint position,
                          EacpPoint down,
                          EacpPoint wheel,
                          int32_t clicks,
                          int32_t modifiers)
{
    EACP_FIND(Host, target, host);
    target->send(kind,
                 from(position),
                 from(down),
                 from(wheel),
                 clicks,
                 modifiersFrom(modifiers));
}

void eacp_host_send_key(EacpHost* host,
                        int32_t key,
                        const char* value,
                        int32_t modifiers)
{
    EACP_HOST(view, host);
    auto event = Graphics::KeyEvent {};
    event.characters = text(value);
    event.charactersIgnoringModifiers = event.characters;
    event.keyCode = static_cast<uint16_t>(key);
    event.modifiers = modifiersFrom(modifiers);
    event.timestamp = now();
    view->keyDown(event);

    event.type = Graphics::KeyEventType::Up;
    view->keyUp(event);
}
