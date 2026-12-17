#include <volk.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <print>
#include <queue>
#include "Vk/vk.h"
#include "Vk/vma.h"

using namespace imgmap;

static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
    const VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData, void*)
{
    if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
        LOG_ERROR(pCallbackData->pMessage);
    else if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
        LOG_WARNING(pCallbackData->pMessage);
    else
        LOG(pCallbackData->pMessage);

    return VK_FALSE;
}

int main(int argc, char** argv)
{
    std::println("Starting {}...", APP_NAME);

    // Volk
    if (volkInitialize() != VK_SUCCESS)
    {
        LOG_ERROR("Could not initialize volk.");
        return EXIT_FAILURE;
    }

    // GLFW
    glfwInitVulkanLoader(vkGetInstanceProcAddr);
    glfwInit();
    if (glfwVulkanSupported() != GLFW_TRUE)
    {
        LOG_ERROR("GLFW does not have Vulkan support.");
        return EXIT_FAILURE;
    }

    // Vulkan
    VkApplicationInfo appInfo{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = APP_NAME,
        .apiVersion = VK_API_VERSION_1_4
    };

    // Extensions
    std::vector extensions{ VK_EXT_DEBUG_UTILS_EXTENSION_NAME };
    uint32_t glfwExtensionCount;
    const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
    if (glfwExtensions == nullptr)
    {
        LOG_ERROR("Could not get required extensions for GLFW.");
        return EXIT_FAILURE;
    }
    extensions.append_range(std::span(glfwExtensions, glfwExtensionCount));
    LOG("Vulkan extensions: {}", extensions);

    // Layers
    std::vector requestedLayers{
        "VK_LAYER_KHRONOS_validation",
    };

    VkDebugUtilsMessengerCreateInfoEXT debugInfo{
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = debugCallback
    };

    // Create instance
    auto createRes = vk::CreateInstance(appInfo, requestedLayers, extensions, &debugInfo);
    if (!createRes.has_value())
    {
        LOG_ERROR("Could not create Vulkan instance ({}).", createRes.error());
        return EXIT_FAILURE;
    }
    auto vkInstance = createRes.value();
    volkLoadInstance(vkInstance);

    // Pick physical device
    auto physicalDevicesRes = vk::EnumeratePhysicalDevices(vkInstance);
    if (!physicalDevicesRes.has_value())
    {
        LOG_ERROR("Could not enumerate Vulkan devices ({}).", physicalDevicesRes.error());
        return EXIT_FAILURE;
    }
    std::string devicesString;
    for (auto device: physicalDevicesRes.value())
    {
        auto deviceProperties = vk::GetDevicePhysicalProperties2(device);
        devicesString += std::format("{} (API {}), ", deviceProperties.properties.deviceName, deviceProperties.properties.apiVersion);
    }
    LOG("Physical devices: {}", devicesString);
    auto physicalDevice = physicalDevicesRes.value()[0];

    // Pick queue family
    auto queueFamilies = vk::GetPhysicalDeviceQueueFamilyProperties(physicalDevice);
    u32 queueFamily = 0;
    for (u32 i = 0; i < queueFamilies.size(); i++)
    {
        if (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
        {
            queueFamily = i;
            break;
        }
    }
    if (glfwGetPhysicalDevicePresentationSupport(vkInstance, physicalDevice, queueFamily) != GLFW_TRUE)
    {
        LOG_ERROR("Failed to get presentation support.");
        return EXIT_FAILURE;
    }

    // Create device and queue
    const float qfPriorities{ 1.0f };
    VkDeviceQueueCreateInfo queueCreateInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = queueFamily,
        .queueCount = 1,
        .pQueuePriorities = &qfPriorities,
    };

    VkPhysicalDeviceFeatures vk10features{};
    VkPhysicalDeviceVulkan12Features vk12Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .descriptorIndexing = true,
        .shaderSampledImageArrayNonUniformIndexing = true,
        .descriptorBindingVariableDescriptorCount = true,
        .runtimeDescriptorArray = true,
        .bufferDeviceAddress = true
    };
    VkPhysicalDeviceVulkan13Features vk13Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = &vk12Features,
        .synchronization2 = true,
        .dynamicRendering = true
    };

    const std::vector deviceExtensions{ VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    VkDeviceCreateInfo deviceCreateInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &vk13Features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queueCreateInfo,
        .enabledExtensionCount = static_cast<u32>(deviceExtensions.size()),
        .ppEnabledExtensionNames = deviceExtensions.data(),
        .pEnabledFeatures = &vk10features
    };
    auto deviceRes = vk::CreateDevice(physicalDevice, deviceCreateInfo);
    if (!deviceRes.has_value())
    {
        LOG_ERROR("Failed to create logical device ({}).", deviceRes.error());
        return EXIT_FAILURE;
    }
    auto device = deviceRes.value();
    auto queue = vk::GetDeviceQueue(device, queueFamily, 0);

    // VMA
    VmaAllocatorCreateInfo allocatorCreateInfo{
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = physicalDevice,
        .device = device,
        .instance = vkInstance,
        .vulkanApiVersion = VK_API_VERSION_1_4
    };
    auto allocatorRes = vma::CreateAllocator(allocatorCreateInfo);
    if (!allocatorRes.has_value())
    {
        LOG_ERROR("Failed to create allocator ({}).", allocatorRes.error());
        return EXIT_FAILURE;
    }
    auto allocator = allocatorRes.value();

    // Window
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow* window = glfwCreateWindow(1600, 900, APP_NAME, nullptr, nullptr);

    VkSurfaceKHR surface;
    if (auto vkRes = glfwCreateWindowSurface(vkInstance, window, nullptr, &surface); vkRes != VK_SUCCESS)
    {
        LOG_ERROR("Failed to create Vulkan surface ({}).", vkRes);
        return EXIT_FAILURE;
    }

    // Surface and swapchain
    auto surfaceCapabilitiesRes = vk::GetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface);
    if (!surfaceCapabilitiesRes.has_value())
    {
        LOG_ERROR("Failed to get surface capabilities ({}).", surfaceCapabilitiesRes.error());
        return EXIT_FAILURE;
    }
    auto surfaceCapabilities = surfaceCapabilitiesRes.value();
    VkExtent2D swapchainExtent{ surfaceCapabilities.currentExtent };
    if (surfaceCapabilities.currentExtent.width == 0xFFFFFFFF)
        swapchainExtent = { .width = static_cast<u32>(1600), .height = static_cast<u32>(900) };

    const VkFormat imageFormat{ VK_FORMAT_B8G8R8A8_SRGB };
    VkSwapchainCreateInfoKHR swapchainCreateInfo{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = surface,
        .minImageCount = surfaceCapabilities.minImageCount,
        .imageFormat = imageFormat,
        .imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR,
        .imageExtent = swapchainExtent,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
    };
    auto swapchainRes = vk::CreateSwapchainKHR(device, swapchainCreateInfo);
    if (!swapchainRes.has_value())
    {
        LOG_ERROR("Failed to create swapchain ({}).", swapchainRes.error());
        return EXIT_FAILURE;
    }
    auto swapchain = swapchainRes.value();

    auto swapchainImagesRes = vk::GetSwapchainImagesKHR(device, swapchain);
    if (!swapchainImagesRes.has_value())
    {
        LOG_ERROR("Failed to get swapchain images ({}).", swapchainImagesRes.error());
        return EXIT_FAILURE;
    }
    auto swapchainImages = swapchainImagesRes.value();


    // while (!glfwWindowShouldClose(window))
    // {
    //
    // };

    // Shutdown
    vk::DestroySwapchainKHR(device, swapchain);
    vk::DestroySurfaceKHR(vkInstance, surface);
    vk::DestroyDevice(device);
    vk::DestroyInstance(vkInstance);

    volkFinalize();

    return EXIT_SUCCESS;
}
