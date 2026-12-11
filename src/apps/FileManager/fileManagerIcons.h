#ifndef FILE_MANAGER_ICONS_H
#define FILE_MANAGER_ICONS_H

#include "fileManagerCore.h"
#include "renderer/veilCanvas.h"
#include "state/veilTokens.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
	FM_KIND_DIR = 0,
	FM_KIND_IMAGE,
	FM_KIND_AUDIO,
	FM_KIND_VIDEO,
	FM_KIND_ARCHIVE,
	FM_KIND_CODE,
	FM_KIND_PDF,
	FM_KIND_TEXT,
	FM_KIND_EXEC,
	FM_KIND_GENERIC
} FmFileKind;

FmFileKind fmDetectFileKind(const char *name, bool isDir, uint32_t mode);
void fmDrawFolderGlyph(VeilCanvas *c, double x, double y, double scale, VeilColor col);
void fmDrawFileKindGlyph(
	VeilCanvas *c,
	const VeilTokens *t,
	FmFileKind kind,
	bool isSymlink,
	double x,
	double y,
	double scale,
	bool selected
);

#endif
