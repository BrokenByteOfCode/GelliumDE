#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompGlxInternal.h"

#include <time.h>

static double glxNowMs(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec * 1e-6;
}

static void runBlurPass(CompGlxContext *ctx, GLuint prog, GLint uTexel, GLint uTex, const CompGlxFbo *src, const CompGlxFbo *dst)
{
	glBindFramebuffer(GL_FRAMEBUFFER, dst->fbo);
	glViewport(0, 0, dst->width, dst->height);
	glDisable(GL_BLEND);
	glUseProgram(prog);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, src->tex);
	glUniform1i(uTex, 0);
	glUniform2f(uTexel, 1.0f / (float)src->width, 1.0f / (float)src->height);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void runDualKawaseGlx(CompGlxContext *ctx)
{
	runBlurPass(ctx, ctx->progBlurDown, ctx->uBdTexel, ctx->uBdTex, &ctx->scene, &ctx->blurHalf);
	runBlurPass(ctx, ctx->progBlurDown, ctx->uBdTexel, ctx->uBdTex, &ctx->blurHalf, &ctx->blurQuarter);
	runBlurPass(ctx, ctx->progBlurDown, ctx->uBdTexel, ctx->uBdTex, &ctx->blurQuarter, &ctx->blurEighth);
	runBlurPass(ctx, ctx->progBlurUp, ctx->uBuTexel, ctx->uBuTex, &ctx->blurEighth, &ctx->blurQuarter);
	runBlurPass(ctx, ctx->progBlurUp, ctx->uBuTexel, ctx->uBuTex, &ctx->blurQuarter, &ctx->blurHalf);

	glBindFramebuffer(GL_FRAMEBUFFER, ctx->scene.fbo);
	glViewport(0, 0, ctx->scene.width, ctx->scene.height);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}

static void drawWindowQuad(
	CompGlxContext *ctx,
	GLuint tex,
	float x,
	float y,
	float w,
	float h,
	float u0,
	float v0,
	float u1,
	float v1,
	float radius,
	float opacity,
	bool hasAlpha,
	float borderWidth,
	float borderR,
	float borderG,
	float borderB,
	float borderA
)
{
	glUseProgram(ctx->progWindow);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, tex);
	glUniform1i(ctx->uWinTex, 0);
	glUniform4f(ctx->uWinDst, x, y, w, h);
	glUniform4f(ctx->uWinUv, u0, v0, u1, v1);
	glUniform4f(ctx->uWinVp, (float)ctx->scene.width, (float)ctx->scene.height, 0.0f, 0.0f);
	glUniform4f(ctx->uWinParams, radius, opacity, hasAlpha ? 1.0f : 0.0f, borderWidth);
	glUniform4f(ctx->uWinBorder, borderR, borderG, borderB, borderA);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void drawOverlayQuadGlx(CompGlxContext *ctx, const WmCompDrawItem *it)
{
	glUseProgram(ctx->progWindow);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, ctx->blurHalf.tex);
	glUniform1i(ctx->uWinTex, 0);
	glUniform4f(ctx->uWinDst, it->x, it->y, it->w, it->h);
	glUniform4f(ctx->uWinUv, 0.0f, 0.0f, 1.0f, 1.0f);
	glUniform4f(ctx->uWinVp, (float)ctx->scene.width, (float)ctx->scene.height, 0.0f, 0.0f);
	glUniform4f(ctx->uWinParams, it->cornerRadius, it->opacity, 2.0f, it->borderWidth);
	glUniform4f(ctx->uWinBorder, it->borderR, it->borderG, it->borderB, it->borderA);
	glUniform4f(ctx->uWinFill, it->fillR, it->fillG, it->fillB, it->fillA);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

static void drawShadowQuad(CompGlxContext *ctx, const WmCompDrawItem *it)
{
	float pad = it->shadowRadius * 1.4f;
	float sx = it->x + it->shadowOffsetX - pad;
	float sy = it->y + it->shadowOffsetY - pad;
	float sw = it->w + pad * 2.0f;
	float sh = it->h + pad * 2.0f;

	glUseProgram(ctx->progShadow);
	glUniform4f(ctx->uShadDst, sx, sy, sw, sh);
	glUniform4f(ctx->uShadClip, it->shadowClipX, it->shadowClipY, it->shadowClipX + it->shadowClipW, it->shadowClipY + it->shadowClipH);
	glUniform4f(ctx->uShadVp, (float)ctx->scene.width, (float)ctx->scene.height, 0.0f, 0.0f);
	glUniform4f(ctx->uShadParams, it->cornerRadius, it->shadowOpacity * it->opacity, pad, it->shadowRadius);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

void compGlxRenderFrame(
	WmComp *comp,
	const WmCompDrawItem *items,
	int itemCount,
	void *wallpaperTex,
	int wallW,
	int wallH
)
{
	if (comp == NULL || comp->backendData == NULL)
	{
		return;
	}
	CompGlxContext *ctx = (CompGlxContext *)comp->backendData;
	double tDrawStart = glxNowMs();
	comp->perf.lastWaitMs = 0.0;
	comp->perf.lastBlurPasses = 0;

	if (!glXMakeCurrent(ctx->glxDisplay, ctx->outputWin, ctx->glxCtx))
	{
		return;
	}
	if (ctx->scene.fbo == 0 || ctx->scene.width <= 0 || ctx->scene.height <= 0 ||
		ctx->blurHalf.fbo == 0 || ctx->blurQuarter.fbo == 0 || ctx->blurEighth.fbo == 0)
	{
		if (!compGlxRebuildTargets(ctx, comp->rootW, comp->rootH))
		{
			return;
		}
	}
	glBindVertexArray(ctx->vao);
	glBindFramebuffer(GL_FRAMEBUFFER, ctx->scene.fbo);
	glViewport(0, 0, ctx->scene.width, ctx->scene.height);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_SCISSOR_TEST);
	glClearColor(0.05f, 0.07f, 0.11f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

	if (wallpaperTex != NULL && wallW > 0 && wallH > 0)
	{
		const CompGlxTex *wt = (const CompGlxTex *)wallpaperTex;
		float v0 = wt->yInverted ? 1.0f : 0.0f;
		float v1 = wt->yInverted ? 0.0f : 1.0f;
		drawWindowQuad(ctx, wt->tex, 0.0f, 0.0f, (float)ctx->scene.width, (float)ctx->scene.height, 0.0f, v0, 1.0f, v1, 0.0f, 1.0f, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	}

	float invW = 1.0f / (float)ctx->scene.width;
	float invH = 1.0f / (float)ctx->scene.height;

	for (int i = 0; i < itemCount; i++)
	{
		const WmCompDrawItem *it = &items[i];
		if (it->w <= 0.5f || it->h <= 0.5f || it->opacity <= 0.004f)
		{
			continue;
		}
		if (it->isOverlay)
		{
			drawOverlayQuadGlx(ctx, it);
			continue;
		}
		const CompGlxTex *tex = (const CompGlxTex *)it->texHandle;
		if (tex == NULL || tex->tex == 0)
		{
			continue;
		}

		if (it->blurBackground && it->opacity > 0.01f && it->blurW > 0.5f && it->blurH > 0.5f)
		{
			comp->perf.lastBlurPasses++;
			runDualKawaseGlx(ctx);
			if (it->hasShadow)
			{
				drawShadowQuad(ctx, it);
			}
			float u0 = it->blurX * invW;
			float u1 = (it->blurX + it->blurW) * invW;
			float v0 = 1.0f - it->blurY * invH;
			float v1 = 1.0f - (it->blurY + it->blurH) * invH;
			drawWindowQuad(
				ctx,
				ctx->blurHalf.tex,
				it->blurX,
				it->blurY,
				it->blurW,
				it->blurH,
				u0,
				v0,
				u1,
				v1,
				it->blurRadius,
				it->opacity,
				false,
				0.0f,
				0.0f,
				0.0f,
				0.0f,
				0.0f
			);
		}
		else if (it->hasShadow)
		{
			drawShadowQuad(ctx, it);
		}

		float v0 = tex->yInverted ? 1.0f : 0.0f;
		float v1 = tex->yInverted ? 0.0f : 1.0f;
		drawWindowQuad(
			ctx,
			tex->tex,
			it->x,
			it->y,
			it->w,
			it->h,
			0.0f,
			v0,
			1.0f,
			v1,
			it->cornerRadius,
			it->opacity,
			it->hasAlpha,
			it->borderWidth,
			it->borderR,
			it->borderG,
			it->borderB,
			it->borderA
		);
	}

	glBindFramebuffer(GL_READ_FRAMEBUFFER, ctx->scene.fbo);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
	glBlitFramebuffer(0, 0, ctx->scene.width, ctx->scene.height, 0, 0, ctx->width, ctx->height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	double tPresStart = glxNowMs();
	comp->perf.lastDrawMs = tPresStart - tDrawStart;
	glXSwapBuffers(ctx->glxDisplay, ctx->outputWin);
	comp->perf.lastPresentMs = glxNowMs() - tPresStart;
}
