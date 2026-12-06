#include "veilSettingsKeyboardData.h"

#include <stdio.h>
#include <string.h>

static const VeilKeyboardVariant gVariants[] = {
	{ "us", "English (US)", "English" },
	{ "gb", "English (UK)", "English" },
	{ "us(intl)", "English (US, intl., with dead keys)", "English" },
	{ "us(colemak)", "English (Colemak)", "English" },
	{ "us(dvorak)", "English (Dvorak)", "English" },
	{ "ua", "Ukrainian", "Ukrainian" },
	{ "ua(homophonic)", "Ukrainian (homophonic)", "Ukrainian" },
	{ "ua(typewriter)", "Ukrainian (typewriter)", "Ukrainian" },
	{ "pl", "Polish", "Polish" },
	{ "pl(qwertz)", "Polish (QWERTZ)", "Polish" },
	{ "de", "German", "German" },
	{ "de(nodeadkeys)", "German (no dead keys)", "German" },
	{ "fr", "French", "French" },
	{ "fr(azerty)", "French (AZERTY)", "French" },
	{ "es", "Spanish", "Spanish" },
	{ "es(latam)", "Spanish (Latin American)", "Spanish" },
	{ "es(nodeadkeys)", "Spanish (no dead keys)", "Spanish" },
	{ "ru", "Russian", "Russian" },
	{ "ru(phonetic)", "Russian (phonetic)", "Russian" },
	{ "by(ru)", "Russian (Belarus)", "Russian" },
	{ "by", "Belarusian", "Belarusian" },
	{ "cz", "Czech", "Czech" },
	{ "it", "Italian", "Italian" },
	{ "pt", "Portuguese", "Portuguese" },
	{ "br", "Portuguese (Brazil)", "Portuguese" }
};

static const VeilKeyboardLanguage gLanguages[] = {
	{ "Belarusian", 20, 1 },
	{ "Czech", 21, 1 },
	{ "English", 0, 5 },
	{ "French", 12, 2 },
	{ "German", 10, 2 },
	{ "Italian", 22, 1 },
	{ "Polish", 8, 2 },
	{ "Portuguese", 23, 2 },
	{ "Russian", 17, 3 },
	{ "Spanish", 14, 3 },
	{ "Ukrainian", 5, 3 }
};

static const VeilXkbOptionItem gAltCharOptions[] = {
	{ "", "Disabled" },
	{ "lv3:ralt_switch", "Right Alt" },
	{ "lv3:lalt_switch", "Left Alt" },
	{ "lv3:rwin_switch", "Right Super" },
	{ "lv3:lwin_switch", "Left Super" },
	{ "lv3:menu_switch", "Menu" },
	{ "lv3:caps_switch", "Caps Lock" }
};

static const VeilXkbOptionItem gComposeOptions[] = {
	{ "", "Disabled" },
	{ "compose:ralt", "Right Alt" },
	{ "compose:lwin", "Left Super" },
	{ "compose:rwin", "Right Super" },
	{ "compose:menu", "Menu" },
	{ "compose:rctrl", "Right Ctrl" },
	{ "compose:lctrl", "Left Ctrl" },
	{ "compose:caps", "Caps Lock" }
};

int veilKeyboardLanguageCount(void)
{
	return (int)(sizeof(gLanguages) / sizeof(gLanguages[0]));
}

const VeilKeyboardLanguage *veilKeyboardLanguageAt(int index)
{
	if (index < 0 || index >= veilKeyboardLanguageCount())
	{
		return NULL;
	}
	return &gLanguages[index];
}

int veilKeyboardVariantCount(void)
{
	return (int)(sizeof(gVariants) / sizeof(gVariants[0]));
}

const VeilKeyboardVariant *veilKeyboardVariantAt(int index)
{
	if (index < 0 || index >= veilKeyboardVariantCount())
	{
		return NULL;
	}
	return &gVariants[index];
}

const char *veilKeyboardLayoutLabel(const char *code)
{
	if (code == NULL)
	{
		return "";
	}
	int count = veilKeyboardVariantCount();
	for (int i = 0; i < count; i++)
	{
		if (strcmp(gVariants[i].code, code) == 0)
		{
			return gVariants[i].label;
		}
	}
	return code;
}

void veilKeyboardLayoutBaseCode(const char *code, char *out, int outSize)
{
	if (out == NULL || outSize <= 0)
	{
		return;
	}
	out[0] = '\0';
	if (code == NULL)
	{
		return;
	}
	const char *lparen = strchr(code, '(');
	if (lparen == NULL)
	{
		snprintf(out, (size_t)outSize, "%s", code);
		return;
	}
	int len = (int)(lparen - code);
	if (len >= outSize)
	{
		len = outSize - 1;
	}
	memcpy(out, code, (size_t)len);
	out[len] = '\0';
}

int veilKeyboardAltCharOptionCount(void)
{
	return (int)(sizeof(gAltCharOptions) / sizeof(gAltCharOptions[0]));
}

const VeilXkbOptionItem *veilKeyboardAltCharOptionAt(int index)
{
	if (index < 0 || index >= veilKeyboardAltCharOptionCount())
	{
		return NULL;
	}
	return &gAltCharOptions[index];
}

int veilKeyboardComposeOptionCount(void)
{
	return (int)(sizeof(gComposeOptions) / sizeof(gComposeOptions[0]));
}

const VeilXkbOptionItem *veilKeyboardComposeOptionAt(int index)
{
	if (index < 0 || index >= veilKeyboardComposeOptionCount())
	{
		return NULL;
	}
	return &gComposeOptions[index];
}

const char *veilKeyboardAltCharLabel(const char *option)
{
	if (option == NULL || option[0] == '\0')
	{
		return "Disabled";
	}
	int count = veilKeyboardAltCharOptionCount();
	for (int i = 0; i < count; i++)
	{
		if (strcmp(gAltCharOptions[i].option, option) == 0)
		{
			return gAltCharOptions[i].label;
		}
	}
	return option;
}

const char *veilKeyboardComposeLabel(const char *option)
{
	if (option == NULL || option[0] == '\0')
	{
		return "Disabled";
	}
	int count = veilKeyboardComposeOptionCount();
	for (int i = 0; i < count; i++)
	{
		if (strcmp(gComposeOptions[i].option, option) == 0)
		{
			return gComposeOptions[i].label;
		}
	}
	return option;
}
