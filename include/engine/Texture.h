#pragma once

#include "engine/Device.h"

#include <string>

namespace engine {

// A 2D texture: device image + image view + sampler, loaded from disk
// with stb_image. Also provides a 1x1 solid-color fallback texture for
// objects that don't have an image.
class Texture {
public:
    Texture(Device& device, const std::string& filepath);
    Texture(Device& device, uint8_t r, uint8_t g, uint8_t b, uint8_t a);  // solid color
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    VkImageView imageView() const { return imageView_; }
    VkSampler sampler() const { return sampler_; }
    VkDescriptorImageInfo descriptorInfo() const {
        return VkDescriptorImageInfo{sampler_, imageView_, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    }

private:
    void createFromPixels(const unsigned char* pixels, int width, int height);
    void createSampler();

    Device& device_;
    VkImage image_ = VK_NULL_HANDLE;
    VkDeviceMemory imageMemory_ = VK_NULL_HANDLE;
    VkImageView imageView_ = VK_NULL_HANDLE;
    VkSampler sampler_ = VK_NULL_HANDLE;
};

}  // namespace engine
