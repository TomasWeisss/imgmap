#include <GLFW/glfw3.h>
#include <iostream>
#include <print>

#include "Data/MappedFile.h"
#include "Data/Formats.h"
#include "Data/RecordFile.h"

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
    VkInstanceCreateInfo instanceCreateInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = &debugInfo,
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = static_cast<uint32_t>(requestedLayers.size()),
        .ppEnabledLayerNames = requestedLayers.data(),
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };
    VkInstance vulkanInstance = nullptr;
    if (vkCreateInstance(&instanceCreateInfo, nullptr, &vulkanInstance) != VK_SUCCESS)
    {
        LOG_ERROR("Could not create Vulkan instance.");
        return EXIT_FAILURE;
    }

    volkLoadInstance(vulkanInstance);

    // Window
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow* window = glfwCreateWindow(1600, 900, APP_NAME, nullptr, nullptr);

    VkSurfaceKHR surface;
    if (glfwCreateWindowSurface(vulkanInstance, window, nullptr, &surface) != VK_SUCCESS)
    {
        LOG_ERROR("Failed to create Vulkan surface.");
        return EXIT_FAILURE;
    }

    // Reader test
    auto items = RecordFile<format::ItemRecord>::Open("data/items.bin");
    auto layout = RecordFile<format::LayoutRecord>::Open("data/layout.bin");
    if (items.has_value() && layout.has_value())
    {
        auto records = items.value().Records();
        auto layouts = layout.value().Records();
        if (records.size() != layouts.size())
        {
            LOG_ERROR("Items and layout record counts do not match.");
            return EXIT_FAILURE;
        }
        LOG("Items records: {}", records.size());
        LOG("Layout records: {}", layouts.size());

        auto readCount = std::min(records.size(), std::size_t{ 10 });
        for (size_t i = 0; i < readCount; i++)
        {
            const auto& r = records[i];
            const auto& l = layouts[i];
            LOG("Image {}: size {}x{}, path: {}, X: {}, Y: {}", i, r.Width, r.Height, items->StringAt(r.PathStringOffset), l.X, l.Y);
        }
    }
    else
    {
        if (!items.has_value())
            LOG_ERROR(items.error());
        if (!layout.has_value())
            LOG_ERROR(layout.error());
    }


    // while (!glfwWindowShouldClose(window))
    // {
    //
    // };

    // Shutdown
    vkDestroySurfaceKHR(vulkanInstance, surface, nullptr);
    if (vulkanInstance)
        vkDestroyInstance(vulkanInstance, nullptr);

    volkFinalize();

    return EXIT_SUCCESS;
}
