#include "engine/Descriptors.h"

#include <cassert>
#include <stdexcept>

namespace engine {

// ---------------------------------------------------------------------------
// DescriptorSetLayout
// ---------------------------------------------------------------------------

DescriptorSetLayout::Builder& DescriptorSetLayout::Builder::addBinding(
    uint32_t binding, VkDescriptorType descriptorType, VkShaderStageFlags stageFlags, uint32_t count) {
    assert(bindings_.count(binding) == 0 && "binding already in use");
    VkDescriptorSetLayoutBinding layoutBinding{};
    layoutBinding.binding = binding;
    layoutBinding.descriptorType = descriptorType;
    layoutBinding.descriptorCount = count;
    layoutBinding.stageFlags = stageFlags;
    bindings_[binding] = layoutBinding;
    return *this;
}

std::unique_ptr<DescriptorSetLayout> DescriptorSetLayout::Builder::build() const {
    return std::make_unique<DescriptorSetLayout>(device_, bindings_);
}

DescriptorSetLayout::DescriptorSetLayout(Device& device,
                                          std::unordered_map<uint32_t, VkDescriptorSetLayoutBinding> bindings)
    : device_(device), bindings_(std::move(bindings)) {
    std::vector<VkDescriptorSetLayoutBinding> setLayoutBindings{};
    for (auto& kv : bindings_) setLayoutBindings.push_back(kv.second);

    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = static_cast<uint32_t>(setLayoutBindings.size());
    layoutInfo.pBindings = setLayoutBindings.data();

    if (vkCreateDescriptorSetLayout(device_.device(), &layoutInfo, nullptr, &layout_) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor set layout");
    }
}

DescriptorSetLayout::~DescriptorSetLayout() {
    vkDestroyDescriptorSetLayout(device_.device(), layout_, nullptr);
}

// ---------------------------------------------------------------------------
// DescriptorPool
// ---------------------------------------------------------------------------

DescriptorPool::Builder& DescriptorPool::Builder::addPoolSize(VkDescriptorType descriptorType,
                                                                uint32_t count) {
    poolSizes_.push_back({descriptorType, count});
    return *this;
}

DescriptorPool::Builder& DescriptorPool::Builder::setMaxSets(uint32_t count) {
    maxSets_ = count;
    return *this;
}

std::unique_ptr<DescriptorPool> DescriptorPool::Builder::build() const {
    return std::make_unique<DescriptorPool>(device_, maxSets_, poolSizes_);
}

DescriptorPool::DescriptorPool(Device& device, uint32_t maxSets,
                                const std::vector<VkDescriptorPoolSize>& poolSizes)
    : device_(device) {
    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    poolInfo.maxSets = maxSets;
    poolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;

    if (vkCreateDescriptorPool(device_.device(), &poolInfo, nullptr, &pool_) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor pool");
    }
}

DescriptorPool::~DescriptorPool() { vkDestroyDescriptorPool(device_.device(), pool_, nullptr); }

bool DescriptorPool::allocateDescriptor(VkDescriptorSetLayout layout, VkDescriptorSet& set) const {
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = pool_;
    allocInfo.pSetLayouts = &layout;
    allocInfo.descriptorSetCount = 1;

    return vkAllocateDescriptorSets(device_.device(), &allocInfo, &set) == VK_SUCCESS;
}

// ---------------------------------------------------------------------------
// DescriptorWriter
// ---------------------------------------------------------------------------

DescriptorWriter::DescriptorWriter(DescriptorSetLayout& layout, DescriptorPool& pool)
    : layout_(layout), pool_(pool) {}

DescriptorWriter& DescriptorWriter::writeBuffer(uint32_t binding, VkDescriptorBufferInfo* bufferInfo) {
    auto& bindingDescription = layout_.bindings_[binding];

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.descriptorType = bindingDescription.descriptorType;
    write.dstBinding = binding;
    write.pBufferInfo = bufferInfo;
    write.descriptorCount = 1;
    writes_.push_back(write);
    return *this;
}

DescriptorWriter& DescriptorWriter::writeImage(uint32_t binding, VkDescriptorImageInfo* imageInfo) {
    auto& bindingDescription = layout_.bindings_[binding];

    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.descriptorType = bindingDescription.descriptorType;
    write.dstBinding = binding;
    write.pImageInfo = imageInfo;
    write.descriptorCount = 1;
    writes_.push_back(write);
    return *this;
}

bool DescriptorWriter::build(VkDescriptorSet& set) {
    if (!pool_.allocateDescriptor(layout_.descriptorSetLayout(), set)) return false;
    overwrite(set);
    return true;
}

void DescriptorWriter::overwrite(VkDescriptorSet& set) {
    for (auto& write : writes_) write.dstSet = set;
    vkUpdateDescriptorSets(pool_.device().device(), static_cast<uint32_t>(writes_.size()), writes_.data(),
                            0, nullptr);
}

}  // namespace engine
