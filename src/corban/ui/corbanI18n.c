#include "ui/corbanI18n.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

typedef struct
{
	char *key;
	char *value;
} CorbanTranslation;

typedef struct
{
	CorbanTranslation *entries;
	size_t count;
	size_t capacity;
} CorbanCatalog;

#define CORBAN_I18N_MAX_LAYERS 8

typedef struct
{
	CorbanCatalog language;
	CorbanCatalog fallback;
} CorbanLayer;

struct CorbanI18n
{
	CorbanLayer layers[CORBAN_I18N_MAX_LAYERS];
	size_t layerCount;
};

static const CorbanI18n *gCurrentTranslations;

static void corbanCatalogClear(CorbanCatalog *catalog)
{
	for (size_t index = 0; index < catalog->count; index++)
	{
		free(catalog->entries[index].key);
		free(catalog->entries[index].value);
	}
	free(catalog->entries);
	*catalog = (CorbanCatalog){0};
}

static char *corbanDuplicateRange(const char *start, size_t length)
{
	char *copy = malloc(length + 1);
	if (copy == NULL)
	{
		return NULL;
	}
	memcpy(copy, start, length);
	copy[length] = '\0';
	return copy;
}

static bool corbanCatalogSet(CorbanCatalog *catalog, const char *key,
			     const char *value)
{
	for (size_t index = 0; index < catalog->count; index++)
	{
		if (strcmp(catalog->entries[index].key, key) == 0)
		{
			char *replacement = strdup(value);
			if (replacement == NULL)
			{
				return false;
			}
			free(catalog->entries[index].value);
			catalog->entries[index].value = replacement;
			return true;
		}
	}
	if (catalog->count == catalog->capacity)
	{
		size_t capacity =
		    catalog->capacity == 0 ? 16 : catalog->capacity * 2;
		if (capacity < catalog->capacity ||
		    capacity > SIZE_MAX / sizeof(*catalog->entries))
		{
			return false;
		}
		CorbanTranslation *entries =
		    realloc(catalog->entries, capacity * sizeof(*entries));
		if (entries == NULL)
		{
			return false;
		}
		catalog->entries = entries;
		catalog->capacity = capacity;
	}
	char *keyCopy = strdup(key);
	char *valueCopy = strdup(value);
	if (keyCopy == NULL || valueCopy == NULL)
	{
		free(keyCopy);
		free(valueCopy);
		return false;
	}
	catalog->entries[catalog->count++] =
	    (CorbanTranslation){keyCopy, valueCopy};
	return true;
}

static char *corbanParseQuotedValue(const char *value)
{
	if (*value != '"')
	{
		return NULL;
	}
	value++;
	size_t capacity = strlen(value) + 1;
	char *result = malloc(capacity);
	if (result == NULL)
	{
		return NULL;
	}
	size_t output = 0;
	while (*value != '\0' && *value != '"')
	{
		if (*value == '\\')
		{
			value++;
			if (*value == '\0')
			{
				free(result);
				return NULL;
			}
			switch (*value)
			{
			case '"':
				result[output++] = '"';
				break;
			case '\\':
				result[output++] = '\\';
				break;
			case 'n':
				result[output++] = '\n';
				break;
			case 'r':
				result[output++] = '\r';
				break;
			case 't':
				result[output++] = '\t';
				break;
			default:
				free(result);
				return NULL;
			}
		}
		else
		{
			result[output++] = *value;
		}
		value++;
	}
	if (*value != '"')
	{
		free(result);
		return NULL;
	}
	value++;
	while (*value == ' ' || *value == '\t' || *value == '\r' || *value == '\n')
	{
		value++;
	}
	if (*value != '\0' && *value != '#')
	{
		free(result);
		return NULL;
	}
	result[output] = '\0';
	return result;
}

static char *corbanParseQuotedKey(const char *start, size_t length)
{
	char *quoted = corbanDuplicateRange(start, length);
	if (quoted == NULL)
		return NULL;
	char *decoded = corbanParseQuotedValue(quoted);
	free(quoted);
	return decoded;
}

static bool corbanCatalogLoad(CorbanCatalog *catalog, const char *path)
{
	FILE *file = fopen(path, "r");
	if (file == NULL)
	{
		return false;
	}
	char *line = NULL;
	size_t lineCapacity = 0;
	char section[256] = "";
	bool valid = true;
	ssize_t lineLength;
	while ((lineLength = getline(&line, &lineCapacity, file)) >= 0)
	{
		char *cursor = line;
		while (*cursor == ' ' || *cursor == '\t' || *cursor == '\r' ||
		       *cursor == '\n')
			cursor++;
		if (*cursor == '\0' || *cursor == '#')
			continue;
		if (*cursor == '[')
		{
			char *end = strchr(cursor + 1, ']');
			if (end == NULL)
			{
				valid = false;
				break;
			}
			char *tail = end + 1;
			while (*tail == ' ' || *tail == '\t' || *tail == '\r' ||
			       *tail == '\n')
				tail++;
			if (*tail != '\0' && *tail != '#')
			{
				valid = false;
				break;
			}
			*end = '\0';
			if (strlen(cursor + 1) >= sizeof(section))
			{
				valid = false;
				break;
			}
			snprintf(section, sizeof(section), "%s", cursor + 1);
			continue;
		}
		char *equals = cursor;
		bool quotedKey = false;
		bool escapedKey = false;
		while (*equals != '\0')
		{
			if (quotedKey)
			{
				if (escapedKey)
					escapedKey = false;
				else if (*equals == '\\')
					escapedKey = true;
				else if (*equals == '"')
					quotedKey = false;
			}
			else if (*equals == '"')
				quotedKey = true;
			else if (*equals == '=')
				break;
			equals++;
		}
		if (*equals != '=')
		{
			valid = false;
			break;
		}
		char *keyStart = cursor;
		while (*keyStart == ' ' || *keyStart == '\t')
			keyStart++;
		char *keyEnd = equals;
		while (keyEnd > keyStart &&
		       (keyEnd[-1] == ' ' || keyEnd[-1] == '\t'))
			keyEnd--;
		char *valueStart = equals + 1;
		while (*valueStart == ' ' || *valueStart == '\t')
			valueStart++;
		if (keyEnd == keyStart || *valueStart != '"')
		{
			valid = false;
			break;
		}
		char *shortKey = *keyStart == '"'
				 ? corbanParseQuotedKey(keyStart, (size_t)(keyEnd - keyStart))
				 : corbanDuplicateRange(keyStart, (size_t)(keyEnd - keyStart));
		char *value = corbanParseQuotedValue(valueStart);
		if (shortKey == NULL || value == NULL)
		{
			free(shortKey);
			free(value);
			valid = false;
			break;
		}
		char fullKey[512];
		int written =
		    section[0] == '\0'
			? snprintf(fullKey, sizeof(fullKey), "%s", shortKey)
			: snprintf(fullKey, sizeof(fullKey), "%s.%s", section,
				   shortKey);
		free(shortKey);
		if (written < 0 || (size_t)written >= sizeof(fullKey) ||
		    !corbanCatalogSet(catalog, fullKey, value))
			valid = false;
		free(value);
		if (!valid)
			break;
	}
	if (ferror(file))
		valid = false;
	free(line);
	if (fclose(file) != 0)
		valid = false;
	return valid;
}

CorbanI18n *corbanI18nCreate(void)
{
	return calloc(1, sizeof(CorbanI18n));
}

static void corbanI18nClearLayers(CorbanI18n *translations)
{
	for (size_t i = 0; i < translations->layerCount; i++)
	{
		corbanCatalogClear(&translations->layers[i].language);
		corbanCatalogClear(&translations->layers[i].fallback);
	}
	translations->layerCount = 0;
}

static bool loadLayerPair(CorbanLayer *layer, const char *languagePath, const char *fallbackPath)
{
	*layer = (CorbanLayer){0};
	bool langOk = false;
	bool fbOk = false;
	if (languagePath != NULL && languagePath[0] != '\0')
	{
		langOk = corbanCatalogLoad(&layer->language, languagePath);
	}
	if (fallbackPath != NULL && fallbackPath[0] != '\0')
	{
		if (languagePath != NULL && strcmp(languagePath, fallbackPath) == 0)
		{
			fbOk = langOk;
		}
		else
		{
			fbOk = corbanCatalogLoad(&layer->fallback, fallbackPath);
		}
	}
	if (!langOk && !fbOk)
	{
		corbanCatalogClear(&layer->language);
		corbanCatalogClear(&layer->fallback);
		return false;
	}
	return true;
}

void corbanI18nDestroy(CorbanI18n *translations)
{
	if (translations == NULL)
		return;
	if (gCurrentTranslations == translations)
		gCurrentTranslations = NULL;
	corbanI18nClearLayers(translations);
	free(translations);
}

bool corbanI18nLoad(CorbanI18n *translations, const char *languagePath,
		    const char *fallbackPath)
{
	if (translations == NULL)
		return false;
	corbanI18nClearLayers(translations);
	if (!loadLayerPair(&translations->layers[0], languagePath, fallbackPath))
	{
		return false;
	}
	translations->layerCount = 1;
	return true;
}

bool corbanI18nAddLayer(CorbanI18n *translations, const char *languagePath,
			const char *fallbackPath)
{
	if (translations == NULL || translations->layerCount >= CORBAN_I18N_MAX_LAYERS)
	{
		return false;
	}
	if (!loadLayerPair(&translations->layers[translations->layerCount], languagePath, fallbackPath))
	{
		return false;
	}
	translations->layerCount++;
	return true;
}

bool corbanI18nPrependLayer(CorbanI18n *translations, const char *languagePath,
			    const char *fallbackPath)
{
	if (translations == NULL || translations->layerCount >= CORBAN_I18N_MAX_LAYERS)
	{
		return false;
	}
	CorbanLayer layer;
	if (!loadLayerPair(&layer, languagePath, fallbackPath))
	{
		return false;
	}
	for (size_t i = translations->layerCount; i > 0; i--)
	{
		translations->layers[i] = translations->layers[i - 1];
	}
	translations->layers[0] = layer;
	translations->layerCount++;
	return true;
}

bool corbanI18nLoadApp(CorbanI18n *translations, const char *appLangDir,
		       const char *languageName, const char *deLangDir)
{
	if (translations == NULL)
	{
		return false;
	}
	corbanI18nClearLayers(translations);
	const char *lang = (languageName != NULL && languageName[0] != '\0') ? languageName : "english";
	bool anyLoaded = false;
	char langPath[1024];
	char fbPath[1024];
	if (appLangDir != NULL && appLangDir[0] != '\0')
	{
		snprintf(langPath, sizeof(langPath), "%s/%s.toml", appLangDir, lang);
		snprintf(fbPath, sizeof(fbPath), "%s/english.toml", appLangDir);
		if (corbanI18nAddLayer(translations, langPath, fbPath))
		{
			anyLoaded = true;
		}
	}
	if (deLangDir != NULL && deLangDir[0] != '\0')
	{
		snprintf(langPath, sizeof(langPath), "%s/%s.toml", deLangDir, lang);
		snprintf(fbPath, sizeof(fbPath), "%s/english.toml", deLangDir);
		if (corbanI18nAddLayer(translations, langPath, fbPath))
		{
			anyLoaded = true;
		}
	}
	return anyLoaded;
}

static void warnMissingTranslation(const char *key)
{
	static char warnedKeys[128][128];
	static int warnedCount = 0;
	if (key == NULL || key[0] == '\0')
	{
		return;
	}
	bool hasAlpha = false;
	for (const char *p = key; *p != '\0'; p++)
	{
		if (isalpha((unsigned char)*p))
		{
			hasAlpha = true;
			break;
		}
	}
	if (!hasAlpha)
	{
		return;
	}
	for (int i = 0; i < warnedCount; i++)
	{
		if (strcmp(warnedKeys[i], key) == 0)
		{
			return;
		}
	}
	if (warnedCount < 128)
	{
		snprintf(warnedKeys[warnedCount++], 128, "%s", key);
	}
	fprintf(stderr, "i18n: missing translation for \"%s\"\n", key);
}

static const char *lookupCatalog(const CorbanCatalog *cat, const char *stringKey, const char *key)
{
	if (stringKey != NULL)
	{
		for (size_t index = 0; index < cat->count; index++)
		{
			if (strcmp(cat->entries[index].key, stringKey) == 0)
			{
				return cat->entries[index].value;
			}
		}
	}
	for (size_t index = 0; index < cat->count; index++)
	{
		if (strcmp(cat->entries[index].key, key) == 0)
		{
			return cat->entries[index].value;
		}
	}
	return NULL;
}

const char *corbanI18nGet(const CorbanI18n *translations, const char *key,
			  const char *fallbackValue)
{
	if (key == NULL)
	{
		return fallbackValue == NULL ? "" : fallbackValue;
	}
	if (translations != NULL && translations->layerCount > 0)
	{
		char stringKey[1024];
		int keyLength = snprintf(stringKey, sizeof(stringKey), "strings.%s", key);
		const char *sk = (keyLength > 0 && (size_t)keyLength < sizeof(stringKey)) ? stringKey : NULL;

		bool hasAnyLang = false;
		bool hasAnyCatalog = false;
		for (size_t i = 0; i < translations->layerCount; i++)
		{
			const CorbanCatalog *lang = &translations->layers[i].language;
			if (lang->count > 0)
			{
				hasAnyLang = true;
				hasAnyCatalog = true;
			}
			const char *hit = lookupCatalog(lang, sk, key);
			if (hit != NULL)
			{
				return hit;
			}
		}
		for (size_t i = 0; i < translations->layerCount; i++)
		{
			const CorbanCatalog *fb = &translations->layers[i].fallback;
			if (fb->count > 0)
			{
				hasAnyCatalog = true;
			}
			const char *hit = lookupCatalog(fb, sk, key);
			if (hit != NULL)
			{
				if (hasAnyLang)
				{
					warnMissingTranslation(key);
				}
				return hit;
			}
		}
		if (hasAnyCatalog)
		{
			warnMissingTranslation(key);
		}
	}
	return fallbackValue == NULL ? key : fallbackValue;
}

void corbanI18nSetCurrent(const CorbanI18n *translations)
{
	gCurrentTranslations = translations;
}

const char *corbanI18nGetCurrent(const char *sourceText)
{
	return corbanI18nGet(gCurrentTranslations, sourceText, sourceText);
}
