#include "engine/Texture.h"
#include "engine/Buffer.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <stdexcept>

namespace engine {

Texture::Texture(Device& device, const std::string& filepath) : device_(device) {
    int width, height, channels;
    stbi_uc* pixels = stbi_load(filepath.c_str(), &width, &height, &channels, STBI_rgb_alpha);
    if (!pixels) {
        throw std::runtime_error("failed to load texture image: " + filepath);
    }
    createFromPixels(pixels, width, height);
    stbi_image_free(pixels);
    createSampler();
}

Texture::Texture(Device& device, uint8_t r, uint8_t g, uint8_t b, uint8_t a) : device_(device) {
    unsigned char pixel[4] = {r, g, b, a};
    createFromPixels(pixel, 1, 1);
    createSampler();
}

Texture::~Texture() {
    vkDestroySampler(device_.device(), sampler_, nullptr);
    vkDestroyImageView(device_.device(), imageView_, nullptr);
    vkDestroyImage(device_.device(), image_, nullptr);
    vkFreeMemory(device_.device(), imageMemory_, nullptr);
}

void Texture::createFromPixels(const unsigned char* pixels, int width, int height) {
    VkDeviceSize imageSize = static_cast<VkDeviceSize>(width) * height * 4;

    Buffer stagingBuffer(device_, imageSize, 1, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    stagingBuffer.map();
    stagingBuffer.writeToBuffer((void*)pixels, imageSize);

    VkFormat format = VK_FORMAT_R8G8B8A8_SRGB;

    device_.createImage(width, height, format, VK_IMAGE_TILING_OPTIMAL,
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                         VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, image_, imageMemory_);

    device_.transitionImageLayout(image_, format, VK_IMAGE_LAYOUT_UNDEFINED,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    device_.copyBufferToImage(stagingBuffer.buffer(), image_, static_cast<uint32_t>(width),
                               static_cast<uint32_t>(height));
    device_.transitionImageLayout(image_, format, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    imageView_ = device_.createImageView(image_, format, VK_IMAGE_ASPECT_COLOR_BIT);
}

void Texture::createSampler() {
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    samplerInfo.anisotropyEnable = VK_TRUE;
    samplerInfo.maxAnisotropy = device_.properties.limits.maxSamplerAnisotropy;
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable = VK_FALSE;
    samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

    if (vkCreateSampler(device_.device(), &samplerInfo, nullptr, &sampler_) != VK_SUCCESS) {
        throw std::runtime_error("failed to create texture sampler");
    }
}

}  // namespace engine
