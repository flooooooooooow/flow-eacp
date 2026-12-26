#include "Component.h"

using namespace flow;

namespace flow
{
EacpMouseEvent toC(const UI::MouseEvent& event)
{
    return {.position = to(event.position),
            .down_position = to(event.downPosition),
            .delta = to(event.delta),
            .raw_delta = to(event.rawDelta),
            .wheel = to(event.wheelDelta),
            .pressure = event.pressure,
            .magnify = event.magnifyScale,
            .button = static_cast<int32_t>(event.button),
            .clicks = event.clickCount,
            .precise_wheel = event.preciseWheel,
            .from_touch = event.fromTouch,
            .shift = event.modifiers.shift,
            .control = event.modifiers.control,
            .alt = event.modifiers.alt,
            .command = event.modifiers.command,
            .time = event.timestamp};
}

bool sendKey(const std::optional<EacpKeyFn>& handler, const UI::KeyEvent& event)
{
    if (!handler)
        return false;

    auto converted =
        EacpKeyEvent {.text = event.characters.c_str(),
                      .text_plain = event.charactersIgnoringModifiers.c_str(),
                      .code = event.keyCode,
                      .is_repeat = event.isRepeat,
                      .shift = event.modifiers.shift,
                      .control = event.modifiers.control,
                      .alt = event.modifiers.alt,
                      .command = event.modifiers.command,
                      .time = event.timestamp};
    return call(*handler, &converted);
}
} // namespace flow

namespace
{
class FlowComponent final : public Scripted<UI::Component>
{
public:
    void paint(UI::Graphics& g) override { draw(Handlers::paint, g); }
    void paintOverChildren(UI::Graphics& g) override { draw(paintOver, g); }

    bool advanceAnimation(double seconds) override
    {
        return animate && call(*animate, seconds);
    }

private:
    void draw(const std::optional<EacpPaintFn>& handler, UI::Graphics& g)
    {
        if (!handler)
            return;

        auto scope = Paint {g, *this};
        call(*handler, static_cast<EacpGraphics*>(scope));
    }
};

template <typename Handler>
void setHandler(EacpComponent* handle,
                std::optional<Handler> Handlers::*slot,
                Handler handler,
                const char* function)
{
    if (auto* handlers = findAs<Handlers>(handle, function))
        handlers->*slot = handler;
}

template <typename Handler>
void setMouseHandler(EacpComponent* handle,
                     std::optional<Handler> Handlers::*slot,
                     Handler handler,
                     const char* function)
{
    if (auto* handlers = findAs<Handlers>(handle, function))
    {
        handlers->*slot = handler;
        findComponent(handle, function)->setInterceptsMouseClicks(true);
    }
}

// Paint and animate, which a GPU component has its own use for.
template <typename Handler>
void setDrawHandler(EacpComponent* handle,
                    std::optional<Handler> Handlers::*slot,
                    Handler handler,
                    const char* function)
{
    if (auto* component = findAs<FlowComponent>(handle, function))
    {
        component->*slot = handler;
        component->repaint();
    }
}

void collectOwned(UI::Component& component, Vector<UI::Component*>& found)
{
    for (auto* child: component.getChildren())
    {
        if (isOwned(*child))
            found.push_back(child);
        else
            collectOwned(*child, found);
    }
}

void freeTree(UI::Component& component)
{
    // Found first, as a widget's own parts go when it does.
    auto below = Vector<UI::Component*> {};
    collectOwned(component, below);

    // The parent before its children: tabs and scroll panels keep pointers to
    // their pages.
    freeComponent(component);

    for (auto* child: below)
        freeTree(*child);
}

template <typename G, typename Setup>
EacpGesture* addGesture(EacpComponent* handle, const char* function, Setup&& setup)
{
    auto* component = findComponent(handle, function);

    if (component == nullptr)
        return nullptr;

    auto gesture = std::make_unique<G>(*component);
    component->setInterceptsMouseClicks(true);
    setup(*gesture);

    UI::Gesture* raw = gesture.release();
    handles().add(raw, typeid(UI::Gesture), [raw] { delete raw; });
    handles().attach(component, [raw] { handles().free(raw, typeid(UI::Gesture)); });
    return reinterpret_cast<EacpGesture*>(raw);
}

void sendGesture(const EacpGestureFn& handler, EacpGestureEvent event)
{
    call(handler, &event);
}
} // namespace

EacpComponent* eacp_component_new(void)
{
    return ownComponent(std::make_unique<FlowComponent>());
}

void eacp_component_free(EacpComponent* component)
{
    if (component == nullptr)
        return;

    EACP_COMPONENT(target, component);
    freeComponent(*target);
}

void eacp_component_free_tree(EacpComponent* component)
{
    if (component == nullptr)
        return;

    EACP_COMPONENT(target, component);
    freeTree(*target);
}

void eacp_component_add(EacpComponent* parent, EacpComponent* child)
{
    EACP_COMPONENT(target, parent);
    EACP_COMPONENT(added, child);

    for (auto* above = target; above != nullptr; above = above->getParentComponent())
    {
        if (above == added)
        {
            report(__func__, "a component cannot go inside itself");
            return;
        }
    }

    target->addAndMakeVisible(*added);
}

void eacp_component_remove(EacpComponent* parent, EacpComponent* child)
{
    EACP_COMPONENT(target, parent);
    EACP_COMPONENT(removed, child);
    target->removeChildComponent(*removed);
}

EacpComponent* eacp_component_parent(EacpComponent* component)
{
    EACP_COMPONENT(target, component, nullptr);
    return handleOf(target->getParentComponent());
}

int32_t eacp_component_child_count(EacpComponent* component)
{
    EACP_COMPONENT(target, component, 0);
    auto found = Vector<UI::Component*> {};
    collectOwned(*target, found);
    return static_cast<int32_t>(found.size());
}

EacpComponent* eacp_component_child(EacpComponent* component, int32_t index)
{
    EACP_COMPONENT(target, component, nullptr);
    auto found = Vector<UI::Component*> {};
    collectOwned(*target, found);

    if (index >= 0 && index < static_cast<int32_t>(found.size()))
        return handleOf(found[index]);

    report(__func__, "the index is out of range");
    return nullptr;
}

void eacp_component_to_front(EacpComponent* component)
{
    EACP_COMPONENT(target, component);
    target->toFront();
}

void eacp_component_to_back(EacpComponent* component)
{
    EACP_COMPONENT(target, component);
    target->toBack();
}

void eacp_component_set_bounds(EacpComponent* component, EacpRect bounds)
{
    EACP_COMPONENT(target, component);
    target->setBounds(from(bounds));
}

void eacp_component_set_relative(EacpComponent* component, EacpRect ratio)
{
    EACP_COMPONENT(target, component);
    target->setPos(from(ratio));
}

EacpRect eacp_component_bounds(EacpComponent* component)
{
    EACP_COMPONENT(target, component, {});
    return to(target->getBounds());
}

EacpRect eacp_component_local_bounds(EacpComponent* component)
{
    EACP_COMPONENT(target, component, {});
    return to(target->getLocalBounds());
}

EacpPoint eacp_component_to_root(EacpComponent* component, EacpPoint point)
{
    EACP_COMPONENT(target, component, {});
    return to(target->localPointToRoot(from(point)));
}

EacpPoint eacp_component_from_root(EacpComponent* component, EacpPoint point)
{
    EACP_COMPONENT(target, component, {});
    return to(target->rootPointToLocal(from(point)));
}

void eacp_component_set_visible(EacpComponent* component, bool visible)
{
    EACP_COMPONENT(target, component);
    target->setVisible(visible);
}

bool eacp_component_is_visible(EacpComponent* component)
{
    EACP_COMPONENT(target, component, false);
    return target->isVisible();
}

void eacp_component_repaint(EacpComponent* component)
{
    EACP_COMPONENT(target, component);
    target->repaint();
}

void eacp_component_set_takes_mouse(EacpComponent* component, bool takes)
{
    EACP_COMPONENT(target, component);
    target->setInterceptsMouseClicks(takes);
}

bool eacp_component_is_mouse_over(EacpComponent* component)
{
    EACP_COMPONENT(target, component, false);
    return target->isMouseOver();
}

void eacp_component_set_cursor(EacpComponent* component, int32_t cursor)
{
    EACP_COMPONENT(target, component);
    target->setMouseCursor(enumFrom(cursor, Graphics::MouseCursor::Crosshair));
}

void eacp_component_set_wants_focus(EacpComponent* component, bool wants)
{
    EACP_COMPONENT(target, component);
    target->setWantsKeyboardFocus(wants);
}

void eacp_component_focus(EacpComponent* component)
{
    EACP_COMPONENT(target, component);
    target->grabKeyboardFocus();
}

void eacp_component_unfocus(EacpComponent* component)
{
    EACP_COMPONENT(target, component);
    target->giveAwayKeyboardFocus();
}

bool eacp_component_has_focus(EacpComponent* component)
{
    EACP_COMPONENT(target, component, false);
    return target->hasKeyboardFocus();
}

void eacp_component_set_animating(EacpComponent* component, bool animating)
{
    EACP_COMPONENT(target, component);

    if (animating)
        target->startAnimating();
    else
        target->stopAnimating();
}

bool eacp_component_is_animating(EacpComponent* component)
{
    EACP_COMPONENT(target, component, false);
    return target->isAnimating();
}

bool eacp_component_drag_files(EacpComponent* component, EacpStrings* paths)
{
    EACP_COMPONENT(target, component, false);
    EACP_FIND(StringList, list, paths, false);
    return target->startFileDrag(list->items);
}

void eacp_component_on_paint(EacpComponent* component, EacpPaintFn handler)
{
    setDrawHandler(component, &Handlers::paint, handler, __func__);
}

void eacp_component_on_paint_over(EacpComponent* component, EacpPaintFn handler)
{
    setDrawHandler(component, &Handlers::paintOver, handler, __func__);
}

void eacp_component_on_resized(EacpComponent* component, EacpAction handler)
{
    setHandler(component, &Handlers::resized, handler, __func__);
}

void eacp_component_on_hit_test(EacpComponent* component, EacpHitFn handler)
{
    setHandler(component, &Handlers::hitTest, handler, __func__);
}

void eacp_component_on_mouse_enter(EacpComponent* component, EacpMouseFn handler)
{
    setMouseHandler(component, &Handlers::mouseEnter, handler, __func__);
}

void eacp_component_on_mouse_exit(EacpComponent* component, EacpMouseFn handler)
{
    setMouseHandler(component, &Handlers::mouseExit, handler, __func__);
}

void eacp_component_on_mouse_down(EacpComponent* component, EacpMouseFn handler)
{
    setMouseHandler(component, &Handlers::mouseDown, handler, __func__);
}

void eacp_component_on_mouse_drag(EacpComponent* component, EacpMouseFn handler)
{
    setMouseHandler(component, &Handlers::mouseDrag, handler, __func__);
}

void eacp_component_on_mouse_up(EacpComponent* component, EacpMouseFn handler)
{
    setMouseHandler(component, &Handlers::mouseUp, handler, __func__);
}

void eacp_component_on_mouse_move(EacpComponent* component, EacpMouseFn handler)
{
    setMouseHandler(component, &Handlers::mouseMove, handler, __func__);
}

void eacp_component_on_double_click(EacpComponent* component, EacpMouseFn handler)
{
    setMouseHandler(component, &Handlers::doubleClick, handler, __func__);
}

void eacp_component_on_wheel(EacpComponent* component, EacpMouseTestFn handler)
{
    setMouseHandler(component, &Handlers::wheel, handler, __func__);
}

void eacp_component_on_magnify(EacpComponent* component, EacpMouseTestFn handler)
{
    setMouseHandler(component, &Handlers::magnify, handler, __func__);
}

void eacp_component_on_key_down(EacpComponent* component, EacpKeyFn handler)
{
    setHandler(component, &Handlers::keyDown, handler, __func__);
}

void eacp_component_on_key_up(EacpComponent* component, EacpKeyFn handler)
{
    setHandler(component, &Handlers::keyUp, handler, __func__);
}

void eacp_component_on_focus(EacpComponent* component, EacpBoolFn handler)
{
    setHandler(component, &Handlers::focus, handler, __func__);
}

void eacp_component_on_animate(EacpComponent* component, EacpStepFn handler)
{
    setDrawHandler(component, &Handlers::animate, handler, __func__);
}

void eacp_component_on_files(EacpComponent* component,
                             EacpFilesTestFn accepts,
                             EacpDropFn dropped)
{
    setMouseHandler(component, &Handlers::acceptsFiles, accepts, __func__);
    setMouseHandler(component, &Handlers::filesDropped, dropped, __func__);
}

EacpGesture* eacp_gesture_tap(EacpComponent* component,
                              int32_t taps,
                              EacpGestureFn handler)
{
    return addGesture<UI::TapGesture>(
        component,
        __func__,
        [&](UI::TapGesture& gesture)
        {
            gesture.setTapsRequired(taps);
            gesture.onTap = [handler](const UI::TapEvent& e)
            {
                sendGesture(handler,
                            {.phase = EACP_GESTURE_ENDED,
                             .count = e.tapCount,
                             .position = to(e.position)});
            };
        });
}

EacpGesture* eacp_gesture_long_press(EacpComponent* component,
                                     double seconds,
                                     EacpGestureFn handler)
{
    return addGesture<UI::LongPressGesture>(
        component,
        __func__,
        [&](UI::LongPressGesture& gesture)
        {
            gesture.setMinimumDuration(seconds);
            gesture.onLongPress = [handler](const UI::LongPressEvent& e)
            {
                sendGesture(handler,
                            {.phase = static_cast<int32_t>(e.phase),
                             .position = to(e.position)});
            };
        });
}

EacpGesture* eacp_gesture_pan(EacpComponent* component, EacpGestureFn handler)
{
    return addGesture<UI::PanGesture>(
        component,
        __func__,
        [&](UI::PanGesture& gesture)
        {
            gesture.onPan = [handler](const UI::PanEvent& e)
            {
                sendGesture(handler,
                            {.phase = static_cast<int32_t>(e.phase),
                             .count = e.pointerCount,
                             .position = to(e.position),
                             .translation = to(e.translation),
                             .delta = to(e.delta),
                             .velocity = to(e.velocity)});
            };
        });
}

EacpGesture* eacp_gesture_pinch(EacpComponent* component, EacpGestureFn handler)
{
    return addGesture<UI::PinchGesture>(
        component,
        __func__,
        [&](UI::PinchGesture& gesture)
        {
            gesture.onPinch = [handler](const UI::PinchEvent& e)
            {
                sendGesture(handler,
                            {.phase = static_cast<int32_t>(e.phase),
                             .position = to(e.centre),
                             .value = e.scale,
                             .step = e.scaleStep});
            };
        });
}

EacpGesture* eacp_gesture_rotate(EacpComponent* component, EacpGestureFn handler)
{
    return addGesture<UI::RotationGesture>(
        component,
        __func__,
        [&](UI::RotationGesture& gesture)
        {
            gesture.onRotate = [handler](const UI::RotationEvent& e)
            {
                sendGesture(handler,
                            {.phase = static_cast<int32_t>(e.phase),
                             .position = to(e.centre),
                             .value = e.angle,
                             .step = e.angleStep});
            };
        });
}

void eacp_gesture_set_enabled(EacpGesture* gesture, bool enabled)
{
    EACP_FIND(UI::Gesture, target, gesture);
    target->setEnabled(enabled);
}

void eacp_gesture_set_touch_only(EacpGesture* gesture, bool touch_only)
{
    EACP_FIND(UI::Gesture, target, gesture);
    target->setTouchOnly(touch_only);
}
