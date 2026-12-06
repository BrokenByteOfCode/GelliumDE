#ifndef VEIL_FONT_H
#define VEIL_FONT_H

#include <stdbool.h>
#include <stdint.h>

#define VEIL_FONT_ATLAS_SIZE 1024

typedef struct
{
	int atlasX;
	int atlasY;
	int width;
	int height;
	int bearingX;
	int bearingY;
	float advance;
} VeilGlyphInfo;

typedef struct VeilFont VeilFont;

VeilFont *veilFontCreate(void);
void veilFontDestroy(VeilFont *font);
uint32_t veilUtf8Decode(const char **cursor);
const VeilGlyphInfo *veilFontGetGlyph(VeilFont *font, const char *family, double size, bool bold, uint32_t codepoint);
double veilFontMeasureText(VeilFont *font, const char *family, double size, bool bold, const char *text);
const uint8_t *veilFontAtlasData(const VeilFont *font, int *sizeOut, uint64_t *versionOut);

#endif
