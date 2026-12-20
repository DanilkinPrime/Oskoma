#pragma once

#include "engine/Device.h"

#include <memory>
#include <vector>

namespace engine {

// Owns the swapchain images, the depth buffer, the render pass and the
// framebuffers, plus the per-frame synchronization primitives.
class SwapChain {
public:
    static constexpr int kMaxFramesInFlight = 2;

    SwapChain(Device& device, VkExtent2D windowExtent);
    SwapChain(Device& device, VkExtent2D windowExtent, std::shared_ptr<SwapChain> previous);
    ~SwapChain();

    SwapChain(const SwapChain&) = delete;
    SwapChain& operator=(const SwapChain&) = delete;

    VkFramebuffer framebuffer(int index) const { return framebuffers_[index]; }
    VkRenderPass renderPass() const { return renderPass_; }
    VkExtent2D extent() const { return extent_; }
    uint32_t imageCount() const { return static_cast<uint32_t>(images_.size()); }
    float aspectRatio() const {
        return static_cast<float>(extent_.width) / static_cast<float>(extent_.height);
    }

    VkResult acquireNextImage(uint32_t* imageIndex);
    VkResult submitCommandBuffers(const VkCommandBuffer* buffers, uint32_t* imageIndex);

    bool compareSwapFormats(const SwapChain& other) const {
        return other.depthFormat_ == depthFormat_ && other.imageFormat_ == imageFormat_;
    }

private:
    void init();
    void createSwapChain();
    void createImageViews();
    void createRenderPass();
    void createDepthResources();
    void createFramebuffers();
    void createSyncObjects();

    VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& formats);
    VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& modes);
    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities);

    VkFormat imageFormat_;
    VkFormat depthFormat_;
    VkExtent2D extent_;

    std::vector<VkFramebuffer> framebuffers_;
    VkRenderPass renderPass_ = VK_NULL_HANDLE;

    std::vector<VkImage> depthImages_;
    std::vector<VkDeviceMemory> depthImageMemorys_;
    std::vector<VkImageView> depthImageViews_;
    std::vector<VkImage> images_;
    std::vector<VkImageView> imageViews_;

    Device& device_;
    VkExtent2D windowExtent_;

    VkSwapchainKHR swapChain_ = VK_NULL_HANDLE;
    std::shared_ptr<SwapChain> oldSwapChain_;

    std::vector<VkSemaphore> imageAvailableSemaphores_;
    std::vector<VkSemaphore> renderFinishedSemaphores_;
    std::vector<VkFence> inFlightFences_;
    std::vector<VkFence> imagesInFlight_;
    size_t currentFrame_ = 0;
};

}  // namespace engine
