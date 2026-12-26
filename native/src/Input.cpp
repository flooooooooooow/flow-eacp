#include "Window.h"

#include <eacp/Graphics/Input/GameInput.h>

using namespace flow;

namespace
{
struct Input
{
    explicit Input(Graphics::Window& window)
        : input(window)
        , frame(&input.snapshot())
    {
    }

    const Graphics::GamepadState* pad(int32_t index) const
    {
        const auto& pads = frame->gamepads();
        auto inRange = index >= 0 && index < static_cast<int32_t>(pads.size());
        return inRange ? &pads[index] : nullptr;
    }

    Graphics::GameInput input;
    const Graphics::GameInputFrame* frame;
};

uint16_t keyFrom(int32_t key)
{
    return key >= 0 && key < Graphics::GameInputFrame::keyCount
               ? static_cast<uint16_t>(key)
               : Graphics::KeyCode::Unknown;
}

Graphics::GamepadButton buttonFrom(int32_t button)
{
    auto last = static_cast<int32_t>(Graphics::GamepadButton::Count);
    return static_cast<Graphics::GamepadButton>(
        button >= 0 && button < last ? button : last);
}

Graphics::GamepadAxis axisFrom(int32_t axis)
{
    auto last = static_cast<int32_t>(Graphics::GamepadAxis::Count);
    return static_cast<Graphics::GamepadAxis>(axis >= 0 && axis < last ? axis : last);
}
} // namespace

EacpInput* eacp_input_new(EacpWindow* window)
{
    EACP_FIND(flow::Window, target, window, nullptr);
    auto* input = own(std::make_unique<Input>(*target->window));
    handles().attach(target, [input] { handles().free(input, typeid(Input)); });
    return reinterpret_cast<EacpInput*>(input);
}

void eacp_input_free(EacpInput* input)
{
    release<Input>(input, __func__);
}

void eacp_input_poll(EacpInput* input)
{
    EACP_FIND(Input, target, input);
    target->frame = &target->input.snapshot();
}

bool eacp_input_is_down(EacpInput* input, int32_t key)
{
    EACP_FIND(Input, target, input, false);
    return target->frame->isDown(keyFrom(key));
}

bool eacp_input_was_pressed(EacpInput* input, int32_t key)
{
    EACP_FIND(Input, target, input, false);
    return target->frame->wasPressed(keyFrom(key));
}

bool eacp_input_was_released(EacpInput* input, int32_t key)
{
    EACP_FIND(Input, target, input, false);
    return target->frame->wasReleased(keyFrom(key));
}

bool eacp_input_is_mouse_down(EacpInput* input, int32_t button)
{
    EACP_FIND(Input, target, input, false);
    return target->frame->isMouseDown(
        enumFrom(button, Graphics::MouseButton::Middle));
}

EacpPoint eacp_input_mouse_delta(EacpInput* input)
{
    EACP_FIND(Input, target, input, {});
    return to(target->frame->mouseDelta());
}

int32_t eacp_input_pad_count(EacpInput* input)
{
    EACP_FIND(Input, target, input, 0);
    return static_cast<int32_t>(target->frame->gamepads().size());
}

bool eacp_input_pad_is_down(EacpInput* input, int32_t pad, int32_t button)
{
    EACP_FIND(Input, target, input, false);
    auto* state = target->pad(pad);
    return state != nullptr && state->isDown(buttonFrom(button));
}

bool eacp_input_pad_was_pressed(EacpInput* input, int32_t pad, int32_t button)
{
    EACP_FIND(Input, target, input, false);
    auto* state = target->pad(pad);
    return state != nullptr && state->wasPressed(buttonFrom(button));
}

float eacp_input_pad_axis(EacpInput* input, int32_t pad, int32_t axis)
{
    EACP_FIND(Input, target, input, 0.f);
    auto* state = target->pad(pad);
    return state != nullptr ? state->axis(axisFrom(axis)) : 0.f;
}
