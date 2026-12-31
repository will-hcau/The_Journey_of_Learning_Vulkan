#pragma once

#include <vector>

#include <vulkan/vulkan_raii.hpp>

#include "device.hpp"
#include "window.hpp"

/**
 * @brief Owns the swap chain and image views used for presentation.
 *
 * The swap chain depends on the selected device, presentation surface,
 * and window framebuffer dimensions.
 */
class Swapchain
{
public:
    /** @brief Creates a swap chain using the best supported surface options. */
    Swapchain(const Device&, const vk::raii::SurfaceKHR&, const Window&);
    /** @brief Rebuilds image views and the swap chain, retiring the old handle safely. */
    void recreate();

    vk::Format imageFormat() const { return _imageFormat; }
    const std::vector<vk::Image>& images() const { return _images; }
    const std::vector<vk::raii::ImageView>& imageViews() const { return _imageViews; }

    vk::Extent2D extent() const { return _extent; }
    const vk::raii::SwapchainKHR& handle() const { return _swapchain; }

private:
    struct Support
    {
        vk::SurfaceCapabilitiesKHR capabilities;
        std::vector<vk::SurfaceFormatKHR> formats;
        std::vector<vk::PresentModeKHR> modes;
    };

    Support query() const;

    vk::SurfaceFormatKHR chooseFormat(const std::vector<vk::SurfaceFormatKHR>&) const;
    vk::PresentModeKHR chooseMode(const std::vector<vk::PresentModeKHR>&) const;
    vk::Extent2D chooseExtent(const vk::SurfaceCapabilitiesKHR&) const;

    void create();

    const Device& _device;
    const vk::raii::SurfaceKHR& _surface;
    const Window& _window;

    vk::raii::SwapchainKHR _swapchain = nullptr;
    std::vector<vk::Image> _images;
    std::vector<vk::raii::ImageView> _imageViews;
    vk::Format _imageFormat = vk::Format::eUndefined;
    vk::Extent2D _extent{};
};
