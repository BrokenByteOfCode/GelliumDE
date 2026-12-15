#ifndef VEIL_WM_COMP_VULKAN_INTERNAL_H
#define VEIL_WM_COMP_VULKAN_INTERNAL_H

#define VK_USE_PLATFORM_XLIB_KHR
#include "wm/comp/wmCompInternal.h"

#include <X11/Xlib-xcb.h>
#include <X11/extensions/XShm.h>
#include <vulkan/vulkan.h>
#include <xcb/dri3.h>
#include <xcb/xcb.h>

#define COMP_VK_MAX_SWAP_IMAGES 8
#define COMP_VK_MAX_DESC_SETS 512

typedef struct
{
	float dstRect[4];
	float uvRect[4];
	float viewport[4];
	float params[4];
	float borderColor[4];
} CompVkPush;

typedef struct
{
	VkImage image;
	VkDeviceMemory memory;
	VkImageView view;
	VkFramebuffer fbClear;
	VkFramebuffer fbLoad;
	VkDescriptorSet descSet;
	int width;
	int height;
} CompVkOffscreen;

typedef struct
{
	int width;
	int height;
	int depth;
	bool isDmaBuf;
	bool needsAcquireBarrier;
	VkImage image;
	VkDeviceMemory memory;
	VkImageView view;
	VkDescriptorSet descSet;
	VkBuffer stagingBuf;
	VkDeviceMemory stagingMem;
	void *stagingPtr;
	VkDeviceSize stagingSize;
} CompVkTexture;

typedef struct
{
	Display *display;
	Display *vkDisplay;
	int screen;
	Window outputWin;
	int width;
	int height;

	xcb_connection_t *xcb;
	bool hasDri3;
	bool hasDri3Modifiers;
	bool hasShm;

	VkInstance instance;
	VkPhysicalDevice physDevice;
	VkDevice device;
	uint32_t queueFamily;
	VkQueue queue;
	VkCommandPool cmdPool;
	VkCommandBuffer cmdBuf;
	VkCommandBuffer uploadCmdBuf;
	VkFence inFlightFence;
	VkFence uploadFence;
	VkSemaphore imageAvailSem;
	VkSemaphore renderDoneSem;
	bool inFlightPending;
	bool uploadPending;

	bool hasDmaBuf;
	bool hasDrmModifier;
	PFN_vkGetMemoryFdPropertiesKHR pfnGetMemoryFdPropertiesKHR;

	VkSurfaceKHR surface;
	VkSwapchainKHR swapchain;
	VkFormat swapFormat;
	VkColorSpaceKHR swapColorSpace;
	VkExtent2D swapExtent;
	VkImage swapImages[COMP_VK_MAX_SWAP_IMAGES];
	uint32_t swapImageCount;
	bool swapDirty;

	VkSampler linearSampler;
	VkDescriptorSetLayout descLayout;
	VkDescriptorPool descPool;
	VkPipelineLayout pipeLayout;
	VkRenderPass passClear;
	VkRenderPass passLoad;
	VkRenderPass passBlur;
	VkPipeline pipeWindow;
	VkPipeline pipeShadow;
	VkPipeline pipeBlurDown;
	VkPipeline pipeBlurUp;

	CompVkOffscreen scene;
	CompVkOffscreen blurHalf;
	CompVkOffscreen blurQuarter;
	CompVkOffscreen blurEighth;

	bool shmScratchReady;
	int shmScratchW;
	int shmScratchH;
	int shmScratchDepth;
	XShmSegmentInfo shmInfo;
	XImage *shmImage;
} CompVkContext;

uint32_t compVkFindMemoryType(VkPhysicalDevice phys, uint32_t typeBits, VkMemoryPropertyFlags flags);
void compVkTransitionImage(
	VkCommandBuffer cmd,
	VkImage image,
	VkImageLayout oldLayout,
	VkImageLayout newLayout,
	VkAccessFlags srcAccess,
	VkAccessFlags dstAccess,
	VkPipelineStageFlags srcStage,
	VkPipelineStageFlags dstStage
);
VkDescriptorSet compVkAllocImageDescSet(CompVkContext *ctx, VkImageView view);
void compVkFreeDescSet(CompVkContext *ctx, VkDescriptorSet set);

void compVkTexShutdownScratch(CompVkContext *ctx);
bool compVkCopyPixmapRectToStaging(CompVkContext *ctx, CompVkTexture *tex, Pixmap pixmap, int rx, int ry, int rw, int rh);
void *compVkTexCreate(WmComp *comp, Pixmap pixmap, int width, int height, int depth);
void compVkTexUpdate(WmComp *comp, void *texHandle, Pixmap pixmap, int width, int height, int depth);
void compVkTexUpdateRegion(
	WmComp *comp,
	void *texHandle,
	Pixmap pixmap,
	int width,
	int height,
	int depth,
	int rx,
	int ry,
	int rw,
	int rh
);
void compVkTexDestroy(WmComp *comp, void *texHandle);

VkShaderModule compVkCreateShaderModule(VkDevice device, const uint32_t *code, size_t byteSize);
VkRenderPass compVkCreateColorRenderPass(VkDevice device, VkAttachmentLoadOp loadOp, VkImageLayout initialLayout);
VkPipeline compVkCreateCompPipeline(
	CompVkContext *ctx,
	VkRenderPass pass,
	VkShaderModule vertMod,
	VkShaderModule fragMod,
	bool enableBlend
);
void compVkDestroyOffscreen(CompVkContext *ctx, CompVkOffscreen *off);
bool compVkRebuildOffscreens(CompVkContext *ctx, int width, int height);
bool compVkRebuildSwapchain(CompVkContext *ctx);
void compVkRenderFrame(
	WmComp *comp,
	const WmCompDrawItem *items,
	int itemCount,
	void *wallpaperTex,
	int wallW,
	int wallH
);

#endif
