#include "Window.h"

using namespace flow;

namespace
{
std::optional<Graphics::KeyEquivalent> shortcut(const char* key, int32_t modifiers)
{
    return Graphics::KeyEquivalent {text(key), modifiersFrom(modifiers)};
}

EacpMenu* ownMenu(Graphics::Menu menu)
{
    return reinterpret_cast<EacpMenu*>(
        own(std::make_unique<Graphics::Menu>(std::move(menu))));
}

// One popup is open at a time, as opening another closes it.
UI::PopupMenu* openPopup = nullptr;
} // namespace

EacpMenu* eacp_menu_new(const char* title)
{
    return ownMenu(Graphics::Menu {text(title)});
}

EacpMenu* eacp_menu_standard_app(const char* app_name)
{
    return ownMenu(Graphics::standardApplicationMenu(text(app_name)));
}

EacpMenu* eacp_menu_standard_edit(void)
{
    return ownMenu(Graphics::standardEditMenu());
}

void eacp_menu_free(EacpMenu* menu)
{
    release<Graphics::Menu>(menu, __func__);
}

void eacp_menu_add(EacpMenu* menu, const char* title, EacpAction action)
{
    EACP_FIND(Graphics::Menu, target, menu);
    target->add(
        Graphics::MenuItem::withAction(text(title), [action] { call(action); }));
}

void eacp_menu_add_shortcut(EacpMenu* menu,
                            const char* title,
                            const char* key,
                            int32_t modifiers,
                            EacpAction action)
{
    EACP_FIND(Graphics::Menu, target, menu);
    target->add(Graphics::MenuItem::withAction(
        text(title), [action] { call(action); }, shortcut(key, modifiers)));
}

void eacp_menu_add_checkable(EacpMenu* menu,
                             const char* title,
                             EacpTestFn checked,
                             EacpAction action)
{
    EACP_FIND(Graphics::Menu, target, menu);
    target->add(Graphics::MenuItem::withCheckableAction(
        text(title), [action] { call(action); }, [checked] { return call(checked); }));
}

void eacp_menu_add_separator(EacpMenu* menu)
{
    EACP_FIND(Graphics::Menu, target, menu);
    target->addSeparator();
}

void eacp_menu_add_submenu(EacpMenu* menu, EacpMenu* submenu)
{
    EACP_FIND(Graphics::Menu, target, menu);
    EACP_FIND(Graphics::Menu, inner, submenu);
    target->add(Graphics::MenuItem::withSubmenu(inner->title, *inner));
}

int32_t eacp_menu_count(EacpMenu* menu)
{
    EACP_FIND(Graphics::Menu, target, menu, 0);
    return static_cast<int32_t>(target->items.size());
}

bool eacp_menu_popup(EacpMenu* menu, EacpComponent* component, EacpPoint point)
{
    EACP_FIND(Graphics::Menu, target, menu, false);
    EACP_COMPONENT(over, component, false);

    if (handles().holds(openPopup, typeid(UI::PopupMenu)))
    {
        openPopup->dismiss();
        handles().free(openPopup, typeid(UI::PopupMenu), When::whenIdle);
    }

    openPopup = own(std::make_unique<UI::PopupMenu>(
        UI::MenuBarComponent::toPopupMenu(*target)));

    auto options = UI::PopupMenu::Options {};
    options.style = UI::PopupMenuStyle::fromTheme(over->getHostTheme());
    return openPopup->showAt(*over, {point.x, point.y, 0.f, 0.f}, options);
}

EacpMenuBar* eacp_menu_bar_new(void)
{
    return reinterpret_cast<EacpMenuBar*>(own(std::make_unique<Graphics::MenuBar>()));
}

void eacp_menu_bar_free(EacpMenuBar* bar)
{
    release<Graphics::MenuBar>(bar, __func__);
}

void eacp_menu_bar_add(EacpMenuBar* bar, EacpMenu* menu)
{
    EACP_FIND(Graphics::MenuBar, target, bar);
    EACP_FIND(Graphics::Menu, added, menu);
    target->add(*added);
}

void eacp_menu_bar_install(EacpMenuBar* bar, EacpWindow* window)
{
    EACP_FIND(Graphics::MenuBar, target, bar);
    EACP_FIND(flow::Window, owner, window);
    Graphics::setApplicationMenuBar(*target, *owner->window);
}

EacpComponent* eacp_menu_bar_component(EacpMenuBar* bar)
{
    EACP_FIND(Graphics::MenuBar, target, bar, nullptr);
    auto component = std::make_unique<UI::MenuBarComponent>();
    component->setMenuBar(*target);
    return ownComponent(std::move(component));
}

EacpTray* eacp_tray_new(EacpImage* icon, const char* tooltip)
{
    EACP_FIND(Graphics::Image, image, icon, nullptr);
    auto tray = std::make_unique<Graphics::TrayIcon>();
    tray->setIcon(*image);
    tray->setTooltip(text(tooltip));
    return reinterpret_cast<EacpTray*>(own(std::move(tray)));
}

void eacp_tray_free(EacpTray* tray)
{
    release<Graphics::TrayIcon>(tray, __func__, When::whenIdle);
}

void eacp_tray_set_icon(EacpTray* tray, EacpImage* icon)
{
    EACP_FIND(Graphics::TrayIcon, target, tray);
    EACP_FIND(Graphics::Image, image, icon);
    target->setIcon(*image);
}

void eacp_tray_set_template(EacpTray* tray, bool is_template)
{
    EACP_FIND(Graphics::TrayIcon, target, tray);
    target->setTemplateRendering(is_template);
}

void eacp_tray_set_menu(EacpTray* tray, EacpMenu* menu)
{
    EACP_FIND(Graphics::TrayIcon, target, tray);
    EACP_FIND(Graphics::Menu, shown, menu);
    target->setMenu(*shown);
}

void eacp_tray_on_click(EacpTray* tray, EacpAction handler)
{
    EACP_FIND(Graphics::TrayIcon, target, tray);
    target->setOnClick([handler] { call(handler); });
}
