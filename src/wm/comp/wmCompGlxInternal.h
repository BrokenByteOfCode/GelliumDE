#ifndef WM_COMP_GLX_INTERNAL_H
#define WM_COMP_GLX_INTERNAL_H

#define GL_GLEXT_PROTOTYPES

#include "wm/comp/wmCompInternal.h"

#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glx.h>
#include <GL/glxext.h>

typedef void (*PfnGlxSwapIntervalExt)(Display *, GLXDrawable, int);
typedef int (*PfnGlxSwapIntervalMesa)(unsigned int);

typedef struct
{
	GLuint fbo;
	GLuint tex;
	int width;
	int height;
} CompGlxFbo;

typedef struct
{
	int width;
	int height;
	int depth;
	bool yInverted;
	bool bound;
	GLXPixmap glxPixmap;
	GLuint tex;
} CompGlxTex;

typedef struct
{
	Display *display;
	Display *glxDisplay;
	int screen;
	Window outputWin;
	int width;
	int height;

	GLXContext glxCtx;
	GLXFBConfig fbRgba;
	GLXFBConfig fbRgb;
	bool hasFbRgba;
	bool hasFbRgb;

	PFNGLXBINDTEXIMAGEEXTPROC pfnBindTexImage;
	PFNGLXRELEASETEXIMAGEEXTPROC pfnReleaseTexImage;
	PfnGlxSwapIntervalExt pfnSwapIntervalExt;
	PfnGlxSwapIntervalMesa pfnSwapIntervalMesa;

	GLuint vao;
	GLuint progWindow;
	GLuint progShadow;
	GLuint progBlurDown;
	GLuint progBlurUp;

	GLint uWinDst;
	GLint uWinUv;
	GLint uWinVp;
	GLint uWinParams;
	GLint uWinBorder;
	GLint uWinFill;
	GLint uWinTex;

	GLint uShadDst;
	GLint uShadClip;
	GLint uShadVp;
	GLint uShadParams;

	GLint uBdTexel;
	GLint uBdTex;
	GLint uBuTexel;
	GLint uBuTex;

	CompGlxFbo scene;
	CompGlxFbo blurHalf;
	CompGlxFbo blurQuarter;
	CompGlxFbo blurEighth;
} CompGlxContext;

bool compGlxInitPrograms(CompGlxContext *ctx);
void compGlxDestroyFbo(CompGlxFbo *f);
bool compGlxRebuildTargets(CompGlxContext *ctx, int w, int h);
void compGlxRenderFrame(
	WmComp *comp,
	const WmCompDrawItem *items,
	int itemCount,
	void *wallpaperTex,
	int wallW,
	int wallH
);

#endif
