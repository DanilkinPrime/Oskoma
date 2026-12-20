#include "engine/Buffer.h"

#include <cstring>

namespace engine {

Buffer::Buffer(Device& device, VkDeviceSize instanceSize, uint32_t instanceCount,
               VkBufferUsageFlags usageFlags, VkMemoryPropertyFlags memoryPropertyFlags)
    : device_(device), instanceSize_(instanceSize), instanceCount_(instanceCount) {
    bufferSize_ = instanceSize_ * instanceCount_;
    device_.createBuffer(bufferSize_, usageFlags, memoryPropertyFlags, buffer_, memory_);
}

Buffer::~Buffer() {
    unmap();
    vkDestroyBuffer(device_.device(), buffer_, nullptr);
    vkFreeMemory(device_.device(), memory_, nullptr);
}

VkResult Buffer::map(VkDeviceSize size, VkDeviceSize offset) {
    return vkMapMemory(device_.device(), memory_, offset, size, 0, &mapped_);
}

void Buffer::unmap() {
    if (mapped_) {
        vkUnmapMemory(device_.device(), memory_);
        mapped_ = nullptr;
    }
}

void Buffer::writeToBuffer(void* data, VkDeviceSize size, VkDeviceSize offset) {
    if (size == VK_WHOLE_SIZE) {
        std::memcpy(mapped_, data, bufferSize_);
    } else {
        char* memOffset = reinterpret_cast<char*>(mapped_) + offset;
        std::memcpy(memOffset, data, size);
    }
}

VkDescriptorBufferInfo Buffer::descriptorInfo(VkDeviceSize size, VkDeviceSize offset) {
    return VkDescriptorBufferInfo{buffer_, offset, size};
}

}  // namespace engine
