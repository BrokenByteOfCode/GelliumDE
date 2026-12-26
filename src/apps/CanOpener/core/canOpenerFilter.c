#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include "canOpenerCore.h"

#include <ctype.h>
#include <fnmatch.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

typedef struct
{
	const char *ext;
	const char *mime;
} ExtMimePair;

static const ExtMimePair kExtMimeMap[] = {
	{ ".png", "image/png" },
	{ ".jpg", "image/jpeg" },
	{ ".jpeg", "image/jpeg" },
	{ ".webp", "image/webp" },
	{ ".gif", "image/gif" },
	{ ".bmp", "image/bmp" },
	{ ".svg", "image/svg+xml" },
	{ ".ico", "image/x-icon" },
	{ ".tif", "image/tiff" },
	{ ".tiff", "image/tiff" },
	{ ".avif", "image/avif" },
	{ ".heic", "image/heic" },
	{ ".mp3", "audio/mpeg" },
	{ ".wav", "audio/wav" },
	{ ".ogg", "audio/ogg" },
	{ ".opus", "audio/opus" },
	{ ".flac", "audio/flac" },
	{ ".m4a", "audio/mp4" },
	{ ".aac", "audio/aac" },
	{ ".mp4", "video/mp4" },
	{ ".mkv", "video/x-matroska" },
	{ ".webm", "video/webm" },
	{ ".avi", "video/x-msvideo" },
	{ ".mov", "video/quicktime" },
	{ ".txt", "text/plain" },
	{ ".md", "text/markdown" },
	{ ".csv", "text/csv" },
	{ ".tsv", "text/tab-separated-values" },
	{ ".json", "application/json" },
	{ ".xml", "application/xml" },
	{ ".html", "text/html" },
	{ ".htm", "text/html" },
	{ ".css", "text/css" },
	{ ".js", "text/javascript" },
	{ ".mjs", "text/javascript" },
	{ ".ts", "text/typescript" },
	{ ".c", "text/x-c" },
	{ ".h", "text/x-chdr" },
	{ ".cpp", "text/x-c++" },
	{ ".cc", "text/x-c++" },
	{ ".hpp", "text/x-c++hdr" },
	{ ".py", "text/x-python" },
	{ ".rs", "text/x-rust" },
	{ ".go", "text/x-go" },
	{ ".sh", "text/x-shellscript" },
	{ ".toml", "text/x-toml" },
	{ ".yaml", "text/yaml" },
	{ ".yml", "text/yaml" },
	{ ".ini", "text/plain" },
	{ ".conf", "text/plain" },
	{ ".log", "text/plain" },
	{ ".pdf", "application/pdf" },
	{ ".zip", "application/zip" },
	{ ".tar", "application/x-tar" },
	{ ".gz", "application/gzip" },
	{ ".xz", "application/x-xz" },
	{ ".7z", "application/x-7z-compressed" },
	{ ".rar", "application/vnd.rar" },
	{ ".doc", "application/msword" },
	{ ".docx", "application/vnd.openxmlformats-officedocument.wordprocessingml.document" },
	{ ".xls", "application/vnd.ms-excel" },
	{ ".xlsx", "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet" },
	{ ".ppt", "application/vnd.ms-powerpoint" },
	{ ".pptx", "application/vnd.openxmlformats-officedocument.presentationml.presentation" },
	{ ".odt", "application/vnd.oasis.opendocument.text" },
	{ ".ods", "application/vnd.oasis.opendocument.spreadsheet" },
	{ ".ttf", "font/ttf" },
	{ ".otf", "font/otf" },
	{ ".woff", "font/woff" },
	{ ".woff2", "font/woff2" }
};

static const char *trimWhitespace(char *s)
{
	while (*s != '\0' && isspace((unsigned char)*s))
	{
		s++;
	}
	size_t len = strlen(s);
	while (len > 0 && isspace((unsigned char)s[len - 1]))
	{
		s[--len] = '\0';
	}
	return s;
}

static const char *detectMimeFromName(const char *fileName)
{
	if (fileName == NULL)
	{
		return NULL;
	}
	const char *dot = strrchr(fileName, '.');
	if (dot == NULL || dot[1] == '\0')
	{
		return NULL;
	}
	size_t count = sizeof(kExtMimeMap) / sizeof(kExtMimeMap[0]);
	for (size_t i = 0; i < count; i++)
	{
		if (strcasecmp(dot, kExtMimeMap[i].ext) == 0)
		{
			return kExtMimeMap[i].mime;
		}
	}
	return NULL;
}

static bool mimeMatches(const char *fileMime, const char *pattern)
{
	if (strcasecmp(pattern, "*/*") == 0 || strcasecmp(pattern, "application/octet-stream") == 0)
	{
		return true;
	}
	if (fileMime == NULL)
	{
		return false;
	}
	if (strcasecmp(fileMime, pattern) == 0)
	{
		return true;
	}
	size_t patLen = strlen(pattern);
	if (patLen >= 2 && pattern[patLen - 2] == '/' && pattern[patLen - 1] == '*')
	{
		size_t prefixLen = patLen - 1;
		return strncasecmp(fileMime, pattern, prefixLen) == 0;
	}
	return false;
}

bool canOpenerModelAddFilterSpec(CanOpenerModel *model, const char *spec)
{
	if (model == NULL || spec == NULL || spec[0] == '\0' || model->filterCount >= CAN_OPENER_MAX_FILTERS)
	{
		return false;
	}

	char copy[2048];
	snprintf(copy, sizeof(copy), "%s", spec);

	char *sep = strchr(copy, '\x1f');
	if (sep == NULL)
	{
		sep = strchr(copy, '|');
	}
	const char *labelSrc = NULL;
	char *patternsSrc = NULL;
	if (sep != NULL)
	{
		*sep = '\0';
		labelSrc = trimWhitespace(copy);
		patternsSrc = sep + 1;
	}
	else
	{
		labelSrc = spec;
		patternsSrc = copy;
	}

	CanOpenerFilter filter;
	memset(&filter, 0, sizeof(filter));
	snprintf(filter.label, sizeof(filter.label), "%s", labelSrc[0] != '\0' ? labelSrc : spec);

	char *p = patternsSrc;
	while (*p != '\0' && filter.patternCount < CAN_OPENER_MAX_PATTERNS)
	{
		while (*p == ';' || *p == ',' || isspace((unsigned char)*p))
		{
			p++;
		}
		if (*p == '\0')
		{
			break;
		}
		char *start = p;
		while (*p != '\0' && *p != ';' && *p != ',')
		{
			p++;
		}
		char saved = *p;
		*p = '\0';
		const char *tok = trimWhitespace(start);
		if (tok[0] != '\0')
		{
			bool isMime = false;
			if (strncasecmp(tok, "mime:", 5) == 0)
			{
				tok += 5;
				isMime = true;
			}
			else if (strchr(tok, '/') != NULL && !(tok[0] == '*' && tok[1] == '.'))
			{
				isMime = true;
			}
			if (tok[0] != '\0')
			{
				int idx = filter.patternCount++;
				filter.isMime[idx] = isMime;
				snprintf(filter.patterns[idx], sizeof(filter.patterns[idx]), "%s", tok);
			}
		}
		if (saved == '\0')
		{
			break;
		}
		p++;
	}

	if (filter.patternCount <= 0)
	{
		return false;
	}

	model->filters[model->filterCount++] = filter;
	return true;
}

bool canOpenerModelSetActiveFilter(CanOpenerModel *model, int index)
{
	if (model == NULL || index < 0 || index >= model->filterCount)
	{
		return false;
	}
	model->activeFilter = index;
	return true;
}

bool canOpenerModelMatchesActiveFilter(const CanOpenerModel *model, const char *fileName)
{
	if (model == NULL || model->filterCount <= 0)
	{
		return true;
	}
	if (fileName == NULL || fileName[0] == '\0')
	{
		return false;
	}
	int idx = model->activeFilter;
	if (idx < 0 || idx >= model->filterCount)
	{
		idx = 0;
	}
	const CanOpenerFilter *filter = &model->filters[idx];
	const char *fileMime = NULL;
	bool mimeResolved = false;

	for (int i = 0; i < filter->patternCount; i++)
	{
		const char *pat = filter->patterns[i];
		if (!filter->isMime[i])
		{
			if (strcmp(pat, "*") == 0 || strcmp(pat, "*.*") == 0)
			{
				return true;
			}
			if (fnmatch(pat, fileName, FNM_CASEFOLD) == 0)
			{
				return true;
			}
		}
		else
		{
			if (!mimeResolved)
			{
				fileMime = detectMimeFromName(fileName);
				mimeResolved = true;
			}
			if (mimeMatches(fileMime, pat))
			{
				return true;
			}
		}
	}
	return false;
}
