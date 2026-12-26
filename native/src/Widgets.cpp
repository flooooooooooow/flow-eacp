#include "Support.h"

#include <eacp/SVG/SVG.h>

#include <optional>

using namespace flow;

namespace
{
// Calls `action` with the component as the first of the types it is.
template <typename... Types, typename Action>
bool with(EacpComponent* handle, const char* function, Action&& action)
{
    auto* component = findComponent(handle, function);

    if (component == nullptr)
        return false;

    auto attempt = [&]<typename T>(T*)
    {
        auto* wanted = dynamic_cast<T*>(component);

        if (wanted != nullptr)
            action(*wanted);

        return wanted != nullptr;
    };

    if ((attempt(static_cast<Types*>(nullptr)) || ...))
        return true;

    report(function, "the component is of another kind");
    return false;
}

struct ListModel final : UI::ListBoxModel
{
    ListModel(UI::ListBox& listToUse, EacpCountFn countToUse, EacpRowFn rowToUse)
        : list(listToUse)
        , count(countToUse)
        , row(rowToUse)
    {
    }

    int getNumRows() override { return std::max(0, call(count)); }

    void paintRow(UI::Graphics& g,
                  int index,
                  const UI::Rect& bounds,
                  bool selected) override
    {
        auto scope = Paint {g, list};
        call(row, static_cast<EacpGraphics*>(scope), index, to(bounds), selected);
    }

    void paintCell(UI::Graphics& g,
                   int index,
                   int column,
                   const UI::Rect& bounds,
                   bool selected) override
    {
        if (!cell)
            return;

        auto scope = Paint {g, list};
        call(*cell,
             static_cast<EacpGraphics*>(scope),
             index,
             column,
             to(bounds),
             selected);
    }

    void selectedRowChanged(int index) override
    {
        if (selected)
            call(*selected, index);
    }

    void rowDoubleClicked(int index) override
    {
        if (doubleClicked)
            call(*doubleClicked, index);
    }

    UI::ListBox& list;
    EacpCountFn count;
    EacpRowFn row;
    std::optional<EacpCellFn> cell;
    std::optional<EacpIntFn> selected;
    std::optional<EacpIntFn> doubleClicked;
};

ListModel* modelOf(EacpComponent* handle, const char* function)
{
    auto* list = findAs<UI::ListBox>(handle, function);
    return list != nullptr ? static_cast<ListModel*>(list->getModel()) : nullptr;
}

std::function<void(int)> sendIndex(EacpIntFn handler)
{
    return [handler](int index) { call(handler, index); };
}
} // namespace

void eacp_widget_set_accent(EacpComponent* widget, EacpColor colour)
{
    auto* component = findComponent(widget, __func__);

    if (auto* tabs = dynamic_cast<UI::TabbedComponent*>(component))
    {
        tabs->getTabBar().setAccentColour(from(colour));
        return;
    }

    with<UI::Button,
         UI::Checkbox,
         UI::TextEditor,
         UI::Slider,
         UI::Knob,
         UI::ComboBox,
         UI::TabBar>(
        widget, __func__, [&](auto& target) { target.setAccentColour(from(colour)); });
}

void eacp_widget_set_text(EacpComponent* widget, const char* value)
{
    with<UI::Label, UI::Button, UI::Checkbox, UI::TextEditor>(
        widget, __func__, [&](auto& target) { target.setText(text(value)); });
}

const char* eacp_widget_text(EacpComponent* widget)
{
    auto result = std::string {};
    with<UI::Label, UI::Checkbox, UI::TextEditor, UI::ComboBox>(
        widget, __func__, [&](auto& target) { result = target.getText(); });
    return copyOut(result);
}

EacpComponent* eacp_label_new(const char* value)
{
    return ownComponent(std::make_unique<UI::Label>(text(value)));
}

void eacp_label_set_colour(EacpComponent* label, EacpColor colour)
{
    EACP_WIDGET(UI::Label, target, label);
    target->setColour(from(colour));
}

void eacp_label_set_align(EacpComponent* label, int32_t align)
{
    EACP_WIDGET(UI::Label, target, label);
    target->setJustification(enumFrom(align, UI::Justification::Right));
}

void eacp_label_set_font_size(EacpComponent* label, float size)
{
    EACP_WIDGET(UI::Label, target, label);
    target->setFontSize(size);
}

void eacp_label_set_font_style(EacpComponent* label, int32_t style)
{
    EACP_WIDGET(UI::Label, target, label);
    target->setFontStyle(enumFrom(style, UI::FontStyle::BoldItalic));
}

EacpComponent* eacp_button_new(const char* value)
{
    return ownComponent(std::make_unique<UI::Button>(text(value)));
}

void eacp_button_on_click(EacpComponent* button, EacpAction handler)
{
    EACP_WIDGET(UI::Button, target, button);
    target->onClick = [handler] { call(handler); };
}

void eacp_button_set_toggleable(EacpComponent* button, bool toggleable)
{
    EACP_WIDGET(UI::Button, target, button);
    target->setToggleable(toggleable);
}

void eacp_button_set_on(EacpComponent* button, bool on)
{
    EACP_WIDGET(UI::Button, target, button);
    target->setToggleState(on);
}

bool eacp_button_is_on(EacpComponent* button)
{
    EACP_WIDGET(UI::Button, target, button, false);
    return target->getToggleState();
}

EacpComponent* eacp_checkbox_new(const char* value)
{
    return ownComponent(std::make_unique<UI::Checkbox>(text(value)));
}

void eacp_checkbox_on_change(EacpComponent* checkbox, EacpBoolFn handler)
{
    EACP_WIDGET(UI::Checkbox, target, checkbox);
    target->onChange = [handler](bool checked) { call(handler, checked); };
}

void eacp_checkbox_set_checked(EacpComponent* checkbox, bool checked)
{
    EACP_WIDGET(UI::Checkbox, target, checkbox);
    target->setChecked(checked);
}

bool eacp_checkbox_is_checked(EacpComponent* checkbox)
{
    EACP_WIDGET(UI::Checkbox, target, checkbox, false);
    return target->isChecked();
}

EacpComponent* eacp_slider_new(bool vertical)
{
    return ownComponent(
        std::make_unique<UI::Slider>(vertical ? UI::Slider::Orientation::Vertical
                                              : UI::Slider::Orientation::Horizontal));
}

EacpComponent* eacp_knob_new(void)
{
    return ownComponent(std::make_unique<UI::Knob>());
}

void eacp_slider_set_value(EacpComponent* slider, float value)
{
    with<UI::Slider, UI::Knob>(
        slider, __func__, [&](auto& target) { target.setValue(value); });
}

float eacp_slider_value(EacpComponent* slider)
{
    auto result = 0.f;
    with<UI::Slider, UI::Knob>(
        slider, __func__, [&](auto& target) { result = target.getValue(); });
    return result;
}

void eacp_slider_set_default(EacpComponent* slider, float value)
{
    with<UI::Slider, UI::Knob>(
        slider, __func__, [&](auto& target) { target.setDefaultValue(value); });
}

void eacp_slider_on_change(EacpComponent* slider, EacpFloatFn handler)
{
    with<UI::Slider, UI::Knob>(
        slider,
        __func__,
        [&](auto& target)
        { target.onValueChange = [handler](float value) { call(handler, value); }; });
}

void eacp_slider_on_drag(EacpComponent* slider, EacpAction started, EacpAction ended)
{
    with<UI::Slider, UI::Knob>(slider,
                               __func__,
                               [&](auto& target)
                               {
                                   target.onDragStart = [started] { call(started); };
                                   target.onDragEnd = [ended] { call(ended); };
                               });
}

EacpComponent* eacp_text_editor_new(const char* value)
{
    return ownComponent(std::make_unique<UI::TextEditor>(text(value)));
}

void eacp_text_editor_set_multi_line(EacpComponent* editor, bool multi_line)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->setMultiLine(multi_line);
}

void eacp_text_editor_set_placeholder(EacpComponent* editor, const char* value)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->setPlaceholder(text(value));
}

void eacp_text_editor_set_read_only(EacpComponent* editor, bool read_only)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->setReadOnly(read_only);
}

void eacp_text_editor_set_password(EacpComponent* editor, const char* mask)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->setPasswordCharacter(text(mask));
}

void eacp_text_editor_set_font(EacpComponent* editor, const char* family, float size)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    auto font = target->getHostFont();

    if (auto name = text(family); !name.empty())
        font.family = name;
    if (size > 0.f)
        font.pointSize = size;

    target->setFont(font);
}

void eacp_text_editor_set_colour(EacpComponent* editor, EacpColor colour)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->setColour(from(colour));
}

void eacp_text_editor_select(EacpComponent* editor, int32_t anchor, int32_t caret)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->setSelection(anchor, caret);
}

void eacp_text_editor_select_all(EacpComponent* editor)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->selectAll();
}

int32_t eacp_text_editor_caret(EacpComponent* editor)
{
    EACP_WIDGET(UI::TextEditor, target, editor, 0);
    return target->getCaretPosition();
}

const char* eacp_text_editor_selected_text(EacpComponent* editor)
{
    EACP_WIDGET(UI::TextEditor, target, editor, copyOut(""));
    return copyOut(target->getSelectedText());
}

void eacp_text_editor_undo(EacpComponent* editor)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->undo();
}

void eacp_text_editor_redo(EacpComponent* editor)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->redo();
}

void eacp_text_editor_on_change(EacpComponent* editor, EacpTextFn handler)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->onTextChange = [handler](const std::string& value)
    { call(handler, value.c_str()); };
}

void eacp_text_editor_on_return(EacpComponent* editor, EacpTextFn handler)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->onReturnKey = [handler](const std::string& value)
    { call(handler, value.c_str()); };
}

void eacp_text_editor_on_escape(EacpComponent* editor, EacpAction handler)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->onEscapeKey = [handler] { call(handler); };
}

void eacp_text_editor_on_focus(EacpComponent* editor, EacpBoolFn handler)
{
    EACP_WIDGET(UI::TextEditor, target, editor);
    target->onFocusChange = [handler](bool focused) { call(handler, focused); };
}

EacpComponent* eacp_combo_box_new(const char* placeholder)
{
    return ownComponent(std::make_unique<UI::ComboBox>(text(placeholder)));
}

void eacp_combo_box_add(EacpComponent* combo, const char* value)
{
    EACP_WIDGET(UI::ComboBox, target, combo);
    target->addItem(text(value));
}

void eacp_combo_box_clear(EacpComponent* combo)
{
    EACP_WIDGET(UI::ComboBox, target, combo);
    target->clear();
}

int32_t eacp_combo_box_count(EacpComponent* combo)
{
    EACP_WIDGET(UI::ComboBox, target, combo, 0);
    return target->getNumItems();
}

void eacp_combo_box_select(EacpComponent* combo, int32_t index)
{
    EACP_WIDGET(UI::ComboBox, target, combo);
    target->setSelectedIndex(index);
}

int32_t eacp_combo_box_selected(EacpComponent* combo)
{
    EACP_WIDGET(UI::ComboBox, target, combo, -1);
    return target->getSelectedIndex();
}

void eacp_combo_box_on_change(EacpComponent* combo, EacpIntFn handler)
{
    EACP_WIDGET(UI::ComboBox, target, combo);
    target->onChange = sendIndex(handler);
}

EacpComponent* eacp_list_box_new(EacpCountFn count, EacpRowFn paint_row)
{
    auto list = std::make_unique<UI::ListBox>();
    auto* raw = list.get();
    auto* model = new ListModel {*raw, count, paint_row};
    raw->setModel(model);

    auto* handle = ownComponent(std::move(list));
    handles().attach(raw,
                     [raw, model]
                     {
                         raw->setModel(nullptr);
                         delete model;
                     });
    return handle;
}

void eacp_list_box_update(EacpComponent* list)
{
    EACP_WIDGET(UI::ListBox, target, list);
    target->updateContent();
}

void eacp_list_box_set_row_height(EacpComponent* list, float height)
{
    EACP_WIDGET(UI::ListBox, target, list);
    target->setRowHeight(height);
}

void eacp_list_box_select(EacpComponent* list, int32_t row)
{
    EACP_WIDGET(UI::ListBox, target, list);
    target->setSelectedRow(row);
}

int32_t eacp_list_box_selected(EacpComponent* list)
{
    EACP_WIDGET(UI::ListBox, target, list, -1);
    return target->getSelectedRow();
}

void eacp_list_box_scroll_to(EacpComponent* list, int32_t row)
{
    EACP_WIDGET(UI::ListBox, target, list);
    target->scrollToRow(row);
}

void eacp_list_box_add_column(EacpComponent* list, const char* name, float width)
{
    EACP_WIDGET(UI::ListBox, target, list);
    auto columns = target->getColumns();
    columns.push_back({text(name), width});
    target->setColumns(std::move(columns));
}

void eacp_list_box_on_paint_cell(EacpComponent* list, EacpCellFn paint_cell)
{
    if (auto* model = modelOf(list, __func__))
        model->cell = paint_cell;
}

void eacp_list_box_on_select(EacpComponent* list, EacpIntFn handler)
{
    if (auto* model = modelOf(list, __func__))
        model->selected = handler;
}

void eacp_list_box_on_double_click(EacpComponent* list, EacpIntFn handler)
{
    if (auto* model = modelOf(list, __func__))
        model->doubleClicked = handler;
}

EacpComponent* eacp_tab_bar_new(void)
{
    return ownComponent(std::make_unique<UI::TabBar>());
}

void eacp_tab_bar_add(EacpComponent* tabs, const char* name)
{
    EACP_WIDGET(UI::TabBar, target, tabs);
    target->addTab(text(name));
}

EacpComponent* eacp_tabs_new(void)
{
    return ownComponent(std::make_unique<UI::TabbedComponent>());
}

void eacp_tabs_add(EacpComponent* tabs, const char* name, EacpComponent* page)
{
    EACP_WIDGET(UI::TabbedComponent, target, tabs);
    EACP_COMPONENT(content, page);
    target->addTab(text(name), *content);
}

void eacp_tabs_select(EacpComponent* tabs, int32_t index)
{
    with<UI::TabbedComponent, UI::TabBar>(
        tabs, __func__, [&](auto& target) { target.setCurrentTabIndex(index); });
}

int32_t eacp_tabs_selected(EacpComponent* tabs)
{
    auto result = -1;
    with<UI::TabbedComponent, UI::TabBar>(
        tabs, __func__, [&](auto& target) { result = target.getCurrentTabIndex(); });
    return result;
}

void eacp_tabs_on_change(EacpComponent* tabs, EacpIntFn handler)
{
    with<UI::TabbedComponent, UI::TabBar>(
        tabs, __func__, [&](auto& target) { target.onChange = sendIndex(handler); });
}

EacpComponent* eacp_scroll_panel_new(EacpComponent* content)
{
    EACP_COMPONENT(inside, content, nullptr);
    auto panel = std::make_unique<UI::ScrollPanel>();
    panel->setContent(*inside);
    return ownComponent(std::move(panel));
}

void eacp_scroll_panel_set_position(EacpComponent* panel, float offset)
{
    EACP_WIDGET(UI::ScrollPanel, target, panel);
    target->setScrollPosition(offset);
}

float eacp_scroll_panel_position(EacpComponent* panel)
{
    EACP_WIDGET(UI::ScrollPanel, target, panel, 0.f);
    return target->getScrollPosition();
}

EacpComponent* eacp_viewport_new(EacpComponent* content)
{
    EACP_COMPONENT(inside, content, nullptr);
    auto viewport = std::make_unique<UI::Viewport>();
    viewport->setContent(*inside);
    return ownComponent(std::move(viewport));
}

void eacp_viewport_set_content_size(EacpComponent* viewport, float width, float height)
{
    EACP_WIDGET(UI::Viewport, target, viewport);
    target->setContentSize(width, height);
}

void eacp_viewport_set_position(EacpComponent* viewport, EacpPoint position)
{
    EACP_WIDGET(UI::Viewport, target, viewport);
    target->setViewPosition(from(position));
}

EacpPoint eacp_viewport_position(EacpComponent* viewport)
{
    EACP_WIDGET(UI::Viewport, target, viewport, {});
    return to(target->getViewPosition());
}

void eacp_viewport_on_moved(EacpComponent* viewport, EacpPointFn handler)
{
    EACP_WIDGET(UI::Viewport, target, viewport);
    target->onViewPositionChanged = [handler](UI::Point position)
    { call(handler, to(position)); };
}

EacpComponent* eacp_svg_new(const char* markup)
{
    return guarded(__func__,
                   [&]() -> EacpComponent*
                   {
                       auto document = SVG::parseXML(text(markup));

                       if (!document)
                       {
                           report("eacp_svg_new", "the markup did not parse");
                           return nullptr;
                       }

                       auto component = std::make_unique<SVG::SVGComponent>();
                       component->setDocument(*document);
                       return ownComponent(std::move(component));
                   });
}

bool eacp_svg_set_markup(EacpComponent* svg, const char* markup)
{
    EACP_WIDGET(SVG::SVGComponent, target, svg, false);
    return guarded(__func__,
                   [&]
                   {
                       auto document = SVG::parseXML(text(markup));

                       if (document)
                           target->setDocument(*document);
                       else
                           report("eacp_svg_set_markup", "the markup did not parse");

                       return document.has_value();
                   });
}
