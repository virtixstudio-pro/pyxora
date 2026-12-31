// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Declarations Vulkan 1.0 minimales chargees a l'execution (dlopen libvulkan).
// Aucun en-tete Vulkan externe n'est requis pour compiler sur Termux/Android.
#pragma once

#include <dlfcn.h>

#include <cstddef>
#include <cstdint>

namespace gpxvk {

using VkResult = int32_t;
using VkFlags = uint32_t;
using VkBool32 = uint32_t;
using VkDeviceSize = uint64_t;
using VkDeviceAddress = uint64_t;

#define GPXVK_HANDLE(name) struct name##_T; using name = name##_T*
GPXVK_HANDLE(VkInstance);
GPXVK_HANDLE(VkPhysicalDevice);
GPXVK_HANDLE(VkDevice);
GPXVK_HANDLE(VkQueue);
GPXVK_HANDLE(VkCommandBuffer);
#undef GPXVK_HANDLE
using VkBuffer = uint64_t;
using VkImage = uint64_t;
using VkImageView = uint64_t;
using VkSampler = uint64_t;
using VkShaderModule = uint64_t;
using VkPipelineLayout = uint64_t;
using VkDescriptorSetLayout = uint64_t;
using VkDescriptorPool = uint64_t;
using VkDescriptorSet = uint64_t;
using VkPipeline = uint64_t;
using VkRenderPass = uint64_t;
using VkFramebuffer = uint64_t;
using VkCommandPool = uint64_t;
using VkFence = uint64_t;
using VkDeviceMemory = uint64_t;
using VkSemaphore = uint64_t;

constexpr VkResult VK_SUCCESS = 0;
constexpr VkBool32 VK_TRUE = 1;
constexpr VkBool32 VK_FALSE = 0;
constexpr uint32_t VK_WHOLE_SIZE = 0xFFFFFFFFu;
constexpr uint32_t VK_QUEUE_FAMILY_IGNORED = 0xFFFFFFFFu;
constexpr uint32_t VK_REMAINING_MIP_LEVELS = 0xFFFFFFFFu;
constexpr uint32_t VK_REMAINING_ARRAY_LAYERS = 0xFFFFFFFFu;

// Types de structures (Vulkan 1.0).
enum VkStructureType : uint32_t {
  VK_STRUCTURE_TYPE_APPLICATION_INFO = 0,
  VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO = 1,
  VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO = 2,
  VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO = 3,
  VK_STRUCTURE_TYPE_SUBMIT_INFO = 4,
  VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO = 5,
  VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE = 6,
  VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2 = 1000059002,
  VK_STRUCTURE_TYPE_FENCE_CREATE_INFO = 8,
  VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO = 12,
  VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO = 14,
  VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO = 15,
  VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO = 16,
  VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO = 17,
  VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO = 18,
  VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO = 19,
  VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO = 21,
  VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO = 22,
  VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO = 23,
  VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO = 24,
  VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO = 25,
  VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO = 28,
  VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO = 30,
  VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO = 31,
  VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO = 32,
  VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO = 33,
  VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO = 34,
  VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET = 35,
  VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO = 37,
  VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO = 38,
  VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO = 39,
  VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO = 41,
  VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO = 42,
  VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO = 43,
  VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER = 45,
  VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO = 27,
};

enum VkFormat : uint32_t {
  VK_FORMAT_UNDEFINED = 0,
  VK_FORMAT_R8_UNORM = 9,
  VK_FORMAT_R8G8_UNORM = 16,
  VK_FORMAT_R8G8B8A8_UNORM = 37,
  VK_FORMAT_B8G8R8A8_UNORM = 44,
  VK_FORMAT_R16G16B16A16_SFLOAT = 97,
  VK_FORMAT_R32_SFLOAT = 100,
  VK_FORMAT_R32G32_SFLOAT = 103,
  VK_FORMAT_R32G32B32_SFLOAT = 106,
  VK_FORMAT_R32G32B32A32_SFLOAT = 109,
  VK_FORMAT_D16_UNORM = 124,
  VK_FORMAT_D32_SFLOAT = 126,
};

enum VkImageType : uint32_t { VK_IMAGE_TYPE_1D = 0, VK_IMAGE_TYPE_2D = 1, VK_IMAGE_TYPE_3D = 2 };
enum VkImageViewType : uint32_t {
  VK_IMAGE_VIEW_TYPE_1D = 0,
  VK_IMAGE_VIEW_TYPE_2D = 1,
  VK_IMAGE_VIEW_TYPE_3D = 2,
  VK_IMAGE_VIEW_TYPE_CUBE = 3,
};
enum VkImageTiling : uint32_t { VK_IMAGE_TILING_OPTIMAL = 0, VK_IMAGE_TILING_LINEAR = 1 };
enum VkSharingMode : uint32_t { VK_SHARING_MODE_EXCLUSIVE = 0, VK_SHARING_MODE_CONCURRENT = 1 };
enum VkSampleCountFlagBits : uint32_t { VK_SAMPLE_COUNT_1_BIT = 1 };
enum VkImageLayout : uint32_t {
  VK_IMAGE_LAYOUT_UNDEFINED = 0,
  VK_IMAGE_LAYOUT_GENERAL = 1,
  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL = 2,
  VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL = 3,
  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL = 5,
  VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL = 6,
  VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL = 7,
};

enum VkImageUsageFlagBits : uint32_t {
  VK_IMAGE_USAGE_TRANSFER_SRC_BIT = 1u << 0,
  VK_IMAGE_USAGE_TRANSFER_DST_BIT = 1u << 1,
  VK_IMAGE_USAGE_SAMPLED_BIT = 1u << 2,
  VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT = 1u << 4,
  VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT = 1u << 5,
};
using VkImageUsageFlags = VkFlags;

enum VkImageAspectFlagBits : uint32_t {
  VK_IMAGE_ASPECT_COLOR_BIT = 1u << 0,
  VK_IMAGE_ASPECT_DEPTH_BIT = 1u << 1,
};
using VkImageAspectFlags = VkFlags;

enum VkBufferUsageFlagBits : uint32_t {
  VK_BUFFER_USAGE_TRANSFER_SRC_BIT = 1u << 0,
  VK_BUFFER_USAGE_TRANSFER_DST_BIT = 1u << 1,
  VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT = 1u << 4,
  VK_BUFFER_USAGE_INDEX_BUFFER_BIT = 1u << 5,
  VK_BUFFER_USAGE_VERTEX_BUFFER_BIT = 1u << 6,
};
using VkBufferUsageFlags = VkFlags;

enum VkMemoryPropertyFlagBits : uint32_t {
  VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT = 1u << 0,
  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT = 1u << 1,
  VK_MEMORY_PROPERTY_HOST_COHERENT_BIT = 1u << 2,
  VK_MEMORY_PROPERTY_HOST_CACHED_BIT = 1u << 3,
};
using VkMemoryPropertyFlags = VkFlags;

enum VkQueueFlagBits : uint32_t { VK_QUEUE_GRAPHICS_BIT = 1u << 0, VK_QUEUE_COMPUTE_BIT = 1u << 1 };
using VkQueueFlags = VkFlags;

enum VkDescriptorType : uint32_t {
  VK_DESCRIPTOR_TYPE_SAMPLER = 0,
  VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER = 1,
  VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE = 2,
  VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER = 6,
};

enum VkShaderStageFlagBits : uint32_t {
  VK_SHADER_STAGE_VERTEX_BIT = 1u << 0,
  VK_SHADER_STAGE_FRAGMENT_BIT = 1u << 4,
};
using VkShaderStageFlags = VkFlags;

enum VkPipelineBindPoint : uint32_t { VK_PIPELINE_BIND_POINT_GRAPHICS = 0 };
enum VkPrimitiveTopology : uint32_t {
  VK_PRIMITIVE_TOPOLOGY_POINT_LIST = 0,
  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST = 3,
  VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP = 4,
};
enum VkPolygonMode : uint32_t { VK_POLYGON_MODE_FILL = 0 };
enum VkCullModeFlagBits : uint32_t {
  VK_CULL_MODE_NONE = 0,
  VK_CULL_MODE_FRONT_BIT = 1,
  VK_CULL_MODE_BACK_BIT = 2,
};
using VkCullModeFlags = VkFlags;
enum VkFrontFace : uint32_t { VK_FRONT_FACE_COUNTER_CLOCKWISE = 0, VK_FRONT_FACE_CLOCKWISE = 1 };
enum VkCompareOp : uint32_t {
  VK_COMPARE_OP_NEVER = 0,
  VK_COMPARE_OP_LESS = 1,
  VK_COMPARE_OP_EQUAL = 2,
  VK_COMPARE_OP_LESS_OR_EQUAL = 3,
  VK_COMPARE_OP_GREATER = 4,
  VK_COMPARE_OP_NOT_EQUAL = 5,
  VK_COMPARE_OP_GREATER_OR_EQUAL = 6,
  VK_COMPARE_OP_ALWAYS = 7,
};
enum VkBlendFactor : uint32_t {
  VK_BLEND_FACTOR_ZERO = 0,
  VK_BLEND_FACTOR_ONE = 1,
  VK_BLEND_FACTOR_SRC_ALPHA = 4,
  VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA = 5,
  VK_BLEND_FACTOR_DST_ALPHA = 6,
};
enum VkBlendOp : uint32_t { VK_BLEND_OP_ADD = 0 };
enum VkColorComponentFlagBits : uint32_t {
  VK_COLOR_COMPONENT_R_BIT = 1u << 0,
  VK_COLOR_COMPONENT_G_BIT = 1u << 1,
  VK_COLOR_COMPONENT_B_BIT = 1u << 2,
  VK_COLOR_COMPONENT_A_BIT = 1u << 3,
  VK_COLOR_COMPONENT_ALL_BITS = 0xF,
};
using VkColorComponentFlags = VkFlags;
enum VkFilter : uint32_t { VK_FILTER_NEAREST = 0, VK_FILTER_LINEAR = 1 };
enum VkSamplerMipmapMode : uint32_t { VK_SAMPLER_MIPMAP_MODE_NEAREST = 0, VK_SAMPLER_MIPMAP_MODE_LINEAR = 1 };
enum VkSamplerAddressMode : uint32_t {
  VK_SAMPLER_ADDRESS_MODE_REPEAT = 0,
  VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT = 1,
  VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE = 2,
  VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER = 3,
};
enum VkBorderColor : uint32_t {
  VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK = 0,
  VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK = 1,
  VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE = 2,
};
enum VkComponentSwizzle : uint32_t {
  VK_COMPONENT_SWIZZLE_IDENTITY = 0,
  VK_COMPONENT_SWIZZLE_ZERO = 1,
  VK_COMPONENT_SWIZZLE_ONE = 2,
  VK_COMPONENT_SWIZZLE_R = 3,
  VK_COMPONENT_SWIZZLE_G = 4,
  VK_COMPONENT_SWIZZLE_B = 5,
  VK_COMPONENT_SWIZZLE_A = 6,
};
enum VkVertexInputRate : uint32_t { VK_VERTEX_INPUT_RATE_VERTEX = 0, VK_VERTEX_INPUT_RATE_INSTANCE = 1 };
enum VkAttachmentLoadOp : uint32_t {
  VK_ATTACHMENT_LOAD_OP_LOAD = 0,
  VK_ATTACHMENT_LOAD_OP_CLEAR = 1,
  VK_ATTACHMENT_LOAD_OP_DONT_CARE = 2,
};
enum VkAttachmentStoreOp : uint32_t {
  VK_ATTACHMENT_STORE_OP_STORE = 0,
  VK_ATTACHMENT_STORE_OP_DONT_CARE = 1,
};
enum VkCommandBufferLevel : uint32_t { VK_COMMAND_BUFFER_LEVEL_PRIMARY = 0 };
enum VkIndexType : uint32_t { VK_INDEX_TYPE_UINT16 = 0, VK_INDEX_TYPE_UINT32 = 1 };
enum VkDynamicState : uint32_t { VK_DYNAMIC_STATE_VIEWPORT = 0, VK_DYNAMIC_STATE_SCISSOR = 1 };
constexpr uint32_t VK_SUBPASS_EXTERNAL = 0xFFFFFFFFu;

using VkPipelineStageFlags = VkFlags;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT = 1u << 0;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_VERTEX_SHADER_BIT = 1u << 3;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT = 1u << 4;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT = 1u << 8;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT = 1u << 9;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT = 1u << 10;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_TRANSFER_BIT = 1u << 12;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT = 1u << 13;
constexpr VkPipelineStageFlags VK_PIPELINE_STAGE_ALL_COMMANDS_BIT = 0x00010000u;

using VkAccessFlags = VkFlags;
constexpr VkAccessFlags VK_ACCESS_SHADER_READ_BIT = 1u << 5;
constexpr VkAccessFlags VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT = 1u << 8;
constexpr VkAccessFlags VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT = 1u << 10;
constexpr VkAccessFlags VK_ACCESS_TRANSFER_READ_BIT = 1u << 11;
constexpr VkAccessFlags VK_ACCESS_TRANSFER_WRITE_BIT = 1u << 12;
constexpr VkAccessFlags VK_ACCESS_HOST_WRITE_BIT = 1u << 14;
constexpr VkAccessFlags VK_ACCESS_MEMORY_WRITE_BIT = 1u << 16;
constexpr VkAccessFlags VK_ACCESS_MEMORY_READ_BIT = 1u << 15;  // approx. VK_ACCESS_MEMORY_READ_BIT = 0x8000

using VkCommandPoolCreateFlags = VkFlags;
constexpr VkCommandPoolCreateFlags VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT = 1u << 1;
using VkCommandBufferUsageFlags = VkFlags;
constexpr VkCommandBufferUsageFlags VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT = 1u << 0;
using VkFenceCreateFlags = VkFlags;
constexpr VkFenceCreateFlags VK_FENCE_CREATE_SIGNALED_BIT = 1u << 0;
using VkDescriptorPoolCreateFlags = VkFlags;
using VkPipelineCreateFlags = VkFlags;

enum VkResultError : int32_t { VK_ERROR_INITIALIZATION_FAILED = -3, VK_ERROR_DEVICE_LOST = -4 };

struct VkExtent2D { uint32_t width = 0, height = 0; };
struct VkExtent3D { uint32_t width = 0, height = 0, depth = 1; };
struct VkOffset2D { int32_t x = 0, y = 0; };
struct VkOffset3D { int32_t x = 0, y = 0, z = 0; };
struct VkRect2D { VkOffset2D offset; VkExtent2D extent; };
struct VkViewport { float x = 0, y = 0, width = 0, height = 0, minDepth = 0, maxDepth = 1; };

struct VkApplicationInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  const void* pNext = nullptr;
  const char* pApplicationName = nullptr;
  uint32_t applicationVersion = 0;
  const char* pEngineName = nullptr;
  uint32_t engineVersion = 0;
  uint32_t apiVersion = 0;
};
struct VkInstanceCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  const VkApplicationInfo* pApplicationInfo = nullptr;
  uint32_t enabledLayerCount = 0;
  const char* const* ppEnabledLayerNames = nullptr;
  uint32_t enabledExtensionCount = 0;
  const char* const* ppEnabledExtensionNames = nullptr;
};
struct VkDeviceQueueCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t queueFamilyIndex = 0;
  uint32_t queueCount = 1;
  const float* pQueuePriorities = nullptr;
};
struct VkDeviceCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t queueCreateInfoCount = 0;
  const VkDeviceQueueCreateInfo* pQueueCreateInfos = nullptr;
  uint32_t enabledLayerCount = 0;
  const char* const* ppEnabledLayerNames = nullptr;
  uint32_t enabledExtensionCount = 0;
  const char* const* ppEnabledExtensionNames = nullptr;
  const void* pEnabledFeatures = nullptr;
};
struct VkQueueFamilyProperties {
  VkQueueFlags queueFlags = 0;
  uint32_t queueCount = 0;
  uint32_t timestampValidBits = 0;
  VkExtent3D minImageTransferGranularity;
};
struct VkMemoryType { VkMemoryPropertyFlags propertyFlags = 0; uint32_t heapIndex = 0; };
struct VkMemoryHeap { VkDeviceSize size = 0; VkFlags flags = 0; };
struct VkPhysicalDeviceMemoryProperties {
  uint32_t memoryTypeCount = 0;
  VkMemoryType memoryTypes[32];
  uint32_t memoryHeapCount = 0;
  VkMemoryHeap memoryHeaps[16];
};
struct VkMemoryAllocateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  const void* pNext = nullptr;
  VkDeviceSize allocationSize = 0;
  uint32_t memoryTypeIndex = 0;
};
struct VkBufferCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkDeviceSize size = 0;
  VkBufferUsageFlags usage = 0;
  VkSharingMode sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  uint32_t queueFamilyIndexCount = 0;
  const uint32_t* pQueueFamilyIndices = nullptr;
};
struct VkMemoryRequirements { VkDeviceSize size = 0, alignment = 0; uint32_t memoryTypeBits = 0; };
struct VkFormatProperties { VkFlags linearTilingFeatures = 0, optimalTilingFeatures = 0, bufferFeatures = 0; };
struct VkImageCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkImageType imageType = VK_IMAGE_TYPE_2D;
  VkFormat format = VK_FORMAT_UNDEFINED;
  VkExtent3D extent;
  uint32_t mipLevels = 1;
  uint32_t arrayLayers = 1;
  VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
  VkImageTiling tiling = VK_IMAGE_TILING_OPTIMAL;
  VkImageUsageFlags usage = 0;
  VkSharingMode sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  uint32_t queueFamilyIndexCount = 0;
  const uint32_t* pQueueFamilyIndices = nullptr;
  VkImageLayout initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
};
struct VkImageSubresourceRange {
  VkImageAspectFlags aspectMask = 0;
  uint32_t baseMipLevel = 0;
  uint32_t levelCount = 1;
  uint32_t baseArrayLayer = 0;
  uint32_t layerCount = 1;
};
struct VkImageSubresourceLayers {
  VkImageAspectFlags aspectMask = 0;
  uint32_t mipLevel = 0;
  uint32_t baseArrayLayer = 0;
  uint32_t layerCount = 1;
};
struct VkComponentMapping {
  VkComponentSwizzle r = VK_COMPONENT_SWIZZLE_IDENTITY;
  VkComponentSwizzle g = VK_COMPONENT_SWIZZLE_IDENTITY;
  VkComponentSwizzle b = VK_COMPONENT_SWIZZLE_IDENTITY;
  VkComponentSwizzle a = VK_COMPONENT_SWIZZLE_IDENTITY;
};
struct VkImageViewCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkImage image = 0;
  VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D;
  VkFormat format = VK_FORMAT_UNDEFINED;
  VkComponentMapping components;
  VkImageSubresourceRange subresourceRange;
};
struct VkSamplerCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkFilter magFilter = VK_FILTER_LINEAR;
  VkFilter minFilter = VK_FILTER_LINEAR;
  VkSamplerMipmapMode mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
  VkSamplerAddressMode addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  VkSamplerAddressMode addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  VkSamplerAddressMode addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  float mipLodBias = 0;
  VkBool32 anisotropyEnable = VK_FALSE;
  float maxAnisotropy = 1;
  VkBool32 compareEnable = VK_FALSE;
  VkCompareOp compareOp = VK_COMPARE_OP_NEVER;
  float minLod = 0;
  float maxLod = 0;
  VkBorderColor borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK;
  VkBool32 unnormalizedCoordinates = VK_FALSE;
};
struct VkShaderModuleCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  size_t codeSize = 0;
  const uint32_t* pCode = nullptr;
};
struct VkPipelineShaderStageCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkShaderStageFlagBits stage = VK_SHADER_STAGE_VERTEX_BIT;
  VkShaderModule module = 0;
  const char* pName = "main";
  const void* pSpecializationInfo = nullptr;
};
struct VkVertexInputBindingDescription {
  uint32_t binding = 0;
  uint32_t stride = 0;
  VkVertexInputRate inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
};
struct VkVertexInputAttributeDescription {
  uint32_t location = 0;
  uint32_t binding = 0;
  VkFormat format = VK_FORMAT_UNDEFINED;
  uint32_t offset = 0;
};
struct VkPipelineVertexInputStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t vertexBindingDescriptionCount = 0;
  const VkVertexInputBindingDescription* pVertexBindingDescriptions = nullptr;
  uint32_t vertexAttributeDescriptionCount = 0;
  const VkVertexInputAttributeDescription* pVertexAttributeDescriptions = nullptr;
};
struct VkPipelineInputAssemblyStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkBool32 primitiveRestartEnable = VK_FALSE;
};
struct VkPipelineViewportStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t viewportCount = 1;
  const VkViewport* pViewports = nullptr;
  uint32_t scissorCount = 1;
  const VkRect2D* pScissors = nullptr;
};
struct VkPipelineRasterizationStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkBool32 depthClampEnable = VK_FALSE;
  VkBool32 rasterizerDiscardEnable = VK_FALSE;
  VkPolygonMode polygonMode = VK_POLYGON_MODE_FILL;
  VkCullModeFlags cullMode = VK_CULL_MODE_NONE;
  VkFrontFace frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
  VkBool32 depthBiasEnable = VK_FALSE;
  float depthBiasConstantFactor = 0;
  float depthBiasClamp = 0;
  float depthBiasSlopeFactor = 0;
  float lineWidth = 1;
};
struct VkPipelineMultisampleStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkSampleCountFlagBits rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
  VkBool32 sampleShadingEnable = VK_FALSE;
  float minSampleShading = 1;
  const void* pSampleMask = nullptr;
  VkBool32 alphaToCoverageEnable = VK_FALSE;
  VkBool32 alphaToOneEnable = VK_FALSE;
};
struct VkStencilOpState {
  uint32_t failOp = 0, passOp = 0, depthFailOp = 0, compareOp = 0, compareMask = 0, writeMask = 0, reference = 0;
};
struct VkPipelineDepthStencilStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkBool32 depthTestEnable = VK_FALSE;
  VkBool32 depthWriteEnable = VK_FALSE;
  VkCompareOp depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
  VkBool32 depthBoundsTestEnable = VK_FALSE;
  VkBool32 stencilTestEnable = VK_FALSE;
  VkStencilOpState front;
  VkStencilOpState back;
  float minDepthBounds = 0, maxDepthBounds = 1;
};
struct VkPipelineColorBlendAttachmentState {
  VkBool32 blendEnable = VK_FALSE;
  VkBlendFactor srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
  VkBlendFactor dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
  VkBlendOp colorBlendOp = VK_BLEND_OP_ADD;
  VkBlendFactor srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
  VkBlendFactor dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
  VkBlendOp alphaBlendOp = VK_BLEND_OP_ADD;
  VkColorComponentFlags colorWriteMask = VK_COLOR_COMPONENT_ALL_BITS;
};
struct VkPipelineColorBlendStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkBool32 logicOpEnable = VK_FALSE;
  uint32_t logicOp = 0;
  uint32_t attachmentCount = 0;
  const VkPipelineColorBlendAttachmentState* pAttachments = nullptr;
  float blendConstants[4] = {0, 0, 0, 0};
};
struct VkPushConstantRange { VkShaderStageFlags stageFlags = 0; uint32_t offset = 0; uint32_t size = 0; };
struct VkPipelineLayoutCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t setLayoutCount = 0;
  const VkDescriptorSetLayout* pSetLayouts = nullptr;
  uint32_t pushConstantRangeCount = 0;
  const VkPushConstantRange* pPushConstantRanges = nullptr;
};
struct VkGraphicsPipelineCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t stageCount = 0;
  const VkPipelineShaderStageCreateInfo* pStages = nullptr;
  const VkPipelineVertexInputStateCreateInfo* pVertexInputState = nullptr;
  const VkPipelineInputAssemblyStateCreateInfo* pInputAssemblyState = nullptr;
  const void* pTessellationState = nullptr;
  const VkPipelineViewportStateCreateInfo* pViewportState = nullptr;
  const VkPipelineRasterizationStateCreateInfo* pRasterizationState = nullptr;
  const VkPipelineMultisampleStateCreateInfo* pMultisampleState = nullptr;
  const VkPipelineDepthStencilStateCreateInfo* pDepthStencilState = nullptr;
  const VkPipelineColorBlendStateCreateInfo* pColorBlendState = nullptr;
  const void* pDynamicState = nullptr;
  VkPipelineLayout layout = 0;
  VkRenderPass renderPass = 0;
  uint32_t subpass = 0;
  VkPipeline basePipelineHandle = 0;
  int32_t basePipelineIndex = -1;
};
struct VkDescriptorSetLayoutBinding {
  uint32_t binding = 0;
  VkDescriptorType descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  uint32_t descriptorCount = 1;
  VkShaderStageFlags stageFlags = 0;
  const void* pImmutableSamplers = nullptr;
};
struct VkDescriptorSetLayoutCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  const void* pNext = nullptr;
  VkDescriptorPoolCreateFlags flags = 0;
  uint32_t bindingCount = 0;
  const VkDescriptorSetLayoutBinding* pBindings = nullptr;
};
struct VkDescriptorPoolSize { VkDescriptorType type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; uint32_t descriptorCount = 0; };
struct VkDescriptorPoolCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t maxSets = 0;
  uint32_t poolSizeCount = 0;
  const VkDescriptorPoolSize* pPoolSizes = nullptr;
};
struct VkDescriptorSetAllocateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
  const void* pNext = nullptr;
  VkDescriptorPool descriptorPool = 0;
  uint32_t descriptorSetCount = 0;
  const VkDescriptorSetLayout* pSetLayouts = nullptr;
};
struct VkDescriptorBufferInfo { VkBuffer buffer = 0; VkDeviceSize offset = 0; VkDeviceSize range = 0; };
struct VkDescriptorImageInfo { VkSampler sampler = 0; VkImageView imageView = 0; VkImageLayout imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; };
struct VkWriteDescriptorSet {
  VkStructureType sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
  const void* pNext = nullptr;
  VkDescriptorSet dstSet = 0;
  uint32_t dstBinding = 0;
  uint32_t dstArrayElement = 0;
  uint32_t descriptorCount = 0;
  VkDescriptorType descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
  const VkDescriptorImageInfo* pImageInfo = nullptr;
  const VkDescriptorBufferInfo* pBufferInfo = nullptr;
  const void* pTexelBufferView = nullptr;
};
struct VkAttachmentDescription {
  VkFlags flags = 0;
  VkFormat format = VK_FORMAT_UNDEFINED;
  VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
  VkAttachmentLoadOp loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  VkAttachmentStoreOp storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  VkAttachmentLoadOp stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  VkAttachmentStoreOp stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  VkImageLayout initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  VkImageLayout finalLayout = VK_IMAGE_LAYOUT_UNDEFINED;
};
struct VkAttachmentReference { uint32_t attachment = 0; VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED; };
struct VkSubpassDependency;
struct VkSubpassDescription {
  VkFlags flags = 0;
  VkPipelineBindPoint pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
  uint32_t inputAttachmentCount = 0;
  const VkAttachmentReference* pInputAttachments = nullptr;
  uint32_t colorAttachmentCount = 0;
  const VkAttachmentReference* pColorAttachments = nullptr;
  const VkAttachmentReference* pResolveAttachments = nullptr;
  const VkAttachmentReference* pDepthStencilAttachment = nullptr;
  uint32_t preserveAttachmentCount = 0;
  const uint32_t* pPreserveAttachments = nullptr;
};
struct VkRenderPassCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t attachmentCount = 0;
  const VkAttachmentDescription* pAttachments = nullptr;
  uint32_t subpassCount = 0;
  const VkSubpassDescription* pSubpasses = nullptr;
  uint32_t dependencyCount = 0;
  const VkSubpassDependency* pDependencies = nullptr;
};
struct VkFramebufferCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  VkRenderPass renderPass = 0;
  uint32_t attachmentCount = 0;
  const VkImageView* pAttachments = nullptr;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t layers = 1;
};
struct VkCommandPoolCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  const void* pNext = nullptr;
  VkCommandPoolCreateFlags flags = 0;
  uint32_t queueFamilyIndex = 0;
};
struct VkCommandBufferAllocateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  const void* pNext = nullptr;
  VkCommandPool commandPool = 0;
  VkCommandBufferLevel level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  uint32_t commandBufferCount = 0;
};
struct VkCommandBufferBeginInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  const void* pNext = nullptr;
  VkCommandBufferUsageFlags flags = 0;
  const void* pInheritanceInfo = nullptr;
};
union VkClearColorValue { float float32[4]; int32_t int32[4]; uint32_t uint32[4]; };
struct VkClearDepthStencilValue { float depth; uint32_t stencil; };
union VkClearValue {
  VkClearColorValue color;
  VkClearDepthStencilValue depthStencil;
  VkClearValue() {}
};
struct VkRenderPassBeginInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
  const void* pNext = nullptr;
  VkRenderPass renderPass = 0;
  VkFramebuffer framebuffer = 0;
  VkRect2D renderArea;
  uint32_t clearValueCount = 0;
  const VkClearValue* pClearValues = nullptr;
};
struct VkImageMemoryBarrier {
  VkStructureType sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
  const void* pNext = nullptr;
  VkAccessFlags srcAccessMask = 0;
  VkAccessFlags dstAccessMask = 0;
  VkImageLayout oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  VkImageLayout newLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  uint32_t srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  uint32_t dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  VkImage image = 0;
  VkImageSubresourceRange subresourceRange;
};
struct VkBufferImageCopy {
  VkDeviceSize bufferOffset = 0;
  uint32_t bufferRowLength = 0;
  uint32_t bufferImageHeight = 0;
  VkImageSubresourceLayers imageSubresource;
  VkOffset3D imageOffset;
  VkExtent3D imageExtent;
};
struct VkPipelineDynamicStateCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFlags flags = 0;
  uint32_t dynamicStateCount = 0;
  const VkDynamicState* pDynamicStates = nullptr;
};
struct VkSubpassDependency {
  uint32_t srcSubpass = 0;
  uint32_t dstSubpass = 0;
  VkPipelineStageFlags srcStageMask = 0;
  VkPipelineStageFlags dstStageMask = 0;
  VkAccessFlags srcAccessMask = 0;
  VkAccessFlags dstAccessMask = 0;
  VkFlags dependencyFlags = 0;
};
struct VkMappedMemoryRange {
  VkStructureType sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
  const void* pNext = nullptr;
  VkDeviceMemory memory = 0;
  VkDeviceSize offset = 0;
  VkDeviceSize size = 0;
};
struct VkSubmitInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  const void* pNext = nullptr;
  uint32_t waitSemaphoreCount = 0;
  const VkSemaphore* pWaitSemaphores = nullptr;
  const VkPipelineStageFlags* pWaitDstStageMask = nullptr;
  uint32_t commandBufferCount = 0;
  const VkCommandBuffer* pCommandBuffers = nullptr;
  uint32_t signalSemaphoreCount = 0;
  const VkSemaphore* pSignalSemaphores = nullptr;
};
struct VkFenceCreateInfo {
  VkStructureType sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  const void* pNext = nullptr;
  VkFenceCreateFlags flags = 0;
};

// Prototypes des fonctions chargees dynamiquement.
struct Functions {
  VkResult (*vkCreateInstance)(const VkInstanceCreateInfo*, const void*, VkInstance*) = nullptr;
  void (*vkDestroyInstance)(VkInstance, const void*) = nullptr;
  VkResult (*vkEnumeratePhysicalDevices)(VkInstance, uint32_t*, VkPhysicalDevice*) = nullptr;
  void (*vkGetPhysicalDeviceQueueFamilyProperties)(VkPhysicalDevice, uint32_t*, VkQueueFamilyProperties*) = nullptr;
  void (*vkGetPhysicalDeviceMemoryProperties)(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties*) = nullptr;
  VkResult (*vkCreateDevice)(VkPhysicalDevice, const VkDeviceCreateInfo*, const void*, VkDevice*) = nullptr;
  void (*vkDestroyDevice)(VkDevice, const void*) = nullptr;
  void (*vkGetDeviceQueue)(VkDevice, uint32_t, uint32_t, VkQueue*) = nullptr;
  VkResult (*vkCreateBuffer)(VkDevice, const VkBufferCreateInfo*, const void*, VkBuffer*) = nullptr;
  void (*vkDestroyBuffer)(VkDevice, VkBuffer, const void*) = nullptr;
  void (*vkGetBufferMemoryRequirements)(VkDevice, VkBuffer, VkMemoryRequirements*) = nullptr;
  VkResult (*vkBindBufferMemory)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) = nullptr;
  VkResult (*vkCreateImage)(VkDevice, const VkImageCreateInfo*, const void*, VkImage*) = nullptr;
  void (*vkDestroyImage)(VkDevice, VkImage, const void*) = nullptr;
  void (*vkGetImageMemoryRequirements)(VkDevice, VkImage, VkMemoryRequirements*) = nullptr;
  VkResult (*vkBindImageMemory)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize) = nullptr;
  VkResult (*vkAllocateMemory)(VkDevice, const VkMemoryAllocateInfo*, const void*, VkDeviceMemory*) = nullptr;
  void (*vkFreeMemory)(VkDevice, VkDeviceMemory, const void*) = nullptr;
  VkResult (*vkMapMemory)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**) = nullptr;
  void (*vkUnmapMemory)(VkDevice, VkDeviceMemory) = nullptr;
  VkResult (*vkCreateImageView)(VkDevice, const VkImageViewCreateInfo*, const void*, VkImageView*) = nullptr;
  void (*vkDestroyImageView)(VkDevice, VkImageView, const void*) = nullptr;
  VkResult (*vkCreateSampler)(VkDevice, const VkSamplerCreateInfo*, const void*, VkSampler*) = nullptr;
  void (*vkDestroySampler)(VkDevice, VkSampler, const void*) = nullptr;
  VkResult (*vkCreateShaderModule)(VkDevice, const VkShaderModuleCreateInfo*, const void*, VkShaderModule*) = nullptr;
  void (*vkDestroyShaderModule)(VkDevice, VkShaderModule, const void*) = nullptr;
  VkResult (*vkCreateDescriptorSetLayout)(VkDevice, const VkDescriptorSetLayoutCreateInfo*, const void*, VkDescriptorSetLayout*) = nullptr;
  void (*vkDestroyDescriptorSetLayout)(VkDevice, VkDescriptorSetLayout, const void*) = nullptr;
  VkResult (*vkCreatePipelineLayout)(VkDevice, const VkPipelineLayoutCreateInfo*, const void*, VkPipelineLayout*) = nullptr;
  void (*vkDestroyPipelineLayout)(VkDevice, VkPipelineLayout, const void*) = nullptr;
  VkResult (*vkCreateDescriptorPool)(VkDevice, const VkDescriptorPoolCreateInfo*, const void*, VkDescriptorPool*) = nullptr;
  void (*vkDestroyDescriptorPool)(VkDevice, VkDescriptorPool, const void*) = nullptr;
  void (*vkResetDescriptorPool)(VkDevice, VkDescriptorPool, VkFlags) = nullptr;
  VkResult (*vkAllocateDescriptorSets)(VkDevice, const VkDescriptorSetAllocateInfo*, VkDescriptorSet*) = nullptr;
  void (*vkUpdateDescriptorSets)(VkDevice, uint32_t, const VkWriteDescriptorSet*, uint32_t, const void*) = nullptr;
  VkResult (*vkCreateRenderPass)(VkDevice, const VkRenderPassCreateInfo*, const void*, VkRenderPass*) = nullptr;
  void (*vkDestroyRenderPass)(VkDevice, VkRenderPass, const void*) = nullptr;
  VkResult (*vkCreateFramebuffer)(VkDevice, const VkFramebufferCreateInfo*, const void*, VkFramebuffer*) = nullptr;
  void (*vkDestroyFramebuffer)(VkDevice, VkFramebuffer, const void*) = nullptr;
  VkResult (*vkCreateGraphicsPipelines)(VkDevice, VkPipeline, uint32_t, const VkGraphicsPipelineCreateInfo*, const void*, VkPipeline*) = nullptr;
  void (*vkDestroyPipeline)(VkDevice, VkPipeline, const void*) = nullptr;
  VkResult (*vkCreateCommandPool)(VkDevice, const VkCommandPoolCreateInfo*, const void*, VkCommandPool*) = nullptr;
  void (*vkDestroyCommandPool)(VkDevice, VkCommandPool, const void*) = nullptr;
  VkResult (*vkAllocateCommandBuffers)(VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*) = nullptr;
  VkResult (*vkResetCommandBuffer)(VkCommandBuffer, VkFlags) = nullptr;
  VkResult (*vkBeginCommandBuffer)(VkCommandBuffer, const VkCommandBufferBeginInfo*) = nullptr;
  VkResult (*vkEndCommandBuffer)(VkCommandBuffer) = nullptr;
  void (*vkCmdBeginRenderPass)(VkCommandBuffer, const VkRenderPassBeginInfo*, uint32_t) = nullptr;
  void (*vkCmdEndRenderPass)(VkCommandBuffer) = nullptr;
  void (*vkCmdBindPipeline)(VkCommandBuffer, VkPipelineBindPoint, VkPipeline) = nullptr;
  void (*vkCmdBindDescriptorSets)(VkCommandBuffer, VkPipelineBindPoint, VkPipelineLayout, uint32_t, uint32_t, const VkDescriptorSet*, uint32_t, const uint32_t*) = nullptr;
  void (*vkCmdPushConstants)(VkCommandBuffer, VkPipelineLayout, VkShaderStageFlags, uint32_t, uint32_t, const void*) = nullptr;
  void (*vkCmdBindVertexBuffers)(VkCommandBuffer, uint32_t, uint32_t, const VkBuffer*, const VkDeviceSize*) = nullptr;
  void (*vkCmdBindIndexBuffer)(VkCommandBuffer, VkBuffer, VkDeviceSize, VkIndexType) = nullptr;
  void (*vkCmdDraw)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t) = nullptr;
  void (*vkCmdDrawIndexed)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, int32_t, uint32_t) = nullptr;
  void (*vkCmdCopyImageToBuffer)(VkCommandBuffer, VkImage, VkImageLayout, VkBuffer, uint32_t, const VkBufferImageCopy*) = nullptr;
  void (*vkCmdCopyBufferToImage)(VkCommandBuffer, VkBuffer, VkImage, VkImageLayout, uint32_t, const VkBufferImageCopy*) = nullptr;
  void (*vkCmdPipelineBarrier)(VkCommandBuffer, VkPipelineStageFlags, VkPipelineStageFlags, VkFlags, uint32_t, const void*, uint32_t, const void*, uint32_t, const VkImageMemoryBarrier*) = nullptr;
  VkResult (*vkCreateFence)(VkDevice, const VkFenceCreateInfo*, const void*, VkFence*) = nullptr;
  void (*vkDestroyFence)(VkDevice, VkFence, const void*) = nullptr;
  VkResult (*vkWaitForFences)(VkDevice, uint32_t, const VkFence*, VkBool32, uint64_t) = nullptr;
  VkResult (*vkResetFences)(VkDevice, uint32_t, const VkFence*) = nullptr;
  VkResult (*vkQueueSubmit)(VkQueue, uint32_t, const VkSubmitInfo*, VkFence) = nullptr;
  VkResult (*vkQueueWaitIdle)(VkQueue) = nullptr;
  void (*vkCmdSetViewport)(VkCommandBuffer, uint32_t, uint32_t, const VkViewport*) = nullptr;
  void (*vkCmdSetScissor)(VkCommandBuffer, uint32_t, uint32_t, const VkRect2D*) = nullptr;
  VkResult (*vkFlushMappedMemoryRanges)(VkDevice, uint32_t, const VkMappedMemoryRange*) = nullptr;
  VkResult (*vkInvalidateMappedMemoryRanges)(VkDevice, uint32_t, const VkMappedMemoryRange*) = nullptr;
  void (*vkGetPhysicalDeviceProperties)(VkPhysicalDevice, void*) = nullptr;
  void (*vkGetPhysicalDeviceFormatProperties)(VkPhysicalDevice, VkFormat, VkFormatProperties*) = nullptr;
  VkResult (*vkDeviceWaitIdle)(VkDevice) = nullptr;

  // Charge la bibliotheque Vulkan systeme et toutes les fonctions utilisees.
  bool load() {
    if (ok) return true;
    void* lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return false;
    bool all = true;
#define GPXVK_LOAD(name) do { name = reinterpret_cast<decltype(name)>(dlsym(lib, #name)); if (!name) all = false; } while (0)
    GPXVK_LOAD(vkCreateInstance);
    GPXVK_LOAD(vkDestroyInstance);
    GPXVK_LOAD(vkEnumeratePhysicalDevices);
    GPXVK_LOAD(vkGetPhysicalDeviceQueueFamilyProperties);
    GPXVK_LOAD(vkGetPhysicalDeviceMemoryProperties);
    GPXVK_LOAD(vkGetPhysicalDeviceProperties);
    GPXVK_LOAD(vkGetPhysicalDeviceFormatProperties);
    GPXVK_LOAD(vkCreateDevice);
    GPXVK_LOAD(vkDestroyDevice);
    GPXVK_LOAD(vkGetDeviceQueue);
    GPXVK_LOAD(vkCreateBuffer);
    GPXVK_LOAD(vkDestroyBuffer);
    GPXVK_LOAD(vkGetBufferMemoryRequirements);
    GPXVK_LOAD(vkBindBufferMemory);
    GPXVK_LOAD(vkCreateImage);
    GPXVK_LOAD(vkDestroyImage);
    GPXVK_LOAD(vkGetImageMemoryRequirements);
    GPXVK_LOAD(vkBindImageMemory);
    GPXVK_LOAD(vkAllocateMemory);
    GPXVK_LOAD(vkFreeMemory);
    GPXVK_LOAD(vkMapMemory);
    GPXVK_LOAD(vkUnmapMemory);
    GPXVK_LOAD(vkFlushMappedMemoryRanges);
    GPXVK_LOAD(vkInvalidateMappedMemoryRanges);
    GPXVK_LOAD(vkCreateImageView);
    GPXVK_LOAD(vkDestroyImageView);
    GPXVK_LOAD(vkCreateSampler);
    GPXVK_LOAD(vkDestroySampler);
    GPXVK_LOAD(vkCreateShaderModule);
    GPXVK_LOAD(vkDestroyShaderModule);
    GPXVK_LOAD(vkCreateDescriptorSetLayout);
    GPXVK_LOAD(vkDestroyDescriptorSetLayout);
    GPXVK_LOAD(vkCreatePipelineLayout);
    GPXVK_LOAD(vkDestroyPipelineLayout);
    GPXVK_LOAD(vkCreateDescriptorPool);
    GPXVK_LOAD(vkDestroyDescriptorPool);
    GPXVK_LOAD(vkResetDescriptorPool);
    GPXVK_LOAD(vkAllocateDescriptorSets);
    GPXVK_LOAD(vkUpdateDescriptorSets);
    GPXVK_LOAD(vkCreateRenderPass);
    GPXVK_LOAD(vkDestroyRenderPass);
    GPXVK_LOAD(vkCreateFramebuffer);
    GPXVK_LOAD(vkDestroyFramebuffer);
    GPXVK_LOAD(vkCreateGraphicsPipelines);
    GPXVK_LOAD(vkDestroyPipeline);
    GPXVK_LOAD(vkCreateCommandPool);
    GPXVK_LOAD(vkDestroyCommandPool);
    GPXVK_LOAD(vkAllocateCommandBuffers);
    GPXVK_LOAD(vkResetCommandBuffer);
    GPXVK_LOAD(vkBeginCommandBuffer);
    GPXVK_LOAD(vkEndCommandBuffer);
    GPXVK_LOAD(vkCmdBeginRenderPass);
    GPXVK_LOAD(vkCmdEndRenderPass);
    GPXVK_LOAD(vkCmdBindPipeline);
    GPXVK_LOAD(vkCmdBindDescriptorSets);
    GPXVK_LOAD(vkCmdPushConstants);
    GPXVK_LOAD(vkCmdBindVertexBuffers);
    GPXVK_LOAD(vkCmdBindIndexBuffer);
    GPXVK_LOAD(vkCmdDraw);
    GPXVK_LOAD(vkCmdDrawIndexed);
    GPXVK_LOAD(vkCmdCopyImageToBuffer);
    GPXVK_LOAD(vkCmdCopyBufferToImage);
    GPXVK_LOAD(vkCmdPipelineBarrier);
    GPXVK_LOAD(vkCmdSetViewport);
    GPXVK_LOAD(vkCmdSetScissor);
    GPXVK_LOAD(vkCreateFence);
    GPXVK_LOAD(vkDestroyFence);
    GPXVK_LOAD(vkWaitForFences);
    GPXVK_LOAD(vkResetFences);
    GPXVK_LOAD(vkQueueSubmit);
    GPXVK_LOAD(vkQueueWaitIdle);
    GPXVK_LOAD(vkDeviceWaitIdle);
#undef GPXVK_LOAD
    ok = all;
    return ok;
  }
  bool ok = false;
};

}  // namespace gpxvk
