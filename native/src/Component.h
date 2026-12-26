#pragma once

#include "Support.h"

#include <optional>

namespace flow
{
// The callbacks a scripted component can carry, whatever it is built on.
struct Handlers
{
    virtual ~Handlers() = default;

    std::optional<EacpPaintFn> paint;
    std::optional<EacpPaintFn> paintOver;
    std::optional<EacpAction> resized;
    std::optional<EacpHitFn> hitTest;
    std::optional<EacpMouseFn> mouseEnter;
    std::optional<EacpMouseFn> mouseExit;
    std::optional<EacpMouseFn> mouseDown;
    std::optional<EacpMouseFn> mouseDrag;
    std::optional<EacpMouseFn> mouseUp;
    std::optional<EacpMouseFn> mouseMove;
    std::optional<EacpMouseFn> doubleClick;
    std::optional<EacpMouseTestFn> wheel;
    std::optional<EacpMouseTestFn> magnify;
    std::optional<EacpKeyFn> keyDown;
    std::optional<EacpKeyFn> keyUp;
    std::optional<EacpBoolFn> focus;
    std::optional<EacpStepFn> animate;
    std::optional<EacpFilesTestFn> acceptsFiles;
    std::optional<EacpDropFn> filesDropped;
};

EacpMouseEvent toC(const UI::MouseEvent& event);
bool sendKey(const std::optional<EacpKeyFn>& handler, const UI::KeyEvent& event);

// Mouse, key, focus and file drop callbacks over any component type.
template <typename Base>
class Scripted
    : public Base
    , public Handlers
    , public UI::FileDropTarget
{
public:
    void resized() override
    {
        Base::resized();

        if (Handlers::resized)
            call(*Handlers::resized);
    }

    bool hitTest(UI::Point point) const override
    {
        if (Handlers::hitTest)
            return call(*Handlers::hitTest, to(point));

        return Base::hitTest(point);
    }

    void mouseEnter(const UI::MouseEvent& e) override { send(Handlers::mouseEnter, e); }
    void mouseExit(const UI::MouseEvent& e) override { send(Handlers::mouseExit, e); }
    void mouseDown(const UI::MouseEvent& e) override { send(Handlers::mouseDown, e); }
    void mouseDrag(const UI::MouseEvent& e) override { send(Handlers::mouseDrag, e); }
    void mouseUp(const UI::MouseEvent& e) override { send(Handlers::mouseUp, e); }
    void mouseMove(const UI::MouseEvent& e) override { send(Handlers::mouseMove, e); }

    void mouseDoubleClick(const UI::MouseEvent& e) override
    {
        send(Handlers::doubleClick, e);
    }

    bool mouseWheelMove(const UI::MouseEvent& e) override
    {
        return ask(Handlers::wheel, e);
    }

    bool mouseMagnify(const UI::MouseEvent& e) override
    {
        return ask(Handlers::magnify, e);
    }

    bool keyDown(const UI::KeyEvent& e) override
    {
        return sendKey(Handlers::keyDown, e);
    }

    bool keyUp(const UI::KeyEvent& e) override
    {
        return sendKey(Handlers::keyUp, e);
    }

    void focusGained() override { sendFocus(true); }
    void focusLost() override { sendFocus(false); }

    bool isInterestedInFileDrop(const Vector<std::string>& files) override
    {
        if (!Handlers::acceptsFiles)
            return false;

        auto list = StringList {files};
        auto lent = Lent {list};
        return call(*Handlers::acceptsFiles, lent.template as<EacpStrings>());
    }

    void filesDropped(const Vector<std::string>& files, UI::Point point) override
    {
        if (!Handlers::filesDropped)
            return;

        auto list = StringList {files};
        auto lent = Lent {list};
        call(*Handlers::filesDropped, lent.template as<EacpStrings>(), to(point));
    }

private:
    static void send(const std::optional<EacpMouseFn>& handler,
                     const UI::MouseEvent& event)
    {
        if (!handler)
            return;

        auto converted = toC(event);
        call(*handler, &converted);
    }

    static bool ask(const std::optional<EacpMouseTestFn>& handler,
                    const UI::MouseEvent& event)
    {
        if (!handler)
            return false;

        auto converted = toC(event);
        return call(*handler, &converted);
    }

    void sendFocus(bool focused)
    {
        if (Handlers::focus)
            call(*Handlers::focus, focused);
    }
};
} // namespace flow
