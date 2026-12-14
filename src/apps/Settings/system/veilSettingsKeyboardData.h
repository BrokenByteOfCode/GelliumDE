#ifndef VEIL_SETTINGS_KEYBOARD_DATA_H
#define VEIL_SETTINGS_KEYBOARD_DATA_H

#include <stdbool.h>

typedef struct
{
	const char *code;
	const char *label;
	const char *langName;
} VeilKeyboardVariant;

typedef struct
{
	const char *name;
	int startIdx;
	int count;
} VeilKeyboardLanguage;

typedef struct
{
	const char *option;
	const char *label;
} VeilXkbOptionItem;

int veilKeyboardLanguageCount(void);
const VeilKeyboardLanguage *veilKeyboardLanguageAt(int index);
int veilKeyboardVariantCount(void);
const VeilKeyboardVariant *veilKeyboardVariantAt(int index);
const char *veilKeyboardLayoutLabel(const char *code);
void veilKeyboardLayoutBaseCode(const char *code, char *out, int outSize);

int veilKeyboardAltCharOptionCount(void);
const VeilXkbOptionItem *veilKeyboardAltCharOptionAt(int index);
int veilKeyboardComposeOptionCount(void);
const VeilXkbOptionItem *veilKeyboardComposeOptionAt(int index);
const char *veilKeyboardAltCharLabel(const char *option);
const char *veilKeyboardComposeLabel(const char *option);

#endif
