#include "renderer/veilRendererInternal.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool containsIgnoreCase(const char *haystack, const char *needle)
{
	if (haystack == NULL || needle == NULL || needle[0] == '\0')
	{
		return false;
	}

	size_t nlen = strlen(needle);
	for (const char *p = haystack; *p != '\0'; p++)
	{
		size_t i = 0;
		while (i < nlen && p[i] != '\0' && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i]))
		{
			i++;
		}

		if (i == nlen)
		{
			return true;
		}
	}

	return false;
}

bool veilRendererIsSoftwareDeviceName(const char *name)
{
	if (name == NULL || name[0] == '\0')
	{
		return false;
	}

	return containsIgnoreCase(name, "llvmpipe") ||
		containsIgnoreCase(name, "lavapipe") ||
		containsIgnoreCase(name, "swiftshader") ||
		containsIgnoreCase(name, "software rasterizer") ||
		containsIgnoreCase(name, "cpu rasterizer") ||
		containsIgnoreCase(name, "swrast") ||
		containsIgnoreCase(name, "softpipe");
}

int veilRendererSelectGpuIndex(const VeilGpuCandidate *candidates, int count)
{
	int bestDiscrete = -1;
	int bestIntegrated = -1;

	for (int i = 0; i < count; i++)
	{
		const VeilGpuCandidate *c = &candidates[i];
		if (!c->supportsGraphics || !c->supportsPresent)
		{
			continue;
		}

		if (c->kind == VEIL_GPU_CPU || veilRendererIsSoftwareDeviceName(c->name))
		{
			continue;
		}

		if (c->kind == VEIL_GPU_DISCRETE && bestDiscrete < 0)
		{
			bestDiscrete = i;
		}
		else if (c->kind == VEIL_GPU_INTEGRATED && bestIntegrated < 0)
		{
			bestIntegrated = i;
		}
	}

	if (bestDiscrete >= 0)
	{
		return bestDiscrete;
	}

	return bestIntegrated;
}

const char *veilRendererBackendLabel(VeilRenderBackend backend)
{
	switch (backend)
	{
		case VEIL_BACKEND_VULKAN:
			return "Vulkan";
		case VEIL_BACKEND_SOFTWARE:
			return "Software";
		case VEIL_BACKEND_NONE:
		default:
			return "None";
	}
}

const char *veilRendererModeLabel(VeilRenderMode mode)
{
	switch (mode)
	{
		case VEIL_RENDER_VULKAN:
			return "Vulkan";
		case VEIL_RENDER_SOFTWARE:
			return "Software";
		case VEIL_RENDER_AUTO:
		default:
			return "Auto";
	}
}

VeilRenderer *veilRendererCreate(Display *display, int screen, VeilRenderMode mode)
{
	if (display == NULL)
	{
		return NULL;
	}

	VeilRenderer *r = calloc(1, sizeof(VeilRenderer));
	if (r == NULL)
	{
		return NULL;
	}

	r->display = display;
	r->screen = screen;
	r->requestedMode = mode;
	r->font = veilFontCreate();
	r->software = veilSoftwareContextCreate(display, screen);

	if (mode != VEIL_RENDER_SOFTWARE)
	{
		char gpuName[256] = "";
		r->vulkan = veilVulkanContextCreate(display, screen, gpuName, (int)sizeof(gpuName));
		if (r->vulkan != NULL)
		{
			r->activeBackend = VEIL_BACKEND_VULKAN;
			snprintf(r->deviceName, sizeof(r->deviceName), "%s", gpuName);
			return r;
		}
	}

	r->activeBackend = VEIL_BACKEND_SOFTWARE;
	snprintf(r->deviceName, sizeof(r->deviceName), "%s", veilSoftwareContextName(r->software));
	return r;
}

void veilRendererDestroy(VeilRenderer *renderer)
{
	if (renderer == NULL)
	{
		return;
	}

	if (renderer->vulkan != NULL)
	{
		veilVulkanContextDestroy(renderer->vulkan);
		renderer->vulkan = NULL;
	}

	if (renderer->software != NULL)
	{
		veilSoftwareContextDestroy(renderer->software);
		renderer->software = NULL;
	}

	if (renderer->font != NULL)
	{
		veilFontDestroy(renderer->font);
		renderer->font = NULL;
	}

	free(renderer);
}

VeilRenderBackend veilRendererGetBackend(const VeilRenderer *renderer)
{
	return renderer != NULL ? renderer->activeBackend : VEIL_BACKEND_NONE;
}

const char *veilRendererGetDeviceName(const VeilRenderer *renderer)
{
	if (renderer == NULL || renderer->deviceName[0] == '\0')
	{
		return "Unknown";
	}

	return renderer->deviceName;
}

VeilFont *veilRendererGetFont(VeilRenderer *renderer)
{
	return renderer != NULL ? renderer->font : NULL;
}

VeilRenderTarget *veilRenderTargetCreate(
	VeilRenderer *renderer,
	Window window,
	Visual *visual,
	int depth,
	int width,
	int height
)
{
	if (renderer == NULL || window == None || visual == NULL)
	{
		return NULL;
	}

	int w = width > 1 ? width : 1;
	int h = height > 1 ? height : 1;

	VeilRenderTarget *target = calloc(1, sizeof(VeilRenderTarget));
	if (target == NULL)
	{
		return NULL;
	}

	target->renderer = renderer;
	target->window = window;
	target->visual = visual;
	target->depth = depth;
	target->width = w;
	target->height = h;
	veilCanvasInit(&target->canvas, renderer->font);

	if (renderer->activeBackend == VEIL_BACKEND_VULKAN && renderer->vulkan != NULL)
	{
		target->impl = veilVulkanTargetCreate(renderer->vulkan, window, visual, depth, w, h);
		if (target->impl != NULL)
		{
			target->backend = VEIL_BACKEND_VULKAN;
			return target;
		}
	}

	target->impl = veilSoftwareTargetCreate(renderer->software, window, visual, depth, w, h);
	if (target->impl == NULL)
	{
		veilCanvasDestroy(&target->canvas);
		free(target);
		return NULL;
	}

	target->backend = VEIL_BACKEND_SOFTWARE;
	return target;
}

void veilRenderTargetDestroy(VeilRenderTarget *target)
{
	if (target == NULL)
	{
		return;
	}

	if (target->backend == VEIL_BACKEND_VULKAN && target->renderer->vulkan != NULL)
	{
		veilVulkanTargetDestroy(target->renderer->vulkan, target->impl);
	}
	else if (target->backend == VEIL_BACKEND_SOFTWARE && target->renderer->software != NULL)
	{
		veilSoftwareTargetDestroy(target->renderer->software, target->impl);
	}

	veilCanvasDestroy(&target->canvas);
	free(target);
}

bool veilRenderTargetResize(VeilRenderTarget *target, int width, int height)
{
	if (target == NULL)
	{
		return false;
	}

	int w = width > 1 ? width : 1;
	int h = height > 1 ? height : 1;
	if (w == target->width && h == target->height)
	{
		return true;
	}

	bool ok = false;
	if (target->backend == VEIL_BACKEND_VULKAN && target->renderer->vulkan != NULL)
	{
		ok = veilVulkanTargetResize(target->renderer->vulkan, target->impl, w, h);
	}
	else if (target->backend == VEIL_BACKEND_SOFTWARE && target->renderer->software != NULL)
	{
		ok = veilSoftwareTargetResize(target->renderer->software, target->impl, w, h);
	}

	if (ok)
	{
		target->width = w;
		target->height = h;
	}

	return ok;
}

VeilCanvas *veilRenderTargetBegin(VeilRenderTarget *target)
{
	if (target == NULL || target->impl == NULL)
	{
		return NULL;
	}

	if (target->backend == VEIL_BACKEND_VULKAN)
	{
		veilVulkanTargetGetSize(target->impl, &target->width, &target->height);
	}
	veilCanvasReset(&target->canvas, target->width, target->height);
	return &target->canvas;
}

bool veilRenderTargetEnd(VeilRenderTarget *target, VeilCanvas *canvas)
{
	if (target == NULL || target->impl == NULL || canvas == NULL)
	{
		return false;
	}

	if (target->backend == VEIL_BACKEND_VULKAN && target->renderer->vulkan != NULL)
	{
		bool ok = veilVulkanTargetSubmit(target->renderer->vulkan, target->impl, canvas);
		veilVulkanTargetGetSize(target->impl, &target->width, &target->height);
		return ok;
	}

	if (target->backend == VEIL_BACKEND_SOFTWARE && target->renderer->software != NULL)
	{
		return veilSoftwareTargetSubmit(target->renderer->software, target->impl, canvas);
	}

	return false;
}

int veilRenderTargetWidth(const VeilRenderTarget *target)
{
	return target != NULL ? target->width : 0;
}

int veilRenderTargetHeight(const VeilRenderTarget *target)
{
	return target != NULL ? target->height : 0;
}

VeilRenderBackend veilRenderTargetBackend(const VeilRenderTarget *target)
{
	return target != NULL ? target->backend : VEIL_BACKEND_NONE;
}
