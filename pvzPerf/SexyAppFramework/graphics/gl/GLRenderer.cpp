#include "GLRendererInternal.h"
#include "../GpuRectangle.inl"
#include "../PoolRectangles.inl"
#include "GLShaders.h"
#include "graphics/vulkan/VulkanViewport.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>

namespace Sexy {
using namespace GL3;

namespace {
// WebGL 2 reserves the largest element index as its fixed restart index.
// Keep each shared index window on a whole quad without ever emitting it.
constexpr size_t QuadIndexWindowVertices = 65532;
}

static void SetBoundTextureSampling(GLTexture& texture, unsigned int sampler)
{
    const unsigned int changed = texture.sampler ^ sampler;
    if (changed & 1U) {
        const int filter = (sampler & 1U) ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    }
    if (changed & 2U) {
        const int wrap = (sampler & 2U) ? GL_REPEAT : GL_CLAMP_TO_EDGE;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    }
    texture.sampler = sampler;
}

GLTexture::~GLTexture()
{
    if (framebuffer) glDeleteFramebuffers(1, &framebuffer);
    if (image) glDeleteTextures(1, &image);
}
void GLRenderer::Impl::Dimensions(int w, int h) const
{
    if (w <= 0 || h <= 0 || w > maximum || h > maximum)
        throw std::invalid_argument("OpenGL texture dimensions exceed GL_MAX_TEXTURE_SIZE");
}
void GLRenderer::Impl::AllocateStorage(GLTexture& texture, int w, int h, unsigned int format)
{
    Dimensions(w, h);
    auto* result = &texture;
    result->width = result->drawingWidth = w; result->height = result->drawingHeight = h; result->format = format;
    glGenTextures(1, &result->image);
    glBindTexture(GL_TEXTURE_2D, result->image);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0,
        GL_RGBA,
        (format == GL_RGBA16F || format == GL_RGBA32F) ? GL_FLOAT : GL_UNSIGNED_BYTE, nullptr);
    GL3::CheckError("Allocate OpenGL image");
}
void GLRenderer::Impl::Register(GLTexture* texture)
{
    for (unsigned int slot = 1; slot < staticBase; ++slot)
        if (!slots[slot]) {
            texture->slot = slot; slots[slot] = texture;
            return;
        }
    throw std::runtime_error("OpenGL logical texture slots exhausted");
}
GLTexture* GLRenderer::Impl::Allocate(int w, int h, unsigned int format,
    bool registerSlot)
{
    Dimensions(w, h);
    auto* result = new GLTexture;
    try {
        AllocateStorage(*result, w, h, format);
        textures.insert(result);
        if (registerSlot) Register(result);
    } catch (...) {
        textures.erase(result);
        delete result;
        throw;
    }
    return result;
}
void GLRenderer::Impl::Upload(GLTexture* texture, const void* data, int pitch,
    unsigned int format)
{
    const int bytes = 4;
    if (!data || pitch < static_cast<long long>(texture->width) * bytes)
        throw std::invalid_argument("Invalid OpenGL texture upload");
#if !defined(PVZ_GPU_WEBGL)
    std::vector<unsigned char> packed;
    if (pitch % bytes) {
        packed.resize(size_t(texture->width) * texture->height * bytes);
        for (int row = 0; row < texture->height; ++row)
            std::memcpy(packed.data() + size_t(row) * texture->width * bytes,
                static_cast<const unsigned char*>(data) + size_t(row) * pitch,
                size_t(texture->width) * bytes);
        data = packed.data(); pitch = texture->width * bytes;
    }
#endif
    glBindTexture(GL_TEXTURE_2D, texture->image);
    GLPlatform::UploadPixels(texture->width, texture->height, data, pitch, format);
    GL3::CheckError("Upload OpenGL image");
}
unsigned int GLRenderer::Impl::Program(std::string_view vs, std::string_view fs, bool mixed)
{
    const auto shader = [&](unsigned int type, std::string_view text) {
        std::string storage;
        GLPlatform::PrepareShaderSource(storage, text);
        const unsigned int object = glCreateShader(type);
        const char* source = text.data(); const int length = static_cast<int>(text.size());
        glShaderSource(object, 1, &source, &length);
        glCompileShader(object);
        int success = 0; glGetShaderiv(object, GL_COMPILE_STATUS, &success);
        if (!success) {
            std::string log(8192, '\0'); int used = 0;
            glGetShaderInfoLog(object, static_cast<int>(log.size()), &used, log.data());
            glDeleteShader(object); log.resize(used);
            throw std::runtime_error("GLSL 1.30 compile failed: " + log);
        }
        return object;
    };
    const auto vertex = shader(GL_VERTEX_SHADER, vs);
    unsigned int fragment = 0, program = 0;
    try {
        fragment = shader(GL_FRAGMENT_SHADER, fs);
        program = glCreateProgram();
        glAttachShader(program, vertex); glAttachShader(program, fragment);
        static constexpr const char* attributes[]{"inPosition", "inColor", "inUV", "inSlot", "inSampler"};
        for (unsigned int i = 0; i < std::size(attributes); ++i)
            glBindAttribLocation(program, i, attributes[i]);
        static constexpr const char* instanceAttributes[]{"cornerSide", "pose", "scaleMaterial", "axes", "bounds"};
        if (vs == RectangleVertexShader())
            for (unsigned i = 0; i < std::size(instanceAttributes); ++i)
                glBindAttribLocation(program, i, instanceAttributes[i]);
        GLPlatform::BindFragmentOutputs(program, mixed);
        glLinkProgram(program);
        int success = 0; glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success) {
            std::string log(8192, '\0'); int used = 0;
            glGetProgramInfoLog(program, static_cast<int>(log.size()), &used, log.data());
            log.resize(used); throw std::runtime_error("GLSL 1.30 link failed: " + log);
        }
    } catch (...) {
        if (program) glDeleteProgram(program);
        if (fragment) glDeleteShader(fragment);
        glDeleteShader(vertex); throw;
    }
    glDeleteShader(vertex); glDeleteShader(fragment);
    return program;
}
GLRenderer::Impl::Impl(GLContext& window, int w, int h)
    : context(window), width(w), height(h), frameSync(GLPlatform::SupportsFrameSync())
{
    context.MakeCurrent();
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glDisable(GL_DITHER);
    GLPlatform::InitializeColorState();
    std::vector<unsigned short> indices(QuadIndexWindowVertices / 4 * 6);
    for (size_t quad = 0; quad < QuadIndexWindowVertices / 4; ++quad) {
        const auto base = static_cast<unsigned short>(quad * 4);
        const size_t at = quad * 6;
        indices[at] = base;
        indices[at + 1] = base + 1;
        indices[at + 2] = base + 2;
        indices[at + 3] = base + 2;
        indices[at + 4] = base + 1;
        indices[at + 5] = base + 3;
    }
    glGenBuffers(1, &quadIndices);
    for (auto& frame : frames) {
        glGenVertexArrays(1, &frame.vao); glBindVertexArray(frame.vao);
        glGenBuffers(1, &frame.stream); glBindBuffer(GL_ARRAY_BUFFER, frame.stream);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, quadIndices);
        for (unsigned int attribute = 0; attribute < 5; ++attribute)
            glEnableVertexAttribArray(attribute);
        VertexBase(0);
    }
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(indices.size() * sizeof(unsigned short)),
        indices.data(), GL_STATIC_DRAW);
    constexpr float corners[]{0,0, 0,1, 1,0, 1,1};
    glGenVertexArrays(1, &rectangleVao);
    glBindVertexArray(rectangleVao);
    glGenBuffers(1, &cornerBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, cornerBuffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);
    for (unsigned i = 1; i < 5; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribDivisor(i, 1);
    }
    vao = frames[0].vao; stream = frames[0].stream;
    glBindVertexArray(vao);
    vertices = std::make_unique_for_overwrite<std::byte[]>(GeometryStreamBytes);
    batches.reserve(1024);
}
GLRenderer::Impl::~Impl()
{
    context.MakeCurrent();
    batches.clear();
    for (auto* texture : textures) delete texture;
    for (auto* texture : retired) delete texture;
    for (const auto program : {sceneProgram, spriteProgram, mixedSpriteProgram, imageProgram, fontProgram, presentProgram})
        if (program) glDeleteProgram(program);
    for (auto program : rectanglePrograms) if (program) glDeleteProgram(program);
    if (rectangleVao) glDeleteVertexArrays(1, &rectangleVao);
    if (cornerBuffer) glDeleteBuffers(1, &cornerBuffer);
    if (poolProgram) glDeleteProgram(poolProgram);
    if (poolVao) glDeleteVertexArrays(1, &poolVao);
    if (poolVertices) glDeleteBuffers(1, &poolVertices);
    if (poolIndices) glDeleteBuffers(1, &poolIndices);
    if (quadIndices) glDeleteBuffers(1,&quadIndices);
    for (auto& frame : frames) {
        if (frame.fence) glDeleteSync(frame.fence);
        if (frame.stream) glDeleteBuffers(1, &frame.stream);
        if (frame.vao) glDeleteVertexArrays(1, &frame.vao);
    }
}
void GLRenderer::Impl::VertexBase(size_t first)
{
    const size_t base=first;
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(base));
    glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),
        reinterpret_cast<const void*>(base+offsetof(Vertex,r)));
    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),
        reinterpret_cast<const void*>(base+offsetof(Vertex,u)));
    glVertexAttribIPointer(3,1,GL_UNSIGNED_INT,sizeof(Vertex),
        reinterpret_cast<const void*>(base+offsetof(Vertex,slot)));
    glVertexAttribIPointer(4,1,GL_UNSIGNED_INT,sizeof(Vertex),
        reinterpret_cast<const void*>(base+offsetof(Vertex,sampler)));
}
void GLRenderer::Impl::BindTarget()
{
    auto* target = selected ? selected : scene;
    auto& storage = *target;
    if (!storage.framebuffer) {
        glGenFramebuffers(1, &storage.framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, storage.framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, storage.image, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("OpenGL required image format is not framebuffer complete");
    } else glBindFramebuffer(GL_FRAMEBUFFER, storage.framebuffer);
    glViewport(0, 0, target->width, target->height);
}
void GLRenderer::Impl::Flush()
{
    if (vertexBytes) FlushGeometry();
    for (auto* texture : retired) delete texture;
    retired.clear();
}

// Capacity rollover may occur in the middle of a feedback draw. Keep its
// snapshot alive until the complete submission has been flushed.
void GLRenderer::Impl::FlushGeometry()
{
    BindTarget();
    const auto* target = selected ? selected : scene;
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, stream);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertexBytes),
        vertices.get(), GL_STREAM_DRAW);
    glActiveTexture(GL_TEXTURE0);
    unsigned int currentProgram=0;
    unsigned int configuredPrograms=0;
    size_t vertexBase = 0;
    // These caches start unknown on every Flush: other passes may have changed
    // all GL state. The draw loop keeps its target and batch storage fixed.
    const Batch* previousBatch=nullptr;
    glEnable(GL_SCISSOR_TEST);
    for (const auto& batch : batches) {
        const unsigned variant = batch.mixed ? 2 : batch.sprite ? 1 : 0;
        const unsigned int program=batch.rectangle ? rectanglePrograms[variant] : batch.mixed?mixedSpriteProgram:batch.sprite?spriteProgram:sceneProgram;
        if(currentProgram!=program) {
            glUseProgram(program);
            const unsigned int programBit = 1u << (variant + (batch.rectangle ? 3 : 0));
            if(!(configuredPrograms&programBit)) {
                const auto& uniforms=batch.rectangle ? rectangleUniforms[variant] : batch.mixed?mixedSpriteUniforms:batch.sprite?spriteUniforms:sceneUniforms;
                glUniform2f(uniforms[uTargetExtent],float(selected?target->drawingWidth:width),float(selected?target->drawingHeight:height));
                glUniform1i(uniforms[uImage],0);
                if(!batch.sprite)glUniform1i(uniforms[uPremultipliedOutput],target->render);
                configuredPrograms|=programBit;
            }
            currentProgram=program;
        }
        if(!previousBatch||batch.texture!=previousBatch->texture)
            glBindTexture(GL_TEXTURE_2D,batch.texture->image);
        if(batch.sprite && batch.texture->sampler!=batch.sampler)
            SetBoundTextureSampling(*batch.texture,batch.sampler);
        if(!previousBatch||batch.clip.x!=previousBatch->clip.x||batch.clip.y!=previousBatch->clip.y||
            batch.clip.width!=previousBatch->clip.width||batch.clip.height!=previousBatch->clip.height) {
            const int logicalWidth = selected ? selected->drawingWidth : width;
            const int logicalHeight = selected ? selected->drawingHeight : height;
            const auto x = [&](int edge) { return int(int64_t(edge) * target->width / logicalWidth); };
            const auto y = [&](int edge) { return int(int64_t(edge) * target->height / logicalHeight); };
            const int left = x(batch.clip.x), bottom = y(batch.clip.y);
            glScissor(left, bottom, x(batch.clip.x + batch.clip.width) - left,
                      y(batch.clip.y + batch.clip.height) - bottom);
        }
        if(!previousBatch||batch.blend!=previousBatch->blend||batch.mixed!=previousBatch->mixed){
            if (batch.blend == GpuBlend::Opaque) glDisable(GL_BLEND);
            else {
                glEnable(GL_BLEND);
                glBlendFuncSeparate((target->render || batch.mixed) ? GL_ONE : GL_SRC_ALPHA,
                    batch.mixed ? GL_ONE_MINUS_SRC1_ALPHA :
                        batch.blend == GpuBlend::Additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA,
                    GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            }
        }
        if (batch.rectangle) {
            glBindVertexArray(rectangleVao);
            const auto at = [&](size_t offset) {
                return reinterpret_cast<const void*>(batch.first + offset);
            };
            constexpr int stride = sizeof(RectangleRecord);
            glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride, at(0));
            glVertexAttribIPointer(2, 4, GL_UNSIGNED_INT, stride, at(16));
            glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, at(32));
            glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, stride, at(48));
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<int>(batch.count));
            previousBatch = &batch;
            continue;
        }
        if (previousBatch && previousBatch->rectangle) {
            glBindVertexArray(vao);
            vertexBase = batch.first;
            VertexBase(vertexBase);
        }
        for (size_t offset = 0; offset < batch.count;) {
            const size_t first = batch.first + offset * sizeof(Vertex);
            if (first - vertexBase >= QuadIndexWindowVertices * sizeof(Vertex)) {
                VertexBase(first);
                vertexBase = first;
            }
            const size_t relative = (first - vertexBase) / sizeof(Vertex);
            const size_t count = std::min(QuadIndexWindowVertices - relative, batch.count - offset);
            const size_t indexOffset = relative / 4 * 6 * sizeof(unsigned short);
            glDrawElements(GL_TRIANGLES, static_cast<int>(count / 4 * 6), GL_UNSIGNED_SHORT,
                reinterpret_cast<const void*>(indexOffset));
            offset += count;
        }
        previousBatch=&batch;
    }
    glBindVertexArray(vao);
    if (vertexBase != 0) VertexBase(0);
    vertexBytes = 0; batches.clear();
    Check("Draw OpenGL triangles");
}
void GLRenderer::Impl::Snapshot(const GLTexture& original, GLTexture& result)
{
    Flush();
    const auto* texture = &original;
    auto* copy = &result;
    AllocateStorage(result, texture->width, texture->height, texture->format);
    result.flags = texture->flags;
    result.render = texture->render;
    unsigned int source = 0, destination = 0;
    glGenFramebuffers(1, &source); glGenFramebuffers(1, &destination);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
        texture->image, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, destination);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, copy->image, 0);
    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, texture->width, texture->height,
        0, 0, texture->width, texture->height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glDeleteFramebuffers(1, &source); glDeleteFramebuffers(1, &destination);
    Check("Snapshot OpenGL feedback source");
}
void GLRenderer::Impl::QueueBatch(const Batch& batch)
{
    if (!batches.empty()) {
        auto& last = batches.back();
        if (last.texture == batch.texture && last.rectangle == batch.rectangle &&
            last.blend == batch.blend && last.sprite == batch.sprite && last.mixed == batch.mixed &&
            last.sampler == batch.sampler && last.clip.x == batch.clip.x && last.clip.y == batch.clip.y &&
            last.clip.width == batch.clip.width && last.clip.height == batch.clip.height) {
            last.count += batch.count;
            return;
        }
    }
    batches.push_back(batch);
}

template<bool DirectQuad>
void GLRenderer::Impl::Submit(std::span<const GpuVertex> input, GLTexture* source,
    GpuBlend blend, const GpuClip* requested, const GpuTexturedQuad* quad, RectangleRun* run, bool additive)
{
    const size_t primitiveSize = run ? 1 : 4;
    const size_t inputCount = DirectQuad ? primitiveSize : input.size();
    if (!open || inputCount % primitiveSize)
        throw std::logic_error("OpenGL submission requires an open scene and complete primitive list");
    auto* target = selected ? selected : scene;
    const int logicalWidth=selected?target->drawingWidth:width;
    const int logicalHeight=selected?target->drawingHeight:height;
    const GpuClip bounds{0, 0, logicalWidth, logicalHeight};
    GpuClip clip = requested ? *requested : bounds;
    if (requested && (clip.x < 0 || clip.y < 0 ||
        clip.width > int64_t(bounds.width) - clip.x ||
        clip.height > int64_t(bounds.height) - clip.y || clip.width <= 0 || clip.height <= 0)) {
        const auto right = std::min<int64_t>(logicalWidth, int64_t(clip.x) + std::max(0, clip.width));
        const auto top = std::min<int64_t>(logicalHeight, int64_t(clip.y) + std::max(0, clip.height));
        clip.x = std::max(0, clip.x); clip.y = std::max(0, clip.y);
        clip.width = static_cast<int>(std::max<int64_t>(0, right - clip.x));
        clip.height = static_cast<int>(std::max<int64_t>(0, top - clip.y));
    }
    if (!clip.width || !clip.height) return;
    const bool affine = !DirectQuad && CanInstance(input);
    GLTexture* feedback = nullptr;
    for (size_t index = 0; index < inputCount;) {
        const auto sourceSlot = DirectQuad
            ? GLRenderer::SlotOf(source) | (run ? run->material & ~GpuRectangle::AlternateDiagonal : quad->samplingFlags)
            : input[index].slot;
        auto* image = DirectQuad ? source : slots[sourceSlot & 4095U];
        if (!image) throw std::logic_error("OpenGL draw references an unbound logical texture");
        auto* native = image;
        if (image == target) {
            if (additive) return;
            if (!feedback) {
                auto* copy = new GLTexture;
                try {
                    Snapshot(*image, *copy);
                    retired.push_back(copy);
                } catch (...) { delete copy; throw; }
                feedback = copy;
            }
            native = feedback;
        }
        constexpr unsigned int complexSampling = 0x80000000U |
            GpuVertex::kIndependentColorFilter | GpuVertex::kColorFilterMask |
            GpuVertex::kAlphaEdgeFilter;
        const bool sprite=!target->render && !image->render &&
            (sourceSlot&complexSampling)==0;
        const bool mixed=GLPlatform::MixedSprites && sprite && blend!=GpuBlend::Opaque;
        const GpuBlend batchBlend=mixed?GpuBlend::Normal:blend;
        const auto runSampler = (sourceSlot & GpuRectangle::Caustic) ? 3u : 1u;
        const auto quadSampler=DirectQuad ? (run ? runSampler : quad->sampler) : input[index].sampler;
        const unsigned int sampler=sprite?quadSampler:0;
        // Resolve texture/sampling and batch identity once for an adjacent run,
        // rather than repeating all bookkeeping for both triangles of every quad.
        // Only provoking metadata controls a triangle; UV and color stay per vertex.
        const auto slot=sourceSlot | (mixed && blend == GpuBlend::Additive ? GpuRectangle::MixedAdditive : 0U);
        if (run) {
            if (additive && (!mixed || blend != GpuBlend::Normal)) return;
            if (vertexBytes + (additive ? 2u : 1u) * sizeof(RectangleRecord) > GeometryStreamBytes)
                FlushGeometry();
            const auto room = (GeometryStreamBytes - vertexBytes) / sizeof(RectangleRecord);
            run->material = (slot & GpuRectangle::BoundFlags) | (run->material & GpuRectangle::AlternateDiagonal);
            run->batch = {native, vertexBytes, 0, batchBlend, clip, sprite, mixed, sampler, true};
            run->next = reinterpret_cast<RectangleRecord*>(vertices.get() + vertexBytes);
            run->end = run->next + (additive ? room & ~std::size_t{1} : room);
            return;
        }

        // Raw draws using the general program can vary the sampler without
        // splitting the batch. The rectangle shader fixes it to linear clamp.
        const bool rectangles = affine && sprite;
        const auto primitiveBytes = rectangles ? sizeof(RectangleRecord) : 4 * sizeof(Vertex);
        if (vertexBytes + primitiveBytes > GeometryStreamBytes) FlushGeometry();
        size_t end=index+primitiveSize;
        if constexpr (!DirectQuad) {
            const size_t room = (GeometryStreamBytes - vertexBytes) / primitiveBytes;
            const size_t limit = std::min(inputCount, index + room * primitiveSize);
            while(end<limit && input[end].slot==sourceSlot &&
                  input[end].sampler==quadSampler) end+=primitiveSize;
        }
        const size_t count=end-index;
        const size_t first=vertexBytes;
        if constexpr (DirectQuad) {
            auto* dst = reinterpret_cast<Vertex*>(vertices.get() + first);
            WriteQuadVertices(dst, *quad, requested != nullptr, slot);
        } else if (rectangles) {
            WriteBoundRectangles(vertices.get() + first, input.subspan(index, count), slot);
        } else {
            auto* output = static_cast<Vertex*>(std::memcpy(vertices.get() + first,
                input.data() + index, count * sizeof(Vertex)));
            // Flat outputs are taken from the last vertex on GL 3.0. The first two
            // vertices' metadata is unobserved; preserve their position/color/UV.
            for(size_t offset=0;offset<count;offset+=primitiveSize) {
                output[offset+2].slot=slot;
                output[offset+2].sampler=quadSampler;
                output[offset+3].slot=slot;
                output[offset+3].sampler=quadSampler;
            }
        }
        QueueBatch({native, first, rectangles ? count / 4 : count, batchBlend, clip, sprite, mixed, sampler, rectangles});
        vertexBytes += static_cast<unsigned>(count / 4 * primitiveBytes);
        index=end;
    }
}
GLRenderer::GLRenderer(GLContext& context, int w, int h,
    const std::filesystem::path&, const VulkanHdrParams* hdr)
    : impl_(std::make_unique<Impl>(context, w, h)), whiteTexture(impl_->white),
      causticsTexture(impl_->causticTarget), sceneOpen(impl_->open),
      sceneWidth(impl_->width), sceneHeight(impl_->height)
{
    if (context.hdr) throw std::runtime_error("OpenGL 3.0 backend supports SDR output only");
    if (hdr) impl_->hdr = *hdr;
    PrepareLoadingPipelines();
    const unsigned int white = 0xffffffffU;
    impl_->white = CreateTexture(1, 1, &white, 4);
    impl_->slots[impl_->white->slot] = nullptr;
    impl_->white->slot = 0; impl_->slots[0] = impl_->white;
    const auto [sceneWidthPx, sceneHeightPx] = impl_->context.resolution.ScenePixels(w,h);
    impl_->scene = impl_->Allocate(sceneWidthPx, sceneHeightPx, GL_RGBA8, false);
    impl_->BindTarget(); glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
}
GLRenderer::~GLRenderer() = default;
void GLRenderer::PrepareLoadingPipelines()
{
    auto& s = *impl_;
    if (s.initialized) return;
    s.sceneProgram = s.Program(SceneVertexShader(), SceneFragmentShader());
    s.spriteProgram = s.Program(SceneVertexShader(), SpriteFragmentShader());
    s.mixedSpriteProgram=s.Program(SceneVertexShader(),GLPlatform::MixedSpriteSource(),GLPlatform::MixedSprites);
    s.imageProgram = s.Program(QuadVertexShader(), ImageFragmentShader());
    s.fontProgram = s.Program(QuadVertexShader(), FontFragmentShader());
    s.presentProgram = s.Program(QuadVertexShader(), PresentFragmentShader());
    static constexpr std::array names{"targetExtent","image","premultipliedOutput",
        "sourceImage","alphaImage","sourceRect","alphaRect","sourceSlot",
        "operation","rectangle","tint","packedColor","causticU0","causticU1","causticV1","colorOnly",
        "samplingFlags","forceWhite","xRanges","yRanges","xTaps","yTaps",
        "xTapExtent","yTapExtent","glyphSrc","glyphDst"};
    static_assert(names.size()==Impl::uUniformCount);
    const auto cache=[&](unsigned int program,Impl::UniformLocations& locations) {
        for(size_t i=0;i<names.size();++i)
            locations[i]=glGetUniformLocation(program,names[i]);
    };
    s.rectanglePrograms[0] = s.Program(RectangleVertexShader(), SceneFragmentShader());
    s.rectanglePrograms[1] = s.Program(RectangleVertexShader(), SpriteFragmentShader());
    s.rectanglePrograms[2] = s.Program(RectangleVertexShader(), GLPlatform::MixedSpriteSource(), GLPlatform::MixedSprites);
    for (unsigned i = 0; i < s.rectanglePrograms.size(); ++i)
        cache(s.rectanglePrograms[i], s.rectangleUniforms[i]);
    cache(s.sceneProgram,s.sceneUniforms);cache(s.spriteProgram,s.spriteUniforms);
    cache(s.mixedSpriteProgram,s.mixedSpriteUniforms);
    cache(s.imageProgram,s.imageUniforms);
    cache(s.fontProgram,s.fontUniforms);cache(s.presentProgram,s.presentUniforms);
    s.poolProgram = s.Program(PoolVertexShader(), SceneFragmentShader());
    static constexpr std::array poolNames{"targetExtent","image","premultipliedOutput",
        "poolSize","poolTranslation","waveTime","poolLayer","poolNight","poolSlot","poolSampler"};
    for (size_t i=0;i<poolNames.size();++i)
        s.poolUniforms[i]=glGetUniformLocation(s.poolProgram,poolNames[i]);
    glGenVertexArrays(1,&s.poolVao); glBindVertexArray(s.poolVao);
    glGenBuffers(1,&s.poolVertices); glBindBuffer(GL_ARRAY_BUFFER,s.poolVertices);
    glBufferData(GL_ARRAY_BUFFER,sizeof(GpuPoolVertices),GpuPoolVertices.data(),GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,sizeof(GpuPoolVertex),nullptr);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,sizeof(GpuPoolVertex),
        reinterpret_cast<const void*>(offsetof(GpuPoolVertex,phaseX)));
    glGenBuffers(1,&s.poolIndices); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,s.poolIndices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,sizeof(GpuPoolIndices),GpuPoolIndices.data(),GL_STATIC_DRAW);
    glBindVertexArray(s.vao);
    s.initialized = true;
}
GLTexture* GLRenderer::CreateTexture(int w, int h, const void* pixels, int pitch, bool opaque)
{
    auto* texture = impl_->Allocate(w, h, GL_RGBA8, true);
    try { impl_->Upload(texture, pixels, pitch, GL_BGRA); }
    catch (...) { DestroyTexture(texture); throw; }
    texture->flags = opaque ? GpuVertex::kOpaqueInput : 0;
    return texture;
}
GLTexture* GLRenderer::CreateRawTexture(int w, int h, const void* pixels, int pitch)
{
    auto* texture = impl_->Allocate(w, h, GL_RGBA8, false);
    try { impl_->Upload(texture, pixels, pitch, GL_BGRA); }
    catch (...) { DestroyTexture(texture); throw; }
    return texture;
}
void GLRenderer::ReserveStaticTextureSlots(unsigned int count)
{
    auto& s = *impl_;
    if (count >= 4095) throw std::invalid_argument("OpenGL static slots exceed logical table");
    const unsigned int base = 4096 - count - 1;
    if (s.staticBase != 4096 && s.staticBase != base)
        throw std::logic_error("OpenGL static table already reserved");
    for (unsigned int i = base; i < s.slots.size(); ++i)
        if (s.slots[i]) throw std::logic_error("OpenGL static/dynamic slot overlap");
    s.staticBase = base;
}
void GLRenderer::BindStaticTexture(GLTexture* texture, unsigned int slot)
{
    auto& s = *impl_;
    if (!texture || !s.textures.contains(texture) || !slot ||
        static_cast<unsigned long long>(s.staticBase) + slot >= 4096)
        throw std::invalid_argument("Invalid OpenGL static symbol");
    if (texture->staticSlot != ~0U && texture->staticSlot != s.staticBase + slot)
        throw std::invalid_argument("OpenGL texture already has a different static symbol");
    if (texture->slot != ~0U && s.slots[texture->slot] == texture)
        s.slots[texture->slot] = nullptr;
    texture->slot = texture->staticSlot = s.staticBase + slot;
    s.slots[texture->slot] = texture;
}
GLTexture* GLRenderer::CreateTextureStatic(int w, int h, const void* pixels,
    int pitch, bool opaque, unsigned int slot)
{
    auto* texture = impl_->Allocate(w, h, GL_RGBA8, false);
    texture->flags = opaque ? GpuVertex::kOpaqueInput : 0;
    try { impl_->Upload(texture, pixels, pitch, GL_BGRA); BindStaticTexture(texture, slot); }
    catch (...) { DestroyTexture(texture); throw; }
    return texture;
}
GLTexture* GLRenderer::ReplaceTexture(GLTexture* old, int w, int h,
    const void* pixels, int pitch, bool opaque)
{
    if (!old) return CreateTexture(w,h,pixels,pitch,opaque);
    if (!impl_->textures.contains(old) || old == impl_->white || old->render || old->caustic)
        throw std::invalid_argument("Cannot host-replace this OpenGL image");
    // Recorded batches keep the old native name until Flush completes.
    auto* next = impl_->Allocate(w, h, GL_RGBA8, false);
    next->flags = opaque ? GpuVertex::kOpaqueInput : 0;
    try {
        impl_->Upload(next, pixels, pitch, GL_BGRA);
        if (old->staticSlot != ~0U)
            BindStaticTexture(next,old->staticSlot-impl_->staticBase);
        else {
            next->slot=old->slot;
            impl_->slots[next->slot]=next;
        }
    }
    catch (...) { DestroyTexture(next); throw; }
    DestroyTexture(old);
    return next;
}
GLTexture* GLRenderer::CreateRenderImage(int w, int h, int pixelScale)
{
    if((pixelScale!=1 && pixelScale!=2 && pixelScale!=4) || w<=0 || h<=0 ||
        unsigned(w)>MaxImageDimension2D()/pixelScale || unsigned(h)>MaxImageDimension2D()/pixelScale)
        throw std::invalid_argument("Invalid render image pixel scale or dimensions");

    auto& s = *impl_; s.Flush();
    auto* image = s.Allocate(w*pixelScale, h*pixelScale, GL_RGBA16F, true);
    image->render = true; image->flags = 0x80000000U;
    auto* previous = s.selected; s.selected = image;
    try {
        s.BindTarget(); glDisable(GL_SCISSOR_TEST);
        glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
        s.Check("Clear RGBA16F OpenGL render image");
    } catch (...) { s.selected = previous; DestroyTexture(image); throw; }
    s.selected = previous;
    image->drawingWidth=w; image->drawingHeight=h; image->pixelScale=pixelScale;
    return image;
}
void GLRenderer::DestroyTexture(GLTexture* image)
{
    if (!image) return;
    auto& s = *impl_;
    if (!s.textures.contains(image) || image == s.white)
        throw std::invalid_argument("Cannot destroy the OpenGL white image or a foreign handle");
    if (image == s.selected) throw std::logic_error("Deselect OpenGL render image before destruction");
    if (!s.batches.empty()) s.retired.push_back(image);
    if (image == s.causticTarget) s.causticTarget = nullptr;
    if (image == s.causticSource) s.causticSource = nullptr;
    if (image->slot != ~0U && s.slots[image->slot] == image) s.slots[image->slot] = nullptr;
    s.textures.erase(image);
    if (s.batches.empty()) delete image;
}
unsigned int GLRenderer::SlotOf(const GLTexture* texture)
{
    if (!texture || texture->slot == ~0U)
        throw std::logic_error("OpenGL raw scratch image is not a drawable logical texture");
    return texture->slot | texture->flags;
}
void GLRenderer::SetRenderImage(GLTexture* image)
{
    auto& s = *impl_;
    if (image && (!s.textures.contains(image) || !image->render))
        throw std::invalid_argument("OpenGL target is not a live generated float image");
    if(image==s.selected)return;
    s.Flush(); s.selected = image;
    if (s.open && !s.mainFrame && !image) { glFinish(); s.open = false; }
}
bool GLRenderer::BeginScene()
{
    auto& s = *impl_;
    if (s.open) throw std::logic_error("OpenGL scene already open");
    if (!s.selected && !s.context.BeginPresent()) return false;
    if (!s.selected) {
        auto& frame = s.frames[s.frameIndex];
        if (frame.fence) {
            const auto status = glClientWaitSync(frame.fence, 0, 0);
            if (status == GL_TIMEOUT_EXPIRED) return false;
            if (status != GL_ALREADY_SIGNALED && status != GL_CONDITION_SATISFIED)
                throw std::runtime_error("OpenGL frame fence query failed");
            glDeleteSync(frame.fence); frame.fence = nullptr;
        }
        s.vao = frame.vao; s.stream = frame.stream;
    }
    // GL command ordering protects shared textures. VBO data stores are
    // replaced by BufferData at each flush; image-only jobs need no CPU wait
    // for an earlier main frame and never overwrite its submitted storage.
    s.open = true; s.mainFrame = !s.selected;
    if (s.causticsQueued && s.causticTarget && s.causticSource) {
        s.ImagePass(s.causticTarget, s.causticSource, nullptr, 3);
        s.causticsQueued = false;
    }
    s.BindTarget();
    return true;
}
bool GLRenderer::BeginRectangleRun(RectangleRun& run, GLTexture* texture, std::uint32_t sampling,
    GpuBlend blend, const GpuClip* clip, bool additive)
{
    if (run.next) throw std::logic_error("Rectangle range already active");
    run.material = sampling;
    impl_->Submit<true>({}, texture, blend, clip, nullptr, &run, additive);
    return run.next != nullptr;
}

void GLRenderer::EndRectangleRun(RectangleRun& run)
{
    auto& s = *impl_;
    auto& batch = run.batch;
    const auto* first = reinterpret_cast<const RectangleRecord*>(s.vertices.get() + batch.first);
    batch.count = static_cast<unsigned>(run.next - first);
    run.next = nullptr;
    if (batch.count == 0) return;
    s.QueueBatch(batch);
    s.vertexBytes += static_cast<unsigned>(batch.count * sizeof(RectangleRecord));
}

void GLRenderer::SubmitRectangle(const GpuRectangle& rectangle, GLTexture* texture,
    GpuBlend blend, const GpuClip* clip)
{
    RectangleRun run;
    if (!BeginRectangleRun(run, texture, rectangle.texture, blend, clip, false))
        return;
    WriteRectangle(run, rectangle);
    EndRectangleRun(run);
}

void GLRenderer::SubmitQuads(std::span<const GpuVertex> vertices,
    GLTexture* texture, bool, bool, GpuBlend blend, const GpuClip* clip)
{
    impl_->Submit(vertices,texture,blend,clip);
}
void GLRenderer::SubmitTexturedQuad(const GpuTexturedQuad& quad, GLTexture* texture,
    GpuBlend blend, const GpuClip* clip)
{
    if (SubmitAsRectangle(*this, quad, texture, blend, clip)) return;
    impl_->Submit<true>({},texture,blend,clip,&quad);
}
void GLRenderer::SubmitPool(GLTexture* texture,const GpuPoolParams& params)
{
    auto& s=*impl_;
    if (!s.open || !texture || !s.textures.contains(texture))
        throw std::logic_error("OpenGL pool requires an open scene and live source texture");
    if (params.layer>2 || params.sampler>3 ||
        static_cast<unsigned>(params.blend)>static_cast<unsigned>(GpuBlend::Opaque))
        throw std::invalid_argument("Invalid OpenGL pool layer/sampler/blend");
    if (TrySubmitCausticRectangles(*this, texture, params)) return;
    s.Flush();
    auto* target=s.selected ? s.selected : s.scene;
    const auto clip = params.Scissor(s.selected ? target->drawingWidth : s.width,
        s.selected ? target->drawingHeight : s.height, target->width, target->height);
    if (clip.width <= 0 || clip.height <= 0) return;
    GLTexture feedback;
    if (texture==target) {
        s.Snapshot(*texture,feedback);
    }
    s.BindTarget();
    glBindVertexArray(s.poolVao); glUseProgram(s.poolProgram);
    const auto& u=s.poolUniforms;
    glUniform2f(u[0],float(s.selected?target->drawingWidth:s.width),float(s.selected?target->drawingHeight:s.height));
    glUniform1i(u[1],0); glUniform1i(u[2],target->render);
    glUniform2f(u[3],params.width,params.height);
    glUniform2f(u[4],params.transX,params.transY);
    glUniform4f(u[5],params.time1,params.time2,params.time3,params.time5);
    glUniform1ui(u[6],params.layer); glUniform1ui(u[7],params.night);
    glUniform1ui(u[8],texture->slot|texture->flags|params.samplingFlags);
    glUniform1ui(u[9],params.sampler);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,feedback.image ? feedback.image : texture->image);
    glEnable(GL_SCISSOR_TEST);
    glScissor(clip.x, clip.y, clip.width, clip.height);
    if (params.blend==GpuBlend::Opaque) glDisable(GL_BLEND);
    else {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(target->render ? GL_ONE : GL_SRC_ALPHA,
            params.blend==GpuBlend::Additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    }
    glDrawElements(GL_TRIANGLES,450,GL_UNSIGNED_SHORT,nullptr);
    // Every regular flush/image pass rebinds its own VAO, program and target.
    s.Check("Draw OpenGL pool");
}
void GLRenderer::Impl::Quad()
{
    glBindVertexArray(vao); glDisable(GL_BLEND); glDisable(GL_SCISSOR_TEST);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}
bool GLRenderer::Impl::Present()
{
    if (!context.BeginPresent()) return false;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const auto rect = FitSceneToSurface(width, height, context.width, context.height);
    if (static_cast<unsigned int>(rect.width) != context.width ||
        static_cast<unsigned int>(rect.height) != context.height) {
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    glViewport(rect.x, context.height - rect.y - rect.height, rect.width, rect.height);
    glUseProgram(presentProgram); glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene->image);
    if (scene->sampler != 1)
        SetBoundTextureSampling(*scene, 1);
    glUniform1i(presentUniforms[uImage], 0);
    Quad(); Check("Present retained OpenGL scene"); context.Present();
    return true;
}
void GLRenderer::EndSceneAndPresent()
{
    auto& s = *impl_;
    if (!s.open) throw std::logic_error("No OpenGL scene to end");
    s.Flush();
    if (s.mainFrame) {
        s.Present();
        s.sceneInitialized = true;
        if (s.frameSync) {
            auto& frame = s.frames[s.frameIndex];
            frame.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            if (!frame.fence) throw std::runtime_error("OpenGL frame fence allocation failed");
            // The fence follows presentation commands too. Submit it now,
            // rather than making the next frame's zero-timeout query flush.
            glFlush();
        }
        s.frameIndex = (s.frameIndex + 1) % Impl::FrameCount;
    }
    else {
        // The common image-only batch contract is synchronous. Core GL 3.0
        // has no sync objects; main-frame draws never take this wait.
        glFinish();
    }
    s.open = false;
}
bool GLRenderer::PresentRetainedScene()
{
    if (impl_->open || impl_->selected)
        throw std::logic_error("Retained OpenGL presentation requires the main scene and no open batch");
    if (!impl_->sceneInitialized) return false;
    return impl_->Present();
}
bool GLRenderer::ResizePresent()
{
    if (impl_->open) throw std::logic_error("Resize OpenGL presentation between scenes");
    return impl_->context.BeginPresent();
}
void GLRenderer::ResizeScene(int width, int height)
{
    auto& s = *impl_;
    if (s.open || s.selected)
        throw std::logic_error("Resize the main OpenGL canvas between scenes");
    if (s.width == width && s.height == height) return;
    const auto [sceneWidthPx, sceneHeightPx] = s.context.resolution.ScenePixels(width,height);
    auto* next = s.Allocate(sceneWidthPx, sceneHeightPx, GL_RGBA8, false);
    auto* previous = s.scene;
    s.scene = next;
    s.width = width;
    s.height = height;
    s.sceneInitialized = false;
    DestroyTexture(previous);
    s.BindTarget();
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}
void GLRenderer::SetHdrParams(const VulkanHdrParams& params) { params.Validate(); impl_->hdr = params; }
VulkanHdrParams GLRenderer::HdrParams() const { return impl_->hdr; }
void GLRenderer::PrepareScale(bool, std::span<const GLScaleStep> steps, unsigned int, unsigned int)
{
    if (!steps.empty()) throw std::runtime_error(
        "OpenGL 3.0 cannot execute the configured HLSL compute scaling chain; GLSL 1.30 has no compute stage");
}
void GLRenderer::WarmScale(bool) {}
void GLRenderer::SetScaleMode(bool enabled, bool)
{
    if (enabled) throw std::runtime_error("OpenGL 3.0 custom compute scaling is not supported");
}
GLScaleImage GLRenderer::ScaleOutput(bool) const { return {}; }
GLRenderer::ScaleCounts GLRenderer::GetScaleCounts() const { return {}; }
GpuClip GLRenderer::PresentRect(int w, int h) const
{
    return FitSceneToSurface(impl_->width, impl_->height, w, h);
}
unsigned int GLRenderer::MaxImageDimension2D() const { return impl_->maximum; }
GLRenderer::ResourceCounts GLRenderer::GetResourceCounts() const
{
    return {impl_->textures.size(),impl_->retired.size(),0,
        Impl::FrameCount+size_t(bool(impl_->poolVertices)),impl_->batches.size()};
}
}
