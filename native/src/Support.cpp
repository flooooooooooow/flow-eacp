#include "Support.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <unordered_map>

namespace flow
{
namespace
{
std::string& lastError()
{
    static auto& error = *new std::string;
    return error;
}

Paint* innermostPaint = nullptr;

int callbackDepth = 0;
} // namespace

void report(const char* function, const std::string& message)
{
    lastError() = std::string(function) + ": " + message;
    std::fprintf(stderr, "eacp: %s\n", lastError().c_str());
}

// Never destroyed: static destructors run after the GPU device's are gone.
struct Handles::Impl
{
    struct Entry
    {
        std::type_index kind;
        std::uint64_t serial;
        Destroy destroy;
    };

    std::unordered_map<void*, Entry> entries;
    std::map<std::uint64_t, void*> bySerial;
    std::uint64_t nextSerial = 0;
    std::unordered_map<void*, Vector<Destroy>> attached;
    Vector<Destroy> pending;

    void destroyPending()
    {
        // One destroy may free more, which joins the end.
        while (!pending.empty())
        {
            auto batch = std::exchange(pending, {});

            for (auto& destroy: batch)
                destroy();
        }
    }
};

Handles::Impl& Handles::impl()
{
    static auto& instance = *new Impl;
    return instance;
}

Handles& handles()
{
    static auto instance = Handles {};
    return instance;
}

void Handles::add(void* handle, std::type_index kind, Destroy destroy)
{
    auto& all = impl();
    auto serial = all.nextSerial++;
    all.entries.insert_or_assign(handle,
                                 Impl::Entry {kind, serial, std::move(destroy)});
    all.bySerial[serial] = handle;
}

bool Handles::holds(void* handle, std::type_index kind) const
{
    auto found = impl().entries.find(handle);
    return found != impl().entries.end() && found->second.kind == kind;
}

bool Handles::free(void* handle, std::type_index kind, When when)
{
    if (!holds(handle, kind))
        return false;

    // Out of the table first, so a destructor that frees it again is harmless.
    auto destroy = std::move(impl().entries.at(handle).destroy);
    auto extras = impl().attached.extract(handle);
    forget(handle);

    if (!extras.empty())
        destroy = [list = std::move(extras.mapped()), last = std::move(destroy)]
        {
            for (auto i = list.size(); i > 0; --i)
                list[i - 1]();

            last();
        };

    if (when == When::whenIdle && callbackDepth > 0)
        impl().pending.push_back(std::move(destroy));
    else
        destroy();

    return true;
}

void Handles::attach(void* owner, Destroy destroy)
{
    impl().attached[owner].push_back(std::move(destroy));
}

void Handles::forget(void* handle)
{
    auto found = impl().entries.find(handle);

    if (found == impl().entries.end())
        return;

    impl().bySerial.erase(found->second.serial);
    impl().entries.erase(found);
}

void Handles::freeAll()
{
    impl().destroyPending();

    while (!impl().bySerial.empty())
    {
        auto* newest = impl().bySerial.rbegin()->second;
        free(newest, impl().entries.at(newest).kind);
    }
}

InCallback::InCallback()
{
    ++callbackDepth;
}

InCallback::~InCallback()
{
    if (--callbackDepth == 0)
        handles().callbackEnded();
}

void Handles::callbackEnded()
{
    if (impl().pending.empty())
        return;

    // The caller is still on the stack, inside the object perhaps.
    Threads::callAsync(
        []
        {
            if (callbackDepth == 0)
                impl().destroyPending();
        });
}

int Handles::count() const
{
    return static_cast<int>(impl().entries.size());
}

const char* copyOut(std::string_view value)
{
    auto* copy = static_cast<char*>(std::malloc(value.size() + 1));

    if (copy == nullptr)
        std::abort();

    std::memcpy(copy, value.data(), value.size());
    copy[value.size()] = '\0';
    return copy;
}

Graphics::ModifierKeys modifiersFrom(int32_t bits)
{
    return {.shift = (bits & EACP_MOD_SHIFT) != 0,
            .control = (bits & EACP_MOD_CONTROL) != 0,
            .alt = (bits & EACP_MOD_ALT) != 0,
            .command = (bits & EACP_MOD_COMMAND) != 0};
}

UI::Component* findComponent(EacpComponent* handle, const char* function)
{
    return find<UI::Component>(handle, function);
}

EacpComponent* ownComponent(std::unique_ptr<UI::Component> component)
{
    auto* raw = component.release();
    handles().add(raw, typeid(UI::Component), [raw] { delete raw; });
    return reinterpret_cast<EacpComponent*>(raw);
}

void freeComponent(UI::Component& component)
{
    if (auto* parent = component.getParentComponent())
        parent->removeChildComponent(component);

    handles().free(&component, typeid(UI::Component), When::whenIdle);
}

bool isOwned(UI::Component& component)
{
    return handles().holds(&component, typeid(UI::Component));
}

EacpComponent* handleOf(UI::Component* component)
{
    while (component != nullptr && !isOwned(*component))
        component = component->getParentComponent();

    return reinterpret_cast<EacpComponent*>(component);
}

Paint::Paint(UI::Graphics& graphicsToUse, UI::Component& componentToUse)
    : graphics(graphicsToUse)
    , component(componentToUse)
    , outer(innermostPaint)
{
    innermostPaint = this;
}

Paint::~Paint()
{
    innermostPaint = outer;
}

Paint* Paint::find(EacpGraphics* handle, const char* function)
{
    for (auto* paint = innermostPaint; paint != nullptr; paint = paint->outer)
        if (reinterpret_cast<EacpGraphics*>(paint) == handle)
            return paint;

    report(function, "drawing is only possible inside the paint callback");
    return nullptr;
}
} // namespace flow

using namespace flow;

void eacp_free_all(void)
{
    handles().freeAll();
}

int32_t eacp_live_handles(void)
{
    return handles().count();
}

const char* eacp_last_error(void)
{
    return copyOut(lastError());
}

void eacp_clear_error(void)
{
    lastError().clear();
}

void eacp_text_free(const char* text)
{
    std::free(const_cast<char*>(text));
}

EacpStrings* eacp_strings_new(void)
{
    return reinterpret_cast<EacpStrings*>(own(std::make_unique<StringList>()));
}

void eacp_strings_free(EacpStrings* strings)
{
    release<StringList>(strings, __func__);
}

void eacp_strings_add(EacpStrings* strings, const char* value)
{
    EACP_FIND(StringList, list, strings);
    list->items.push_back(text(value));
}

int32_t eacp_strings_count(EacpStrings* strings)
{
    EACP_FIND(StringList, list, strings, 0);
    return static_cast<int32_t>(list->items.size());
}

const char* eacp_strings_get(EacpStrings* strings, int32_t index)
{
    EACP_FIND(StringList, list, strings, copyOut(""));

    if (index < 0 || index >= static_cast<int32_t>(list->items.size()))
    {
        report(__func__, "the index is out of range");
        return copyOut("");
    }

    return copyOut(list->items[index]);
}

const char* eacp_text_int(int64_t value)
{
    return copyOut(std::to_string(value));
}

const char* eacp_text_float(double value, int32_t decimals)
{
    auto places = std::clamp(decimals, 0, 17);
    auto length = std::snprintf(nullptr, 0, "%.*f", places, value);
    auto result = std::string(static_cast<size_t>(length), '\0');
    std::snprintf(result.data(), result.size() + 1, "%.*f", places, value);
    return copyOut(result);
}

const char* eacp_text_join(const char* a, const char* b)
{
    return copyOut(text(a) + text(b));
}

bool eacp_text_contains(const char* value, const char* part)
{
    return text(value).find(text(part)) != std::string::npos;
}

bool eacp_text_equals(const char* a, const char* b)
{
    return text(a) == text(b);
}
