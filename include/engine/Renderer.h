#pragma once

#include "engine/Device.h"
#include "engine/SwapChain.h"
#include "engine/Window.h"

#include <cassert>
#include <memory>
#include <vector>

namespace engine {

// Owns the swapchain, the primary command buffers and the begin/end-frame
// logic, including recreating the swapchain when the window is resized.
class Renderer {
public:
    Renderer(Window& window, Device& device);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    VkRenderPass swapChainRenderPass() const { return swapChain_->renderPass(); }
    float aspectRatio() const { return swapChain_->aspectRatio(); }
    bool isFrameInProgress() const { return isFrameStarted_; }

    VkCommandBuffer currentCommandBuffer() const {
        assert(isFrameStarted_ && "cannot get command buffer when frame not in progress");
        return commandBuffers_[currentFrameIndex_];
    }

    int frameIndex() const {
        assert(isFrameStarted_ && "cannot get frame index when frame not in progress");
        return currentFrameIndex_;
    }

    VkCommandBuffer beginFrame();
    void endFrame();
    void beginSwapChainRenderPass(VkCommandBuffer commandBuffer);
    void endSwapChainRenderPass(VkCommandBuffer commandBuffer);

private:
    void createCommandBuffers();
    void freeCommandBuffers();
    void recreateSwapChain();

    Window& window_;
    Device& device_;
    std::unique_ptr<SwapChain> swapChain_;
    std::vector<VkCommandBuffer> commandBuffers_;

    uint32_t currentImageIndex_ = 0;
    int currentFrameIndex_ = 0;
    bool isFrameStarted_ = false;
};

}  // namespace engine
