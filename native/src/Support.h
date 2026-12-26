#pragma once

#include "eacp_flow.h"

#include <eacp/UI/UI.h>

#include <cstring>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <typeindex>
#include <utility>

namespace flow
{
using namespace eacp;

// Records a misuse or a failure for eacp_last_error, and prints it.
void report(const char* function, const std::string& message);

enum class When
{
    now,
    // From inside a callback, once the outermost one has returned.
    whenIdle
};

// Every live handle, by address. A lookup checks the kind, so a stale or
// mistaken handle is reported instead of dereferenced.
class Handles
{
public:
    using Destroy = std::function<void()>;

    void add(void* handle, std::type_index kind, Destroy destroy);
    bool holds(void* handle, std::type_index kind) const;
    bool free(void* handle, std::type_index kind, When when = When::now);
    // The entry goes, the object stays: for one that something else destroys.
    void forget(void* handle);
    // Runs just before `owner` is destroyed.
    void attach(void* owner, Destroy destroy);
    void freeAll();
    int count() const;
    void callbackEnded();

private:
    struct Impl;
    static Impl& impl();
};

Handles& handles();

template <typename T>
T* own(std::unique_ptr<T> object)
{
    auto* raw = object.release();
    handles().add(raw, typeid(T), [raw] { delete raw; });
    return raw;
}

template <typename T>
T* find(void* handle, const char* function)
{
    if (handle != nullptr && handles().holds(handle, typeid(T)))
        return static_cast<T*>(handle);

    report(function,
           handle == nullptr ? "the handle is null"
                             : "the handle was freed or is of another kind");
    return nullptr;
}

template <typename T>
void release(void* handle, const char* function, When when = When::now)
{
    if (handle != nullptr && !handles().free(handle, typeid(T), when))
        report(function, "the handle was already freed or is of another kind");
}

// An object lent to a callback as a handle, live only while it runs.
template <typename T>
struct Lent
{
    explicit Lent(T& objectToLend)
        : object(objectToLend)
    {
        handles().add(&object, typeid(T), [] {});
    }

    ~Lent() { handles().forget(&object); }
    Lent(const Lent&) = delete;
    Lent& operator=(const Lent&) = delete;

    template <typename Handle>
    Handle* as()
    {
        return reinterpret_cast<Handle*>(&object);
    }

    T& object;
};

// Held while Flow code runs, so nothing it frees goes from under its caller.
struct InCallback
{
    InCallback();
    ~InCallback();
    InCallback(const InCallback&) = delete;
    InCallback& operator=(const InCallback&) = delete;
};

// No C++ exception may reach Flow's C frames.
template <typename Body>
auto guarded(const char* function, Body&& body) -> decltype(body())
{
    using Result = decltype(body());

    try
    {
        return body();
    }
    catch (const std::exception& error)
    {
        report(function, error.what());
    }
    catch (...)
    {
        report(function, "unknown C++ exception");
    }

    if constexpr (!std::is_void_v<Result>)
        return Result {};
}

// Calls a Flow function value.
template <typename Closure, typename... Args>
auto call(const Closure& closure, Args... args)
{
    auto scope = InCallback {};
    return closure.fn(closure.env, args...);
}

inline std::string text(const char* value)
{
    return value != nullptr ? value : "";
}

const char* copyOut(std::string_view value);

inline Graphics::Point from(EacpPoint p)
{
    return {p.x, p.y};
}

inline Graphics::Rect from(EacpRect r)
{
    return {r.x, r.y, r.w, r.h};
}

inline Graphics::Color from(EacpColor c)
{
    return {c.r, c.g, c.b, c.a};
}

inline EacpPoint to(const Graphics::Point& p)
{
    return {p.x, p.y};
}

inline EacpRect to(const Graphics::Rect& r)
{
    return {r.x, r.y, r.w, r.h};
}

inline EacpColor to(const Graphics::Color& c)
{
    return {c.r, c.g, c.b, c.a};
}

Graphics::ModifierKeys modifiersFrom(int32_t bits);

// An enumerator from Flow, held to the range eacp declares.
template <typename Enum>
Enum enumFrom(int32_t value, Enum last)
{
    auto inRange = value >= 0 && value <= static_cast<int32_t>(last);
    return static_cast<Enum>(inRange ? value : 0);
}

struct StringList
{
    Vector<std::string> items;
};

// Components are registered under their base, whatever their type.
UI::Component* findComponent(EacpComponent* handle, const char* function);
EacpComponent* ownComponent(std::unique_ptr<UI::Component> component);
void freeComponent(UI::Component& component);
bool isOwned(UI::Component& component);
// The component, or the nearest one above it that Flow made. Widgets are built
// of parts Flow has no handle for. Null when there is none.
EacpComponent* handleOf(UI::Component* component);

template <typename T>
T* findAs(EacpComponent* handle, const char* function)
{
    auto* component = findComponent(handle, function);

    if (component == nullptr)
        return nullptr;

    if (auto* wanted = dynamic_cast<T*>(component))
        return wanted;

    report(function, "the component is of another kind");
    return nullptr;
}

// What an EacpGraphics is: one paint call and the component it is for.
struct Paint
{
    Paint(UI::Graphics& graphicsToUse, UI::Component& componentToUse);
    ~Paint();
    Paint(const Paint&) = delete;
    Paint& operator=(const Paint&) = delete;

    operator EacpGraphics*() { return reinterpret_cast<EacpGraphics*>(this); }

    static Paint* find(EacpGraphics* handle, const char* function);

    UI::Graphics& graphics;
    UI::Component& component;
    Paint* outer;
    int saved = 0;
};

struct Shape
{
    explicit Shape(UI::Component& owner)
        : path(owner)
    {
    }

    UI::PathShape path;
};
} // namespace flow

#define EACP_FIND(Type, name, handle, ...)                                          \
    auto* name = flow::find<Type>(handle, __func__);                                \
    if (name == nullptr)                                                            \
    return __VA_ARGS__

#define EACP_COMPONENT(name, handle, ...)                                           \
    auto* name = flow::findComponent(handle, __func__);                             \
    if (name == nullptr)                                                            \
    return __VA_ARGS__

#define EACP_WIDGET(Type, name, handle, ...)                                        \
    auto* name = flow::findAs<Type>(handle, __func__);                              \
    if (name == nullptr)                                                            \
    return __VA_ARGS__

#define EACP_PAINT(name, handle, ...)                                               \
    auto* name = flow::Paint::find(handle, __func__);                               \
    if (name == nullptr)                                                            \
    return __VA_ARGS__
