#include "Component.h"

#include <eacp/GPU/GPU.h>

using namespace flow;

namespace
{
// Work being recorded, with at most one pass open.
struct Recording
{
    ~Recording() { endOpenPass(); }

    void endOpenPass()
    {
        if (open != nullptr)
            handles().free(std::exchange(open, nullptr), kind);
    }

    template <typename Pass, typename Begin>
    Pass* begin(Begin&& makePass, const char* function)
    {
        if (open != nullptr && handles().holds(open, kind))
            report(function, "the last pass was still open, and was ended");

        endOpenPass();

        // The pass cannot be moved, so it is built in place.
        auto* pass = own(std::unique_ptr<Pass>(new Pass(makePass())));
        open = pass;
        kind = typeid(Pass);
        return pass;
    }

    void* open = nullptr;
    std::type_index kind = typeid(void);
};

struct FlowFrame
{
    GPU::Frame& frame;
    Recording recording;
};

struct Commands
{
    GPU::CommandBuffer buffer {GPU::Device::shared()};
    Recording recording;
};

struct Shader
{
    explicit Shader(const GPU::ShaderSource& source)
        : library(GPU::Device::shared().makeShaderLibrary(source))
    {
    }

    GPU::ShaderLibrary library;
};

struct Pipeline
{
    std::unique_ptr<GPU::RenderPipeline> render;
    std::unique_ptr<GPU::ComputePipeline> compute;
};

class FlowGpuComponent final : public Scripted<UI::GPUComponent>
{
public:
    explicit FlowGpuComponent(EacpFrameFn renderToUse)
        : renderer(renderToUse)
    {
    }

    void render(GPU::Frame& frame) override
    {
        auto wrapped = FlowFrame {frame, {}};
        auto lent = Lent {wrapped};
        call(renderer, lent.as<EacpFrame>());
    }

    void update(Threads::FrameTime time) override
    {
        if (updater)
            call(*updater, time.time, time.delta);
    }

    EacpFrameFn renderer;
    std::optional<EacpTickFn> updater;
};

GPU::ShaderSource sourceFrom(const char* msl,
                             const char* hlsl,
                             const char* glsl,
                             const char* wgsl)
{
    return GPU::ShaderSource::native({.msl = text(msl),
                                      .hlsl = text(hlsl),
                                      .glsl = text(glsl),
                                      .wgsl = text(wgsl)});
}

EacpShader* ownShader(const GPU::ShaderSource& source)
{
    return reinterpret_cast<EacpShader*>(own(std::make_unique<Shader>(source)));
}

EacpPipeline* ownPipeline(Pipeline pipeline)
{
    return reinterpret_cast<EacpPipeline*>(
        own(std::make_unique<Pipeline>(std::move(pipeline))));
}

EacpRenderPass* handle(GPU::RenderPass* pass)
{
    return reinterpret_cast<EacpRenderPass*>(pass);
}

EacpComputePass* handle(GPU::ComputePass* pass)
{
    return reinterpret_cast<EacpComputePass*>(pass);
}

bool isInside(const GPU::Buffer& buffer,
              const void* memory,
              int64_t bytes,
              int64_t offset,
              const char* function)
{
    if (memory != nullptr && bytes >= 0 && offset >= 0 && offset <= buffer.size()
        && bytes <= buffer.size() - offset)
        return true;

    report(function, "the range is outside the buffer");
    return false;
}

GPU::TextureSampling samplingFrom(bool linear, bool repeat)
{
    return {.filter =
                linear ? GPU::TextureFilter::Linear : GPU::TextureFilter::Nearest,
            .addressMode = repeat ? GPU::TextureAddressMode::Repeat
                                  : GPU::TextureAddressMode::Clamp};
}
} // namespace

bool eacp_gpu_is_available(void)
{
    return GPU::Device::shared().isValid();
}

const char* eacp_gpu_name(void)
{
    return copyOut(GPU::Device::shared().name());
}

EacpComponent* eacp_gpu_component_new(EacpFrameFn render)
{
    return ownComponent(std::make_unique<FlowGpuComponent>(render));
}

void eacp_gpu_component_on_update(EacpComponent* component, EacpTickFn update)
{
    EACP_WIDGET(FlowGpuComponent, target, component);
    target->updater = update;
    target->setContinuous(true);
}

void eacp_gpu_component_set_continuous(EacpComponent* component, bool continuous)
{
    EACP_WIDGET(FlowGpuComponent, target, component);
    target->setContinuous(continuous);
}

void eacp_gpu_component_set_samples(EacpComponent* component, int32_t samples)
{
    EACP_WIDGET(FlowGpuComponent, target, component);

    if (GPU::Device::shared().supportsSampleCount(samples))
        target->setSampleCount(samples);
    else
        report(__func__, "the GPU has no such sample count");
}

void eacp_gpu_component_set_depth(EacpComponent* component, bool depth)
{
    EACP_WIDGET(FlowGpuComponent, target, component);
    target->setDepth(depth);
}

void eacp_gpu_component_set_transparent(EacpComponent* component, bool transparent)
{
    EACP_WIDGET(FlowGpuComponent, target, component);
    target->setTransparent(transparent);
}

EacpShader* eacp_gpu_shader_new(const char* msl,
                                const char* hlsl,
                                const char* glsl,
                                const char* wgsl,
                                const char* vertex_entry,
                                const char* fragment_entry)
{
    return guarded(__func__,
                   [&]
                   {
                       auto source = sourceFrom(msl, hlsl, glsl, wgsl);
                       source.withVertex(text(vertex_entry));
                       source.withFragment(text(fragment_entry));
                       return ownShader(source);
                   });
}

EacpShader* eacp_gpu_kernel_new(const char* msl,
                                const char* hlsl,
                                const char* glsl,
                                const char* wgsl,
                                const char* entry,
                                int32_t group_x,
                                int32_t group_y,
                                int32_t group_z)
{
    return guarded(__func__,
                   [&]
                   {
                       auto source = sourceFrom(msl, hlsl, glsl, wgsl);
                       source.withCompute(text(entry));
                       source.withThreadGroup({group_x, group_y, group_z});
                       return ownShader(source);
                   });
}

void eacp_gpu_shader_free(EacpShader* shader)
{
    release<Shader>(shader, __func__);
}

bool eacp_gpu_shader_is_valid(EacpShader* shader)
{
    EACP_FIND(Shader, target, shader, false);
    return target->library.isValid();
}

const char* eacp_gpu_shader_error(EacpShader* shader)
{
    EACP_FIND(Shader, target, shader, copyOut(""));
    return copyOut(target->library.compilationInfo().describe());
}

EacpBuffer* eacp_gpu_buffer_new(const void* data, int64_t bytes, int32_t usage)
{
    if (bytes <= 0)
    {
        report(__func__, "the size has to be above zero");
        return nullptr;
    }

    return guarded(__func__,
                   [&]
                   {
                       return reinterpret_cast<EacpBuffer*>(
                           own(std::make_unique<GPU::Buffer>(
                               GPU::Device::shared(),
                               data,
                               bytes,
                               enumFrom(usage, GPU::BufferUsage::Storage))));
                   });
}

void eacp_gpu_buffer_free(EacpBuffer* buffer)
{
    release<GPU::Buffer>(buffer, __func__);
}

void eacp_gpu_buffer_update(EacpBuffer* buffer,
                            const void* data,
                            int64_t bytes,
                            int64_t offset)
{
    EACP_FIND(GPU::Buffer, target, buffer);

    if (isInside(*target, data, bytes, offset, __func__))
        target->update(data, bytes, offset);
}

void eacp_gpu_buffer_read(EacpBuffer* buffer,
                          void* destination,
                          int64_t bytes,
                          int64_t offset)
{
    EACP_FIND(GPU::Buffer, target, buffer);

    if (isInside(*target, destination, bytes, offset, __func__))
        target->read(destination, bytes, offset);
}

int64_t eacp_gpu_buffer_size(EacpBuffer* buffer)
{
    EACP_FIND(GPU::Buffer, target, buffer, 0);
    return target->size();
}

EacpTexture* eacp_gpu_texture_new(int32_t width,
                                  int32_t height,
                                  int32_t format,
                                  bool render_target,
                                  bool compute_write,
                                  const void* pixels)
{
    if (width <= 0 || height <= 0)
    {
        report(__func__, "the size has to be above zero");
        return nullptr;
    }

    return guarded(
        __func__,
        [&]
        {
            auto descriptor = GPU::TextureDescriptor {};
            descriptor.width = width;
            descriptor.height = height;
            descriptor.format = enumFrom(format, GPU::TextureFormat::R32Float);
            descriptor.renderTarget = render_target;
            descriptor.computeWrite = compute_write;
            return reinterpret_cast<EacpTexture*>(own(std::make_unique<GPU::Texture>(
                GPU::Device::shared(), descriptor, pixels)));
        });
}

EacpTexture* eacp_gpu_texture_from_image(EacpImage* image)
{
    EACP_FIND(Graphics::Image, source, image, nullptr);
    return guarded(__func__,
                   [&]
                   {
                       return reinterpret_cast<EacpTexture*>(
                           own(std::make_unique<GPU::Texture>(
                               GPU::Device::shared().makeTexture(*source))));
                   });
}

void eacp_gpu_texture_free(EacpTexture* texture)
{
    release<GPU::Texture>(texture, __func__);
}

void eacp_gpu_texture_update(EacpTexture* texture, const void* pixels)
{
    EACP_FIND(GPU::Texture, target, texture);

    if (pixels != nullptr)
        target->update(pixels);
    else
        report(__func__, "the pixels are null");
}

void eacp_gpu_texture_read(EacpTexture* texture, void* destination)
{
    EACP_FIND(GPU::Texture, target, texture);

    if (destination != nullptr)
        target->read(destination);
    else
        report(__func__, "the destination is null");
}

EacpVertexLayout* eacp_gpu_layout_new(int32_t stride)
{
    auto layout = std::make_unique<GPU::VertexLayout>();
    layout->stride = stride;
    return reinterpret_cast<EacpVertexLayout*>(own(std::move(layout)));
}

void eacp_gpu_layout_free(EacpVertexLayout* layout)
{
    release<GPU::VertexLayout>(layout, __func__);
}

void eacp_gpu_layout_add(EacpVertexLayout* layout, int32_t format, int32_t offset)
{
    EACP_FIND(GPU::VertexLayout, target, layout);
    target->attribute(enumFrom(format, GPU::VertexFormat::UByte4Norm), offset);
}

EacpPipelineOptions eacp_gpu_pipeline_options(void)
{
    return {.format = EACP_TEXTURE_BGRA8,
            .topology = EACP_TOPOLOGY_TRIANGLES,
            .blend = EACP_BLEND_NONE,
            .cull = EACP_CULL_NONE,
            .samples = 1,
            .depth = false,
            .depth_write = true};
}

EacpPipeline* eacp_gpu_pipeline_new(EacpShader* shader,
                                    EacpVertexLayout* layout,
                                    EacpPipelineOptions options)
{
    EACP_FIND(Shader, program, shader, nullptr);
    auto descriptor = GPU::RenderPipelineDescriptor {};

    if (layout != nullptr)
    {
        EACP_FIND(GPU::VertexLayout, vertices, layout, nullptr);
        descriptor.vertexLayout = *vertices;
    }

    if (!program->library.isValid())
    {
        report(__func__, "the shader did not compile");
        return nullptr;
    }

    descriptor.library = &program->library;
    descriptor.colorFormat = GPU::pixelFormatFor(
        enumFrom(options.format, GPU::TextureFormat::R32Float));
    descriptor.topology = enumFrom(options.topology, GPU::PrimitiveTopology::Points);
    descriptor.blendMode = enumFrom(options.blend, GPU::BlendMode::Additive);
    descriptor.cullMode = enumFrom(options.cull, GPU::CullMode::Back);
    descriptor.sampleCount = options.samples;
    descriptor.depth = options.depth;
    descriptor.depthWrite = options.depth_write;

    return guarded(__func__,
                   [&]
                   {
                       return ownPipeline(
                           {.render = std::make_unique<GPU::RenderPipeline>(
                                GPU::Device::shared(), descriptor),
                            .compute = nullptr});
                   });
}

EacpPipeline* eacp_gpu_compute_pipeline_new(EacpShader* kernel)
{
    EACP_FIND(Shader, program, kernel, nullptr);

    if (!program->library.isValid())
    {
        report(__func__, "the kernel did not compile");
        return nullptr;
    }

    return guarded(__func__,
                   [&]
                   {
                       return ownPipeline(
                           {.render = nullptr,
                            .compute = std::make_unique<GPU::ComputePipeline>(
                                GPU::Device::shared(), program->library)});
                   });
}

void eacp_gpu_pipeline_free(EacpPipeline* pipeline)
{
    release<Pipeline>(pipeline, __func__);
}

bool eacp_gpu_pipeline_is_valid(EacpPipeline* pipeline)
{
    EACP_FIND(Pipeline, target, pipeline, false);
    return target->render != nullptr ? target->render->isValid()
                                     : target->compute->isValid();
}

EacpPoint eacp_frame_pixel_size(EacpFrame* frame)
{
    EACP_FIND(FlowFrame, target, frame, {});
    return to(target->frame.pixelSize());
}

EacpRenderPass* eacp_frame_begin_pass(EacpFrame* frame, EacpColor clear)
{
    EACP_FIND(FlowFrame, target, frame, nullptr);
    return handle(target->recording.begin<GPU::RenderPass>(
        [&] { return target->frame.beginPass({.clearColor = from(clear)}); },
        __func__));
}

EacpRenderPass* eacp_frame_begin_texture_pass(EacpFrame* frame,
                                              EacpTexture* texture,
                                              EacpColor clear)
{
    EACP_FIND(FlowFrame, target, frame, nullptr);
    EACP_FIND(GPU::Texture, output, texture, nullptr);

    if (!output->isRenderTarget())
    {
        report(__func__, "the texture was not made as a render target");
        return nullptr;
    }

    return handle(target->recording.begin<GPU::RenderPass>(
        [&] { return target->frame.beginPass(*output, {.clearColor = from(clear)}); },
        __func__));
}

EacpComputePass* eacp_frame_begin_compute(EacpFrame* frame)
{
    EACP_FIND(FlowFrame, target, frame, nullptr);
    return handle(target->recording.begin<GPU::ComputePass>(
        [&] { return target->frame.beginCompute(); }, __func__));
}

void eacp_pass_end(EacpRenderPass* pass)
{
    release<GPU::RenderPass>(pass, __func__);
}

void eacp_pass_set_pipeline(EacpRenderPass* pass, EacpPipeline* pipeline)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    EACP_FIND(Pipeline, state, pipeline);

    if (state->render != nullptr)
        target->setPipeline(*state->render);
    else
        report(__func__, "this is a compute pipeline");
}

void eacp_pass_set_vertex_buffer(EacpRenderPass* pass, EacpBuffer* buffer, int32_t index)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    EACP_FIND(GPU::Buffer, vertices, buffer);
    target->setVertexBuffer(*vertices, index);
}

void eacp_pass_set_storage_buffer(EacpRenderPass* pass, EacpBuffer* buffer, int32_t slot)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    EACP_FIND(GPU::Buffer, storage, buffer);
    target->setVertexStorageBuffer(*storage, slot);
    target->setFragmentStorageBuffer(*storage, slot);
}

void eacp_pass_set_texture(EacpRenderPass* pass,
                           EacpTexture* texture,
                           int32_t slot,
                           bool linear,
                           bool repeat)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    EACP_FIND(GPU::Texture, source, texture);
    target->setFragmentTexture(*source, slot, samplingFrom(linear, repeat));
}

void eacp_pass_set_uniforms(EacpRenderPass* pass,
                            const void* data,
                            int32_t bytes,
                            int32_t slot)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    target->setVertexBytes(data, bytes, slot);
    target->setFragmentBytes(data, bytes, slot);
}

void eacp_pass_set_viewport(EacpRenderPass* pass, EacpRect area)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    target->setViewport(from(area));
}

void eacp_pass_set_scissor(EacpRenderPass* pass, EacpRect area)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    target->setScissorRect(from(area));
}

void eacp_pass_draw(EacpRenderPass* pass, int32_t vertices, int32_t first)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    target->draw(vertices, first);
}

void eacp_pass_draw_instanced(EacpRenderPass* pass, int32_t vertices, int32_t instances)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    target->drawInstanced(vertices, instances);
}

void eacp_pass_draw_indexed(EacpRenderPass* pass,
                            EacpBuffer* indices,
                            int32_t count,
                            int32_t instances)
{
    EACP_FIND(GPU::RenderPass, target, pass);
    EACP_FIND(GPU::Buffer, buffer, indices);
    target->drawIndexedInstanced(*buffer, count, instances);
}

void eacp_compute_end(EacpComputePass* pass)
{
    release<GPU::ComputePass>(pass, __func__);
}

void eacp_compute_set_pipeline(EacpComputePass* pass, EacpPipeline* pipeline)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    EACP_FIND(Pipeline, state, pipeline);

    if (state->compute != nullptr)
        target->setPipeline(*state->compute);
    else
        report(__func__, "this is a render pipeline");
}

void eacp_compute_set_input(EacpComputePass* pass, EacpBuffer* buffer, int32_t slot)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    EACP_FIND(GPU::Buffer, source, buffer);
    target->setInputBuffer(*source, slot);
}

void eacp_compute_set_output(EacpComputePass* pass, EacpBuffer* buffer, int32_t slot)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    EACP_FIND(GPU::Buffer, output, buffer);
    target->setOutputBuffer(*output, slot);
}

void eacp_compute_set_input_texture(EacpComputePass* pass,
                                    EacpTexture* texture,
                                    int32_t slot)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    EACP_FIND(GPU::Texture, source, texture);
    target->setInputTexture(*source, slot);
}

void eacp_compute_set_output_texture(EacpComputePass* pass,
                                     EacpTexture* texture,
                                     int32_t slot)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    EACP_FIND(GPU::Texture, output, texture);

    if (output->isComputeWritable())
        target->setOutputTexture(*output, slot);
    else
        report(__func__, "the texture was not made for compute_write");
}

void eacp_compute_set_uniforms(EacpComputePass* pass,
                               const void* data,
                               int32_t bytes,
                               int32_t slot)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    target->setBytes(data, bytes, slot);
}

void eacp_compute_dispatch(EacpComputePass* pass, int32_t count)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    target->dispatch(count);
}

void eacp_compute_dispatch_2d(EacpComputePass* pass, int32_t width, int32_t height)
{
    EACP_FIND(GPU::ComputePass, target, pass);
    target->dispatch(width, height);
}

EacpCommands* eacp_commands_new(void)
{
    return guarded(__func__,
                   [&]
                   {
                       return reinterpret_cast<EacpCommands*>(
                           own(std::make_unique<Commands>()));
                   });
}

EacpComputePass* eacp_commands_begin_compute(EacpCommands* commands)
{
    EACP_FIND(Commands, target, commands, nullptr);
    return handle(target->recording.begin<GPU::ComputePass>(
        [&] { return target->buffer.beginCompute(); }, __func__));
}

void eacp_commands_run(EacpCommands* commands)
{
    EACP_FIND(Commands, target, commands);
    target->recording.endOpenPass();
    guarded(__func__, [&] { target->buffer.commit(); });
}

void eacp_commands_free(EacpCommands* commands)
{
    release<Commands>(commands, __func__);
}
