#ifndef CORBAN_I18N_H
#define CORBAN_I18N_H

#include <stdbool.h>

typedef struct CorbanI18n CorbanI18n;

CorbanI18n *corbanI18nCreate(void);
void corbanI18nDestroy(CorbanI18n *translations);
bool corbanI18nLoad(CorbanI18n *translations, const char *languagePath,
		    const char *fallbackPath);
bool corbanI18nAddLayer(CorbanI18n *translations, const char *languagePath,
			const char *fallbackPath);
bool corbanI18nPrependLayer(CorbanI18n *translations, const char *languagePath,
			    const char *fallbackPath);
bool corbanI18nLoadApp(CorbanI18n *translations, const char *appLangDir,
		       const char *languageName, const char *deLangDir);
const char *corbanI18nGet(const CorbanI18n *translations, const char *key,
			  const char *fallbackValue);
void corbanI18nSetCurrent(const CorbanI18n *translations);
const char *corbanI18nGetCurrent(const char *sourceText);

#endif
