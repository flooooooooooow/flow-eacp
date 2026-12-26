#include "Support.h"

#include <eacp/Core/App/Alert.h>
#include <eacp/Core/App/AppEvents.h>
#include <eacp/Core/App/AppShell.h>
#include <eacp/Core/App/Clipboard.h>
#include <eacp/Core/App/FilePicker.h>
#include <eacp/Core/App/LoginItem.h>
#include <eacp/Core/App/ScreenAwake.h>
#include <eacp/Core/Threads/Timer.h>
#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/Logging.h>
#include <eacp/Graphics/Image/ClipboardImage.h>

#include <optional>

using namespace flow;

namespace
{
struct FlowApp
{
    explicit FlowApp(const EacpAction& setup) { call(setup); }
    ~FlowApp() { handles().freeAll(); }
};

struct FlowTimer
{
    FlowTimer(EacpAction action, int milliseconds)
        : timer([action] { call(action); }, Time::MS {milliseconds})
    {
    }

    Threads::Timer timer;
};

struct HotKey
{
    HotKey(int32_t modifiers, int32_t key, EacpAction pressed)
        : hotKey(modifiersFrom(modifiers),
                 static_cast<uint16_t>(key),
                 [pressed] { call(pressed); })
    {
    }

    Graphics::GlobalHotKey hotKey;
};

struct DarkModeObserver
{
    explicit DarkModeObserver(EacpBoolFn handler)
        : observer([handler](bool dark) { call(handler, dark); })
    {
    }

    Graphics::SystemAppearanceObserver observer;
};

Vector<std::string> extensionsFrom(const char* list)
{
    auto result = Vector<std::string> {};

    for (auto& part: Strings::split(text(list), ',', 0))
        if (auto name = std::string {Strings::trim(part)}; !name.empty())
            result.push_back(name);

    return result;
}

void answer(const EacpFilesFn& chosen, const Vector<std::string>& paths)
{
    auto list = StringList {paths};
    auto lent = Lent {list};
    call(chosen, lent.as<EacpStrings>());
}

Apps::FileChosenCallback answerOne(EacpFilesFn chosen)
{
    return [chosen](const std::optional<std::string>& path)
    {
        auto paths = Vector<std::string> {};

        if (path)
            paths.push_back(*path);

        answer(chosen, paths);
    };
}
} // namespace

int32_t eacp_app_run(EacpAction setup)
{
    if (Threads::isEventLoopRunning())
    {
        report(__func__, "the app is already running");
        return 1;
    }

    // Apps::run would take this library for a plug-in, whose host runs the
    // loop, and return at once. These are the steps it takes for a program.
    return guarded(__func__,
                   [&]
                   {
                       auto& factory = Apps::getAppFactory();
                       factory = Apps::Detail::makeAppFactory<FlowApp>(setup);
                       Apps::setReturnValue(0);
                       Threads::runEventLoop(factory);
                       return Apps::Detail::finishRootLoop();
                   });
}

void eacp_app_quit(int32_t exit_code)
{
    Apps::quit(exit_code);
}

void eacp_app_set_headless(bool headless)
{
    Apps::setHeadless(headless);
}

bool eacp_app_is_headless(void)
{
    return Apps::getAppEnvironment().headless;
}

void eacp_app_on_quit_requested(EacpTestFn allow)
{
    Apps::setQuitHandler([allow] { return call(allow); });
}

void eacp_app_on_reopen(EacpAction handler)
{
    Apps::setReopenHandler([handler] { call(handler); });
}

void eacp_app_set_dock_icon_visible(bool visible)
{
    Apps::setDockIconVisible(visible);
}

void eacp_app_set_badge(const char* value)
{
    Apps::setAppBadge(text(value));
}

void eacp_app_open_url(const char* url)
{
    Apps::openExternalURL(text(url));
}

void eacp_app_set_launch_at_login(bool enabled)
{
    guarded(__func__, [&] { Apps::setLaunchAtLogin(enabled); });
}

bool eacp_app_launches_at_login(void)
{
    return Apps::isLaunchAtLogin();
}

void eacp_app_keep_awake(bool awake)
{
    static auto& held = *new std::optional<Apps::KeepScreenAwake>;

    if (!awake)
        held.reset();
    else if (!held)
        held.emplace();
}

void eacp_call_async(EacpAction action)
{
    Threads::callAsync([action] { call(action); });
}

void eacp_call_after(int32_t milliseconds, EacpAction action)
{
    Threads::callAfter(Time::MS {milliseconds}, [action] { call(action); });
}

EacpTimer* eacp_timer_new(int32_t milliseconds, EacpAction action)
{
    if (milliseconds < 1)
    {
        report(__func__, "the interval has to be at least a millisecond");
        return nullptr;
    }

    return reinterpret_cast<EacpTimer*>(
        own(std::make_unique<FlowTimer>(action, milliseconds)));
}

void eacp_timer_free(EacpTimer* timer)
{
    release<FlowTimer>(timer, __func__, When::whenIdle);
}

void eacp_pump_events(int32_t milliseconds)
{
    guarded(__func__,
            [&] { Threads::runEventLoopFor(Time::MS {milliseconds}); });
}

bool eacp_pump_until(EacpTestFn ready, int32_t milliseconds)
{
    return guarded(__func__,
                   [&]
                   {
                       return Threads::runEventLoopUntil(
                           [&] { return call(ready); }, Time::MS {milliseconds});
                   });
}

bool eacp_clipboard_set_text(const char* value)
{
    return Clipboard::copyText(text(value));
}

const char* eacp_clipboard_text(void)
{
    return copyOut(Clipboard::getText());
}

bool eacp_clipboard_set_image(EacpImage* image)
{
    EACP_FIND(Graphics::Image, source, image, false);
    return Clipboard::copyImage(*source);
}

EacpImage* eacp_clipboard_image(void)
{
    if (!Clipboard::hasImage())
        return nullptr;

    return reinterpret_cast<EacpImage*>(
        own(std::make_unique<Graphics::Image>(Clipboard::getImage())));
}

void eacp_alert(const char* title,
                const char* message,
                int32_t icon,
                EacpStrings* buttons,
                EacpIntFn answered)
{
    auto options = Apps::AlertOptions {};
    options.title = text(title);
    options.message = text(message);
    options.icon = enumFrom(icon, Apps::AlertIcon::error);

    if (buttons != nullptr)
    {
        EACP_FIND(StringList, list, buttons);
        options.buttons = list->items;
    }

    Apps::showAlert(options, [answered](int button) { call(answered, button); });
}

void eacp_choose_files(const char* title,
                       const char* extensions,
                       bool allow_multiple,
                       EacpFilesFn chosen)
{
    auto options = Apps::FilePickerOptions {};
    options.title = text(title);
    options.allowedExtensions = extensionsFrom(extensions);
    options.allowMultiple = allow_multiple;

    Apps::chooseFilesAsync(options,
                           [chosen](const Vector<std::string>& paths)
                           { answer(chosen, paths); });
}

void eacp_choose_save_file(const char* title,
                           const char* suggested_name,
                           const char* extensions,
                           EacpFilesFn chosen)
{
    auto options = Apps::FileSaveOptions {};
    options.title = text(title);
    options.suggestedName = text(suggested_name);
    options.allowedExtensions = extensionsFrom(extensions);

    Apps::chooseSaveFileAsync(options, answerOne(chosen));
}

void eacp_choose_directory(const char* title, EacpFilesFn chosen)
{
    auto options = Apps::FilePickerOptions {};
    options.title = text(title);

    Apps::chooseDirectoryAsync(options, answerOne(chosen));
}

bool eacp_is_dark_mode(void)
{
    return Graphics::isSystemDarkMode();
}

void eacp_on_dark_mode_changed(EacpBoolFn handler)
{
    own(std::make_unique<DarkModeObserver>(handler));
}

EacpRect eacp_display_frame(void)
{
    return to(Graphics::primaryDisplay().frame);
}

EacpRect eacp_display_work_area(void)
{
    return to(Graphics::primaryDisplay().workArea);
}

float eacp_display_scale(void)
{
    return Graphics::primaryDisplay().backingScale;
}

EacpHotKey* eacp_hotkey_new(int32_t modifiers, int32_t key, EacpAction pressed)
{
    return guarded(__func__,
                   [&]
                   {
                       return reinterpret_cast<EacpHotKey*>(own(
                           std::make_unique<HotKey>(modifiers, key, pressed)));
                   });
}

void eacp_hotkey_free(EacpHotKey* hotkey)
{
    release<HotKey>(hotkey, __func__, When::whenIdle);
}

void eacp_log_line(const char* value)
{
    logMessage(text(value));
}

const char* eacp_directory(int32_t which)
{
    switch (which)
    {
        case EACP_DIR_HOME:
            return copyOut(FilePath::homeDirectory().str());
        case EACP_DIR_DOCUMENTS:
            return copyOut(FilePath::documentsDirectory().str());
        case EACP_DIR_DOWNLOADS:
            return copyOut(FilePath::downloadsDirectory().str());
        case EACP_DIR_DESKTOP:
            return copyOut(FilePath::desktopDirectory().str());
        case EACP_DIR_TEMP:
            return copyOut(FilePath::tempDirectory().str());
        case EACP_DIR_APP_SUPPORT:
            return copyOut(FilePath::appSupportDirectory().str());
        case EACP_DIR_APP_CACHE:
            return copyOut(FilePath::appCacheDirectory().str());
        case EACP_DIR_RESOURCES:
            return copyOut(Files::resourcesDirectory().str());
        default:
            report(__func__, "no such directory");
            return copyOut("");
    }
}
