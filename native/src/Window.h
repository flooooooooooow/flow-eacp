#pragma once

#include "Support.h"

namespace flow
{
// A component tree's view, and where the last synthetic pointer event was.
struct Host
{
    void send(int32_t kind,
              Graphics::Point position,
              Graphics::Point down,
              Graphics::Point wheel,
              int clicks,
              Graphics::ModifierKeys modifiers);

    UI::ComponentHost view;
    Graphics::Point lastPosition;
};

struct Window
{
    Window(const EacpWindowOptions& options, UI::Component& root);
    Window(const EacpWindowOptions& options, Graphics::View& view);

    // Declared before the window, which points at the host's view.
    std::unique_ptr<Host> host;
    EacpAction closed {};
    EacpSizeFn resized {};
    std::unique_ptr<Graphics::Window> window;

private:
    void open(const EacpWindowOptions& options, Graphics::View& view);
};
} // namespace flow
