#ifndef VEIL_RENDERER_H
#define VEIL_RENDERER_H

#include "renderer/veilCanvas.h"
#include "state/veilConfig.h"

#include <X11/Xlib.h>
#include <stdbool.h>
#include <stdint.h>

typedef enum
{
	VEIL_BACKEND_NONE = 0,
	VEIL_BACKEND_SOFTWARE = 1,
	VEIL_BACKEND_VULKAN = 2
} VeilRenderBackend;

typedef enum
{
	VEIL_GPU_OTHER = 0,
	VEIL_GPU_INTEGRATED = 1,
	VEIL_GPU_DISCRETE = 2,
	VEIL_GPU_VIRTUAL = 3,
	VEIL_GPU_CPU = 4
} VeilGpuKind;

typedef struct
{
	char name[256];
	VeilGpuKind kind;
	bool supportsGraphics;
	bool supportsPresent;
} VeilGpuCandidate;

typedef struct VeilRenderer VeilRenderer;
typedef struct VeilRenderTarget VeilRenderTarget;

bool veilRendererIsSoftwareDeviceName(const char *name);
int veilRendererSelectGpuIndex(const VeilGpuCandidate *candidates, int count);
const char *veilRendererBackendLabel(VeilRenderBackend backend);
const char *veilRendererModeLabel(VeilRenderMode mode);

VeilRenderer *veilRendererCreate(Display *display, int screen, VeilRenderMode mode);
void veilRendererDestroy(VeilRenderer *renderer);
VeilRenderBackend veilRendererGetBackend(const VeilRenderer *renderer);
const char *veilRendererGetDeviceName(const VeilRenderer *renderer);
VeilFont *veilRendererGetFont(VeilRenderer *renderer);

VeilRenderTarget *veilRenderTargetCreate(
	VeilRenderer *renderer,
	Window window,
	Visual *visual,
	int depth,
	int width,
	int height
);
void veilRenderTargetDestroy(VeilRenderTarget *target);
bool veilRenderTargetResize(VeilRenderTarget *target, int width, int height);
VeilCanvas *veilRenderTargetBegin(VeilRenderTarget *target);
bool veilRenderTargetEnd(VeilRenderTarget *target, VeilCanvas *canvas);
int veilRenderTargetWidth(const VeilRenderTarget *target);
int veilRenderTargetHeight(const VeilRenderTarget *target);
VeilRenderBackend veilRenderTargetBackend(const VeilRenderTarget *target);
VeilImage *veilCanvasRasterizeToImage(const VeilCanvas *canvas);

#endif
