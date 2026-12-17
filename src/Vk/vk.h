#pragma once
#include <expected>
#include <volk.h>
#include <vulkan/vk_enum_string_helper.h>
#include <vulkan/utility/vk_format_utils.h>

#include "vulkan/utility/vk_struct_helper.hpp"

namespace vk {

template<class T>
using Result = std::expected<T, VkResult>;

template<class F>
struct FnTraits;

template<class R, class... Params>
struct FnTraits<R (VKAPI_PTR*)(Params...)>
{
    using Return = R;
    using List = std::tuple<Params...>;
    using Last = std::tuple_element_t<sizeof...(Params) - 1, List>;
    using Out = std::remove_pointer_t<Last>;
};

template<auto& Fn>
using FnTraitsOf = FnTraits<std::remove_cvref_t<decltype(Fn)> >;


template<auto& Fn, class... Args>
auto GetArray(Args... args)
{
    using Traits = FnTraitsOf<Fn>;

    uint32_t count;
    if constexpr (std::is_void_v<typename Traits::Return>)
    {
        Fn(args..., &count, nullptr);
        std::vector<typename Traits::Out> elements(count);
        Fn(args..., &count, elements.data());

        return elements;
    }
    else
    {
        using Return = Result<std::vector<typename Traits::Out> >;
        auto res = Fn(args..., &count, nullptr);
        if (res != VK_SUCCESS)
            return Return{ std::unexpect, res };
        std::vector<typename Traits::Out> elements(count);

        res = Fn(args..., &count, elements.data());
        if (res != VK_SUCCESS)
            return Return{ std::unexpect, res };

        return Return{ std::move(elements) };
    }
}

// Does not support .pNext
template<auto& Fn, class... Args>
auto Get(Args... args)
{
    using Traits = FnTraitsOf<Fn>;
    using StructType = Traits::Out;

    auto outStruct = vku::InitStruct<StructType>(nullptr);

    if constexpr (std::is_void_v<typename Traits::Return>)
    {
        Fn(args..., &outStruct);
        return outStruct;
    }
    else
    {
        using Return = Result<StructType>;

        auto res = Fn(args..., &outStruct);
        if (res != VK_SUCCESS)
            return Return{ std::unexpect, res };

        return Return{ outStruct };
    }
}


[[nodiscard]] inline Result<VkInstance> CreateInstance(VkApplicationInfo appInfo, std::span<const char*> layers, std::span<const char*> extensions, const void* next)
{
    VkInstanceCreateInfo instanceCreateInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext = next,
        .pApplicationInfo = &appInfo,
        .enabledLayerCount = static_cast<uint32_t>(layers.size()),
        .ppEnabledLayerNames = layers.data(),
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };

    VkInstance vulkanInstance = nullptr;
    auto res = vkCreateInstance(&instanceCreateInfo, nullptr, &vulkanInstance);
    if (res != VK_SUCCESS)
        return std::unexpected(res);

    return vulkanInstance;
}

[[nodiscard]] inline Result<VkDevice> CreateDevice(VkPhysicalDevice physicalDevice, VkDeviceCreateInfo createInfo)
{
    VkDevice device{};
    auto res = vkCreateDevice(physicalDevice, &createInfo, nullptr, &device);
    if (res != VK_SUCCESS)
        return std::unexpected(res);

    return device;
}

inline void DestroyDevice(VkDevice device)
{
    vkDestroyDevice(device, nullptr);
}

[[nodiscard]] inline Result<VkSurfaceCapabilitiesKHR> GetPhysicalDeviceSurfaceCapabilitiesKHR(VkPhysicalDevice physicalDevice, VkSurfaceKHR surface)
{
    VkSurfaceCapabilitiesKHR surfaceCapabilities{};
    auto res = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &surfaceCapabilities);
    if (res != VK_SUCCESS)
        return std::unexpected(res);

    return surfaceCapabilities;
}

inline void DestroyInstance(VkInstance instance)
{
    vkDestroyInstance(instance, nullptr);
}

[[nodiscard]] inline Result<std::vector<VkPhysicalDevice> > EnumeratePhysicalDevices(VkInstance instance)
{
    return GetArray<vkEnumeratePhysicalDevices>(instance);
}

[[nodiscard]] inline VkPhysicalDeviceProperties2 GetDevicePhysicalProperties2(VkPhysicalDevice device)
{
    return Get<vkGetPhysicalDeviceProperties2>(device);
}

[[nodiscard]] inline std::vector<VkQueueFamilyProperties> GetPhysicalDeviceQueueFamilyProperties(VkPhysicalDevice device)
{
    return GetArray<vkGetPhysicalDeviceQueueFamilyProperties>(device);
}

[[nodiscard]] inline VkQueue GetDeviceQueue(VkDevice device, uint32_t queueFamilyIndex, uint32_t queueIndex)
{
    VkQueue queue{};
    vkGetDeviceQueue(device, queueFamilyIndex, queueIndex, &queue);
    return queue;
}


// Swapchain
[[nodiscard]] inline Result<VkSwapchainKHR> CreateSwapchainKHR(VkDevice device, VkSwapchainCreateInfoKHR createInfo)
{
    VkSwapchainKHR swapchain{};
    auto res = vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapchain);
    if (res != VK_SUCCESS)
        return std::unexpected(res);

    return swapchain;
}

[[nodiscard]] inline Result<std::vector<VkImage> > GetSwapchainImagesKHR(VkDevice device, VkSwapchainKHR swapchain)
{
    return GetArray<vkGetSwapchainImagesKHR>(device, swapchain);
}

inline void DestroySwapchainKHR(VkDevice device, VkSwapchainKHR swapchain)
{
    vkDestroySwapchainKHR(device, swapchain, nullptr);
}


// Surface
inline void DestroySurfaceKHR(VkInstance instance, VkSurfaceKHR surface)
{
    vkDestroySurfaceKHR(instance, surface, nullptr);
}

}

template<>
struct std::formatter<VkResult> : std::formatter<std::string_view>
{
    auto format(const VkResult& input, std::format_context& ctx) const
    {
        return std::formatter<std::string_view>::format(string_VkResult(input), ctx);
    }
};
