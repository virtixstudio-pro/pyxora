// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Rendu 3D Vulkan hors ecran (chargement dynamique de libvulkan) :
// PBR Cook-Torrance, ombres PCF, bloom, FXAA, particules et HUD.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "gpx/render3d.hpp"
#include "gpx/vk_api.hpp"
#include "gpx/vk_shaders.hpp"

namespace gpx3d {

using namespace gpxvk;

class VulkanRenderer {
 public:
  VulkanRenderer() = default;
  ~VulkanRenderer() { shutdown(); }
  VulkanRenderer(const VulkanRenderer&) = delete;
  VulkanRenderer& operator=(const VulkanRenderer&) = delete;

  // Initialise l'instance, le peripherique et les pipelines (une seule fois).
  bool init() {
    if (ready_) return true;
    if (failed_) return false;
    failed_ = true;
    if (!vk_.load()) {
      log_ = "libvulkan introuvable";
      return false;
    }
    VkApplicationInfo app;
    app.pApplicationName = "GPX Game";
    app.applicationVersion = 1;
    app.pEngineName = "GPX3D";
    app.engineVersion = 1;
    app.apiVersion = (1u << 22);
    VkInstanceCreateInfo ici;
    ici.pApplicationInfo = &app;
    if (vk_.vkCreateInstance(&ici, nullptr, &inst_) != VK_SUCCESS || !inst_) return false;
    uint32_t count = 0;
    if (vk_.vkEnumeratePhysicalDevices(inst_, &count, nullptr) != VK_SUCCESS || count == 0)
      return fail();
    std::vector<VkPhysicalDevice> devs(count);
    if (vk_.vkEnumeratePhysicalDevices(inst_, &count, devs.data()) != VK_SUCCESS || count == 0)
      return fail();
    for (VkPhysicalDevice pd : devs) {
      uint32_t qn = 0;
      vk_.vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, nullptr);
      if (!qn) continue;
      std::vector<VkQueueFamilyProperties> qf(qn);
      vk_.vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, qf.data());
      int pick = -1;
      for (uint32_t i = 0; i < qn; ++i)
        if (qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) { pick = int(i); break; }
      if (pick < 0) continue;
      phys_ = pd;
      queueFamily_ = uint32_t(pick);
      break;
    }
    if (!phys_) return fail();
    float prio = 1.f;
    VkDeviceQueueCreateInfo qci;
    qci.queueFamilyIndex = queueFamily_;
    qci.queueCount = 1;
    qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    if (vk_.vkCreateDevice(phys_, &dci, nullptr, &dev_) != VK_SUCCESS || !dev_) return fail();
    vk_.vkGetDeviceQueue(dev_, queueFamily_, 0, &queue_);
    vk_.vkGetPhysicalDeviceMemoryProperties(phys_, &memProps_);
    if (vk_.vkGetPhysicalDeviceProperties) {
      std::vector<uint8_t> buf(4096, 0);
      vk_.vkGetPhysicalDeviceProperties(phys_, buf.data());
      const char* n = reinterpret_cast<const char*>(buf.data() + 20);
      if (n[0]) deviceName_ = std::string("Vulkan GPU ") + n;
    }
    if (deviceName_.empty()) deviceName_ = "VULKAN GPU";
    // Format de profondeur : attachement + echantillonnage si possible.
    auto feat = [&](VkFormat f) {
      VkFormatProperties fp;
      vk_.vkGetPhysicalDeviceFormatProperties(phys_, f, &fp);
      return fp.optimalTilingFeatures;
    };
    const VkFlags kAttach = 0x200u, kSample = 0x1u;
    VkFlags f32 = feat(VK_FORMAT_D32_SFLOAT);
    VkFlags f16 = feat(VK_FORMAT_D16_UNORM);
    if ((f32 & (kAttach | kSample)) == (kAttach | kSample)) {
      depthFormat_ = VK_FORMAT_D32_SFLOAT;
      canSampleDepth_ = true;
    } else if ((f16 & (kAttach | kSample)) == (kAttach | kSample)) {
      depthFormat_ = VK_FORMAT_D16_UNORM;
      canSampleDepth_ = true;
    } else if (f32 & kAttach) {
      depthFormat_ = VK_FORMAT_D32_SFLOAT;
    } else {
      depthFormat_ = VK_FORMAT_D16_UNORM;
    }
    if (!createCommands()) return fail();
    if (!createSamplers()) return fail();
    if (!createLayouts()) return fail();
    if (!createRenderPasses()) return fail();
    if (!createPipelines()) return fail();
    if (!createDefaults()) return fail();
    ready_ = true;
    failed_ = false;
    return true;
  }

  bool available() {
    if (ready_) return true;
    if (failed_) return false;
    return init();
  }
  bool failed() const { return failed_; }
  const std::string& deviceName() const { return deviceName_; }
  const std::string& log() const { return log_; }
  const char* backendLabel() const { return "VULKAN GPU"; }
  bool shadowsEnabled() const { return shadowsActive_; }
  int internalW() const { return rw_; }
  int internalH() const { return rh_; }

  // Enregistre la scene 3D et le post-traitement (sans composer le HUD).
  bool render(const std::vector<DrawItem>& items, const Camera& cam,
              const DirectionalLight& light, Renderer& ren,
              const ParticleSystem& particles, int quality, int rw, int rh,
              uint32_t skyTop, uint32_t skyBottom) {
    if (!init()) return false;
    if (frameOpen_) cancelFrame();
    rw = std::clamp(rw, 16, 4096);
    rh = std::clamp(rh, 16, 4096);
    if (!ensureTargets(rw, rh, quality == 0 ? 512 : 1024)) return false;
    if (!beginFrame()) return false;
    ++frame_;
    if (frame_ == 0) frame_ = 1;
    ren.drawCalls = 0;
    ren.trianglesDrawn = 0;
    ren.trianglesCulled = 0;

    lightDir_ = normalize(light.direction);
    orderScratch_.clear();
    if (orderScratch_.capacity() < items.size()) orderScratch_.reserve(items.size());
    for (const DrawItem& it : items)
      if (it.mesh && it.mesh->valid()) orderScratch_.push_back(&it);
    std::stable_sort(orderScratch_.begin(), orderScratch_.end(),
                     [](const DrawItem* a, const DrawItem* b) { return a->layer < b->layer; });
    Frustum frustum = Frustum::fromViewProj(cam.viewProj);

    // Prepare les textures (commandes de transfert hors render pass).
    for (const DrawItem* it : orderScratch_) {
      const Material& mat = it->material;
      if (mat.texture) prepareTexture(*mat.texture, mat.filtered);
      if (mat.normalMap) prepareTexture(*mat.normalMap, mat.filtered);
      if (mat.roughnessMap) prepareTexture(*mat.roughnessMap, mat.filtered);
    }

    // Passe d'ombres : carte de profondeur orthographique autour de la scene.
    shadowsActive_ = false;
    lightViewProj_ = Mat4::identity();
    bool wantShadows = light.shadows && canSampleDepth_ && shadowDepth_.image;
    Aabb sceneBox;
    if (wantShadows) {
      for (const DrawItem* it : orderScratch_) {
        if (!it->castShadow) continue;
        const Vec3& lo = it->mesh->bounds.lo;
        const Vec3& hi = it->mesh->bounds.hi;
        for (int i = 0; i < 8; ++i)
          sceneBox.add(transformPoint(it->model, {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y,
                                                  i & 4 ? hi.z : lo.z}));
      }
      if (sceneBox.valid) {
        Vec3 center = sceneBox.center();
        float radius = std::max(1.f, length(sceneBox.hi - sceneBox.lo) * 0.6f);
        Vec3 up = std::fabs(lightDir_.y) > 0.95f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        Mat4 lv = Mat4::lookAt(center - lightDir_ * (radius * 2.f), center, up);
        Mat4 lp = Mat4::ortho(-radius, radius, -radius, radius, 0.05f, radius * 4.f + 10.f);
        lightViewProj_ = lp * lv;
        // La carte d'ombres doit etre en lecture seule avant la passe.
        if (shadowDepth_.layout == VK_IMAGE_LAYOUT_UNDEFINED) {
          transition(shadowDepth_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                     VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                     VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
        }
        transition(shadowDepth_, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT,
                   VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                   VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
        VkClearValue clears[1];
        clears[0].depthStencil.depth = 1.f;
        clears[0].depthStencil.stencil = 0;
        VkRenderPassBeginInfo rp = renderPassInfo(shadowRp_, shadowFb_, shadowSize_, shadowSize_,
                                                  clears, 1);
        vk_.vkCmdBeginRenderPass(cmd_, &rp, 0);
        setViewport(0, 0, shadowSize_, shadowSize_);
        vk_.vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeDepth_);
        VkDescriptorSet frameSet = allocFrameSet(cam, light, ren, false, 0.f);
        vk_.vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutUbo_, 0, 1,
                                    &frameSet, 0, nullptr);
        for (const DrawItem* it : orderScratch_) {
          if (!it->castShadow) continue;
          MeshRes* m = useMesh(*it->mesh, it->dynamic);
          if (!m) continue;
          float model[16];
          std::memcpy(model, it->model.m, sizeof model);
          vk_.vkCmdPushConstants(cmd_, layoutUbo_, VK_SHADER_STAGE_VERTEX_BIT, 0, 64, model);
          vk_.vkCmdBindVertexBuffers(cmd_, 0, 1, &m->vbo.buf, &zeroOffset_);
          vk_.vkCmdDraw(cmd_, uint32_t(m->vcount), 1, 0, 0);
          ++ren.drawCalls;
          ren.trianglesDrawn += int(it->mesh->triangleCount());
        }
        vk_.vkCmdEndRenderPass(cmd_);
        shadowDepth_.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        shadowsActive_ = true;
      }
    }
    if (!shadowsActive_ && shadowDepth_.layout == VK_IMAGE_LAYOUT_UNDEFINED) {
      transition(shadowDepth_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                 VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                 VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    }

    // Cible principale : couleur + profondeur, resolution interne.
    if (sceneDepth_.layout != VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
      transition(sceneDepth_, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                 VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0,
                 VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                     VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                 VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_DEPTH_BIT);
    }
    transition(sceneColor_, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT,
               VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
               VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    VkClearValue sceneClears[2];
    sceneClears[0].color.float32[0] = 0.f;
    sceneClears[0].color.float32[1] = 0.f;
    sceneClears[0].color.float32[2] = 0.f;
    sceneClears[0].color.float32[3] = 1.f;
    sceneClears[1].depthStencil.depth = 1.f;
    sceneClears[1].depthStencil.stencil = 0;
    VkRenderPassBeginInfo rp = renderPassInfo(sceneRp_, sceneFb_, rw, rh, sceneClears, 2);
    vk_.vkCmdBeginRenderPass(cmd_, &rp, 0);
    setViewport(0, 0, rw, rh);
    VkDescriptorSet frameSet = allocFrameSet(cam, light, ren, shadowsActive_,
                                             1.f / float(shadowSize_));

    // Ciel degrade en sRGB direct (meme rendu que le chemin logiciel).
    {
      vk_.vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeSky_);
      vk_.vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutUbo_, 0, 1,
                                  &frameSet, 0, nullptr);
      float sky[8] = {float((skyTop >> 16) & 255) / 255.f, float((skyTop >> 8) & 255) / 255.f,
                      float(skyTop & 255) / 255.f, 1.f,
                      float((skyBottom >> 16) & 255) / 255.f,
                      float((skyBottom >> 8) & 255) / 255.f,
                      float(skyBottom & 255) / 255.f, 1.f};
      vk_.vkCmdPushConstants(cmd_, layoutUbo_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32, sky);
      vk_.vkCmdDraw(cmd_, 3, 1, 0, 0);
    }

    // Geometrie opaque : PBR, cartes, ombres, lumieres ponctuelles, brouillard.
    vk_.vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeScene_);
    vk_.vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutMaterial_, 0, 1,
                                &frameSet, 0, nullptr);
    for (const DrawItem* it : orderScratch_) {
      Aabb wb;
      const Vec3& lo = it->mesh->bounds.lo;
      const Vec3& hi = it->mesh->bounds.hi;
      for (int i = 0; i < 8; ++i)
        wb.add(transformPoint(it->model, {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y,
                                          i & 4 ? hi.z : lo.z}));
      if (!frustum.intersects(wb)) {
        ++ren.trianglesCulled;
        continue;
      }
      MeshRes* m = useMesh(*it->mesh, it->dynamic);
      if (!m) continue;
      const Material& mat = it->material;
      VkDescriptorSet matSet = allocMaterialSet(mat);
      if (!matSet) continue;
      vk_.vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutMaterial_, 1, 1,
                                  &matSet, 0, nullptr);
      DrawPush pc;
      std::memcpy(pc.model, it->model.m, sizeof pc.model);
      uint32_t c = mat.color;
      float cr = float((c >> 16) & 255) / 255.f;
      float cg = float((c >> 8) & 255) / 255.f;
      float cb = float(c & 255) / 255.f;
      if (!mat.unlit) {
        cr = kSrgbDecode[size_t((c >> 16) & 255)];
        cg = kSrgbDecode[size_t((c >> 8) & 255)];
        cb = kSrgbDecode[size_t(c & 255)];
      }
      bool hasTex = mat.texture && mat.texture->valid();
      bool hasNormal = mat.normalMap && mat.normalMap->valid();
      bool hasRough = mat.roughnessMap && mat.roughnessMap->valid();
      pc.baseColor[0] = cr;
      pc.baseColor[1] = cg;
      pc.baseColor[2] = cb;
      pc.baseColor[3] = 1.f;
      pc.params[0] = std::clamp(mat.roughness, 0.04f, 1.f);
      pc.params[1] = std::clamp(mat.metallic, 0.f, 1.f);
      pc.params[2] = mat.normalStrength;
      pc.params[3] = std::max(0.f, mat.emissive);
      pc.flags[0] = hasTex ? 1.f : 0.f;
      pc.flags[1] = hasNormal ? 1.f : 0.f;
      pc.flags[2] = hasRough ? 1.f : 0.f;
      pc.flags[3] = mat.unlit ? 1.f : 0.f;
      pc.extra[0] = std::clamp(mat.reflectivity, 0.f, 1.f);
      pc.extra[1] = mat.uvScaleU;
      pc.extra[2] = mat.uvScaleV;
      pc.extra[3] = 0.f;
      vk_.vkCmdPushConstants(cmd_, layoutMaterial_, VK_SHADER_STAGE_VERTEX_BIT |
                             VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
      vk_.vkCmdBindVertexBuffers(cmd_, 0, 1, &m->vbo.buf, &zeroOffset_);
      vk_.vkCmdBindIndexBuffer(cmd_, m->ibo.buf, 0, VK_INDEX_TYPE_UINT16);
      vk_.vkCmdDrawIndexed(cmd_, uint32_t(m->icount), 1, 0, 0, 0);
      ++ren.drawCalls;
      ren.trianglesDrawn += int(it->mesh->triangleCount());
    }

    // Particules : quads billboard additifs, profondeur testee sans ecriture.
    if (!particles.particles.empty()) {
      buildParticles(particles, cam, rh);
      if (!particleScratch_.empty()) {
        size_t bytes = particleScratch_.size() * sizeof(ParticleVertex);
        if (ensureBuffer(particleBuf_, bytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) {
          std::memcpy(particleBuf_.ptr, particleScratch_.data(), bytes);
          flushBuffer(particleBuf_, 0, bytes);
          vk_.vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeParticle_);
          vk_.vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutUbo_, 0, 1,
                                      &frameSet, 0, nullptr);
          vk_.vkCmdBindVertexBuffers(cmd_, 0, 1, &particleBuf_.buf, &zeroOffset_);
          vk_.vkCmdDraw(cmd_, uint32_t(particleScratch_.size()), 1, 0, 0);
          ++ren.drawCalls;
        }
      }
    }
    vk_.vkCmdEndRenderPass(cmd_);
    sceneColor_.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    // Bloom quart de resolution : extraction puis flou separable.
    bloomResult_ = nullptr;
    bool doBloom = ren.bloom && ren.bloomStrength > 0.f && bloom_[0].image && bloom_[1].image;
    if (doBloom) {
      transition(bloom_[0], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT,
                 VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                 VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
      postPass(bloomRp_, bloomFb_[0], bw_, bh_, pipeBright_, sceneColor_.view,
               sceneColor_.view, white_.view, 1.f / float(rw), 1.f / float(rh), 0.f, 0.f,
               false, false);
      bloom_[0].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      transition(bloom_[1], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT,
                 VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                 VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
      postPass(bloomRp_, bloomFb_[1], bw_, bh_, pipeBlur_, bloom_[0].view, bloom_[0].view,
               white_.view, 1.f / float(bw_), 0.f, 0.f, 0.f, false, false);
      bloom_[1].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      transition(bloom_[0], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT,
                 VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                 VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
      postPass(bloomRp_, bloomFb_[0], bw_, bh_, pipeBlur_, bloom_[1].view, bloom_[1].view,
               white_.view, 0.f, 1.f / float(bh_), 0.f, 0.f, false, false);
      bloom_[0].layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      bloomResult_ = &bloom_[0];
    }
    // Etat conserve pour la passe finale (HUD) : HUD non encore dessine.
    pendingBloomOn_ = doBloom && bloomResult_ != nullptr;
    pendingBloomStrength_ = ren.bloomStrength;
    pendingFxaa_ = ren.fxaa;
    pendingContrast_ = ren.contrast;
    pendingSaturation_ = ren.saturation;
    pendingVignette_ = ren.vignette;
    pendingGrain_ = ren.grain;
    pendingSeed_ = float(ren.gradeSeed % 1000u) * 0.137f;
    return true;
  }

  // Compose scene + bloom + HUD dans l'image finale puis relit vers dst.
  // hudPixels est un Canvas 0xAARRGGBB (octets B,G,R,A), eventuellement null.
  bool presentFinal(const uint32_t* hudPixels, int hudW, int hudH, int outW, int outH,
                    uint32_t* dstPixels) {
    if (!frameOpen_ || !dstPixels) return false;
    outW = std::clamp(outW, 16, 4096);
    outH = std::clamp(outH, 16, 4096);
    if (!ensureOutput(outW, outH)) {
      cancelFrame();
      return false;
    }
    bool hudOn = false;
    if (hudPixels && hudW > 0 && hudH > 0) {
      if (!ensureHud(hudW, hudH)) {
        cancelFrame();
        return false;
      }
      uploadImage(hudImage_, hudPixels, hudW, hudH);
      hudOn = true;
    }
    transition(output_, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
               VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT,
               VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
               VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    VkClearValue clear;
    clear.color.float32[0] = 0.f;
    clear.color.float32[1] = 0.f;
    clear.color.float32[2] = 0.f;
    clear.color.float32[3] = 1.f;
    VkRenderPassBeginInfo rp = renderPassInfo(finalRp_, finalFb_, outW, outH, &clear, 1);
    vk_.vkCmdBeginRenderPass(cmd_, &rp, 0);
    setViewport(0, 0, outW, outH);
    vk_.vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeComposite_);
    VkDescriptorSet set = allocPostSet(sceneColor_.view,
                                       pendingBloomOn_ ? bloomResult_->view : sceneColor_.view,
                                       hudOn ? hudImage_.view : white_.view);
    if (!set) {
      vk_.vkCmdEndRenderPass(cmd_);
      cancelFrame();
      return false;
    }
    vk_.vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutPost_, 0, 1, &set,
                                0, nullptr);
    float push[16] = {pendingBloomOn_ ? 1.f : 0.f, pendingBloomStrength_,
                      pendingFxaa_ ? 1.f : 0.f, hudOn ? 1.f : 0.f,
                      1.f / float(rw_), 1.f / float(rh_), 1.f / float(outW),
                      1.f / float(outH),
                      pendingContrast_, pendingSaturation_, pendingVignette_, pendingGrain_,
                      pendingSeed_, 0.f, 0.f, 0.f};
    vk_.vkCmdPushConstants(cmd_, layoutPost_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, push);
    vk_.vkCmdDraw(cmd_, 3, 1, 0, 0);
    vk_.vkCmdEndRenderPass(cmd_);
    output_.layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

    VkBufferImageCopy copy;
    copy.bufferOffset = 0;
    copy.bufferRowLength = 0;
    copy.bufferImageHeight = 0;
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.mipLevel = 0;
    copy.imageSubresource.baseArrayLayer = 0;
    copy.imageSubresource.layerCount = 1;
    copy.imageOffset.x = 0;
    copy.imageOffset.y = 0;
    copy.imageOffset.z = 0;
    copy.imageExtent.width = uint32_t(outW);
    copy.imageExtent.height = uint32_t(outH);
    copy.imageExtent.depth = 1;
    vk_.vkCmdCopyImageToBuffer(cmd_, output_.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               readback_.buf, 1, &copy);
    vk_.vkEndCommandBuffer(cmd_);
    frameOpen_ = false;
    if (!submitAndWait()) return false;
    if (readback_.ptr) {
      if (!readback_.coherent) {
        VkMappedMemoryRange r;
        r.memory = readback_.mem;
        r.offset = 0;
        r.size = VK_WHOLE_SIZE;
        vk_.vkInvalidateMappedMemoryRanges(dev_, 1, &r);
      }
      std::memcpy(dstPixels, readback_.ptr, size_t(outW) * size_t(outH) * 4u);
    }
    freeTempBuffers();
    return true;
  }

  void cancelFrame() {
    if (!frameOpen_) return;
    vk_.vkEndCommandBuffer(cmd_);
    frameOpen_ = false;
    freeTempBuffers();
  }

  void shutdown() {
    if (dev_) {
      vk_.vkDeviceWaitIdle(dev_);
      if (cmd_) {
        // Rien a liberer individuellement : le pool possede les commandes.
      }
      if (sceneFb_) vk_.vkDestroyFramebuffer(dev_, sceneFb_, nullptr);
      if (shadowFb_) vk_.vkDestroyFramebuffer(dev_, shadowFb_, nullptr);
      if (bloomFb_[0]) vk_.vkDestroyFramebuffer(dev_, bloomFb_[0], nullptr);
      if (bloomFb_[1]) vk_.vkDestroyFramebuffer(dev_, bloomFb_[1], nullptr);
      if (finalFb_) vk_.vkDestroyFramebuffer(dev_, finalFb_, nullptr);
      sceneFb_ = shadowFb_ = bloomFb_[0] = bloomFb_[1] = finalFb_ = 0;
      destroyImage(sceneColor_);
      destroyImage(sceneDepth_);
      destroyImage(shadowDepth_);
      destroyImage(bloom_[0]);
      destroyImage(bloom_[1]);
      destroyImage(output_);
      destroyImage(hudImage_);
      destroyImage(white_);
      destroyImage(flatNormal_);
      for (auto& kv : meshes_) {
        destroyBuffer(kv.second.vbo);
        destroyBuffer(kv.second.ibo);
      }
      meshes_.clear();
      for (auto& kv : textures_) destroyImage(kv.second.img);
      textures_.clear();
      destroyBuffer(uboBuffer_);
      destroyBuffer(staging_);
      destroyBuffer(readback_);
      destroyBuffer(particleBuf_);
      freeTempBuffers();
      VkPipeline pipes[] = {pipeScene_, pipeDepth_, pipeSky_, pipeBright_,
                            pipeBlur_, pipeComposite_, pipeParticle_};
      for (VkPipeline p : pipes)
        if (p) vk_.vkDestroyPipeline(dev_, p, nullptr);
      pipeScene_ = pipeDepth_ = pipeSky_ = pipeBright_ = pipeBlur_ = pipeComposite_ =
          pipeParticle_ = 0;
      VkRenderPass rps[] = {sceneRp_, shadowRp_, bloomRp_, finalRp_};
      for (VkRenderPass r : rps)
        if (r) vk_.vkDestroyRenderPass(dev_, r, nullptr);
      sceneRp_ = shadowRp_ = bloomRp_ = finalRp_ = 0;
      VkPipelineLayout lays[] = {layoutUbo_, layoutMaterial_, layoutPost_};
      for (VkPipelineLayout l : lays)
        if (l) vk_.vkDestroyPipelineLayout(dev_, l, nullptr);
      layoutUbo_ = layoutMaterial_ = layoutPost_ = 0;
      if (descPool_) vk_.vkDestroyDescriptorPool(dev_, descPool_, nullptr);
      descPool_ = 0;
      VkDescriptorSetLayout dls[] = {uboSetLayout_, materialSetLayout_, postSetLayout_};
      for (VkDescriptorSetLayout d : dls)
        if (d) vk_.vkDestroyDescriptorSetLayout(dev_, d, nullptr);
      uboSetLayout_ = materialSetLayout_ = postSetLayout_ = 0;
      VkSampler samps[] = {linearRepeat_, linearClamp_, nearestRepeat_, nearestClamp_};
      for (VkSampler s : samps)
        if (s) vk_.vkDestroySampler(dev_, s, nullptr);
      linearRepeat_ = linearClamp_ = nearestRepeat_ = nearestClamp_ = 0;
      if (fence_) vk_.vkDestroyFence(dev_, fence_, nullptr);
      fence_ = 0;
      if (cmdPool_) vk_.vkDestroyCommandPool(dev_, cmdPool_, nullptr);
      cmdPool_ = 0;
      cmd_ = 0;
      vk_.vkDestroyDevice(dev_, nullptr);
      dev_ = 0;
    }
    if (inst_) {
      vk_.vkDestroyInstance(inst_, nullptr);
      inst_ = 0;
    }
    phys_ = nullptr;
    queue_ = nullptr;
    ready_ = false;
  }

 private:
  struct VkImageRes {
    VkImage image = 0;
    VkImageView view = 0;
    VkDeviceMemory mem = 0;
    int w = 0, h = 0;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
  };
  struct VkBufferRes {
    VkBuffer buf = 0;
    VkDeviceMemory mem = 0;
    void* ptr = nullptr;
    VkDeviceSize size = 0;
    bool coherent = true;
  };
  struct MeshRes {
    VkBufferRes vbo, ibo;
    int vcount = 0, icount = 0;
    const void* vptr = nullptr;
    const void* iptr = nullptr;
    size_t vsize = 0, isize = 0;
    bool dynamic = false;
    unsigned lastFrame = 0;
  };
  struct TexRes {
    VkImageRes img;
    uint32_t rev = 0;
    const void* ptr = nullptr;
  };
  struct ParticleVertex {
    float x, y, z, r, g, b, a, u, v;
  };
  struct FrameUbo {
    float viewProj[16];
    float lightVP[16];
    float camPos[4];
    float lightDir[4];
    float lightColor[4];
    float fogColor[4];
    float fogParams[4];
    float pointPos[8][4];
    float pointColor[8][4];
  };
  struct DrawPush {
    float model[16];
    float baseColor[4];
    float params[4];
    float flags[4];
    float extra[4];
  };
  struct StagingRef {
    VkBuffer buf = 0;
    VkDeviceSize offset = 0;
  };

  bool fail() {
    log_ = "initialisation Vulkan impossible";
    shutdown();
    failed_ = true;
    return false;
  }

  // ------------------------------------------------------- memoire / buffers
  uint32_t findMemType(uint32_t bits, VkMemoryPropertyFlags want, bool& coherent) {
    // Prefere la memoire locale au peripherique quand elle est accessible.
    VkMemoryPropertyFlags first = want;
    if (want & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
      first |= VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    for (int pass = 0; pass < 2; ++pass) {
      VkMemoryPropertyFlags target = pass == 0 ? first : want;
      for (uint32_t i = 0; i < memProps_.memoryTypeCount; ++i) {
        if (!(bits & (1u << i))) continue;
        VkMemoryPropertyFlags f = memProps_.memoryTypes[i].propertyFlags;
        if ((f & target) == target) {
          coherent = (f & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;
          return i;
        }
      }
    }
    for (uint32_t i = 0; i < memProps_.memoryTypeCount; ++i) {
      if (!(bits & (1u << i))) continue;
      VkMemoryPropertyFlags f = memProps_.memoryTypes[i].propertyFlags;
      coherent = (f & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0;
      return i;
    }
    coherent = true;
    return 0;
  }

  bool createBuffer(VkBufferRes& out, VkDeviceSize size, VkBufferUsageFlags usage,
                    VkMemoryPropertyFlags want, bool map) {
    VkBufferCreateInfo bi;
    bi.size = std::max<VkDeviceSize>(size, 16);
    bi.usage = usage;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (vk_.vkCreateBuffer(dev_, &bi, nullptr, &out.buf) != VK_SUCCESS) return false;
    VkMemoryRequirements req;
    vk_.vkGetBufferMemoryRequirements(dev_, out.buf, &req);
    bool coh = true;
    uint32_t type = findMemType(req.memoryTypeBits, want, coh);
    VkMemoryAllocateInfo ai;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = type;
    if (vk_.vkAllocateMemory(dev_, &ai, nullptr, &out.mem) != VK_SUCCESS) {
      vk_.vkDestroyBuffer(dev_, out.buf, nullptr);
      out.buf = 0;
      return false;
    }
    if (vk_.vkBindBufferMemory(dev_, out.buf, out.mem, 0) != VK_SUCCESS) {
      vk_.vkFreeMemory(dev_, out.mem, nullptr);
      vk_.vkDestroyBuffer(dev_, out.buf, nullptr);
      out.mem = 0;
      out.buf = 0;
      return false;
    }
    out.size = req.size;
    out.ptr = nullptr;
    out.coherent = coh;
    if (map) {
      if (vk_.vkMapMemory(dev_, out.mem, 0, VK_WHOLE_SIZE, 0, &out.ptr) != VK_SUCCESS) {
        out.ptr = nullptr;
        return false;
      }
    }
    return true;
  }

  bool ensureBuffer(VkBufferRes& b, VkDeviceSize need, VkBufferUsageFlags usage) {
    if (b.buf && b.size >= need && b.ptr) return true;
    if (b.buf) destroyBuffer(b);
    return createBuffer(b, need, usage, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, true);
  }

  void destroyBuffer(VkBufferRes& b) {
    if (!dev_) return;
    if (b.ptr && b.mem) vk_.vkUnmapMemory(dev_, b.mem);
    if (b.buf) vk_.vkDestroyBuffer(dev_, b.buf, nullptr);
    if (b.mem) vk_.vkFreeMemory(dev_, b.mem, nullptr);
    b = VkBufferRes();
  }

  void flushBuffer(VkBufferRes& b, VkDeviceSize offset, VkDeviceSize size) {
    if (!b.mem || b.coherent) return;
    VkMappedMemoryRange r;
    r.memory = b.mem;
    r.offset = offset & ~VkDeviceSize(63);
    r.size = ((offset + size - r.offset) + 63) & ~VkDeviceSize(63);
    if (r.size == 0) r.size = VK_WHOLE_SIZE;
    vk_.vkFlushMappedMemoryRanges(dev_, 1, &r);
  }

  // ------------------------------------------------------- images
  VkImageRes createImage(int w, int h, VkFormat fmt, VkImageUsageFlags usage,
                         VkImageAspectFlags aspect) {
    VkImageRes res;
    res.w = w;
    res.h = h;
    res.format = fmt;
    VkImageCreateInfo ci;
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = fmt;
    ci.extent.width = uint32_t(w);
    ci.extent.height = uint32_t(h);
    ci.extent.depth = 1;
    ci.mipLevels = 1;
    ci.arrayLayers = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = usage;
    ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vk_.vkCreateImage(dev_, &ci, nullptr, &res.image) != VK_SUCCESS) return VkImageRes();
    VkMemoryRequirements req;
    vk_.vkGetImageMemoryRequirements(dev_, res.image, &req);
    bool coh = true;
    uint32_t type = findMemType(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, coh);
    VkMemoryAllocateInfo ai;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = type;
    if (vk_.vkAllocateMemory(dev_, &ai, nullptr, &res.mem) != VK_SUCCESS) {
      vk_.vkDestroyImage(dev_, res.image, nullptr);
      return VkImageRes();
    }
    if (vk_.vkBindImageMemory(dev_, res.image, res.mem, 0) != VK_SUCCESS) {
      vk_.vkFreeMemory(dev_, res.mem, nullptr);
      vk_.vkDestroyImage(dev_, res.image, nullptr);
      return VkImageRes();
    }
    VkImageViewCreateInfo vi;
    vi.image = res.image;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = fmt;
    vi.subresourceRange.aspectMask = aspect;
    vi.subresourceRange.baseMipLevel = 0;
    vi.subresourceRange.levelCount = 1;
    vi.subresourceRange.baseArrayLayer = 0;
    vi.subresourceRange.layerCount = 1;
    if (vk_.vkCreateImageView(dev_, &vi, nullptr, &res.view) != VK_SUCCESS) {
      vk_.vkFreeMemory(dev_, res.mem, nullptr);
      vk_.vkDestroyImage(dev_, res.image, nullptr);
      return VkImageRes();
    }
    res.layout = VK_IMAGE_LAYOUT_UNDEFINED;
    return res;
  }

  void destroyImage(VkImageRes& im) {
    if (!dev_) return;
    if (im.view) vk_.vkDestroyImageView(dev_, im.view, nullptr);
    if (im.image) vk_.vkDestroyImage(dev_, im.image, nullptr);
    if (im.mem) vk_.vkFreeMemory(dev_, im.mem, nullptr);
    im = VkImageRes();
  }

  void transition(VkImageRes& im, VkImageLayout newLayout, VkPipelineStageFlags srcStage,
                  VkAccessFlags srcAccess, VkPipelineStageFlags dstStage,
                  VkAccessFlags dstAccess, VkImageAspectFlags aspect) {
    if (!im.image) return;
    VkImageMemoryBarrier b;
    b.srcAccessMask = im.layout == VK_IMAGE_LAYOUT_UNDEFINED ? 0 : srcAccess;
    b.dstAccessMask = dstAccess;
    b.oldLayout = im.layout;
    b.newLayout = newLayout;
    b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = im.image;
    b.subresourceRange.aspectMask = aspect;
    b.subresourceRange.baseMipLevel = 0;
    b.subresourceRange.levelCount = 1;
    b.subresourceRange.baseArrayLayer = 0;
    b.subresourceRange.layerCount = 1;
    vk_.vkCmdPipelineBarrier(cmd_, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &b);
    im.layout = newLayout;
  }

  StagingRef stagingAlloc(size_t bytes, const void* data) {
    StagingRef r;
    VkDeviceSize off = (stagingOffset_ + 63) & ~VkDeviceSize(63);
    if (staging_.buf && off + bytes <= staging_.size) {
      std::memcpy(static_cast<uint8_t*>(staging_.ptr) + off, data, bytes);
      flushBuffer(staging_, off, bytes);
      stagingOffset_ = off + bytes;
      r.buf = staging_.buf;
      r.offset = off;
      return r;
    }
    // Depassement ponctuel : buffer temporaire libere apres la frame.
    VkBufferRes tmp;
    if (!createBuffer(tmp, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      true)) {
      return r;
    }
    std::memcpy(tmp.ptr, data, bytes);
    flushBuffer(tmp, 0, bytes);
    tempBuffers_.push_back(tmp);
    r.buf = tmp.buf;
    r.offset = 0;
    return r;
  }

  void freeTempBuffers() {
    for (auto& b : tempBuffers_) destroyBuffer(b);
    tempBuffers_.clear();
  }

  void uploadImage(VkImageRes& im, const void* data, int w, int h) {
    size_t bytes = size_t(w) * size_t(h) * 4u;
    StagingRef s = stagingAlloc(bytes, data);
    if (!s.buf) return;
    transition(im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0,
               VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
               VK_IMAGE_ASPECT_COLOR_BIT);
    VkBufferImageCopy copy;
    copy.bufferOffset = s.offset;
    copy.bufferRowLength = 0;
    copy.bufferImageHeight = 0;
    copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy.imageSubresource.mipLevel = 0;
    copy.imageSubresource.baseArrayLayer = 0;
    copy.imageSubresource.layerCount = 1;
    copy.imageOffset.x = 0;
    copy.imageOffset.y = 0;
    copy.imageOffset.z = 0;
    copy.imageExtent.width = uint32_t(w);
    copy.imageExtent.height = uint32_t(h);
    copy.imageExtent.depth = 1;
    vk_.vkCmdCopyBufferToImage(cmd_, s.buf, im.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                               &copy);
    transition(im, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT,
               VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
               VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
  }

  // ------------------------------------------------------- initialisation
  bool createCommands() {
    VkCommandPoolCreateInfo cp;
    cp.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cp.queueFamilyIndex = queueFamily_;
    if (vk_.vkCreateCommandPool(dev_, &cp, nullptr, &cmdPool_) != VK_SUCCESS) return false;
    VkCommandBufferAllocateInfo ca;
    ca.commandPool = cmdPool_;
    ca.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ca.commandBufferCount = 1;
    if (vk_.vkAllocateCommandBuffers(dev_, &ca, &cmd_) != VK_SUCCESS) return false;
    VkFenceCreateInfo fi;
    if (vk_.vkCreateFence(dev_, &fi, nullptr, &fence_) != VK_SUCCESS) return false;
    return true;
  }

  VkSampler makeSampler(VkFilter filter, VkSamplerAddressMode addr) {
    VkSamplerCreateInfo si;
    si.magFilter = filter;
    si.minFilter = filter;
    si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = addr;
    si.addressModeV = addr;
    si.addressModeW = addr;
    si.anisotropyEnable = VK_FALSE;
    si.maxAnisotropy = 1.f;
    si.compareEnable = VK_FALSE;
    si.compareOp = VK_COMPARE_OP_NEVER;
    si.minLod = 0.f;
    si.maxLod = 0.f;
    si.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
    si.unnormalizedCoordinates = VK_FALSE;
    VkSampler s = 0;
    if (vk_.vkCreateSampler(dev_, &si, nullptr, &s) != VK_SUCCESS) return 0;
    return s;
  }

  bool createSamplers() {
    linearRepeat_ = makeSampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_REPEAT);
    linearClamp_ = makeSampler(VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
    nearestRepeat_ = makeSampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_REPEAT);
    nearestClamp_ = makeSampler(VK_FILTER_NEAREST, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE);
    return linearRepeat_ && linearClamp_ && nearestRepeat_ && nearestClamp_;
  }

  VkDescriptorSetLayout makeSetLayout(const std::vector<VkDescriptorSetLayoutBinding>& binds) {
    VkDescriptorSetLayoutCreateInfo ci;
    ci.bindingCount = uint32_t(binds.size());
    ci.pBindings = binds.data();
    VkDescriptorSetLayout l = 0;
    if (vk_.vkCreateDescriptorSetLayout(dev_, &ci, nullptr, &l) != VK_SUCCESS) return 0;
    return l;
  }

  bool createLayouts() {
    VkDescriptorSetLayoutBinding ubo;
    ubo.binding = 0;
    ubo.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    ubo.descriptorCount = 1;
    ubo.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    uboSetLayout_ = makeSetLayout({ubo});
    if (!uboSetLayout_) return false;

    std::vector<VkDescriptorSetLayoutBinding> mat(4);
    for (int i = 0; i < 4; ++i) {
      mat[size_t(i)].binding = uint32_t(i);
      mat[size_t(i)].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
      mat[size_t(i)].descriptorCount = 1;
      mat[size_t(i)].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    materialSetLayout_ = makeSetLayout(mat);
    if (!materialSetLayout_) return false;

    std::vector<VkDescriptorSetLayoutBinding> post(3);
    for (int i = 0; i < 3; ++i) {
      post[size_t(i)].binding = uint32_t(i);
      post[size_t(i)].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
      post[size_t(i)].descriptorCount = 1;
      post[size_t(i)].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    postSetLayout_ = makeSetLayout(post);
    if (!postSetLayout_) return false;

    VkPushConstantRange pr;
    pr.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pr.offset = 0;
    pr.size = 64;
    VkPipelineLayoutCreateInfo pl;
    pl.setLayoutCount = 1;
    pl.pSetLayouts = &uboSetLayout_;
    pl.pushConstantRangeCount = 1;
    pl.pPushConstantRanges = &pr;
    if (vk_.vkCreatePipelineLayout(dev_, &pl, nullptr, &layoutUbo_) != VK_SUCCESS) return false;

    pr.size = 128;
    VkDescriptorSetLayout matLayouts[2] = {uboSetLayout_, materialSetLayout_};
    pl.setLayoutCount = 2;
    pl.pSetLayouts = matLayouts;
    pl.pPushConstantRanges = &pr;
    if (vk_.vkCreatePipelineLayout(dev_, &pl, nullptr, &layoutMaterial_) != VK_SUCCESS)
      return false;

    pr.size = 64;
    pr.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    pl.setLayoutCount = 1;
    pl.pSetLayouts = &postSetLayout_;
    pl.pPushConstantRanges = &pr;
    if (vk_.vkCreatePipelineLayout(dev_, &pl, nullptr, &layoutPost_) != VK_SUCCESS)
      return false;

    VkDescriptorPoolSize sizes[2];
    sizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    sizes[0].descriptorCount = 64;
    sizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    sizes[1].descriptorCount = 4096;
    VkDescriptorPoolCreateInfo dp;
    dp.maxSets = 1024;
    dp.poolSizeCount = 2;
    dp.pPoolSizes = sizes;
    if (vk_.vkCreateDescriptorPool(dev_, &dp, nullptr, &descPool_) != VK_SUCCESS) return false;
    return true;
  }

  bool createRenderPasses() {
    auto make = [&](const std::vector<VkAttachmentDescription>& atts,
                    const std::vector<VkAttachmentReference>& colors,
                    const VkAttachmentReference* depth,
                    const std::vector<VkSubpassDependency>& deps, VkRenderPass& out) {
      VkSubpassDescription sp;
      sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
      sp.colorAttachmentCount = uint32_t(colors.size());
      sp.pColorAttachments = colors.empty() ? nullptr : colors.data();
      sp.pDepthStencilAttachment = depth;
      VkRenderPassCreateInfo ci;
      ci.attachmentCount = uint32_t(atts.size());
      ci.pAttachments = atts.data();
      ci.subpassCount = 1;
      ci.pSubpasses = &sp;
      ci.dependencyCount = uint32_t(deps.size());
      ci.pDependencies = deps.data();
      return vk_.vkCreateRenderPass(dev_, &ci, nullptr, &out) == VK_SUCCESS;
    };
    auto dep = [](uint32_t src, uint32_t dst, VkPipelineStageFlags srcStage,
                  VkPipelineStageFlags dstStage, VkAccessFlags srcAccess,
                  VkAccessFlags dstAccess) {
      VkSubpassDependency d;
      d.srcSubpass = src;
      d.dstSubpass = dst;
      d.srcStageMask = srcStage;
      d.dstStageMask = dstStage;
      d.srcAccessMask = srcAccess;
      d.dstAccessMask = dstAccess;
      d.dependencyFlags = 0;
      return d;
    };

    // Passe scene : couleur RGBA8 + profondeur.
    {
      VkAttachmentDescription color;
      color.format = VK_FORMAT_R8G8B8A8_UNORM;
      color.samples = VK_SAMPLE_COUNT_1_BIT;
      color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
      color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
      color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
      color.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      color.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      VkAttachmentDescription depth;
      depth.format = depthFormat_;
      depth.samples = VK_SAMPLE_COUNT_1_BIT;
      depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
      depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
      depth.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      depth.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
      depth.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
      depth.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
      VkAttachmentReference cRef;
      cRef.attachment = 0;
      cRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      VkAttachmentReference dRef;
      dRef.attachment = 1;
      dRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
      std::vector<VkSubpassDependency> deps = {
          dep(VK_SUBPASS_EXTERNAL, 0,
              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                  VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                  VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
              0, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                     VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT),
          dep(0, VK_SUBPASS_EXTERNAL,
              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                  VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
              VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                  VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
              VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT)};
      if (!make({color, depth}, {cRef}, &dRef, deps, sceneRp_)) return false;
    }
    // Passe ombres : profondeur seule, echantillonnee ensuite.
    {
      VkAttachmentDescription depth;
      depth.format = depthFormat_;
      depth.samples = VK_SAMPLE_COUNT_1_BIT;
      depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
      depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
      depth.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      depth.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
      depth.initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
      depth.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      VkAttachmentReference dRef;
      dRef.attachment = 0;
      dRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
      std::vector<VkSubpassDependency> deps = {
          dep(VK_SUBPASS_EXTERNAL, 0,
              VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                  VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
              VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                  VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
              0, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT),
          dep(0, VK_SUBPASS_EXTERNAL,
              VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
              VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT)};
      if (!make({depth}, {}, &dRef, deps, shadowRp_)) return false;
    }
    // Passe bloom et passe finale : couleur seule.
    for (int pass = 0; pass < 2; ++pass) {
      VkAttachmentDescription color;
      color.format = VK_FORMAT_R8G8B8A8_UNORM;
      color.samples = VK_SAMPLE_COUNT_1_BIT;
      color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
      color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
      color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
      color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
      color.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      color.finalLayout = pass == 0 ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
                                    : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
      VkAttachmentReference cRef;
      cRef.attachment = 0;
      cRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      std::vector<VkSubpassDependency> deps = {
          dep(VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 0,
              VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT),
          dep(0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
              pass == 0 ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT
                        : VK_PIPELINE_STAGE_TRANSFER_BIT,
              VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
              pass == 0 ? VK_ACCESS_SHADER_READ_BIT : VK_ACCESS_TRANSFER_READ_BIT)};
      if (!make({color}, {cRef}, nullptr, deps, pass == 0 ? bloomRp_ : finalRp_)) return false;
    }
    return true;
  }

  VkPipeline makePipeline(VkRenderPass rp, VkPipelineLayout layout, const uint32_t* vs,
                          size_t vsBytes, const uint32_t* fs, size_t fsBytes,
                          const VkVertexInputBindingDescription* binds, uint32_t nb,
                          const VkVertexInputAttributeDescription* attrs, uint32_t na,
                          bool depthTest, bool depthWrite, VkCompareOp depthOp, bool blendAdd,
                          bool hasColor) {
    VkShaderModuleCreateInfo vci;
    vci.codeSize = vsBytes;
    vci.pCode = vs;
    VkShaderModule vmod = 0;
    if (vk_.vkCreateShaderModule(dev_, &vci, nullptr, &vmod) != VK_SUCCESS) return 0;
    VkShaderModuleCreateInfo fci;
    fci.codeSize = fsBytes;
    fci.pCode = fs;
    VkShaderModule fmod = 0;
    if (vk_.vkCreateShaderModule(dev_, &fci, nullptr, &fmod) != VK_SUCCESS) {
      vk_.vkDestroyShaderModule(dev_, vmod, nullptr);
      return 0;
    }
    VkPipelineShaderStageCreateInfo stages[2];
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vmod;
    stages[0].pName = "main";
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fmod;
    stages[1].pName = "main";
    VkPipelineVertexInputStateCreateInfo vin;
    vin.vertexBindingDescriptionCount = nb;
    vin.pVertexBindingDescriptions = binds;
    vin.vertexAttributeDescriptionCount = na;
    vin.pVertexAttributeDescriptions = attrs;
    VkPipelineInputAssemblyStateCreateInfo ia;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    ia.primitiveRestartEnable = VK_FALSE;
    VkPipelineViewportStateCreateInfo vp;
    vp.viewportCount = 1;
    vp.pViewports = nullptr;
    vp.scissorCount = 1;
    vp.pScissors = nullptr;
    VkPipelineRasterizationStateCreateInfo rs;
    rs.depthClampEnable = VK_FALSE;
    rs.rasterizerDiscardEnable = VK_FALSE;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.depthBiasEnable = VK_FALSE;
    rs.lineWidth = 1.f;
    VkPipelineMultisampleStateCreateInfo ms;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    ms.sampleShadingEnable = VK_FALSE;
    ms.minSampleShading = 1.f;
    ms.alphaToCoverageEnable = VK_FALSE;
    ms.alphaToOneEnable = VK_FALSE;
    VkPipelineDepthStencilStateCreateInfo ds;
    ds.depthTestEnable = depthTest ? VK_TRUE : VK_FALSE;
    ds.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = depthOp;
    ds.depthBoundsTestEnable = VK_FALSE;
    ds.stencilTestEnable = VK_FALSE;
    ds.minDepthBounds = 0.f;
    ds.maxDepthBounds = 1.f;
    VkPipelineColorBlendAttachmentState ba;
    ba.blendEnable = blendAdd ? VK_TRUE : VK_FALSE;
    if (blendAdd) {
      ba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
      ba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
      ba.colorBlendOp = VK_BLEND_OP_ADD;
      ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
      ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
      ba.alphaBlendOp = VK_BLEND_OP_ADD;
    } else {
      ba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
      ba.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
      ba.colorBlendOp = VK_BLEND_OP_ADD;
      ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
      ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
      ba.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    ba.colorWriteMask = VK_COLOR_COMPONENT_ALL_BITS;
    VkPipelineColorBlendStateCreateInfo cb;
    cb.logicOpEnable = VK_FALSE;
    cb.attachmentCount = hasColor ? 1 : 0;
    cb.pAttachments = hasColor ? &ba : nullptr;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynState;
    dynState.dynamicStateCount = 2;
    dynState.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo gp;
    gp.stageCount = 2;
    gp.pStages = stages;
    gp.pVertexInputState = &vin;
    gp.pInputAssemblyState = &ia;
    gp.pViewportState = &vp;
    gp.pRasterizationState = &rs;
    gp.pMultisampleState = &ms;
    gp.pDepthStencilState = &ds;
    gp.pColorBlendState = &cb;
    gp.pDynamicState = &dynState;
    gp.layout = layout;
    gp.renderPass = rp;
    gp.subpass = 0;
    VkPipeline pipe = 0;
    VkResult res = vk_.vkCreateGraphicsPipelines(dev_, 0, 1, &gp, nullptr, &pipe);
    vk_.vkDestroyShaderModule(dev_, vmod, nullptr);
    vk_.vkDestroyShaderModule(dev_, fmod, nullptr);
    return res == VK_SUCCESS ? pipe : 0;
  }

  bool createPipelines() {
    VkVertexInputBindingDescription meshBind;
    meshBind.binding = 0;
    meshBind.stride = sizeof(Vertex);
    meshBind.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    VkVertexInputAttributeDescription meshAttrs[4];
    meshAttrs[0].location = 0;
    meshAttrs[0].binding = 0;
    meshAttrs[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    meshAttrs[0].offset = uint32_t(offsetof(Vertex, pos));
    meshAttrs[1].location = 1;
    meshAttrs[1].binding = 0;
    meshAttrs[1].format = VK_FORMAT_R32G32B32_SFLOAT;
    meshAttrs[1].offset = uint32_t(offsetof(Vertex, normal));
    meshAttrs[2].location = 2;
    meshAttrs[2].binding = 0;
    meshAttrs[2].format = VK_FORMAT_R32G32B32_SFLOAT;
    meshAttrs[2].offset = uint32_t(offsetof(Vertex, tangent));
    meshAttrs[3].location = 3;
    meshAttrs[3].binding = 0;
    meshAttrs[3].format = VK_FORMAT_R32G32_SFLOAT;
    meshAttrs[3].offset = uint32_t(offsetof(Vertex, u));
    pipeScene_ = makePipeline(
        sceneRp_, layoutMaterial_, kSceneVS, sizeof(kSceneVS), kSceneFS, sizeof(kSceneFS),
        &meshBind, 1, meshAttrs, 4, true, true, VK_COMPARE_OP_LESS_OR_EQUAL, false, true);
    VkVertexInputAttributeDescription posAttr = meshAttrs[0];
    pipeDepth_ = makePipeline(shadowRp_, layoutUbo_, kDepthVS, sizeof(kDepthVS), kDepthFS,
                              sizeof(kDepthFS), &meshBind, 1, &posAttr, 1, true, true,
                              VK_COMPARE_OP_LESS_OR_EQUAL, false, false);
    pipeSky_ = makePipeline(sceneRp_, layoutUbo_, kSkyVS, sizeof(kSkyVS), kSkyFS,
                            sizeof(kSkyFS), nullptr, 0, nullptr, 0, false, false,
                            VK_COMPARE_OP_LESS_OR_EQUAL, false, true);
    pipeBright_ = makePipeline(bloomRp_, layoutPost_, kPostVS, sizeof(kPostVS), kBrightFS,
                               sizeof(kBrightFS), nullptr, 0, nullptr, 0, false, false,
                               VK_COMPARE_OP_ALWAYS, false, true);
    pipeBlur_ = makePipeline(bloomRp_, layoutPost_, kPostVS, sizeof(kPostVS), kBlurFS,
                             sizeof(kBlurFS), nullptr, 0, nullptr, 0, false, false,
                             VK_COMPARE_OP_ALWAYS, false, true);
    pipeComposite_ = makePipeline(finalRp_, layoutPost_, kPostVS, sizeof(kPostVS), kCompositeFS,
                                  sizeof(kCompositeFS), nullptr, 0, nullptr, 0, false, false,
                                  VK_COMPARE_OP_ALWAYS, false, true);
    VkVertexInputBindingDescription pBind;
    pBind.binding = 0;
    pBind.stride = sizeof(ParticleVertex);
    pBind.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    VkVertexInputAttributeDescription pAttrs[3];
    pAttrs[0].location = 0;
    pAttrs[0].binding = 0;
    pAttrs[0].format = VK_FORMAT_R32G32B32_SFLOAT;
    pAttrs[0].offset = uint32_t(offsetof(ParticleVertex, x));
    pAttrs[1].location = 1;
    pAttrs[1].binding = 0;
    pAttrs[1].format = VK_FORMAT_R32G32B32A32_SFLOAT;
    pAttrs[1].offset = uint32_t(offsetof(ParticleVertex, r));
    pAttrs[2].location = 2;
    pAttrs[2].binding = 0;
    pAttrs[2].format = VK_FORMAT_R32G32_SFLOAT;
    pAttrs[2].offset = uint32_t(offsetof(ParticleVertex, u));
    pipeParticle_ = makePipeline(sceneRp_, layoutUbo_, kParticleVS, sizeof(kParticleVS),
                                 kParticleFS, sizeof(kParticleFS), &pBind, 1, pAttrs, 3,
                                 true, false, VK_COMPARE_OP_LESS_OR_EQUAL, true, true);
    return pipeScene_ && pipeDepth_ && pipeSky_ && pipeBright_ && pipeBlur_ &&
           pipeComposite_ && pipeParticle_;
  }

  bool createDefaults() {
    // Tampon d'uniformes et zone de staging reutilisable.
    if (!createBuffer(uboBuffer_, sizeof(FrameUbo), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      true))
      return false;
    if (!createBuffer(staging_, 4u * 1024u * 1024u, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      true))
      return false;
    // Textures 1x1 de repli : blanche et normale plate.
    auto make1x1 = [&](uint8_t r, uint8_t g, uint8_t b, VkImageRes& out) {
      out = createImage(1, 1, VK_FORMAT_R8G8B8A8_UNORM,
                        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                        VK_IMAGE_ASPECT_COLOR_BIT);
      if (!out.image) return false;
      uint8_t px[4] = {r, g, b, 255};
      uploadImage(out, px, 1, 1);
      return true;
    };
    // Upload initial dans une commande unique.
    if (!beginFrame()) return false;
    // Normale plate : octets B=255, G=128, R=128 (format Canvas 0xAARRGGBB).
    bool ok = make1x1(255, 255, 255, white_) && make1x1(255, 128, 128, flatNormal_);
    vk_.vkEndCommandBuffer(cmd_);
    frameOpen_ = false;
    if (!ok || !submitAndWait()) return false;
    return true;
  }

  // ------------------------------------------------------- frame
  bool beginFrame() {
    if (!ready_ && !inst_) return false;
    if (frameOpen_) return false;
    vk_.vkResetDescriptorPool(dev_, descPool_, 0);
    vk_.vkResetCommandBuffer(cmd_, 0);
    VkCommandBufferBeginInfo bi;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vk_.vkBeginCommandBuffer(cmd_, &bi) != VK_SUCCESS) return false;
    frameOpen_ = true;
    stagingOffset_ = 0;
    return true;
  }

  bool submitAndWait() {
    VkSubmitInfo si;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd_;
    if (vk_.vkResetFences(dev_, 1, &fence_) != VK_SUCCESS) return false;
    if (vk_.vkQueueSubmit(queue_, 1, &si, fence_) != VK_SUCCESS) return false;
    if (vk_.vkWaitForFences(dev_, 1, &fence_, VK_TRUE, ~0ull) != VK_SUCCESS) return false;
    return true;
  }

  VkRenderPassBeginInfo renderPassInfo(VkRenderPass rp, VkFramebuffer fb, int w, int h,
                                       const VkClearValue* clears, uint32_t n) {
    VkRenderPassBeginInfo bi;
    bi.renderPass = rp;
    bi.framebuffer = fb;
    bi.renderArea.offset.x = 0;
    bi.renderArea.offset.y = 0;
    bi.renderArea.extent.width = uint32_t(w);
    bi.renderArea.extent.height = uint32_t(h);
    bi.clearValueCount = n;
    bi.pClearValues = clears;
    return bi;
  }

  void setViewport(int x, int y, int w, int h) {
    VkViewport vp;
    vp.x = float(x);
    vp.y = float(y);
    vp.width = float(w);
    vp.height = float(h);
    vp.minDepth = 0.f;
    vp.maxDepth = 1.f;
    vk_.vkCmdSetViewport(cmd_, 0, 1, &vp);
    VkRect2D sc;
    sc.offset.x = x;
    sc.offset.y = y;
    sc.extent.width = uint32_t(w);
    sc.extent.height = uint32_t(h);
    vk_.vkCmdSetScissor(cmd_, 0, 1, &sc);
  }

  bool ensureTargets(int rw, int rh, int shadowSize) {
    if (rw != rw_ || rh != rh_ || !sceneFb_) {
      if (sceneFb_) vk_.vkDestroyFramebuffer(dev_, sceneFb_, nullptr);
      if (bloomFb_[0]) vk_.vkDestroyFramebuffer(dev_, bloomFb_[0], nullptr);
      if (bloomFb_[1]) vk_.vkDestroyFramebuffer(dev_, bloomFb_[1], nullptr);
      sceneFb_ = bloomFb_[0] = bloomFb_[1] = 0;
      destroyImage(sceneColor_);
      destroyImage(sceneDepth_);
      destroyImage(bloom_[0]);
      destroyImage(bloom_[1]);
      rw_ = rw;
      rh_ = rh;
      bw_ = std::max(1, rw / 4);
      bh_ = std::max(1, rh / 4);
      sceneColor_ = createImage(rw, rh, VK_FORMAT_R8G8B8A8_UNORM,
                                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                    VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT);
      sceneDepth_ = createImage(rw, rh, depthFormat_, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                                VK_IMAGE_ASPECT_DEPTH_BIT);
      for (int i = 0; i < 2; ++i)
        bloom_[i] = createImage(bw_, bh_, VK_FORMAT_R8G8B8A8_UNORM,
                                VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                    VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT);
      if (!sceneColor_.image || !sceneDepth_.image || !bloom_[0].image || !bloom_[1].image)
        return false;
      VkImageView sceneViews[2] = {sceneColor_.view, sceneDepth_.view};
      VkFramebufferCreateInfo fci;
      fci.renderPass = sceneRp_;
      fci.attachmentCount = 2;
      fci.pAttachments = sceneViews;
      fci.width = uint32_t(rw);
      fci.height = uint32_t(rh);
      fci.layers = 1;
      if (vk_.vkCreateFramebuffer(dev_, &fci, nullptr, &sceneFb_) != VK_SUCCESS) return false;
      for (int i = 0; i < 2; ++i) {
        VkFramebufferCreateInfo bci;
        bci.renderPass = bloomRp_;
        bci.attachmentCount = 1;
        bci.pAttachments = &bloom_[i].view;
        bci.width = uint32_t(bw_);
        bci.height = uint32_t(bh_);
        bci.layers = 1;
        if (vk_.vkCreateFramebuffer(dev_, &bci, nullptr, &bloomFb_[i]) != VK_SUCCESS)
          return false;
      }
    }
    if (canSampleDepth_ && (shadowSize != shadowSize_ || !shadowFb_)) {
      if (shadowFb_) vk_.vkDestroyFramebuffer(dev_, shadowFb_, nullptr);
      shadowFb_ = 0;
      destroyImage(shadowDepth_);
      shadowSize_ = shadowSize;
      shadowDepth_ = createImage(shadowSize_, shadowSize_, depthFormat_,
                                 VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                                     VK_IMAGE_USAGE_SAMPLED_BIT,
                                 VK_IMAGE_ASPECT_DEPTH_BIT);
      if (!shadowDepth_.image) return false;
      VkFramebufferCreateInfo fci;
      fci.renderPass = shadowRp_;
      fci.attachmentCount = 1;
      fci.pAttachments = &shadowDepth_.view;
      fci.width = uint32_t(shadowSize_);
      fci.height = uint32_t(shadowSize_);
      fci.layers = 1;
      if (vk_.vkCreateFramebuffer(dev_, &fci, nullptr, &shadowFb_) != VK_SUCCESS) return false;
    }
    return true;
  }

  bool ensureOutput(int outW, int outH) {
    if (outW == outW_ && outH == outH_ && finalFb_ && output_.image && readback_.buf) return true;
    if (finalFb_) vk_.vkDestroyFramebuffer(dev_, finalFb_, nullptr);
    finalFb_ = 0;
    destroyImage(output_);
    destroyBuffer(readback_);
    outW_ = outW;
    outH_ = outH;
    output_ = createImage(outW, outH, VK_FORMAT_R8G8B8A8_UNORM,
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                          VK_IMAGE_ASPECT_COLOR_BIT);
    if (!output_.image) return false;
    VkFramebufferCreateInfo fci;
    fci.renderPass = finalRp_;
    fci.attachmentCount = 1;
    fci.pAttachments = &output_.view;
    fci.width = uint32_t(outW);
    fci.height = uint32_t(outH);
    fci.layers = 1;
    if (vk_.vkCreateFramebuffer(dev_, &fci, nullptr, &finalFb_) != VK_SUCCESS) return false;
    if (!createBuffer(readback_, VkDeviceSize(outW) * VkDeviceSize(outH) * 4u,
                      VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      true))
      return false;
    return true;
  }

  bool ensureHud(int w, int h) {
    if (hudImage_.image && hudImage_.w == w && hudImage_.h == h) return true;
    destroyImage(hudImage_);
    hudImage_ = createImage(w, h, VK_FORMAT_R8G8B8A8_UNORM,
                            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                            VK_IMAGE_ASPECT_COLOR_BIT);
    return hudImage_.image != 0;
  }

  // ------------------------------------------------------- ressources
  VkDescriptorSet allocSet(VkDescriptorSetLayout layout) {
    VkDescriptorSetAllocateInfo ai;
    ai.descriptorPool = descPool_;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &layout;
    VkDescriptorSet set = 0;
    if (vk_.vkAllocateDescriptorSets(dev_, &ai, &set) != VK_SUCCESS) return 0;
    return set;
  }

  void writeImage(VkDescriptorSet set, uint32_t binding, VkSampler sampler, VkImageView view) {
    VkDescriptorImageInfo info;
    info.sampler = sampler;
    info.imageView = view;
    info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet w;
    w.dstSet = set;
    w.dstBinding = binding;
    w.dstArrayElement = 0;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    w.pImageInfo = &info;
    vk_.vkUpdateDescriptorSets(dev_, 1, &w, 0, nullptr);
  }

  VkDescriptorSet allocPostSet(VkImageView a, VkImageView b, VkImageView c) {
    VkDescriptorSet set = allocSet(postSetLayout_);
    if (!set) return 0;
    writeImage(set, 0, linearClamp_, a);
    writeImage(set, 1, linearClamp_, b);
    writeImage(set, 2, linearClamp_, c);
    return set;
  }

  // Cree et televerse une texture si necessaire (hors render pass).
  void prepareTexture(const Image& img, bool filtered) {
    (void)filtered;
    if (!img.valid()) return;
    TexRes& t = textures_[&img];
    if (t.img.image == 0 || t.img.w != img.w || t.img.h != img.h) {
      destroyImage(t.img);
      t.img = createImage(img.w, img.h, VK_FORMAT_R8G8B8A8_UNORM,
                          VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                          VK_IMAGE_ASPECT_COLOR_BIT);
      t.rev = 0;
      t.ptr = nullptr;
      if (!t.img.image) return;
    }
    if (t.rev != img.revision || t.ptr != img.px.data()) {
      uploadImage(t.img, img.px.data(), img.w, img.h);
      t.rev = img.revision;
      t.ptr = img.px.data();
    }
  }

  VkImageView lookupTexture(const Image* img, VkImageView fallback) const {
    if (!img || !img->valid()) return fallback;
    auto it = textures_.find(img);
    if (it == textures_.end() || !it->second.img.view) return fallback;
    return it->second.img.view;
  }

  VkDescriptorSet allocMaterialSet(const Material& mat) {
    VkDescriptorSet set = allocSet(materialSetLayout_);
    if (!set) return 0;
    VkSampler samp = mat.filtered ? linearRepeat_ : nearestRepeat_;
    VkImageView v0 = lookupTexture(mat.texture, white_.view);
    VkImageView v1 = lookupTexture(mat.normalMap, flatNormal_.view);
    VkImageView v2 = lookupTexture(mat.roughnessMap, white_.view);
    VkImageView v3 = shadowsActive_ ? shadowDepth_.view : white_.view;
    writeImage(set, 0, samp, v0);
    writeImage(set, 1, samp, v1);
    writeImage(set, 2, samp, v2);
    writeImage(set, 3, nearestClamp_, v3);
    return set;
  }

  MeshRes* useMesh(const Mesh& mesh, bool dynamic) {
    if (!mesh.valid() || mesh.vertices.size() > 65535) return nullptr;
    MeshRes& m = meshes_[&mesh];
    bool geom = m.vbo.buf == 0 || m.vptr != mesh.vertices.data() ||
                m.vsize != mesh.vertices.size() || m.iptr != mesh.indices.data() ||
                m.isize != mesh.indices.size();
    bool changed = geom || (dynamic && (!m.dynamic || m.lastFrame != frame_));
    if (changed) {
      size_t vbytes = mesh.vertices.size() * sizeof(Vertex);
      if (!ensureBuffer(m.vbo, vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)) return nullptr;
      std::memcpy(m.vbo.ptr, mesh.vertices.data(), vbytes);
      flushBuffer(m.vbo, 0, vbytes);
      if (geom || m.icount == 0) {
        indexScratch_.resize(mesh.indices.size());
        for (size_t i = 0; i < mesh.indices.size(); ++i)
          indexScratch_[i] = uint16_t(std::min<uint32_t>(mesh.indices[i], 65535u));
        size_t ibytes = indexScratch_.size() * sizeof(uint16_t);
        if (!ensureBuffer(m.ibo, ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT)) return nullptr;
        std::memcpy(m.ibo.ptr, indexScratch_.data(), ibytes);
        flushBuffer(m.ibo, 0, ibytes);
      }
      m.vcount = int(mesh.vertices.size());
      m.icount = int(mesh.indices.size());
      m.vptr = mesh.vertices.data();
      m.iptr = mesh.indices.data();
      m.vsize = mesh.vertices.size();
      m.isize = mesh.indices.size();
      m.dynamic = dynamic;
      m.lastFrame = frame_;
    }
    return &m;
  }

  VkDescriptorSet allocFrameSet(const Camera& cam, const DirectionalLight& light,
                                const Renderer& ren, bool shadows, float shadowTexel) {
    FrameUbo u;
    std::memset(&u, 0, sizeof u);
    std::memcpy(u.viewProj, cam.viewProj.m, sizeof u.viewProj);
    std::memcpy(u.lightVP, lightViewProj_.m, sizeof u.lightVP);
    int pointCount = std::min<int>(int(ren.pointLights.size()), 8);
    u.camPos[0] = cam.position.x;
    u.camPos[1] = cam.position.y;
    u.camPos[2] = cam.position.z;
    u.camPos[3] = float(pointCount);
    u.lightDir[0] = lightDir_.x;
    u.lightDir[1] = lightDir_.y;
    u.lightDir[2] = lightDir_.z;
    u.lightDir[3] = light.ambient;
    float li = light.intensity * 3.14159265f;
    u.lightColor[0] = light.color.x * li;
    u.lightColor[1] = light.color.y * li;
    u.lightColor[2] = light.color.z * li;
    u.lightColor[3] = shadows ? 1.f : 0.f;
    float fr = float((ren.fogColor >> 16) & 255) / 255.f;
    float fg = float((ren.fogColor >> 8) & 255) / 255.f;
    float fb = float(ren.fogColor & 255) / 255.f;
    u.fogColor[0] = srgbToLinear(fr);
    u.fogColor[1] = srgbToLinear(fg);
    u.fogColor[2] = srgbToLinear(fb);
    u.fogColor[3] = ren.fogDensity;
    u.fogParams[0] = ren.fogStart;
    u.fogParams[1] = shadowTexel;
    u.fogParams[2] = ren.exposure;
    u.fogParams[3] = 0.f;
    for (int i = 0; i < pointCount; ++i) {
      const PointLight& pl = ren.pointLights[size_t(i)];
      u.pointPos[i][0] = pl.position.x;
      u.pointPos[i][1] = pl.position.y;
      u.pointPos[i][2] = pl.position.z;
      u.pointPos[i][3] = pl.radius;
      float k = pl.intensity * 3.14159265f;
      u.pointColor[i][0] = pl.color.x * k;
      u.pointColor[i][1] = pl.color.y * k;
      u.pointColor[i][2] = pl.color.z * k;
      u.pointColor[i][3] = 0.f;
    }
    std::memcpy(uboBuffer_.ptr, &u, sizeof u);
    flushBuffer(uboBuffer_, 0, sizeof u);
    VkDescriptorSet set = allocSet(uboSetLayout_);
    if (!set) return 0;
    VkDescriptorBufferInfo bi;
    bi.buffer = uboBuffer_.buf;
    bi.offset = 0;
    bi.range = sizeof(FrameUbo);
    VkWriteDescriptorSet w;
    w.dstSet = set;
    w.dstBinding = 0;
    w.dstArrayElement = 0;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    w.pBufferInfo = &bi;
    vk_.vkUpdateDescriptorSets(dev_, 1, &w, 0, nullptr);
    return set;
  }

  void postPass(VkRenderPass rp, VkFramebuffer fb, int w, int h, VkPipeline pipe,
                VkImageView src, VkImageView second, VkImageView third, float p0x, float p0y,
                float p1x, float p1y, bool bloomOn, bool fxaaOn) {
    VkClearValue clear;
    clear.color.float32[0] = 0.f;
    clear.color.float32[1] = 0.f;
    clear.color.float32[2] = 0.f;
    clear.color.float32[3] = 1.f;
    VkRenderPassBeginInfo bi = renderPassInfo(rp, fb, w, h, &clear, 1);
    vk_.vkCmdBeginRenderPass(cmd_, &bi, 0);
    setViewport(0, 0, w, h);
    vk_.vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
    VkDescriptorSet set = allocPostSet(src, second, third);
    if (set) {
      vk_.vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, layoutPost_, 0, 1, &set,
                                  0, nullptr);
      float push[8] = {p0x, p0y, p1x, p1y, bloomOn ? 1.f : 0.f, fxaaOn ? 1.f : 0.f, 0.f, 0.f};
      vk_.vkCmdPushConstants(cmd_, layoutPost_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push,
                             push);
      vk_.vkCmdDraw(cmd_, 3, 1, 0, 0);
    }
    vk_.vkCmdEndRenderPass(cmd_);
  }

  void buildParticles(const ParticleSystem& particles, const Camera& cam, int rh) {
    particleScratch_.clear();
    if (particles.particles.empty()) return;
    particleScratch_.reserve(particles.particles.size() * 6);
    Vec3 fwd = normalize(cam.target - cam.position);
    Vec3 right = normalize(cross(fwd, cam.up));
    if (length(right) < 1e-4f) right = {1, 0, 0};
    Vec3 up = cross(right, fwd);
    for (const Particle& p : particles.particles) {
      float fade = std::clamp(p.life / p.maxLife, 0.f, 1.f);
      float r = float((p.color >> 16) & 255) / 255.f;
      float g = float((p.color >> 8) & 255) / 255.f;
      float b = float(p.color & 255) / 255.f;
      float a = float((p.color >> 24) & 255) / 255.f * fade;
      // Meme taille apparente que les points GLES (diametre en pixels).
      float pxSize = std::clamp(p.size * 2.f * float(rh) / 270.f, 1.f, 64.f);
      float dist = std::max(0.1f, length(p.pos - cam.position));
      float half = pxSize * std::tan(cam.fovY * 0.5f) * dist / float(rh);
      Vec3 c0 = p.pos - right * half - up * half;
      Vec3 c1 = p.pos + right * half - up * half;
      Vec3 c2 = p.pos + right * half + up * half;
      Vec3 c3 = p.pos - right * half + up * half;
      auto push = [&](Vec3 pos, float u, float v) {
        ParticleVertex vx;
        vx.x = pos.x; vx.y = pos.y; vx.z = pos.z;
        vx.r = r; vx.g = g; vx.b = b; vx.a = a;
        vx.u = u; vx.v = v;
        particleScratch_.push_back(vx);
      };
      push(c0, 0, 0);
      push(c1, 1, 0);
      push(c2, 1, 1);
      push(c0, 0, 0);
      push(c2, 1, 1);
      push(c3, 0, 1);
    }
  }

  // ------------------------------------------------------- etat
  Functions vk_;
  bool ready_ = false, failed_ = false, canSampleDepth_ = false;
  std::string log_, deviceName_;
  VkInstance inst_ = nullptr;
  VkPhysicalDevice phys_ = nullptr;
  VkDevice dev_ = nullptr;
  VkQueue queue_ = nullptr;
  uint32_t queueFamily_ = 0;
  VkPhysicalDeviceMemoryProperties memProps_{};
  VkFormat depthFormat_ = VK_FORMAT_D32_SFLOAT;
  VkCommandPool cmdPool_ = 0;
  VkCommandBuffer cmd_ = 0;
  VkFence fence_ = 0;
  bool frameOpen_ = false;
  unsigned frame_ = 0;

  VkSampler linearRepeat_ = 0, linearClamp_ = 0, nearestRepeat_ = 0, nearestClamp_ = 0;
  VkDescriptorSetLayout uboSetLayout_ = 0, materialSetLayout_ = 0, postSetLayout_ = 0;
  VkPipelineLayout layoutUbo_ = 0, layoutMaterial_ = 0, layoutPost_ = 0;
  VkDescriptorPool descPool_ = 0;
  VkRenderPass sceneRp_ = 0, shadowRp_ = 0, bloomRp_ = 0, finalRp_ = 0;
  VkPipeline pipeScene_ = 0, pipeDepth_ = 0, pipeSky_ = 0, pipeBright_ = 0, pipeBlur_ = 0,
             pipeComposite_ = 0, pipeParticle_ = 0;

  VkImageRes sceneColor_, sceneDepth_, shadowDepth_, bloom_[2], output_, hudImage_;
  VkImageRes white_, flatNormal_;
  VkFramebuffer sceneFb_ = 0, shadowFb_ = 0, bloomFb_[2] = {0, 0}, finalFb_ = 0;
  int rw_ = 0, rh_ = 0, bw_ = 0, bh_ = 0, shadowSize_ = 0, outW_ = 0, outH_ = 0;

  VkBufferRes uboBuffer_, staging_, readback_, particleBuf_;
  VkDeviceSize stagingOffset_ = 0;
  std::vector<VkBufferRes> tempBuffers_;
  std::unordered_map<const Mesh*, MeshRes> meshes_;
  std::unordered_map<const Image*, TexRes> textures_;
  std::vector<uint16_t> indexScratch_;
  std::vector<const DrawItem*> orderScratch_;
  std::vector<ParticleVertex> particleScratch_;

  Mat4 lightViewProj_ = Mat4::identity();
  Vec3 lightDir_{0, -1, 0};
  bool shadowsActive_ = false;
  bool pendingBloomOn_ = false;
  float pendingBloomStrength_ = 0.f;
  bool pendingFxaa_ = false;
  float pendingContrast_ = 1.f, pendingSaturation_ = 1.f;
  float pendingVignette_ = 0.f, pendingGrain_ = 0.f, pendingSeed_ = 0.f;
  VkImageRes* bloomResult_ = nullptr;
  VkDeviceSize zeroOffset_ = 0;
};

}  // namespace gpx3d
