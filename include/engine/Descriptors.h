#pragma once

#include "engine/Device.h"

#include <memory>
#include <unordered_map>
#include <vector>

namespace engine {

// Builds a VkDescriptorSetLayout from a fluent list of bindings.
class DescriptorSetLayout {
public:
    class Builder {
    public:
        explicit Builder(Device& device) : device_(device) {}
        Builder& addBinding(uint32_t binding, VkDescriptorType descriptorType,
                             VkShaderStageFlags stageFlags, uint32_t count = 1);
        std::unique_ptr<DescriptorSetLayout> build() const;

    private:
        Device& device_;
        std::unordered_map<uint32_t, VkDescriptorSetLayoutBinding> bindings_{};
    };

    DescriptorSetLayout(Device& device, std::unordered_map<uint32_t, VkDescriptorSetLayoutBinding> bindings);
    ~DescriptorSetLayout();

    DescriptorSetLayout(const DescriptorSetLayout&) = delete;
    DescriptorSetLayout& operator=(const DescriptorSetLayout&) = delete;

    VkDescriptorSetLayout descriptorSetLayout() const { return layout_; }

private:
    Device& device_;
    VkDescriptorSetLayout layout_ = VK_NULL_HANDLE;
    std::unordered_map<uint32_t, VkDescriptorSetLayoutBinding> bindings_;

    friend class DescriptorWriter;
};

// A VkDescriptorPool with a fluent builder, sized for the engine's needs.
class DescriptorPool {
public:
    class Builder {
    public:
        explicit Builder(Device& device) : device_(device) {}
        Builder& addPoolSize(VkDescriptorType descriptorType, uint32_t count);
        Builder& setMaxSets(uint32_t count);
        std::unique_ptr<DescriptorPool> build() const;

    private:
        Device& device_;
        std::vector<VkDescriptorPoolSize> poolSizes_{};
        uint32_t maxSets_ = 1000;
    };

    DescriptorPool(Device& device, uint32_t maxSets, const std::vector<VkDescriptorPoolSize>& poolSizes);
    ~DescriptorPool();

    DescriptorPool(const DescriptorPool&) = delete;
    DescriptorPool& operator=(const DescriptorPool&) = delete;

    bool allocateDescriptor(VkDescriptorSetLayout layout, VkDescriptorSet& set) const;

    Device& device() { return device_; }
    VkDescriptorPool pool() const { return pool_; }

private:
    Device& device_;
    VkDescriptorPool pool_ = VK_NULL_HANDLE;
};

// Writes buffer/image descriptors into a set allocated from a DescriptorPool.
class DescriptorWriter {
public:
    DescriptorWriter(DescriptorSetLayout& layout, DescriptorPool& pool);

    DescriptorWriter& writeBuffer(uint32_t binding, VkDescriptorBufferInfo* bufferInfo);
    DescriptorWriter& writeImage(uint32_t binding, VkDescriptorImageInfo* imageInfo);

    bool build(VkDescriptorSet& set);
    void overwrite(VkDescriptorSet& set);

private:
    DescriptorSetLayout& layout_;
    DescriptorPool& pool_;
    std::vector<VkWriteDescriptorSet> writes_{};
};

}  // namespace engine
