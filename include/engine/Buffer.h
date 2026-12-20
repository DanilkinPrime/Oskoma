#pragma once

#include "engine/Device.h"

namespace engine {

// RAII wrapper around a VkBuffer + its backing VkDeviceMemory. Used for
// vertex buffers, index buffers and per-frame uniform buffers.
class Buffer {
public:
    Buffer(Device& device, VkDeviceSize instanceSize, uint32_t instanceCount,
           VkBufferUsageFlags usageFlags, VkMemoryPropertyFlags memoryPropertyFlags);
    ~Buffer();

    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    VkResult map(VkDeviceSize size = VK_WHOLE_SIZE, VkDeviceSize offset = 0);
    void unmap();
    void writeToBuffer(void* data, VkDeviceSize size = VK_WHOLE_SIZE, VkDeviceSize offset = 0);

    VkBuffer buffer() const { return buffer_; }
    void* mappedMemory() const { return mapped_; }
    VkDeviceSize bufferSize() const { return bufferSize_; }

    VkDescriptorBufferInfo descriptorInfo(VkDeviceSize size = VK_WHOLE_SIZE, VkDeviceSize offset = 0);

private:
    Device& device_;
    void* mapped_ = nullptr;
    VkBuffer buffer_ = VK_NULL_HANDLE;
    VkDeviceMemory memory_ = VK_NULL_HANDLE;

    VkDeviceSize bufferSize_;
    VkDeviceSize instanceSize_;
    uint32_t instanceCount_;
};

}  // namespace engine
