#ifndef VEIL_RENDERER_INTERNAL_H
#define VEIL_RENDERER_INTERNAL_H

#include "renderer/veilRenderer.h"

typedef struct VeilSoftwareContext VeilSoftwareContext;
typedef struct VeilVulkanContext VeilVulkanContext;

struct VeilRenderer
{
	Display *display;
	int screen;
	VeilRenderMode requestedMode;
	VeilRenderBackend activeBackend;
	char deviceName[256];
	VeilFont *font;
	VeilSoftwareContext *software;
	VeilVulkanContext *vulkan;
};

struct VeilRenderTarget
{
	VeilRenderer *renderer;
	VeilRenderBackend backend;
	Window window;
	Visual *visual;
	int depth;
	int width;
	int height;
	VeilCanvas canvas;
	void *impl;
};

VeilSoftwareContext *veilSoftwareContextCreate(Display *display, int screen);
void veilSoftwareContextDestroy(VeilSoftwareContext *ctx);
const char *veilSoftwareContextName(const VeilSoftwareContext *ctx);
void *veilSoftwareTargetCreate(VeilSoftwareContext *ctx, Window window, Visual *visual, int depth, int width, int height);
void veilSoftwareTargetDestroy(VeilSoftwareContext *ctx, void *impl);
bool veilSoftwareTargetResize(VeilSoftwareContext *ctx, void *impl, int width, int height);
bool veilSoftwareTargetSubmit(VeilSoftwareContext *ctx, void *impl, const VeilCanvas *canvas);

VeilVulkanContext *veilVulkanContextCreate(Display *display, int screen, char *deviceNameOut, int deviceNameSize);
void veilVulkanContextDestroy(VeilVulkanContext *ctx);
void *veilVulkanTargetCreate(VeilVulkanContext *ctx, Window window, Visual *visual, int depth, int width, int height);
void veilVulkanTargetDestroy(VeilVulkanContext *ctx, void *impl);
bool veilVulkanTargetResize(VeilVulkanContext *ctx, void *impl, int width, int height);
void veilVulkanTargetGetSize(const void *impl, int *outWidth, int *outHeight);
bool veilVulkanTargetSubmit(VeilVulkanContext *ctx, void *impl, const VeilCanvas *canvas);

#endif
