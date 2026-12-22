#include "EmbeddedSpirvShaders.h"
#include "gfx/GpuContext.h"
#include "gfx/VfxLayersGpu.h"

#include <SDL3/SDL_error.h>

#include <cstddef>
#include <cstdio>
#include <cstring>

namespace ba {

VfxLayersGpu::~VfxLayersGpu() {
    shutdown();
}

bool VfxLayersGpu::init(SDL_GPUDevice* device,
                        SDL_GPUTextureFormat targetFormat,
                        SDL_GPUSampleCount sampleCount) {
    releaseGpuResources();
    if (!device || targetFormat == SDL_GPU_TEXTUREFORMAT_INVALID) return false;
    m_device = device;
    m_targetFormat = targetFormat;
    m_sampleCount = sampleCount;

    if (!createPipelines(targetFormat, sampleCount)) {
        releaseGpuResources();
        return false;
    }

    const uint32_t maxBytes = static_cast<uint32_t>(kMaxVerts * 2u * sizeof(VfxVertex));

    SDL_GPUBufferCreateInfo vbInfo{};
    vbInfo.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    vbInfo.size = maxBytes;
    m_vb = SDL_CreateGPUBuffer(m_device, &vbInfo);
    if (!m_vb) {
        std::fprintf(stderr, "[VfxLayersGpu] SDL_CreateGPUBuffer failed: %s\n", SDL_GetError());
        releaseGpuResources();
        return false;
    }

    SDL_GPUTransferBufferCreateInfo tbInfo{};
    tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbInfo.size = maxBytes;
    m_transferBuffer = SDL_CreateGPUTransferBuffer(m_device, &tbInfo);
    if (!m_transferBuffer) {
        std::fprintf(stderr, "[VfxLayersGpu] SDL_CreateGPUTransferBuffer failed: %s\n", SDL_GetError());
        releaseGpuResources();
        return false;
    }

    m_bokehVerts.reserve(kMaxVerts);
    m_glitterVerts.reserve(kMaxVerts);
    return true;
}

void VfxLayersGpu::releaseGpuResources() {
    if (m_device) {
        if (m_transferBuffer) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        if (m_vb) SDL_ReleaseGPUBuffer(m_device, m_vb);
        if (m_glitterPipeline) SDL_ReleaseGPUGraphicsPipeline(m_device, m_glitterPipeline);
        if (m_bokehPipeline) SDL_ReleaseGPUGraphicsPipeline(m_device, m_bokehPipeline);
    }
    m_transferBuffer = nullptr;
    m_vb = nullptr;
    m_glitterPipeline = nullptr;
    m_bokehPipeline = nullptr;
    m_targetFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_sampleCount = SDL_GPU_SAMPLECOUNT_1;
    m_device = nullptr;
}

void VfxLayersGpu::shutdown() {
    releaseGpuResources();
    m_bokehVerts.clear();
    m_glitterVerts.clear();
    clearSimulationState();
}

bool VfxLayersGpu::createPipelines(SDL_GPUTextureFormat targetFormat, SDL_GPUSampleCount sampleCount) {
    SDL_GPUShader* vs = createGpuShader(m_device, ba::spirv::kVfxLayersVSMain, ba::dxil::kVfxLayersVSMain,
                                        "VSMain", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, "VfxLayersGpu");
    SDL_GPUShader* psBokeh = createGpuShader(m_device, ba::spirv::kVfxLayersPSBokeh, ba::dxil::kVfxLayersPSBokeh,
                                             "PSBokeh", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0, "VfxLayersGpu");
    SDL_GPUShader* psGlitter = createGpuShader(m_device, ba::spirv::kVfxLayersPSGlitter, ba::dxil::kVfxLayersPSGlitter,
                                               "PSGlitter", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0, "VfxLayersGpu");
    auto releaseShaders = [&]() {
        if (psGlitter) SDL_ReleaseGPUShader(m_device, psGlitter);
        if (psBokeh) SDL_ReleaseGPUShader(m_device, psBokeh);
        if (vs) SDL_ReleaseGPUShader(m_device, vs);
    };

    if (!vs || !psBokeh || !psGlitter) {
        releaseShaders();
        return false;
    }

    const SDL_GPUVertexBufferDescription vbDesc{
        0,
        static_cast<Uint32>(sizeof(VfxVertex)),
        SDL_GPU_VERTEXINPUTRATE_VERTEX,
        0
    };
    const SDL_GPUVertexAttribute attrs[4] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(VfxVertex, x))},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(VfxVertex, u))},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(VfxVertex, r))},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(VfxVertex, softness))},
    };

    // Exact WebGL screen blend: blendFuncSeparate(ONE, ONE_MINUS_SRC_COLOR, ZERO, ONE)
    SDL_GPUColorTargetDescription colorDesc{};
    colorDesc.format = targetFormat;
    colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    colorDesc.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G
                                           | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    colorDesc.blend_state.enable_blend = true;

    auto buildPipe = [&](SDL_GPUShader* fsh) -> SDL_GPUGraphicsPipeline* {
        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader = vs;
        pi.fragment_shader = fsh;
        pi.vertex_input_state.vertex_buffer_descriptions = &vbDesc;
        pi.vertex_input_state.num_vertex_buffers = 1;
        pi.vertex_input_state.vertex_attributes = attrs;
        pi.vertex_input_state.num_vertex_attributes = 4;
        pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.rasterizer_state.enable_depth_clip = true;
        pi.multisample_state.sample_count = sampleCount;
        pi.target_info.color_target_descriptions = &colorDesc;
        pi.target_info.num_color_targets = 1;

        SDL_GPUGraphicsPipeline* pipe = SDL_CreateGPUGraphicsPipeline(m_device, &pi);
        if (!pipe) {
            std::fprintf(stderr, "[VfxLayersGpu] SDL_CreateGPUGraphicsPipeline failed: %s\n", SDL_GetError());
        }
        return pipe;
    };

    m_bokehPipeline = buildPipe(psBokeh);
    m_glitterPipeline = buildPipe(psGlitter);

    releaseShaders();
    return m_bokehPipeline != nullptr && m_glitterPipeline != nullptr;
}

void VfxLayersGpu::draw(SDL_GPUCommandBuffer* cmd,
                        SDL_GPUTexture* target,
                        float vpW,
                        float vpH,
                        float fadeOutAmount,
                        const MaskLagOffset& maskLag,
                        float l2dScale) {
    m_lastBokehQuads = 0;
    m_lastGlitterQuads = 0;
    if (!m_device || !cmd || !target || !m_bokehPipeline || !m_glitterPipeline ||
        !m_vb || !m_transferBuffer || vpW <= 0.0f || vpH <= 0.0f) {
        return;
    }

    buildFrameQuads(vpW, vpH, fadeOutAmount, maskLag, l2dScale, m_bokehVerts, m_glitterVerts);
    if (m_bokehVerts.empty() && m_glitterVerts.empty()) return;

    const uint32_t bokehCount = static_cast<uint32_t>(m_bokehVerts.size());
    const uint32_t glitterCount = static_cast<uint32_t>(m_glitterVerts.size());
    const uint32_t bokehBytes = bokehCount * static_cast<uint32_t>(sizeof(VfxVertex));
    const uint32_t glitterBytes = glitterCount * static_cast<uint32_t>(sizeof(VfxVertex));
    const uint32_t totalBytes = bokehBytes + glitterBytes;

    // Upload all vertices in a copy pass strictly BEFORE opening the render pass
    auto* mapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(m_device, m_transferBuffer, true));
    if (!mapped) return;
    if (bokehBytes > 0) std::memcpy(mapped, m_bokehVerts.data(), bokehBytes);
    if (glitterBytes > 0) std::memcpy(mapped + bokehBytes, m_glitterVerts.data(), glitterBytes);
    SDL_UnmapGPUTransferBuffer(m_device, m_transferBuffer);

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    if (!copyPass) return;
    SDL_GPUTransferBufferLocation src{m_transferBuffer, 0};
    SDL_GPUBufferRegion dst{m_vb, 0, totalBytes};
    SDL_UploadToGPUBuffer(copyPass, &src, &dst, true);
    SDL_EndGPUCopyPass(copyPass);

    SDL_GPUColorTargetInfo ct{};
    ct.texture = target;
    ct.load_op = SDL_GPU_LOADOP_LOAD;
    ct.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (!pass) return;

    const SDL_GPUViewport vp{0.0f, 0.0f, vpW, vpH, 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &vp);

    bool vbBound = false;
    if (bokehCount > 0) {
        SDL_BindGPUGraphicsPipeline(pass, m_bokehPipeline);
        SDL_GPUBufferBinding vbBind{m_vb, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vbBind, 1);
        vbBound = true;
        SDL_DrawGPUPrimitives(pass, bokehCount, 1, 0, 0);
    }
    if (glitterCount > 0) {
        SDL_BindGPUGraphicsPipeline(pass, m_glitterPipeline);
        if (!vbBound) {
            SDL_GPUBufferBinding vbBind{m_vb, 0};
            SDL_BindGPUVertexBuffers(pass, 0, &vbBind, 1);
        }
        SDL_DrawGPUPrimitives(pass, glitterCount, 1, bokehCount, 0);
    }

    SDL_EndGPURenderPass(pass);
}

} // namespace ba
