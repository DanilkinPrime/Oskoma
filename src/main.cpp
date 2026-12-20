#include "engine/Buffer.h"
#include "engine/Camera.h"
#include "engine/Descriptors.h"
#include "engine/Device.h"
#include "engine/GameObject.h"
#include "engine/Model.h"
#include "engine/Pipeline.h"
#include "engine/Renderer.h"
#include "engine/Texture.h"
#include "engine/Window.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

#include <GLFW/glfw3.h>

#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

#ifndef ENGINE_SHADER_DIR
#define ENGINE_SHADER_DIR "shaders/"
#endif
#ifndef ENGINE_ASSET_DIR
#define ENGINE_ASSET_DIR "assets/"
#endif

namespace engine {

// Must match the `GlobalUbo` block in shader.vert / shader.frag exactly,
// including std140 padding.
struct GlobalUbo {
    glm::mat4 view{1.0f};
    glm::mat4 projection{1.0f};
    glm::vec4 ambientLightColor{1.0f, 1.0f, 1.0f, 0.08f};  // rgb, intensity
    alignas(16) glm::vec3 directionalLightDir{-0.5f, -1.0f, -0.3f};
    glm::vec4 directionalLightColor{1.0f, 0.96f, 0.88f, 0.9f};  // rgb, intensity
    alignas(16) glm::vec3 pointLightPosition{2.0f, 2.5f, 2.0f};
    glm::vec4 pointLightColor{0.4f, 0.6f, 1.0f, 6.0f};  // rgb, intensity
};

struct PushConstantData {
    glm::mat4 modelMatrix{1.0f};
    glm::mat4 normalMatrix{1.0f};
};

// Top-level application: owns every engine subsystem and runs the main
// loop. Builds a small demo scene (textured ground plane + several
// rotating cubes) so the renderer, lighting and camera can all be seen
// working together.
class App {
public:
    App() {
        globalSetLayout_ = DescriptorSetLayout::Builder(device_)
                                .addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                                            VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT)
                                .build();

        textureSetLayout_ = DescriptorSetLayout::Builder(device_)
                                 .addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                                             VK_SHADER_STAGE_FRAGMENT_BIT)
                                 .build();

        globalPool_ = DescriptorPool::Builder(device_)
                          .setMaxSets(SwapChain::kMaxFramesInFlight + 64)
                          .addPoolSize(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, SwapChain::kMaxFramesInFlight)
                          .addPoolSize(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 64)
                          .build();

        for (int i = 0; i < SwapChain::kMaxFramesInFlight; i++) {
            uboBuffers_[i] = std::make_unique<Buffer>(device_, sizeof(GlobalUbo), 1,
                                                       VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                                       VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            uboBuffers_[i]->map();

            auto bufferInfo = uboBuffers_[i]->descriptorInfo();
            DescriptorWriter(*globalSetLayout_, *globalPool_)
                .writeBuffer(0, &bufferInfo)
                .build(globalDescriptorSets_[i]);
        }

        createPipelineLayout();
        createPipeline();
        loadGameObjects();

        camera_.setPerspective(glm::radians(60.0f), renderer_.aspectRatio(), 0.1f, 100.0f);
    }

    ~App() { vkDestroyPipelineLayout(device_.device(), pipelineLayout_, nullptr); }

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    void run() {
        double lastTime = glfwGetTime();

        while (!window_.shouldClose()) {
            glfwPollEvents();

            double now = glfwGetTime();
            float deltaSeconds = static_cast<float>(now - lastTime);
            lastTime = now;

            camera_.update(window_, deltaSeconds);
            camera_.setPerspective(glm::radians(60.0f), renderer_.aspectRatio(), 0.1f, 100.0f);

            updateScene(deltaSeconds);

            if (VkCommandBuffer commandBuffer = renderer_.beginFrame()) {
                int frameIndex = renderer_.frameIndex();

                GlobalUbo ubo{};
                ubo.view = camera_.viewMatrix();
                ubo.projection = camera_.projectionMatrix();
                uboBuffers_[frameIndex]->writeToBuffer(&ubo);

                renderer_.beginSwapChainRenderPass(commandBuffer);
                renderGameObjects(commandBuffer, frameIndex);
                renderer_.endSwapChainRenderPass(commandBuffer);
                renderer_.endFrame();
            }
        }

        vkDeviceWaitIdle(device_.device());
    }

private:
    void createPipelineLayout() {
        VkPushConstantRange pushConstantRange{};
        pushConstantRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        pushConstantRange.offset = 0;
        pushConstantRange.size = sizeof(PushConstantData);

        std::array<VkDescriptorSetLayout, 2> setLayouts = {globalSetLayout_->descriptorSetLayout(),
                                                             textureSetLayout_->descriptorSetLayout()};

        VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
        pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipelineLayoutInfo.setLayoutCount = static_cast<uint32_t>(setLayouts.size());
        pipelineLayoutInfo.pSetLayouts = setLayouts.data();
        pipelineLayoutInfo.pushConstantRangeCount = 1;
        pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;

        if (vkCreatePipelineLayout(device_.device(), &pipelineLayoutInfo, nullptr, &pipelineLayout_) !=
            VK_SUCCESS) {
            throw std::runtime_error("failed to create pipeline layout");
        }
    }

    void createPipeline() {
        PipelineConfigInfo pipelineConfig{};
        Pipeline::defaultPipelineConfigInfo(pipelineConfig);
        pipelineConfig.bindingDescriptions = Model::Vertex::bindingDescriptions();
        pipelineConfig.attributeDescriptions = Model::Vertex::attributeDescriptions();
        pipelineConfig.renderPass = renderer_.swapChainRenderPass();
        pipelineConfig.pipelineLayout = pipelineLayout_;

        pipeline_ = std::make_unique<Pipeline>(device_, ENGINE_SHADER_DIR "shader.vert.spv",
                                                ENGINE_SHADER_DIR "shader.frag.spv", pipelineConfig);
    }

    void loadGameObjects() {
        std::shared_ptr<Model> cubeModel = Model::createCube(device_);
        std::shared_ptr<Model> planeModel = Model::createPlane(device_, 12.0f);

        auto redTexture = std::make_shared<Texture>(device_, 210, 90, 70, 255);
        auto greenTexture = std::make_shared<Texture>(device_, 90, 200, 110, 255);
        auto blueTexture = std::make_shared<Texture>(device_, 80, 130, 220, 255);
        auto groundTexture = std::make_shared<Texture>(device_, 120, 120, 130, 255);

        auto makeDescriptorSet = [&](Texture& texture) {
            VkDescriptorSet set;
            auto imageInfo = texture.descriptorInfo();
            DescriptorWriter(*textureSetLayout_, *globalPool_).writeImage(0, &imageInfo).build(set);
            return set;
        };

        // Ground plane.
        {
            GameObject ground{planeModel, groundTexture};
            ground.transform.translation = {0.0f, 0.0f, 0.0f};
            ground.descriptorSet = makeDescriptorSet(*groundTexture);
            gameObjects_.push_back(std::move(ground));
        }

        // A few cubes with different colors, positions and spin rates.
        struct CubeSpec {
            glm::vec3 position;
            std::shared_ptr<Texture> texture;
            float spinSpeed;
        };
        std::vector<CubeSpec> cubes = {
            {{-2.0f, 0.5f, 0.0f}, redTexture, 0.6f},
            {{0.0f, 0.5f, 0.0f}, greenTexture, -0.4f},
            {{2.0f, 0.5f, 0.0f}, blueTexture, 0.9f},
            {{0.0f, 0.5f, -2.2f}, redTexture, -0.7f},
        };

        for (auto& spec : cubes) {
            GameObject cube{cubeModel, spec.texture};
            cube.transform.translation = spec.position;
            cube.transform.scale = {1.0f, 1.0f, 1.0f};
            cube.descriptorSet = makeDescriptorSet(*spec.texture);
            spinSpeeds_.push_back(spec.spinSpeed);
            gameObjects_.push_back(std::move(cube));
        }
    }

    void updateScene(float deltaSeconds) {
        // Object 0 is the static ground plane; the rest are the spinning cubes.
        for (size_t i = 1; i < gameObjects_.size(); i++) {
            gameObjects_[i].transform.rotation.y += spinSpeeds_[i - 1] * deltaSeconds;
        }
    }

    void renderGameObjects(VkCommandBuffer commandBuffer, int frameIndex) {
        pipeline_->bind(commandBuffer);

        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1,
                                 &globalDescriptorSets_[frameIndex], 0, nullptr);

        for (auto& gameObject : gameObjects_) {
            vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 1, 1,
                                     &gameObject.descriptorSet, 0, nullptr);

            PushConstantData push{};
            push.modelMatrix = gameObject.transform.mat4();
            push.normalMatrix = glm::mat4(gameObject.transform.normalMatrix());

            vkCmdPushConstants(commandBuffer, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0,
                                sizeof(PushConstantData), &push);

            gameObject.model().bind(commandBuffer);
            gameObject.model().draw(commandBuffer);
        }
    }

    Window window_{1280, 720, "VkEngine"};
    Device device_{window_};
    Renderer renderer_{window_, device_};

    std::unique_ptr<DescriptorSetLayout> globalSetLayout_;
    std::unique_ptr<DescriptorSetLayout> textureSetLayout_;
    std::unique_ptr<DescriptorPool> globalPool_;

    std::array<std::unique_ptr<Buffer>, SwapChain::kMaxFramesInFlight> uboBuffers_;
    std::array<VkDescriptorSet, SwapChain::kMaxFramesInFlight> globalDescriptorSets_{};

    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    std::unique_ptr<Pipeline> pipeline_;

    Camera camera_{};
    std::vector<GameObject> gameObjects_;
    std::vector<float> spinSpeeds_;
};

}  // namespace engine

int main() {
    try {
        engine::App app{};
        app.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
