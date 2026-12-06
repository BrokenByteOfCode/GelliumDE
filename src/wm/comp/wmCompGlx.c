#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompGlxInternal.h"

#include <X11/Xutil.h>
#include <stdlib.h>
#include <string.h>

static bool pickTfpFbConfig(Display *dpy, int screen, bool withAlpha, GLXFBConfig *outCfg)
{
	int attribs[] = {
		GLX_RENDER_TYPE, GLX_RGBA_BIT,
		GLX_DRAWABLE_TYPE, GLX_PIXMAP_BIT,
		GLX_BIND_TO_TEXTURE_TARGETS_EXT, GLX_TEXTURE_2D_BIT_EXT,
		GLX_DOUBLEBUFFER, False,
		GLX_RED_SIZE, 8,
		GLX_GREEN_SIZE, 8,
		GLX_BLUE_SIZE, 8,
		GLX_ALPHA_SIZE, withAlpha ? 8 : 0,
		None
	};

	int count = 0;
	GLXFBConfig *list = glXChooseFBConfig(dpy, screen, attribs, &count);
	if (list == NULL || count <= 0)
	{
		if (list != NULL)
		{
			XFree(list);
		}
		return false;
	}

	bool found = false;
	for (int i = 0; i < count; i++)
	{
		int r = 0;
		int g = 0;
		int b = 0;
		int a = 0;
		int bindRgba = 0;
		int bindRgb = 0;
		int srgb = 0;
		int samples = 0;
		glXGetFBConfigAttrib(dpy, list[i], GLX_RED_SIZE, &r);
		glXGetFBConfigAttrib(dpy, list[i], GLX_GREEN_SIZE, &g);
		glXGetFBConfigAttrib(dpy, list[i], GLX_BLUE_SIZE, &b);
		glXGetFBConfigAttrib(dpy, list[i], GLX_ALPHA_SIZE, &a);
		glXGetFBConfigAttrib(dpy, list[i], GLX_BIND_TO_TEXTURE_RGBA_EXT, &bindRgba);
		glXGetFBConfigAttrib(dpy, list[i], GLX_BIND_TO_TEXTURE_RGB_EXT, &bindRgb);
		glXGetFBConfigAttrib(dpy, list[i], GLX_FRAMEBUFFER_SRGB_CAPABLE_ARB, &srgb);
		glXGetFBConfigAttrib(dpy, list[i], GLX_SAMPLE_BUFFERS, &samples);

		if (r != 8 || g != 8 || b != 8 || samples != 0)
		{
			continue;
		}
		if (withAlpha && (a != 8 || !bindRgba))
		{
			continue;
		}
		if (!withAlpha && (a != 0 || !bindRgb))
		{
			continue;
		}
		if (srgb != 0)
		{
			continue;
		}

		*outCfg = list[i];
		found = true;
		break;
	}

	if (!found)
	{
		for (int i = 0; i < count; i++)
		{
			int r = 0;
			int g = 0;
			int b = 0;
			int bindOk = 0;
			glXGetFBConfigAttrib(dpy, list[i], GLX_RED_SIZE, &r);
			glXGetFBConfigAttrib(dpy, list[i], GLX_GREEN_SIZE, &g);
			glXGetFBConfigAttrib(dpy, list[i], GLX_BLUE_SIZE, &b);
			glXGetFBConfigAttrib(dpy, list[i], withAlpha ? GLX_BIND_TO_TEXTURE_RGBA_EXT : GLX_BIND_TO_TEXTURE_RGB_EXT, &bindOk);
			if (r == 8 && g == 8 && b == 8 && bindOk)
			{
				*outCfg = list[i];
				found = true;
				break;
			}
		}
	}

	XFree(list);
	return found;
}

static void compGlxShutdown(WmComp *comp)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompGlxContext *ctx = (CompGlxContext *)comp->backendData;
	comp->backendData = NULL;

	if (ctx->glxDisplay != NULL && ctx->glxCtx != NULL)
	{
		glXMakeCurrent(ctx->glxDisplay, ctx->outputWin, ctx->glxCtx);
		compGlxDestroyFbo(&ctx->scene);
		compGlxDestroyFbo(&ctx->blurHalf);
		compGlxDestroyFbo(&ctx->blurQuarter);
		compGlxDestroyFbo(&ctx->blurEighth);
		if (ctx->progWindow != 0)
		{
			glDeleteProgram(ctx->progWindow);
		}
		if (ctx->progShadow != 0)
		{
			glDeleteProgram(ctx->progShadow);
		}
		if (ctx->progBlurDown != 0)
		{
			glDeleteProgram(ctx->progBlurDown);
		}
		if (ctx->progBlurUp != 0)
		{
			glDeleteProgram(ctx->progBlurUp);
		}
		if (ctx->vao != 0)
		{
			glDeleteVertexArrays(1, &ctx->vao);
		}
		glXMakeCurrent(ctx->glxDisplay, None, NULL);
		glXDestroyContext(ctx->glxDisplay, ctx->glxCtx);
	}

	if (ctx->glxDisplay != NULL)
	{
		XCloseDisplay(ctx->glxDisplay);
	}
	free(ctx);
}

static bool compGlxInit(WmComp *comp, Display *dpy, int screen, Window outputWin, int width, int height)
{
	CompGlxContext *ctx = calloc(1, sizeof(CompGlxContext));
	if (ctx == NULL)
	{
		return false;
	}

	ctx->display = dpy;
	ctx->glxDisplay = XOpenDisplay(DisplayString(dpy));
	ctx->screen = screen;
	ctx->outputWin = outputWin;
	comp->backendData = ctx;

	if (ctx->glxDisplay == NULL)
	{
		compGlxShutdown(comp);
		return false;
	}

	int glxErr = 0;
	int glxEv = 0;
	if (!glXQueryExtension(ctx->glxDisplay, &glxErr, &glxEv))
	{
		compGlxShutdown(comp);
		return false;
	}

	const char *exts = glXQueryExtensionsString(ctx->glxDisplay, screen);
	if (exts == NULL || strstr(exts, "GLX_EXT_texture_from_pixmap") == NULL)
	{
		compGlxShutdown(comp);
		return false;
	}

	ctx->pfnBindTexImage = (PFNGLXBINDTEXIMAGEEXTPROC)glXGetProcAddressARB((const GLubyte *)"glXBindTexImageEXT");
	ctx->pfnReleaseTexImage = (PFNGLXRELEASETEXIMAGEEXTPROC)glXGetProcAddressARB((const GLubyte *)"glXReleaseTexImageEXT");
	ctx->pfnSwapIntervalExt = (PfnGlxSwapIntervalExt)glXGetProcAddressARB((const GLubyte *)"glXSwapIntervalEXT");
	ctx->pfnSwapIntervalMesa = (PfnGlxSwapIntervalMesa)glXGetProcAddressARB((const GLubyte *)"glXSwapIntervalMESA");
	if (ctx->pfnBindTexImage == NULL || ctx->pfnReleaseTexImage == NULL)
	{
		compGlxShutdown(comp);
		return false;
	}

	int winAttribs[] = {
		GLX_RENDER_TYPE, GLX_RGBA_BIT,
		GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT,
		GLX_DOUBLEBUFFER, True,
		GLX_RED_SIZE, 8,
		GLX_GREEN_SIZE, 8,
		GLX_BLUE_SIZE, 8,
		None
	};
	int nfb = 0;
	GLXFBConfig *fbs = glXChooseFBConfig(ctx->glxDisplay, screen, winAttribs, &nfb);
	if (fbs == NULL || nfb <= 0)
	{
		compGlxShutdown(comp);
		return false;
	}

	GLXFBConfig winFb = fbs[0];
	VisualID defVisId = XVisualIDFromVisual(DefaultVisual(ctx->glxDisplay, screen));
	for (int i = 0; i < nfb; i++)
	{
		int vid = 0;
		int srgb = 0;
		glXGetFBConfigAttrib(ctx->glxDisplay, fbs[i], GLX_VISUAL_ID, &vid);
		glXGetFBConfigAttrib(ctx->glxDisplay, fbs[i], GLX_FRAMEBUFFER_SRGB_CAPABLE_ARB, &srgb);
		if ((VisualID)vid == defVisId && srgb == 0)
		{
			winFb = fbs[i];
			break;
		}
	}

	typedef GLXContext (*PfnCreateContextAttribs)(Display *, GLXFBConfig, GLXContext, Bool, const int *);
	PfnCreateContextAttribs pfnCreateAttribs = (PfnCreateContextAttribs)glXGetProcAddressARB((const GLubyte *)"glXCreateContextAttribsARB");
	if (pfnCreateAttribs != NULL)
	{
		int ctxAttribs[] = {
			GLX_CONTEXT_MAJOR_VERSION_ARB, 3,
			GLX_CONTEXT_MINOR_VERSION_ARB, 3,
			GLX_CONTEXT_PROFILE_MASK_ARB, GLX_CONTEXT_CORE_PROFILE_BIT_ARB,
			None
		};
		ctx->glxCtx = pfnCreateAttribs(ctx->glxDisplay, winFb, NULL, True, ctxAttribs);
	}
	if (ctx->glxCtx == NULL)
	{
		ctx->glxCtx = glXCreateNewContext(ctx->glxDisplay, winFb, GLX_RGBA_TYPE, NULL, True);
	}
	XFree(fbs);

	if (ctx->glxCtx == NULL || !glXMakeCurrent(ctx->glxDisplay, outputWin, ctx->glxCtx))
	{
		compGlxShutdown(comp);
		return false;
	}

	const char *rendererStr = (const char *)glGetString(GL_RENDERER);
	if (rendererStr != NULL && (strstr(rendererStr, "llvmpipe") != NULL || strstr(rendererStr, "softpipe") != NULL))
	{
		compGlxShutdown(comp);
		return false;
	}

	ctx->hasFbRgba = pickTfpFbConfig(ctx->glxDisplay, screen, true, &ctx->fbRgba);
	ctx->hasFbRgb = pickTfpFbConfig(ctx->glxDisplay, screen, false, &ctx->fbRgb);
	if (!ctx->hasFbRgba && !ctx->hasFbRgb)
	{
		compGlxShutdown(comp);
		return false;
	}

	if (ctx->pfnSwapIntervalExt != NULL)
	{
		ctx->pfnSwapIntervalExt(ctx->glxDisplay, outputWin, 1);
	}
	else if (ctx->pfnSwapIntervalMesa != NULL)
	{
		ctx->pfnSwapIntervalMesa(1);
	}

	glGenVertexArrays(1, &ctx->vao);
	if (!compGlxInitPrograms(ctx) || !compGlxRebuildTargets(ctx, width, height))
	{
		compGlxShutdown(comp);
		return false;
	}

	return true;
}

static bool gGlxTexXError = false;

static int glxTexErrorHandler(Display *dpy, XErrorEvent *ev)
{
	(void)dpy;
	(void)ev;
	gGlxTexXError = true;
	return 0;
}

static void compGlxResize(WmComp *comp, int width, int height)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompGlxContext *ctx = (CompGlxContext *)comp->backendData;
	XSync(ctx->display, False);
	XSync(ctx->glxDisplay, False);
	if (!glXMakeCurrent(ctx->glxDisplay, ctx->outputWin, ctx->glxCtx))
	{
		return;
	}
	glXWaitX();
	compGlxRebuildTargets(ctx, width, height);
}

static void *compGlxCreateTex(WmComp *comp, Pixmap pixmap, int width, int height, int depth)
{
	if (comp == NULL || comp->backendData == NULL || pixmap == None || width <= 0 || height <= 0)
	{
		return NULL;
	}
	CompGlxContext *ctx = (CompGlxContext *)comp->backendData;
	XSync(ctx->display, False);
	if (!glXMakeCurrent(ctx->glxDisplay, ctx->outputWin, ctx->glxCtx))
	{
		return NULL;
	}

	bool useRgba = (depth == 32 && ctx->hasFbRgba) || !ctx->hasFbRgb;
	GLXFBConfig cfg = useRgba ? ctx->fbRgba : ctx->fbRgb;
	int pixAttribs[] = {
		GLX_TEXTURE_TARGET_EXT, GLX_TEXTURE_2D_EXT,
		GLX_TEXTURE_FORMAT_EXT, useRgba ? GLX_TEXTURE_FORMAT_RGBA_EXT : GLX_TEXTURE_FORMAT_RGB_EXT,
		None
	};

	gGlxTexXError = false;
	int (*prevHandler)(Display *, XErrorEvent *) = XSetErrorHandler(glxTexErrorHandler);
	GLXPixmap glxPix = glXCreatePixmap(ctx->glxDisplay, cfg, pixmap, pixAttribs);
	XSync(ctx->glxDisplay, False);
	XSetErrorHandler(prevHandler);
	if (glxPix == None || gGlxTexXError)
	{
		if (glxPix != None)
		{
			int (*prevCleanup)(Display *, XErrorEvent *) = XSetErrorHandler(glxTexErrorHandler);
			glXDestroyPixmap(ctx->glxDisplay, glxPix);
			XSync(ctx->glxDisplay, False);
			XSetErrorHandler(prevCleanup);
		}
		return NULL;
	}

	CompGlxTex *tex = calloc(1, sizeof(CompGlxTex));
	if (tex == NULL)
	{
		glXDestroyPixmap(ctx->glxDisplay, glxPix);
		return NULL;
	}

	tex->width = width;
	tex->height = height;
	tex->depth = depth;
	tex->glxPixmap = glxPix;

	unsigned int yInv = 0;
	glXQueryDrawable(ctx->glxDisplay, glxPix, GLX_Y_INVERTED_EXT, &yInv);
	tex->yInverted = (yInv != 0);

	glGenTextures(1, &tex->tex);
	glBindTexture(GL_TEXTURE_2D, tex->tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	ctx->pfnBindTexImage(ctx->glxDisplay, glxPix, GLX_FRONT_LEFT_EXT, NULL);
	tex->bound = true;
	glBindTexture(GL_TEXTURE_2D, 0);

	return tex;
}

static void compGlxUpdateTexRegion(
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
)
{
	(void)pixmap;
	(void)rx;
	(void)ry;
	(void)rw;
	(void)rh;
	if (comp == NULL || comp->backendData == NULL || texHandle == NULL)
	{
		return;
	}
	CompGlxContext *ctx = (CompGlxContext *)comp->backendData;
	CompGlxTex *tex = (CompGlxTex *)texHandle;
	if (tex->width != width || tex->height != height || tex->depth != depth || tex->glxPixmap == None)
	{
		return;
	}

	if (!glXMakeCurrent(ctx->glxDisplay, ctx->outputWin, ctx->glxCtx))
	{
		return;
	}
	glBindTexture(GL_TEXTURE_2D, tex->tex);
	if (tex->bound)
	{
		ctx->pfnReleaseTexImage(ctx->glxDisplay, tex->glxPixmap, GLX_FRONT_LEFT_EXT);
	}
	ctx->pfnBindTexImage(ctx->glxDisplay, tex->glxPixmap, GLX_FRONT_LEFT_EXT, NULL);
	tex->bound = true;
	glBindTexture(GL_TEXTURE_2D, 0);
}

static void compGlxUpdateTex(WmComp *comp, void *texHandle, Pixmap pixmap, int width, int height, int depth)
{
	compGlxUpdateTexRegion(comp, texHandle, pixmap, width, height, depth, 0, 0, width, height);
}

static void compGlxDestroyTex(WmComp *comp, void *texHandle)
{
	if (comp == NULL || comp->backendData == NULL || texHandle == NULL)
	{
		return;
	}
	CompGlxContext *ctx = (CompGlxContext *)comp->backendData;
	CompGlxTex *tex = (CompGlxTex *)texHandle;

	if (glXMakeCurrent(ctx->glxDisplay, ctx->outputWin, ctx->glxCtx))
	{
		if (tex->glxPixmap != None)
		{
			if (tex->bound)
			{
				ctx->pfnReleaseTexImage(ctx->glxDisplay, tex->glxPixmap, GLX_FRONT_LEFT_EXT);
			}
			glXDestroyPixmap(ctx->glxDisplay, tex->glxPixmap);
		}
		if (tex->tex != 0)
		{
			glDeleteTextures(1, &tex->tex);
		}
	}
	free(tex);
}

const WmCompBackend kWmCompGlxBackend = {
	"GLX",
	compGlxInit,
	compGlxShutdown,
	compGlxResize,
	compGlxCreateTex,
	compGlxUpdateTex,
	compGlxUpdateTexRegion,
	compGlxDestroyTex,
	compGlxRenderFrame
};
