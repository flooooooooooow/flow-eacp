#include "Support.h"

#include <optional>

using namespace flow;

namespace
{
GPUWidgets::FillRule fillRule(bool evenOdd)
{
    return evenOdd ? GPUWidgets::FillRule::EvenOdd : GPUWidgets::FillRule::NonZero;
}

UI::Justification justification(int32_t align)
{
    return enumFrom(align, UI::Justification::Right);
}

EacpFontMetrics toC(const UI::FontMetrics& metrics)
{
    return {metrics.ascent, metrics.descent, metrics.leading, metrics.lineHeight()};
}
} // namespace

void eacp_g_set_colour(EacpGraphics* g, EacpColor colour)
{
    EACP_PAINT(paint, g);
    paint->graphics.setColour(from(colour));
}

void eacp_g_fill_all(EacpGraphics* g, EacpColor colour)
{
    EACP_PAINT(paint, g);
    paint->graphics.fillAll(from(colour));
}

void eacp_g_fill_rect(EacpGraphics* g, EacpRect area)
{
    EACP_PAINT(paint, g);
    paint->graphics.fillRect(from(area));
}

void eacp_g_fill_rounded_rect(EacpGraphics* g, EacpRect area, float radius)
{
    EACP_PAINT(paint, g);
    paint->graphics.fillRoundedRect(from(area), radius);
}

void eacp_g_draw_rect(EacpGraphics* g, EacpRect area, float thickness)
{
    EACP_PAINT(paint, g);
    paint->graphics.drawRect(from(area), thickness);
}

void eacp_g_draw_rounded_rect(EacpGraphics* g,
                              EacpRect area,
                              float radius,
                              float thickness)
{
    EACP_PAINT(paint, g);
    paint->graphics.drawRoundedRect(from(area), radius, thickness);
}

void eacp_g_fill_circle(EacpGraphics* g, EacpPoint centre, float radius)
{
    EACP_PAINT(paint, g);
    paint->graphics.fillRoundedRect(
        {centre.x - radius, centre.y - radius, radius * 2.f, radius * 2.f}, radius);
}

void eacp_g_draw_line(EacpGraphics* g, EacpPoint a, EacpPoint b, float thickness)
{
    EACP_PAINT(paint, g);
    paint->graphics.drawLine(from(a), from(b), thickness);
}

void eacp_g_draw_shadow(EacpGraphics* g,
                        EacpRect area,
                        float radius,
                        EacpPoint offset,
                        float blur,
                        float spread)
{
    EACP_PAINT(paint, g);
    paint->graphics.drawShadow(
        UI::ShadowShape {from(area), radius, from(offset), blur, spread});
}

void eacp_g_draw_text(EacpGraphics* g, const char* value, EacpRect area, int32_t align)
{
    EACP_PAINT(paint, g);
    paint->graphics.drawText(text(value), from(area), justification(align));
}

float eacp_g_draw_text_at(EacpGraphics* g, const char* value, EacpPoint baseline)
{
    EACP_PAINT(paint, g, 0.f);
    return paint->graphics.drawText(text(value), from(baseline));
}

float eacp_g_measure_text(EacpGraphics* g, const char* value)
{
    EACP_PAINT(paint, g, 0.f);
    return paint->graphics.measureText(text(value));
}

EacpFontMetrics eacp_g_font_metrics(EacpGraphics* g)
{
    EACP_PAINT(paint, g, {});
    return toC(paint->graphics.fontMetrics());
}

void eacp_g_set_font(EacpGraphics* g,
                     const char* family,
                     float size,
                     int32_t style,
                     int32_t weight)
{
    EACP_PAINT(paint, g);
    auto font = paint->graphics.getFont();

    if (auto name = text(family); !name.empty())
        font.family = name;
    if (size > 0.f)
        font.pointSize = size;

    font.style = enumFrom(style, UI::FontStyle::BoldItalic);
    font.weight = weight;
    paint->graphics.setFont(font);
}

void eacp_g_set_font_size(EacpGraphics* g, float size)
{
    EACP_PAINT(paint, g);
    paint->graphics.setFontSize(size);
}

void eacp_g_set_font_style(EacpGraphics* g, int32_t style)
{
    EACP_PAINT(paint, g);
    paint->graphics.setFontStyle(enumFrom(style, UI::FontStyle::BoldItalic));
}

void eacp_g_set_letter_spacing(EacpGraphics* g, float spacing)
{
    EACP_PAINT(paint, g);
    paint->graphics.setLetterSpacing(spacing);
}

void eacp_g_translate(EacpGraphics* g, float x, float y)
{
    EACP_PAINT(paint, g);
    paint->graphics.translate(x, y);
}

void eacp_g_clip_rect(EacpGraphics* g, EacpRect area)
{
    EACP_PAINT(paint, g);
    paint->graphics.reduceClipRegion(from(area));
}

void eacp_g_clip_rounded_rect(EacpGraphics* g, EacpRect area, float radius)
{
    EACP_PAINT(paint, g);
    paint->graphics.reduceClipRegion(from(area), UI::CornerRadii::all(radius));
}

void eacp_g_clip_shape(EacpGraphics* g, EacpShape* shape)
{
    EACP_PAINT(paint, g);
    EACP_FIND(Shape, target, shape);
    paint->graphics.reduceClipToShape(target->path);
}

EacpRect eacp_g_clip_bounds(EacpGraphics* g)
{
    EACP_PAINT(paint, g, {});
    return to(paint->graphics.getClipBounds());
}

void eacp_g_save(EacpGraphics* g)
{
    EACP_PAINT(paint, g);
    paint->graphics.saveState();
    ++paint->saved;
}

void eacp_g_restore(EacpGraphics* g)
{
    EACP_PAINT(paint, g);

    if (paint->saved == 0)
    {
        report(__func__, "there is no g_save to go back to");
        return;
    }

    paint->graphics.restoreState();
    --paint->saved;
}

void eacp_g_set_gradient(EacpGraphics* g, EacpGradient* gradient)
{
    EACP_PAINT(paint, g);
    EACP_FIND(UI::Gradient, target, gradient);
    paint->graphics.setGradient(*target);
}

void eacp_g_set_linear_gradient(EacpGraphics* g,
                                EacpPoint start,
                                EacpColor start_colour,
                                EacpPoint end,
                                EacpColor end_colour)
{
    EACP_PAINT(paint, g);
    paint->graphics.setGradient(UI::Gradient::linear(
        from(start), from(start_colour), from(end), from(end_colour)));
}

void eacp_g_clear_gradient(EacpGraphics* g)
{
    EACP_PAINT(paint, g);
    paint->graphics.clearGradient();
}

void eacp_g_fill_shape(EacpGraphics* g, EacpShape* shape)
{
    EACP_PAINT(paint, g);
    EACP_FIND(Shape, target, shape);
    paint->graphics.fillPath(target->path);
}

namespace
{
void drawImage(EacpGraphics* g,
               EacpImage* image,
               std::optional<EacpRect> source,
               EacpRect dest,
               float opacity,
               const char* function)
{
    auto* paint = Paint::find(g, function);
    auto* pixels = paint != nullptr ? find<Graphics::Image>(image, function) : nullptr;

    if (pixels == nullptr || !pixels->isValid())
        return;

    auto* host = paint->component.getHost();

    if (host == nullptr)
        return;

    auto texture = host->getImageCache().get(*pixels);

    if (source)
        paint->graphics.drawImage(texture, from(*source), from(dest), opacity);
    else
        paint->graphics.drawImage(texture, from(dest), opacity);
}
} // namespace

void eacp_g_draw_image(EacpGraphics* g, EacpImage* image, EacpRect dest, float opacity)
{
    drawImage(g, image, {}, dest, opacity, __func__);
}

void eacp_g_draw_image_part(EacpGraphics* g,
                            EacpImage* image,
                            EacpRect source,
                            EacpRect dest,
                            float opacity)
{
    drawImage(g, image, source, dest, opacity, __func__);
}

EacpGradient* eacp_gradient_linear(EacpPoint start, EacpPoint end)
{
    auto gradient = std::make_unique<UI::Gradient>();
    gradient->start = from(start);
    gradient->end = from(end);
    return reinterpret_cast<EacpGradient*>(own(std::move(gradient)));
}

EacpGradient* eacp_gradient_radial(EacpPoint centre, float radius)
{
    auto gradient = std::make_unique<UI::Gradient>();
    gradient->kind = UI::Gradient::Kind::Radial;
    gradient->start = from(centre);
    gradient->end = {centre.x + radius, centre.y};
    gradient->radius = radius;
    return reinterpret_cast<EacpGradient*>(own(std::move(gradient)));
}

void eacp_gradient_add_stop(EacpGradient* gradient, float position, EacpColor colour)
{
    EACP_FIND(UI::Gradient, target, gradient);
    target->addStop(position, from(colour));
}

void eacp_gradient_free(EacpGradient* gradient)
{
    release<UI::Gradient>(gradient, __func__);
}

EacpPath* eacp_path_new(void)
{
    return reinterpret_cast<EacpPath*>(own(std::make_unique<GPUWidgets::Path>()));
}

void eacp_path_free(EacpPath* path)
{
    release<GPUWidgets::Path>(path, __func__);
}

void eacp_path_clear(EacpPath* path)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->clear();
}

void eacp_path_move_to(EacpPath* path, EacpPoint point)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->moveTo(from(point));
}

void eacp_path_line_to(EacpPath* path, EacpPoint point)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->lineTo(from(point));
}

void eacp_path_quad_to(EacpPath* path, EacpPoint control, EacpPoint point)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->quadTo(control.x, control.y, point.x, point.y);
}

void eacp_path_cubic_to(EacpPath* path,
                        EacpPoint control_a,
                        EacpPoint control_b,
                        EacpPoint point)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->cubicTo(
        control_a.x, control_a.y, control_b.x, control_b.y, point.x, point.y);
}

void eacp_path_close(EacpPath* path)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->close();
}

void eacp_path_add_rect(EacpPath* path, EacpRect area)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->addRect(from(area));
}

void eacp_path_add_rounded_rect(EacpPath* path, EacpRect area, float radius)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->addRoundedRect(from(area), radius);
}

void eacp_path_add_ellipse(EacpPath* path, EacpRect area)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->addEllipse(from(area));
}

void eacp_path_add_arc(EacpPath* path,
                       EacpRect area,
                       float from_angle,
                       float to_angle,
                       bool new_sub_path)
{
    EACP_FIND(GPUWidgets::Path, target, path);
    target->addArc(from(area), from_angle, to_angle, new_sub_path);
}

EacpRect eacp_path_bounds(EacpPath* path)
{
    EACP_FIND(GPUWidgets::Path, target, path, {});
    return to(target->getBounds());
}

EacpShape* eacp_shape_new(EacpComponent* owner)
{
    EACP_COMPONENT(component, owner, nullptr);
    auto* shape = own(std::make_unique<Shape>(*component));
    handles().attach(component, [shape] { handles().free(shape, typeid(Shape)); });
    return reinterpret_cast<EacpShape*>(shape);
}

void eacp_shape_set_fill(EacpShape* shape, EacpPath* path, bool even_odd)
{
    EACP_FIND(Shape, target, shape);
    EACP_FIND(GPUWidgets::Path, outline, path);
    target->path.setPath(*outline, fillRule(even_odd));
}

void eacp_shape_set_stroke(EacpShape* shape,
                           EacpPath* path,
                           float width,
                           int32_t cap,
                           int32_t join)
{
    EACP_FIND(Shape, target, shape);
    EACP_FIND(GPUWidgets::Path, outline, path);
    target->path.setStroke(*outline,
                           {.width = width,
                            .cap = enumFrom(cap, GPUWidgets::LineCap::Square),
                            .join = enumFrom(join, GPUWidgets::LineJoin::Bevel)});
}

void eacp_shape_clear(EacpShape* shape)
{
    EACP_FIND(Shape, target, shape);
    target->path.clear();
}

EacpColor eacp_colour_hsv(float hue_degrees, float saturation, float value, float alpha)
{
    return to(Graphics::Color::fromHSV(hue_degrees, saturation, value, alpha));
}

EacpColor eacp_colour_mix(EacpColor a, EacpColor b, float amount)
{
    return to(from(a).interpolatedWith(from(b), amount));
}

EacpColor eacp_colour_brighter(EacpColor colour, float amount)
{
    return to(from(colour).brighter(amount));
}

EacpColor eacp_colour_darker(EacpColor colour, float amount)
{
    return to(from(colour).darker(amount));
}
