#include "ui/veilUiFileBrowser.h"

#include <string.h>
#include <strings.h>
#include <sys/stat.h>

static bool matchExtList(const char *ext, const char *const *list, size_t count)
{
	if (ext == NULL || ext[0] == '\0')
	{
		return false;
	}
	for (size_t i = 0; i < count; i++)
	{
		if (strcasecmp(ext, list[i]) == 0)
		{
			return true;
		}
	}
	return false;
}

VeilUiFileKind veilUiDetectFileKind(const char *name, bool isDir, uint32_t mode)
{
	if (isDir)
	{
		return VEIL_FILE_KIND_DIR;
	}
	const char *ext = NULL;
	if (name != NULL)
	{
		const char *dot = strrchr(name, '.');
		if (dot != NULL && dot != name && dot[1] != '\0')
		{
			ext = dot + 1;
		}
	}

	static const char *const imageExts[] = { "png", "jpg", "jpeg", "webp", "gif", "svg", "bmp", "ico", "tiff", "avif" };
	static const char *const audioExts[] = { "mp3", "flac", "ogg", "wav", "opus", "m4a", "aac", "wma" };
	static const char *const videoExts[] = { "mp4", "mkv", "webm", "avi", "mov", "m4v", "flv", "wmv" };
	static const char *const archiveExts[] = { "zip", "tar", "gz", "xz", "bz2", "zst", "7z", "rar", "deb", "rpm", "tgz" };
	static const char *const codeExts[] = {
		"c", "h", "cpp", "hpp", "cc", "cxx", "py", "js", "ts", "tsx", "jsx", "rs", "go",
		"sh", "bash", "zsh", "lua", "java", "kt", "rb", "php", "json", "toml", "yaml",
		"yml", "xml", "html", "css", "scss", "sql", "cmake", "Makefile", "mk"
	};
	static const char *const pdfExts[] = { "pdf" };
	static const char *const textExts[] = { "txt", "md", "log", "csv", "ini", "conf", "cfg", "doc", "docx", "odt", "rtf" };
	static const char *const execExts[] = { "out", "bin", "elf", "appimage", "so", "run", "exe" };

	if (matchExtList(ext, imageExts, sizeof(imageExts) / sizeof(imageExts[0]))) { return VEIL_FILE_KIND_IMAGE; }
	if (matchExtList(ext, audioExts, sizeof(audioExts) / sizeof(audioExts[0]))) { return VEIL_FILE_KIND_AUDIO; }
	if (matchExtList(ext, videoExts, sizeof(videoExts) / sizeof(videoExts[0]))) { return VEIL_FILE_KIND_VIDEO; }
	if (matchExtList(ext, archiveExts, sizeof(archiveExts) / sizeof(archiveExts[0]))) { return VEIL_FILE_KIND_ARCHIVE; }
	if (matchExtList(ext, codeExts, sizeof(codeExts) / sizeof(codeExts[0]))) { return VEIL_FILE_KIND_CODE; }
	if (matchExtList(ext, pdfExts, sizeof(pdfExts) / sizeof(pdfExts[0]))) { return VEIL_FILE_KIND_PDF; }
	if (matchExtList(ext, textExts, sizeof(textExts) / sizeof(textExts[0]))) { return VEIL_FILE_KIND_TEXT; }
	if (matchExtList(ext, execExts, sizeof(execExts) / sizeof(execExts[0]))) { return VEIL_FILE_KIND_EXEC; }
	if ((mode & (S_IXUSR | S_IXGRP | S_IXOTH)) != 0) { return VEIL_FILE_KIND_EXEC; }
	return VEIL_FILE_KIND_GENERIC;
}

void veilUiDrawFolderGlyph(VeilCanvas *c, double x, double y, double scale, VeilColor col)
{
	veilCanvasFillRect(c, x, y + 1.0 * scale, 7.0 * scale, 3.0 * scale, 1.4 * scale, col);
	veilCanvasFillRect(c, x, y + 3.0 * scale, 15.0 * scale, 10.0 * scale, 2.4 * scale, col);
}

static void drawSymlinkBadge(VeilCanvas *c, double x, double y, double scale, VeilColor bg, VeilColor fg)
{
	double bx = x + 10.5 * scale;
	double by = y + 8.5 * scale;
	double sz = 5.5 * scale;
	veilCanvasFillRect(c, bx, by, sz, sz, 1.5 * scale, bg);
	double lw = scale > 1.2 ? 1.4 : 1.0;
	veilCanvasLine(c, bx + 1.3 * scale, by + sz - 1.3 * scale, bx + sz - 1.3 * scale, by + 1.3 * scale, lw, fg);
	veilCanvasLine(c, bx + sz - 3.0 * scale, by + 1.3 * scale, bx + sz - 1.3 * scale, by + 1.3 * scale, lw, fg);
	veilCanvasLine(c, bx + sz - 1.3 * scale, by + 1.3 * scale, bx + sz - 1.3 * scale, by + 3.0 * scale, lw, fg);
}

void veilUiDrawFileGlyph(
	VeilCanvas *c,
	const VeilTokens *t,
	VeilUiFileKind kind,
	bool isSymlink,
	double x,
	double y,
	double scale,
	bool selected
)
{
	if (c == NULL || t == NULL)
	{
		return;
	}
	double lw = scale > 1.4 ? 1.6 : 1.2;
	if (kind == VEIL_FILE_KIND_DIR)
	{
		veilUiDrawFolderGlyph(c, x, y, scale, selected ? t->accentText : t->accent);
		if (isSymlink)
		{
			drawSymlinkBadge(c, x, y, scale, selected ? t->accent : t->cardSurface, selected ? t->accentText : t->textPrimary);
		}
		return;
	}

	VeilColor sheetFill = selected ? veilColorAlpha(t->accentText, 0.22) : t->controlSurface;
	VeilColor strokeCol = selected ? t->accentText : t->textSecondary;
	VeilColor tagCol = strokeCol;

	switch (kind)
	{
		case VEIL_FILE_KIND_IMAGE:
			tagCol = selected ? t->accentText : (VeilColor){ 0.22, 0.74, 0.68, 1.0 };
			veilCanvasFillStrokeRect(c, x + 1.0 * scale, y + 1.5 * scale, 13.0 * scale, 11.5 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasFillCircle(c, x + 4.8 * scale, y + 5.0 * scale, 1.3 * scale, tagCol);
			veilCanvasLine(c, x + 2.8 * scale, y + 10.8 * scale, x + 6.8 * scale, y + 7.2 * scale, lw, tagCol);
			veilCanvasLine(c, x + 6.8 * scale, y + 7.2 * scale, x + 9.2 * scale, y + 9.4 * scale, lw, tagCol);
			veilCanvasLine(c, x + 9.2 * scale, y + 9.4 * scale, x + 12.2 * scale, y + 6.6 * scale, lw, tagCol);
			break;
		case VEIL_FILE_KIND_AUDIO:
			tagCol = selected ? t->accentText : (VeilColor){ 0.88, 0.42, 0.62, 1.0 };
			veilCanvasFillStrokeRect(c, x + 1.5 * scale, y + 1.0 * scale, 12.0 * scale, 13.0 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasFillCircle(c, x + 5.6 * scale, y + 10.2 * scale, 1.7 * scale, tagCol);
			veilCanvasFillCircle(c, x + 10.0 * scale, y + 9.2 * scale, 1.7 * scale, tagCol);
			veilCanvasLine(c, x + 7.0 * scale, y + 10.0 * scale, x + 7.0 * scale, y + 4.5 * scale, lw, tagCol);
			veilCanvasLine(c, x + 11.4 * scale, y + 9.0 * scale, x + 11.4 * scale, y + 3.8 * scale, lw, tagCol);
			veilCanvasLine(c, x + 7.0 * scale, y + 4.5 * scale, x + 11.4 * scale, y + 3.8 * scale, lw, tagCol);
			break;
		case VEIL_FILE_KIND_VIDEO:
			tagCol = selected ? t->accentText : (VeilColor){ 0.92, 0.50, 0.28, 1.0 };
			veilCanvasFillStrokeRect(c, x + 1.0 * scale, y + 2.0 * scale, 13.0 * scale, 10.5 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasLine(c, x + 5.8 * scale, y + 4.8 * scale, x + 10.2 * scale, y + 7.2 * scale, lw, tagCol);
			veilCanvasLine(c, x + 10.2 * scale, y + 7.2 * scale, x + 5.8 * scale, y + 9.6 * scale, lw, tagCol);
			veilCanvasLine(c, x + 5.8 * scale, y + 9.6 * scale, x + 5.8 * scale, y + 4.8 * scale, lw, tagCol);
			break;
		case VEIL_FILE_KIND_ARCHIVE:
			tagCol = selected ? t->accentText : (VeilColor){ 0.86, 0.66, 0.22, 1.0 };
			veilCanvasFillStrokeRect(c, x + 1.5 * scale, y + 1.5 * scale, 12.0 * scale, 12.0 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasFillRect(c, x + 6.5 * scale, y + 2.0 * scale, 2.0 * scale, 11.0 * scale, 0.5 * scale, veilColorAlpha(tagCol, 0.4));
			veilCanvasFillRect(c, x + 6.0 * scale, y + 5.0 * scale, 3.0 * scale, 2.2 * scale, 0.6 * scale, tagCol);
			veilCanvasFillRect(c, x + 6.0 * scale, y + 8.5 * scale, 3.0 * scale, 2.2 * scale, 0.6 * scale, tagCol);
			break;
		case VEIL_FILE_KIND_CODE:
			tagCol = selected ? t->accentText : (VeilColor){ 0.30, 0.66, 0.95, 1.0 };
			veilCanvasFillStrokeRect(c, x + 1.8 * scale, y + 1.0 * scale, 11.4 * scale, 13.0 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasLine(c, x + 6.2 * scale, y + 5.2 * scale, x + 4.0 * scale, y + 7.5 * scale, lw, tagCol);
			veilCanvasLine(c, x + 4.0 * scale, y + 7.5 * scale, x + 6.2 * scale, y + 9.8 * scale, lw, tagCol);
			veilCanvasLine(c, x + 8.8 * scale, y + 5.2 * scale, x + 11.0 * scale, y + 7.5 * scale, lw, tagCol);
			veilCanvasLine(c, x + 11.0 * scale, y + 7.5 * scale, x + 8.8 * scale, y + 9.8 * scale, lw, tagCol);
			break;
		case VEIL_FILE_KIND_PDF:
			tagCol = selected ? t->accentText : (VeilColor){ 0.88, 0.32, 0.34, 1.0 };
			veilCanvasFillStrokeRect(c, x + 2.0 * scale, y + 1.0 * scale, 11.0 * scale, 13.0 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasFillRect(c, x + 2.5 * scale, y + 1.5 * scale, 10.0 * scale, 3.5 * scale, 1.2 * scale, tagCol);
			veilCanvasLine(c, x + 4.5 * scale, y + 8.0 * scale, x + 10.5 * scale, y + 8.0 * scale, lw, tagCol);
			veilCanvasLine(c, x + 4.5 * scale, y + 10.8 * scale, x + 9.0 * scale, y + 10.8 * scale, lw, tagCol);
			break;
		case VEIL_FILE_KIND_TEXT:
			tagCol = selected ? t->accentText : (VeilColor){ 0.62, 0.72, 0.84, 1.0 };
			veilCanvasFillStrokeRect(c, x + 2.0 * scale, y + 1.0 * scale, 11.0 * scale, 13.0 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasLine(c, x + 4.4 * scale, y + 5.0 * scale, x + 10.6 * scale, y + 5.0 * scale, lw, tagCol);
			veilCanvasLine(c, x + 4.4 * scale, y + 7.8 * scale, x + 10.6 * scale, y + 7.8 * scale, lw, tagCol);
			veilCanvasLine(c, x + 4.4 * scale, y + 10.6 * scale, x + 8.5 * scale, y + 10.6 * scale, lw, tagCol);
			break;
		case VEIL_FILE_KIND_EXEC:
			tagCol = selected ? t->accentText : (VeilColor){ 0.28, 0.78, 0.48, 1.0 };
			veilCanvasFillStrokeRect(c, x + 1.2 * scale, y + 2.0 * scale, 12.6 * scale, 10.5 * scale, 2.0 * scale, sheetFill, lw, tagCol);
			veilCanvasLine(c, x + 3.8 * scale, y + 5.2 * scale, x + 6.4 * scale, y + 7.2 * scale, lw, tagCol);
			veilCanvasLine(c, x + 6.4 * scale, y + 7.2 * scale, x + 3.8 * scale, y + 9.2 * scale, lw, tagCol);
			veilCanvasLine(c, x + 7.8 * scale, y + 9.2 * scale, x + 11.2 * scale, y + 9.2 * scale, lw, tagCol);
			break;
		case VEIL_FILE_KIND_GENERIC:
		default:
			veilCanvasFillStrokeRect(c, x + 2.0 * scale, y + 1.0 * scale, 11.0 * scale, 13.0 * scale, 2.0 * scale, sheetFill, lw, strokeCol);
			veilCanvasLine(c, x + 9.2 * scale, y + 1.4 * scale, x + 12.6 * scale, y + 4.8 * scale, lw, strokeCol);
			break;
	}

	if (isSymlink)
	{
		drawSymlinkBadge(c, x, y, scale, selected ? t->accent : t->cardSurface, selected ? t->accentText : t->textPrimary);
	}
}
