#include "Support.h"

#include <eacp/SVG/SVG.h>

using namespace flow;

namespace
{
EacpImage* ownImage(Graphics::Image image)
{
    return reinterpret_cast<EacpImage*>(
        own(std::make_unique<Graphics::Image>(std::move(image))));
}

bool isSize(int32_t width, int32_t height, const char* function)
{
    if (width > 0 && height > 0 && width <= 32768 && height <= 32768)
        return true;

    report(function, "the size has to be from 1 to 32768 on each side");
    return false;
}

int64_t byteCount(const Graphics::Image& image)
{
    return static_cast<int64_t>(image.width()) * image.height() * 4;
}

bool contains(const Graphics::Image& image, int32_t x, int32_t y)
{
    return x >= 0 && y >= 0 && x < image.width() && y < image.height();
}
} // namespace

EacpImage* eacp_image_new(int32_t width, int32_t height)
{
    if (!isSize(width, height, __func__))
        return nullptr;

    return ownImage(Graphics::Image {width, height});
}

EacpImage* eacp_image_from_rgba(int32_t width, int32_t height, const void* pixels)
{
    if (!isSize(width, height, __func__))
        return nullptr;

    if (pixels == nullptr)
    {
        report(__func__, "the pixels are null");
        return nullptr;
    }

    auto image = Graphics::Image {};
    auto* target = image.prepareForOverwrite(width, height);
    std::memcpy(target, pixels, static_cast<size_t>(width) * height * 4);
    return ownImage(std::move(image));
}

EacpImage* eacp_image_load(const char* path)
{
    return guarded(__func__,
                   [&]() -> EacpImage*
                   {
                       auto error = std::string {};
                       auto image =
                           Graphics::Image::load(FilePath {text(path)}, &error);

                       if (image.isValid())
                           return ownImage(std::move(image));

                       report("eacp_image_load", text(path) + ": " + error);
                       return nullptr;
                   });
}

EacpImage* eacp_image_decode(const void* data, int64_t bytes)
{
    if (data == nullptr || bytes <= 0 || bytes > INT32_MAX)
    {
        report(__func__, "there is no data");
        return nullptr;
    }

    return guarded(__func__,
                   [&]() -> EacpImage*
                   {
                       auto error = std::string {};
                       auto image = Graphics::Image::decode(
                           static_cast<const std::uint8_t*>(data),
                           static_cast<int>(bytes),
                           &error);

                       if (image.isValid())
                           return ownImage(std::move(image));

                       report("eacp_image_decode", error);
                       return nullptr;
                   });
}

EacpImage* eacp_image_from_svg(const char* markup, int32_t width, int32_t height)
{
    if (!isSize(width, height, __func__))
        return nullptr;

    return guarded(__func__,
                   [&]() -> EacpImage*
                   {
                       auto image = SVG::renderToImage(text(markup), width, height);

                       if (image.isValid())
                           return ownImage(std::move(image));

                       report("eacp_image_from_svg", "the markup did not render");
                       return nullptr;
                   });
}

void eacp_image_free(EacpImage* image)
{
    release<Graphics::Image>(image, __func__);
}

bool eacp_image_save(EacpImage* image, const char* path)
{
    EACP_FIND(Graphics::Image, target, image, false);
    return guarded(__func__,
                   [&]
                   {
                       target->save(FilePath {text(path)});
                       return true;
                   });
}

int32_t eacp_image_width(EacpImage* image)
{
    EACP_FIND(Graphics::Image, target, image, 0);
    return target->width();
}

int32_t eacp_image_height(EacpImage* image)
{
    EACP_FIND(Graphics::Image, target, image, 0);
    return target->height();
}

EacpColor eacp_image_pixel(EacpImage* image, int32_t x, int32_t y)
{
    EACP_FIND(Graphics::Image, target, image, {});

    if (contains(*target, x, y))
        return to(target->at(x, y));

    report(__func__, "the pixel is outside the image");
    return {};
}

void eacp_image_set_pixel(EacpImage* image, int32_t x, int32_t y, EacpColor colour)
{
    EACP_FIND(Graphics::Image, target, image);

    if (contains(*target, x, y))
        target->set(x, y, from(colour));
    else
        report(__func__, "the pixel is outside the image");
}

int64_t eacp_image_read(EacpImage* image, void* destination, int64_t capacity)
{
    EACP_FIND(Graphics::Image, target, image, 0);
    auto bytes = byteCount(*target);

    if (destination == nullptr || capacity < bytes)
    {
        report(__func__, "the destination is too small");
        return 0;
    }

    std::memcpy(destination, target->pixels().data(), static_cast<size_t>(bytes));
    return bytes;
}

void eacp_image_write(EacpImage* image, const void* pixels, int64_t bytes)
{
    EACP_FIND(Graphics::Image, target, image);

    if (pixels == nullptr || bytes != byteCount(*target))
    {
        report(__func__, "the byte count has to be width * height * 4");
        return;
    }

    auto* out = target->prepareForOverwrite(target->width(), target->height());
    std::memcpy(out, pixels, static_cast<size_t>(bytes));
}
