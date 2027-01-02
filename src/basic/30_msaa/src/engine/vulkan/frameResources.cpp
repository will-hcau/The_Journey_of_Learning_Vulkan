#include "frameResources.hpp"

#include "camera.hpp"

FrameResources::FrameResources(const Device& device)
    : _uniforms(device, sizeof(CameraMatrices)),
      _imageAvailable(device.logicalDevice(), vk::SemaphoreCreateInfo{}),
      // The first frame must be able to reuse the slot without waiting for a submission.
      _fence(device.logicalDevice(), vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled})
{
}
