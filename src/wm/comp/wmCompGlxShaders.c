#define _POSIX_C_SOURCE 200809L

#include "wm/comp/wmCompGlxInternal.h"

#include <stddef.h>

static const char *kVertSrc =
	"#version 330 core\n"
	"uniform vec4 uDst;\n"
	"uniform vec4 uUv;\n"
	"uniform vec4 uVp;\n"
	"out vec2 vUv;\n"
	"out vec2 vLocal;\n"
	"out vec2 vScreen;\n"
	"void main()\n"
	"{\n"
	"	vec2 pos[6] = vec2[6](\n"
	"		vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),\n"
	"		vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0)\n"
	"	);\n"
	"	vec2 c = pos[gl_VertexID];\n"
	"	vec2 px = uDst.xy + c * uDst.zw;\n"
	"	vec2 ndc = vec2((px.x / uVp.x) * 2.0 - 1.0, 1.0 - (px.y / uVp.y) * 2.0);\n"
	"	gl_Position = vec4(ndc, 0.0, 1.0);\n"
	"	vUv = mix(uUv.xy, uUv.zw, c);\n"
	"	vLocal = c * uDst.zw;\n"
	"	vScreen = px;\n"
	"}\n";

static const char *kFragWindowSrc =
	"#version 330 core\n"
	"uniform sampler2D uTex;\n"
	"uniform vec4 uDst;\n"
	"uniform vec4 uParams;\n"
	"uniform vec4 uBorderColor;\n"
	"uniform vec4 uFillColor;\n"
	"in vec2 vUv;\n"
	"in vec2 vLocal;\n"
	"out vec4 oColor;\n"
	"float sdRoundedBox(vec2 p, vec2 b, float r)\n"
	"{\n"
	"	vec2 q = abs(p) - b + vec2(r);\n"
	"	return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	float mask = 1.0;\n"
	"	float radius = uParams.x;\n"
	"	float borderWidth = uParams.w;\n"
	"	float d = 0.0;\n"
	"	if (radius > 0.5 || borderWidth > 0.05)\n"
	"	{\n"
	"		vec2 halfSize = uDst.zw * 0.5;\n"
	"		d = sdRoundedBox(vLocal - halfSize, halfSize, min(max(radius, 0.0), min(halfSize.x, halfSize.y)));\n"
	"		mask = 1.0 - smoothstep(-0.65, 0.65, d);\n"
	"		if (mask <= 0.001) { discard; }\n"
	"	}\n"
	"	vec4 base;\n"
	"	if (uParams.z > 1.5)\n"
	"	{\n"
	"		float gradT = clamp(vLocal.y / max(uDst.w, 1.0), 0.0, 1.0);\n"
	"		vec3 topRgb = min(uFillColor.rgb + vec3(0.18), vec3(1.0));\n"
	"		vec3 fillRgb = mix(topRgb, uFillColor.rgb, gradT);\n"
	"		float fillAlpha = mix(uFillColor.a * 1.25, uFillColor.a * 0.72, gradT) * uParams.y * mask;\n"
	"		base = vec4(fillRgb * fillAlpha, fillAlpha);\n"
	"	}\n"
	"	else\n"
	"	{\n"
	"		vec4 texel = texture(uTex, vUv);\n"
	"		float op = uParams.y * mask;\n"
	"		base = (uParams.z > 0.5) ? vec4(texel.rgb * op, texel.a * op) : vec4(texel.rgb * op, op);\n"
	"	}\n"
	"	if (borderWidth > 0.05 && uBorderColor.a > 0.001)\n"
	"	{\n"
	"		float inner = smoothstep(-borderWidth - 0.65, -borderWidth + 0.65, d);\n"
	"		float bAlpha = mask * inner * uBorderColor.a * uParams.y;\n"
	"		vec4 bPremul = vec4(uBorderColor.rgb * bAlpha, bAlpha);\n"
	"		oColor = bPremul + base * (1.0 - bAlpha);\n"
	"	}\n"
	"	else\n"
	"	{\n"
	"		oColor = base;\n"
	"	}\n"
	"}\n";

static const char *kFragShadowSrc =
	"#version 330 core\n"
	"uniform vec4 uDst;\n"
	"uniform vec4 uClip;\n"
	"uniform vec4 uParams;\n"
	"in vec2 vLocal;\n"
	"in vec2 vScreen;\n"
	"out vec4 oColor;\n"
	"float sdRoundedBox(vec2 p, vec2 b, float r)\n"
	"{\n"
	"	vec2 q = abs(p) - b + vec2(r);\n"
	"	return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;\n"
	"}\n"
	"void main()\n"
	"{\n"
	"	if (vScreen.x < uClip.x || vScreen.y < uClip.y || vScreen.x > uClip.z || vScreen.y > uClip.w)\n"
	"	{\n"
	"		discard;\n"
	"	}\n"
	"	float pad = uParams.z;\n"
	"	vec2 boxSize = max(uDst.zw - vec2(pad * 2.0), vec2(2.0));\n"
	"	vec2 halfBox = boxSize * 0.5;\n"
	"	float r = min(uParams.x, min(halfBox.x, halfBox.y));\n"
	"	float d = sdRoundedBox(vLocal - uDst.zw * 0.5, halfBox, r);\n"
	"	float sigma = max(uParams.w * 0.45, 2.0);\n"
	"	float falloff = exp(-max(d, 0.0) * max(d, 0.0) / (2.0 * sigma * sigma));\n"
	"	if (d < 0.0) { falloff = 1.0; }\n"
	"	float a = clamp(falloff * uParams.y, 0.0, 1.0);\n"
	"	if (a <= 0.002) { discard; }\n"
	"	oColor = vec4(0.0, 0.0, 0.0, a);\n"
	"}\n";

static const char *kVertFullSrc =
	"#version 330 core\n"
	"out vec2 vUv;\n"
	"void main()\n"
	"{\n"
	"	vec2 pos[6] = vec2[6](\n"
	"		vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),\n"
	"		vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0)\n"
	"	);\n"
	"	vec2 c = pos[gl_VertexID];\n"
	"	gl_Position = vec4(c * 2.0 - 1.0, 0.0, 1.0);\n"
	"	vUv = c;\n"
	"}\n";

static const char *kFragBlurDownSrc =
	"#version 330 core\n"
	"uniform sampler2D uTex;\n"
	"uniform vec2 uTexel;\n"
	"in vec2 vUv;\n"
	"out vec4 oColor;\n"
	"void main()\n"
	"{\n"
	"	vec2 h = uTexel * 1.5;\n"
	"	vec4 sum = texture(uTex, vUv) * 4.0;\n"
	"	sum += texture(uTex, vUv - h);\n"
	"	sum += texture(uTex, vUv + h);\n"
	"	sum += texture(uTex, vUv + vec2(h.x, -h.y));\n"
	"	sum += texture(uTex, vUv - vec2(h.x, -h.y));\n"
	"	oColor = sum * 0.125;\n"
	"}\n";

static const char *kFragBlurUpSrc =
	"#version 330 core\n"
	"uniform sampler2D uTex;\n"
	"uniform vec2 uTexel;\n"
	"in vec2 vUv;\n"
	"out vec4 oColor;\n"
	"void main()\n"
	"{\n"
	"	vec2 h = uTexel * 1.5;\n"
	"	vec4 sum = texture(uTex, vUv + vec2(-h.x * 2.0, 0.0));\n"
	"	sum += texture(uTex, vUv + vec2(-h.x, h.y)) * 2.0;\n"
	"	sum += texture(uTex, vUv + vec2(0.0, h.y * 2.0));\n"
	"	sum += texture(uTex, vUv + vec2(h.x, h.y)) * 2.0;\n"
	"	sum += texture(uTex, vUv + vec2(h.x * 2.0, 0.0));\n"
	"	sum += texture(uTex, vUv + vec2(h.x, -h.y)) * 2.0;\n"
	"	sum += texture(uTex, vUv + vec2(0.0, -h.y * 2.0));\n"
	"	sum += texture(uTex, vUv + vec2(-h.x, -h.y)) * 2.0;\n"
	"	oColor = sum * (1.0 / 12.0);\n"
	"}\n";

static GLuint compileShader(GLenum type, const char *src)
{
	GLuint sh = glCreateShader(type);
	glShaderSource(sh, 1, &src, NULL);
	glCompileShader(sh);
	GLint ok = 0;
	glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		glDeleteShader(sh);
		return 0;
	}
	return sh;
}

static GLuint linkProgram(const char *vertSrc, const char *fragSrc)
{
	GLuint vs = compileShader(GL_VERTEX_SHADER, vertSrc);
	GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragSrc);
	if (vs == 0 || fs == 0)
	{
		if (vs != 0)
		{
			glDeleteShader(vs);
		}
		if (fs != 0)
		{
			glDeleteShader(fs);
		}
		return 0;
	}

	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);
	glDeleteShader(vs);
	glDeleteShader(fs);

	GLint ok = 0;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok)
	{
		glDeleteProgram(prog);
		return 0;
	}
	return prog;
}

bool compGlxInitPrograms(CompGlxContext *ctx)
{
	ctx->progWindow = linkProgram(kVertSrc, kFragWindowSrc);
	ctx->progShadow = linkProgram(kVertSrc, kFragShadowSrc);
	ctx->progBlurDown = linkProgram(kVertFullSrc, kFragBlurDownSrc);
	ctx->progBlurUp = linkProgram(kVertFullSrc, kFragBlurUpSrc);
	if (ctx->progWindow == 0 || ctx->progShadow == 0 || ctx->progBlurDown == 0 || ctx->progBlurUp == 0)
	{
		return false;
	}

	ctx->uWinDst = glGetUniformLocation(ctx->progWindow, "uDst");
	ctx->uWinUv = glGetUniformLocation(ctx->progWindow, "uUv");
	ctx->uWinVp = glGetUniformLocation(ctx->progWindow, "uVp");
	ctx->uWinParams = glGetUniformLocation(ctx->progWindow, "uParams");
	ctx->uWinBorder = glGetUniformLocation(ctx->progWindow, "uBorderColor");
	ctx->uWinFill = glGetUniformLocation(ctx->progWindow, "uFillColor");
	ctx->uWinTex = glGetUniformLocation(ctx->progWindow, "uTex");

	ctx->uShadDst = glGetUniformLocation(ctx->progShadow, "uDst");
	ctx->uShadClip = glGetUniformLocation(ctx->progShadow, "uClip");
	ctx->uShadVp = glGetUniformLocation(ctx->progShadow, "uVp");
	ctx->uShadParams = glGetUniformLocation(ctx->progShadow, "uParams");

	ctx->uBdTexel = glGetUniformLocation(ctx->progBlurDown, "uTexel");
	ctx->uBdTex = glGetUniformLocation(ctx->progBlurDown, "uTex");
	ctx->uBuTexel = glGetUniformLocation(ctx->progBlurUp, "uTexel");
	ctx->uBuTex = glGetUniformLocation(ctx->progBlurUp, "uTex");
	return true;
}

void compGlxDestroyFbo(CompGlxFbo *f)
{
	if (f->fbo != 0)
	{
		glDeleteFramebuffers(1, &f->fbo);
		f->fbo = 0;
	}
	if (f->tex != 0)
	{
		glDeleteTextures(1, &f->tex);
		f->tex = 0;
	}
	f->width = 0;
	f->height = 0;
}

static bool createFbo(CompGlxFbo *f, int w, int h)
{
	compGlxDestroyFbo(f);
	int rw = w > 1 ? w : 1;
	int rh = h > 1 ? h : 1;

	glGenTextures(1, &f->tex);
	glBindTexture(GL_TEXTURE_2D, f->tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, rw, rh, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glGenFramebuffers(1, &f->fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, f->fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, f->tex, 0);
	GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	if (status != GL_FRAMEBUFFER_COMPLETE)
	{
		compGlxDestroyFbo(f);
		return false;
	}

	f->width = rw;
	f->height = rh;
	return true;
}

bool compGlxRebuildTargets(CompGlxContext *ctx, int w, int h)
{
	ctx->width = w > 1 ? w : 1;
	ctx->height = h > 1 ? h : 1;
	int hw = ctx->width / 2 > 1 ? ctx->width / 2 : 1;
	int hh = ctx->height / 2 > 1 ? ctx->height / 2 : 1;
	int qw = hw / 2 > 1 ? hw / 2 : 1;
	int qh = hh / 2 > 1 ? hh / 2 : 1;
	int ew = qw / 2 > 1 ? qw / 2 : 1;
	int eh = qh / 2 > 1 ? qh / 2 : 1;

	return createFbo(&ctx->scene, ctx->width, ctx->height) &&
		createFbo(&ctx->blurHalf, hw, hh) &&
		createFbo(&ctx->blurQuarter, qw, qh) &&
		createFbo(&ctx->blurEighth, ew, eh);
}
