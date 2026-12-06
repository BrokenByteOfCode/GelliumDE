#define _POSIX_C_SOURCE 200809L

#include "renderer/veilFont.h"

#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FONT_GLYPH_CAP 1024
#define FONT_FACE_CAP 64
#define FONT_PRIMARY_FACE_COUNT 4

typedef struct
{
	bool used;
	uint8_t faceIdx;
	uint8_t requestFaceIdx;
	uint16_t sizePx;
	uint32_t codepoint;
	VeilGlyphInfo info;
} GlyphEntry;

struct VeilFont
{
	FT_Library ftLib;
	FT_Face faces[FONT_FACE_CAP];
	int faceSizes[FONT_FACE_CAP];
	uint8_t fallbackBase[FONT_FACE_CAP];
	uint8_t *atlas;
	int penX;
	int penY;
	int rowH;
	uint64_t atlasVersion;
	GlyphEntry glyphs[FONT_GLYPH_CAP];
};

static bool resolveFontPath(const char *family, bool bold, uint32_t codepoint, char *outPath, int outSize, FT_Long *outFaceIndex)
{
	FcPattern *pat = FcNameParse((const FcChar8 *)family);
	if (pat == NULL)
	{
		return false;
	}

	FcPatternAddInteger(pat, FC_WEIGHT, bold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
	FcCharSet *charset = NULL;
	if (codepoint != 0)
	{
		charset = FcCharSetCreate();
		if (charset == NULL || !FcCharSetAddChar(charset, (FcChar32)codepoint) || !FcPatternAddCharSet(pat, FC_CHARSET, charset))
		{
			if (charset != NULL)
			{
				FcCharSetDestroy(charset);
			}
			FcPatternDestroy(pat);
			return false;
		}
	}
	FcConfigSubstitute(NULL, pat, FcMatchPattern);
	FcDefaultSubstitute(pat);

	FcResult res = FcResultNoMatch;
	FcPattern *match = FcFontMatch(NULL, pat, &res);
	bool ok = false;
	if (match != NULL)
	{
		FcChar8 *filePath = NULL;
		int faceIndex = 0;
		if (FcPatternGetString(match, FC_FILE, 0, &filePath) == FcResultMatch && filePath != NULL)
		{
			snprintf(outPath, (size_t)outSize, "%s", (const char *)filePath);
			FcPatternGetInteger(match, FC_INDEX, 0, &faceIndex);
			*outFaceIndex = (FT_Long)faceIndex;
			ok = true;
		}
		FcPatternDestroy(match);
	}

	if (charset != NULL)
	{
		FcCharSetDestroy(charset);
	}
	FcPatternDestroy(pat);
	return ok;
}

static uint8_t selectFaceIndex(const char *family, bool bold)
{
	bool isMono = (family != NULL && strcmp(family, "monospace") == 0);
	return (uint8_t)((isMono ? 2 : 0) + (bold ? 1 : 0));
}

VeilFont *veilFontCreate(void)
{
	FcInit();
	VeilFont *font = calloc(1, sizeof(VeilFont));
	if (font == NULL)
	{
		return NULL;
	}

	if (FT_Init_FreeType(&font->ftLib) != 0)
	{
		free(font);
		return NULL;
	}

	font->atlas = calloc(VEIL_FONT_ATLAS_SIZE * VEIL_FONT_ATLAS_SIZE, 1);
	if (font->atlas == NULL)
	{
		FT_Done_FreeType(font->ftLib);
		free(font);
		return NULL;
	}

	static const char *families[4] = { "sans-serif", "sans-serif", "monospace", "monospace" };
	static const bool bolds[4] = { false, true, false, true };

	for (int i = 0; i < FONT_PRIMARY_FACE_COUNT; i++)
	{
		char path[512];
		FT_Long faceIndex = 0;
		if (resolveFontPath(families[i], bolds[i], 0, path, (int)sizeof(path), &faceIndex))
		{
			FT_New_Face(font->ftLib, path, faceIndex, &font->faces[i]);
			font->fallbackBase[i] = (uint8_t)i;
		}
	}

	if (font->faces[0] == NULL)
	{
		for (int i = 1; i < 4; i++)
		{
			if (font->faces[i] != NULL)
			{
				font->faces[0] = font->faces[i];
				break;
			}
		}
	}

	font->penX = 2;
	font->penY = 2;
	font->rowH = 2;
	font->atlasVersion = 1;
	return font;
}

void veilFontDestroy(VeilFont *font)
{
	if (font == NULL)
	{
		return;
	}

	for (int i = 0; i < FONT_FACE_CAP; i++)
	{
		if (font->faces[i] != NULL)
		{
			FT_Face f = font->faces[i];
			for (int j = i + 1; j < FONT_FACE_CAP; j++)
			{
				if (font->faces[j] == f)
				{
					font->faces[j] = NULL;
				}
			}
			FT_Done_Face(f);
			font->faces[i] = NULL;
		}
	}

	if (font->ftLib != NULL)
	{
		FT_Done_FreeType(font->ftLib);
	}

	free(font->atlas);
	free(font);
}

uint32_t veilUtf8Decode(const char **cursor)
{
	const unsigned char *s = (const unsigned char *)(*cursor);
	if (s == NULL || *s == '\0')
	{
		return 0;
	}

	unsigned char c = s[0];
	if (c < 0x80)
	{
		*cursor += 1;
		return c;
	}
	if ((c & 0xE0) == 0xC0 && s[1] != '\0')
	{
		uint32_t cp = ((uint32_t)(c & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
		*cursor += 2;
		return cp;
	}
	if ((c & 0xF0) == 0xE0 && s[1] != '\0' && s[2] != '\0')
	{
		uint32_t cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (uint32_t)(s[2] & 0x3F);
		*cursor += 3;
		return cp;
	}
	if ((c & 0xF8) == 0xF0 && s[1] != '\0' && s[2] != '\0' && s[3] != '\0')
	{
		uint32_t cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) | ((uint32_t)(s[2] & 0x3F) << 6) | (uint32_t)(s[3] & 0x3F);
		*cursor += 4;
		return cp;
	}

	*cursor += 1;
	return '?';
}

static uint32_t hashGlyphKey(uint8_t faceIdx, uint16_t sizePx, uint32_t cp)
{
	uint32_t h = cp * 2654435761u;
	h ^= ((uint32_t)sizePx << 8) | (uint32_t)faceIdx;
	h ^= h >> 16;
	return h;
}

static FT_Face findFallbackFace(VeilFont *font, uint8_t baseFaceIdx, uint32_t codepoint, uint8_t *outFaceIdx)
{
	for (int i = FONT_PRIMARY_FACE_COUNT; i < FONT_FACE_CAP; i++)
	{
		if (font->faces[i] != NULL && font->fallbackBase[i] == baseFaceIdx && FT_Get_Char_Index(font->faces[i], codepoint) != 0)
		{
			*outFaceIdx = (uint8_t)i;
			return font->faces[i];
		}
	}

	const char *family = (baseFaceIdx == 2 || baseFaceIdx == 3) ? "monospace" : "sans-serif";
	bool bold = (baseFaceIdx & 1u) != 0;
	char path[512];
	FT_Long faceIndex = 0;
	if (!resolveFontPath(family, bold, codepoint, path, (int)sizeof(path), &faceIndex))
	{
		return NULL;
	}

	int slot = -1;
	for (int i = FONT_PRIMARY_FACE_COUNT; i < FONT_FACE_CAP; i++)
	{
		if (font->faces[i] == NULL)
		{
			slot = i;
			break;
		}
	}
	if (slot < 0 || FT_New_Face(font->ftLib, path, faceIndex, &font->faces[slot]) != 0)
	{
		return NULL;
	}
	if (FT_Get_Char_Index(font->faces[slot], codepoint) == 0)
	{
		FT_Done_Face(font->faces[slot]);
		font->faces[slot] = NULL;
		return NULL;
	}

	font->fallbackBase[slot] = baseFaceIdx;
	*outFaceIdx = (uint8_t)slot;
	return font->faces[slot];
}

static void resetAtlas(VeilFont *font)
{
	memset(font->atlas, 0, VEIL_FONT_ATLAS_SIZE * VEIL_FONT_ATLAS_SIZE);
	memset(font->glyphs, 0, sizeof(font->glyphs));
	font->penX = 2;
	font->penY = 2;
	font->rowH = 2;
	font->atlasVersion++;
}

const VeilGlyphInfo *veilFontGetGlyph(VeilFont *font, const char *family, double size, bool bold, uint32_t codepoint)
{
	if (font == NULL || codepoint == 0)
	{
		return NULL;
	}

	uint8_t faceIdx = selectFaceIndex(family, bold);
	if (font->faces[faceIdx] == NULL)
	{
		faceIdx = 0;
	}
	if (font->faces[faceIdx] == NULL)
	{
		return NULL;
	}
	uint8_t requestFaceIdx = faceIdx;

	int px = (int)floor(size + 0.5);
	if (px < 8)
	{
		px = 8;
	}
	if (px > 96)
	{
		px = 96;
	}
	uint16_t sizePx = (uint16_t)px;

	uint32_t start = hashGlyphKey(requestFaceIdx, sizePx, codepoint) & (FONT_GLYPH_CAP - 1);
	int emptySlot = -1;
	for (int step = 0; step < 64; step++)
	{
		uint32_t idx = (start + (uint32_t)step) & (FONT_GLYPH_CAP - 1);
		GlyphEntry *e = &font->glyphs[idx];
		if (e->used)
		{
			if (e->requestFaceIdx == requestFaceIdx && e->sizePx == sizePx && e->codepoint == codepoint)
			{
				return &e->info;
			}
		}
		else
		{
			emptySlot = (int)idx;
			break;
		}
	}

	if (emptySlot < 0)
	{
		resetAtlas(font);
		emptySlot = (int)(start & (FONT_GLYPH_CAP - 1));
	}

	FT_Face face = font->faces[faceIdx];
	if (FT_Get_Char_Index(face, codepoint) == 0)
	{
		FT_Face fallback = findFallbackFace(font, faceIdx, codepoint, &faceIdx);
		if (fallback != NULL)
		{
			face = fallback;
		}
	}
	if (font->faceSizes[faceIdx] != px)
	{
		FT_Set_Pixel_Sizes(face, 0, (FT_UInt)px);
		font->faceSizes[faceIdx] = px;
	}

	if (FT_Load_Char(face, codepoint, FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL) != 0)
	{
		return NULL;
	}

	FT_GlyphSlot slot = face->glyph;
	int gw = (int)slot->bitmap.width;
	int gh = (int)slot->bitmap.rows;

	if (font->penX + gw + 2 >= VEIL_FONT_ATLAS_SIZE)
	{
		font->penX = 2;
		font->penY += font->rowH + 2;
		font->rowH = 2;
	}

	if (font->penY + gh + 2 >= VEIL_FONT_ATLAS_SIZE)
	{
		resetAtlas(font);
		emptySlot = (int)(start & (FONT_GLYPH_CAP - 1));
	}

	int ax = font->penX;
	int ay = font->penY;
	if (gw > 0 && gh > 0 && slot->bitmap.buffer != NULL)
	{
		int srcPitch = slot->bitmap.pitch;
		for (int y = 0; y < gh; y++)
		{
			const uint8_t *srcRow = slot->bitmap.buffer + y * srcPitch;
			uint8_t *dstRow = font->atlas + (ay + y) * VEIL_FONT_ATLAS_SIZE + ax;
			memcpy(dstRow, srcRow, (size_t)gw);
		}
		font->penX += gw + 2;
		if (gh > font->rowH)
		{
			font->rowH = gh;
		}
		font->atlasVersion++;
	}

	GlyphEntry *entry = &font->glyphs[emptySlot];
	entry->used = true;
	entry->faceIdx = faceIdx;
	entry->requestFaceIdx = requestFaceIdx;
	entry->sizePx = sizePx;
	entry->codepoint = codepoint;
	entry->info.atlasX = ax;
	entry->info.atlasY = ay;
	entry->info.width = gw;
	entry->info.height = gh;
	entry->info.bearingX = slot->bitmap_left;
	entry->info.bearingY = slot->bitmap_top;
	entry->info.advance = (float)slot->advance.x / 64.0f;
	return &entry->info;
}

double veilFontMeasureText(VeilFont *font, const char *family, double size, bool bold, const char *text)
{
	if (font == NULL || text == NULL || text[0] == '\0')
	{
		return 0.0;
	}

	double width = 0.0;
	const char *cursor = text;
	while (*cursor != '\0')
	{
		uint32_t cp = veilUtf8Decode(&cursor);
		if (cp == 0)
		{
			break;
		}

		const VeilGlyphInfo *g = veilFontGetGlyph(font, family, size, bold, cp);
		if (g != NULL)
		{
			width += (double)g->advance;
		}
	}

	return width;
}

const uint8_t *veilFontAtlasData(const VeilFont *font, int *sizeOut, uint64_t *versionOut)
{
	if (font == NULL)
	{
		return NULL;
	}

	if (sizeOut != NULL)
	{
		*sizeOut = VEIL_FONT_ATLAS_SIZE;
	}

	if (versionOut != NULL)
	{
		*versionOut = font->atlasVersion;
	}

	return font->atlas;
}
