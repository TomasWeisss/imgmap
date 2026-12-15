#pragma once
#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 0
#include <volk.h>
#include <vk_mem_alloc.h>
#include "vk.h"

namespace vma {

using vk::Result;

inline Result<VmaAllocator> CreateAllocator(VmaAllocatorCreateInfo& allocatorCreateInfo)
{
    VmaVulkanFunctions vkFunctions{};
    if (auto res = vmaImportVulkanFunctionsFromVolk(&allocatorCreateInfo, &vkFunctions); res != VK_SUCCESS)
        return std::unexpected(res);

    allocatorCreateInfo.pVulkanFunctions = &vkFunctions;
    VmaAllocator vmaAllocator{};
    if (auto res = vmaCreateAllocator(&allocatorCreateInfo, &vmaAllocator); res != VK_SUCCESS)
        return std::unexpected(res);

    return vmaAllocator;
}

}
