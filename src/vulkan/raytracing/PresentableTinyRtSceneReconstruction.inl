#if HORDE_RT_COMPILED_GUIDE_MODE
#include "TemporalPresentShader.inc"
#endif

void PresentableTinyRtScene::SetReconstructionProvider(RtReconstruction* provider) noexcept
{
    if (provider != reconstructionProvider_) InvalidateReconstructionHistory();
    reconstructionProvider_ = provider;
}

void PresentableTinyRtScene::InvalidateReconstructionHistory() noexcept
{
    if (!reconstructionOutput_) return;
    auto& out = *reconstructionOutput_;
    out.valid = out.recorded = out.submitted = out.displayPresented = false;
    out.phase = 0;
}

void PresentableTinyRtScene::NotifyReconstructionPresented(bool success) noexcept
{
    if (!reconstructionOutput_) return;
    auto& out = *reconstructionOutput_;
    if (!success || !out.recorded || !out.submitted) {
        InvalidateReconstructionHistory();
        return;
    }
    out.previous = out.pending;
    out.lastTime = out.pendingTime;
    out.tick = out.pendingTick;
    out.valid = out.displayPresented = true;
    out.recorded = out.submitted = false;
    out.writeIndex ^= 1;
    ++out.phase;
    ++out.presentCount;
}

void PresentableTinyRtScene::DestroyReconstructionOutput() noexcept
{
    if (!reconstructionOutput_) return;
    auto& out = *reconstructionOutput_;
    if (out.pipeline) vkDestroyPipeline(device_,out.pipeline,nullptr);
    if (out.layout) vkDestroyPipelineLayout(device_,out.layout,nullptr);
    if (out.pool) vkDestroyDescriptorPool(device_,out.pool,nullptr);
    if (out.setLayout) vkDestroyDescriptorSetLayout(device_,out.setLayout,nullptr);
    for (auto& image : out.history) DestroyOutputImage(image);
    DestroyOutputImage(out.display);
    reconstructionOutput_.reset();
}

bool PresentableTinyRtScene::PrepareReconstructionFrame(const RtSceneFrameInputs& frame,
    VkExtent2D extent,std::string& diagnostic)
{
#if !HORDE_RT_COMPILED_GUIDE_MODE
    (void)frame;
    (void)extent;
    diagnostic = "This build has no reconstruction guides.";
    return false;
#else
    using horde::graphics::temporal::MakeHordeCamera;
    using horde::graphics::temporal::Dot;
    if (reconstructionOutput_ && (reconstructionOutput_->output.width != extent.width ||
        reconstructionOutput_->output.height != extent.height)) DestroyReconstructionOutput();
    if (!reconstructionOutput_) {
        if (!extent.width || !extent.height) { diagnostic="Reconstruction output extent is empty."; return false; }
        reconstructionOutput_ = std::make_unique<ReconstructionOutput>();
        auto& out = *reconstructionOutput_;
        auto fail = [&](const char* reason) {
            diagnostic=reason; DestroyReconstructionOutput(); return false;
        };
        for (auto& image : out.history) {
            if (!CreateStorageFormatImage(extent,VK_FORMAT_R16G16B16A16_SFLOAT,image,diagnostic,VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)) {
                DestroyReconstructionOutput(); return false;
            }
        }
        if (!CreateOutputImage(extent,out.display,diagnostic)) { DestroyReconstructionOutput(); return false; }
        std::array<VkDescriptorSetLayoutBinding,6> bindings{};
        for (uint32_t i=0;i<bindings.size();++i)
            bindings[i]={i,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo si{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        si.bindingCount=static_cast<uint32_t>(bindings.size()); si.pBindings=bindings.data();
        if(vkCreateDescriptorSetLayout(device_,&si,nullptr,&out.setLayout)!=VK_SUCCESS) return fail("Temporal image layout unavailable.");
        VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,si.bindingCount};
        VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pi.poolSizeCount=1; pi.pPoolSizes=&size; pi.maxSets=1;
        if(vkCreateDescriptorPool(device_,&pi,nullptr,&out.pool)!=VK_SUCCESS) return fail("Temporal descriptor pool allocation failed.");
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool=out.pool; ai.descriptorSetCount=1; ai.pSetLayouts=&out.setLayout;
        if(vkAllocateDescriptorSets(device_,&ai,&out.set)!=VK_SUCCESS) return fail("Temporal descriptors unavailable.");
        VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,16};
        VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        li.setLayoutCount=1; li.pSetLayouts=&out.setLayout; li.pushConstantRangeCount=1; li.pPushConstantRanges=&range;
        if(vkCreatePipelineLayout(device_,&li,nullptr,&out.layout)!=VK_SUCCESS) return fail("Temporal pipeline layout creation failed.");
        VkShaderModuleCreateInfo mi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        mi.codeSize=sizeof(kRtTemporalPresentShader); mi.pCode=kRtTemporalPresentShader;
        VkShaderModule shader{};
        if(vkCreateShaderModule(device_,&mi,nullptr,&shader)!=VK_SUCCESS) return fail("Temporal compute module creation failed.");
        VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        ci.layout=out.layout;
        ci.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,nullptr,0,VK_SHADER_STAGE_COMPUTE_BIT,shader,"main",nullptr};
        const VkResult built=vkCreateComputePipelines(device_,VK_NULL_HANDLE,1,&ci,nullptr,&out.pipeline);
        vkDestroyShaderModule(device_,shader,nullptr);
        if(built!=VK_SUCCESS) return fail("Temporal presentation pipeline creation failed.");
        out.output=extent;
    }
    auto& out=*reconstructionOutput_;
    // Record can be abandoned before queue submission or presentation.
    if(out.recorded || out.submitted) InvalidateReconstructionHistory();
    const auto torso=horde::gameplay::traversal::RescueTorsoOffset(frame.rescue);
    const float eye=horde::gameplay::simulation::PlayerEyeWorldY(frame.playerSupportWorldY)+
        (sceneProfile_==RtSceneProfile::Showcase ? torso.y-frame.playerCrouchDropMetres : 0.f);
    out.pending=MakeHordeCamera(frame.cameraX+torso.x,frame.cameraZ+torso.z,frame.cameraYaw,
        frame.cameraPitch,frame.walkTime,frame.walkAmount,dispatchExtent_.width,dispatchExtent_.height,eye-0.70f,frame.presentationTransform);
    out.pendingTime=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    out.pendingTick=frame.tickIndex;
    const auto travel=out.pending.origin-out.previous.origin;
    out.reset=!out.valid || out.input.width!=dispatchExtent_.width || out.input.height!=dispatchExtent_.height ||
        out.pending.presentationTransform!=out.previous.presentationTransform || frame.tickIndex<out.tick ||
        out.pendingTime-out.lastTime>0.5 || Dot(travel,travel)>4.f || Dot(out.pending.forward,out.previous.forward)<0.7f;
    if(out.reset) out.phase=0;
    // Halton bases 2 and 3. A reset starts exactly on the centred sample.
    constexpr std::array<std::array<float,2>,8> sequence{{
        {0.f,0.f},{-.25f,1.f/6.f},{.25f,-7.f/18.f},{-.375f,-1.f/18.f},
        {.125f,5.f/18.f},{-.125f,-5.f/18.f},{.375f,1.f/18.f},{-.4375f,7.f/18.f}}};
    out.jitter=sequence[out.phase%sequence.size()];
    if (reconstructionProvider_ && !reconstructionProvider_->ChooseJitter(out.phase,out.jitter,diagnostic))
        return false;
    out.input=dispatchExtent_;
    auto toGuide=[](const horde::graphics::temporal::Camera& c) {
        return RtReconstructionCamera{{c.origin.x,c.origin.y,c.origin.z},{c.forward.x,c.forward.y,c.forward.z},
            {c.right.x,c.right.y,c.right.z},{c.up.x,c.up.y,c.up.z}};
    };
    return UploadReconstructionGuideFrame(toGuide(out.pending),toGuide(out.reset?out.pending:out.previous),
        out.jitter,!out.reset,diagnostic);
#endif
}

bool PresentableTinyRtScene::RecordReconstruction(VkCommandBuffer cb,float exposure,std::string& diagnostic)
{
    auto& out=*reconstructionOutput_;
    const bool vendor=reconstructionProvider_!=nullptr;
    auto& target=out.history[out.writeIndex];
    auto& prior=out.history[out.writeIndex^1u];
    const auto stage=executionPolicy_.shaderPipelineStage;
    const auto compute=VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    const auto general=VK_IMAGE_LAYOUT_GENERAL;
    const auto readOnly=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    for(size_t i=0;i<GuideImageCount();++i)
        SetImageBarrier(cb,reconstructionGuideImages_[i].image,general,vendor?readOnly:general,stage,compute,
            VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
    for(const auto& image:out.history)
        SetImageBarrier(cb,image.image,general,general,compute,compute,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT,
            VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
    SetImageBarrier(cb,out.display.image,general,general,VK_PIPELINE_STAGE_TRANSFER_BIT,compute,
        VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_SHADER_WRITE_BIT);
    if(vendor) {
        if(GuideImageCount()!=kRtReconstructionGuideCapacity) {diagnostic="SDK reconstruction needs the full guide set.";return false;}
        auto guide=[&](RtReconstructionGuide role) {
            size_t i=static_cast<size_t>(role); const auto& g=reconstructionGuideImages_[i];
            return RtReconstructionImage{g.image,g.view,kReconstructionGuideFormats[i],dispatchExtent_};
        };
        using G=RtReconstructionGuide;
        RtReconstructionFrame f{};
        f.color=guide(G::Hdr); f.depth=guide(G::ProjectedDepth); f.motion=guide(G::DlssMotion);
        f.normalRoughness=guide(G::NormalRoughness); f.diffuseAlbedo=guide(G::DiffuseAlbedo);
        f.specularAlbedo=guide(G::SpecularAlbedo); f.specularHitDistance=guide(G::SpecularHitDistance);
        f.output={target.image,target.view,VK_FORMAT_R16G16B16A16_SFLOAT,out.output};
        const auto& c=out.pending;
        using horde::graphics::temporal::Dot;
        const auto R=c.right,U=c.up,F=c.forward,C=c.origin;
        f.worldToView={R.x,U.x,F.x,0,R.y,U.y,F.y,0,R.z,U.z,F.z,0,-Dot(R,C),-Dot(U,C),-Dot(F,C),1};
        const float aspect=horde::graphics::RtViewAspectFromImageExtent(c.width,c.height,c.presentationTransform);
        constexpr float z=kRtReconstructionFar/(kRtReconstructionFar-kRtReconstructionNear);
        f.viewToClip={1.22f/aspect,0,0,0, 0,-1.22f/0.74f,0,0, 0,0,z,1, 0,0,-kRtReconstructionNear*z,0};
        f.jitterX=out.jitter[0];f.jitterY=out.jitter[1];f.reset=out.reset;
        f.frameTimeMilliseconds=out.reset?16.67f:float((out.pendingTime-out.lastTime)*1000.0);
        if(!reconstructionProvider_->Evaluate(cb,f,diagnostic))return false;
        SetImageBarrier(cb,target.image,general,general,compute|VK_PIPELINE_STAGE_TRANSFER_BIT,compute,
            VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT);
        for(size_t i=0;i<GuideImageCount();++i)
            SetImageBarrier(cb,reconstructionGuideImages_[i].image,readOnly,general,compute,stage|compute,
                VK_ACCESS_SHADER_READ_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
    }
    const auto view = [&](RtReconstructionGuide guide) {
        return reconstructionGuideImages_[static_cast<std::size_t>(guide)].view;
    };
    using G = RtReconstructionGuide;
    const std::array<VkImageView,6> views{view(G::Hdr),view(G::LinearDepth),view(G::TemporalMotion),
        vendor?target.view:prior.view,target.view,out.display.view};
    std::array<VkDescriptorImageInfo,6> infos{};
    std::array<VkWriteDescriptorSet,6> writes{};
    for(uint32_t i=0;i<writes.size();++i) {
        infos[i]={VK_NULL_HANDLE,views[i],general};
        writes[i]={VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,out.set,i,0,1,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,&infos[i],nullptr,nullptr};
    }
    vkUpdateDescriptorSets(device_,static_cast<uint32_t>(writes.size()),writes.data(),0,nullptr);
    struct Controls {std::array<float,2> jitter;float exposure;uint32_t flags;};
    const Controls pc{out.jitter,exposure,(out.reset?1u:0u)|(vendor?2u:0u)|(presentationUsesBgra_?4u:0u)};
    vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,out.pipeline);
    vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,out.layout,0,1,&out.set,0,nullptr);
    vkCmdPushConstants(cb,out.layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(pc),&pc);
    vkCmdDispatch(cb,(out.output.width+7u)/8u,(out.output.height+7u)/8u,1);
    out.recorded=true;
    return true;
}
