#define _POSIX_C_SOURCE 200809L

#include "ui/corbanI18n.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool writeCatalog(char *path, const char *contents)
{
	int descriptor = mkstemp(path);
	if (descriptor < 0)
	{
		return false;
	}
	FILE *file = fdopen(descriptor, "w");
	if (file == NULL)
	{
		close(descriptor);
		unlink(path);
		return false;
	}
	bool success = fputs(contents, file) >= 0;
	if (fclose(file) != 0)
	{
		success = false;
	}
	return success;
}

static bool check(bool condition, const char *name)
{
	if (!condition)
	{
		fprintf(stderr, "i18n test failed: %s\n", name);
	}
	return condition;
}

int main(void)
{
	char languagePath[] = "/tmp/corban-language-XXXXXX";
	char fallbackPath[] = "/tmp/corban-fallback-XXXXXX";
	if (!writeCatalog(languagePath, "[common]\nhello = \"Привіт\"\nquote = \"a\\\"b\"\n\n[strings]\n\"Source phrase\" = \"Translated phrase\"\n"))
	{
		return 1;
	}
	if (!writeCatalog(fallbackPath, "[common]\nhello = \"Hello\"\ncancel = \"Cancel\"\n"))
	{
		unlink(languagePath);
		return 1;
	}

	CorbanI18n *translations = corbanI18nCreate();
	bool success = check(translations != NULL, "create translation catalog");
	if (success)
	{
		success = check(corbanI18nLoad(translations, languagePath, fallbackPath), "load TOML catalogs");
	}
	if (success)
	{
		success = check(strcmp(corbanI18nGet(translations, "common.hello", NULL), "Привіт") == 0, "selected language wins");
	}
	if (success)
	{
		success = check(strcmp(corbanI18nGet(translations, "common.cancel", NULL), "Cancel") == 0, "English fallback is used");
	}
	if (success)
	{
		success = check(strcmp(corbanI18nGet(translations, "common.missing", "Fallback text"), "Fallback text") == 0, "caller fallback is used");
	}
	if (success)
	{
		success = check(strcmp(corbanI18nGet(translations, "common.missing", NULL), "common.missing") == 0, "key is final fallback");
	}
	if (success)
	{
		success = check(strcmp(corbanI18nGet(translations, "common.quote", NULL), "a\"b") == 0, "quoted values decode escapes");
	}
	if (success)
	{
		success = check(strcmp(corbanI18nGet(translations, "Source phrase", "Source phrase"), "Translated phrase") == 0, "source strings resolve through quoted TOML keys");
	}
	if (success)
	{
		corbanI18nSetCurrent(translations);
		success = check(strcmp(corbanI18nGetCurrent("Source phrase"), "Translated phrase") == 0, "current catalog translates UI strings");
		corbanI18nSetCurrent(NULL);
	}

	char appDir[] = "/tmp/gellium-i18n-app-XXXXXX";
	if (success && mkdtemp(appDir) != NULL)
	{
		char appUk[512];
		char appEn[512];
		snprintf(appUk, sizeof(appUk), "%s/ukrainian.toml", appDir);
		snprintf(appEn, sizeof(appEn), "%s/english.toml", appDir);
		FILE *fUk = fopen(appUk, "w");
		FILE *fEn = fopen(appEn, "w");
		if (fUk != NULL && fEn != NULL)
		{
			fprintf(fUk, "\"Source phrase\" = \"App override\"\n\"App only\" = \"Лише апка\"\n");
			fprintf(fEn, "\"App fallback\" = \"App EN\"\n");
			fclose(fUk);
			fclose(fEn);

			success = check(corbanI18nPrependLayer(translations, appUk, appEn), "prepend app layer");
			if (success)
			{
				success = check(strcmp(corbanI18nGet(translations, "Source phrase", NULL), "App override") == 0, "app layer overrides DE layer");
			}
			if (success)
			{
				success = check(strcmp(corbanI18nGet(translations, "common.hello", NULL), "Привіт") == 0, "missing app key falls back to DE layer");
			}

			CorbanI18n *standalone = corbanI18nCreate();
			if (success)
			{
				success = check(corbanI18nLoadApp(standalone, appDir, "ukrainian", NULL), "load standalone app without DE toml");
			}
			if (success)
			{
				success = check(strcmp(corbanI18nGet(standalone, "App only", NULL), "Лише апка") == 0, "standalone app resolves own language");
			}
			if (success)
			{
				success = check(strcmp(corbanI18nGet(standalone, "App fallback", NULL), "App EN") == 0, "standalone app resolves own English fallback");
			}
			corbanI18nDestroy(standalone);
		}
		else
		{
			if (fUk != NULL) { fclose(fUk); }
			if (fEn != NULL) { fclose(fEn); }
			success = false;
		}
		unlink(appUk);
		unlink(appEn);
		rmdir(appDir);
	}

	corbanI18nDestroy(translations);
	unlink(languagePath);
	unlink(fallbackPath);
	return success ? 0 : 1;
}
