#include "state/veilConfig.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

const char *veilConfigShortcutLabel(VeilShortcutId id)
{
	static const char *labels[VEIL_SHORTCUT_COUNT] = {
		"Quick Search",
		"Run / Hot-Reload",
		"Direct Hot-Reload",
		"Control Center",
		"Settings",
		"Terminal",
		"Snap Window Left",
		"Snap Window Right",
		"Maximize Window",
		"Restore / Minimize",
		"Move to Prev Display",
		"Move to Next Display",
		"Close Window",
		"Switch Input Source"
	};

	if ((int)id < 0 || (int)id >= VEIL_SHORTCUT_COUNT)
	{
		return "Shortcut";
	}

	return labels[(int)id];
}

const char *veilConfigShortcutKeyName(VeilShortcutId id)
{
	static const char *keys[VEIL_SHORTCUT_COUNT] = {
		"key_launcher",
		"key_run",
		"key_restart",
		"key_control",
		"key_settings",
		"key_terminal",
		"key_snap_left",
		"key_snap_right",
		"key_snap_max",
		"key_snap_down",
		"key_mon_prev",
		"key_mon_next",
		"key_close",
		"key_input_source"
	};

	if ((int)id < 0 || (int)id >= VEIL_SHORTCUT_COUNT)
	{
		return "";
	}

	return keys[(int)id];
}

bool veilConfigLayoutCodeValid(const char *code)
{
	if (code == NULL || code[0] == '\0')
	{
		return false;
	}

	size_t len = strlen(code);
	if (len == 0 || len >= VEIL_LAYOUT_CODE_MAX)
	{
		return false;
	}

	if (!islower((unsigned char)code[0]))
	{
		return false;
	}

	bool inVariant = false;
	size_t variantLen = 0;
	for (size_t i = 1; i < len; i++)
	{
		unsigned char ch = (unsigned char)code[i];
		if (!inVariant)
		{
			if (ch == '(')
			{
				inVariant = true;
				continue;
			}
			if (!islower(ch) && !isdigit(ch) && ch != '_')
			{
				return false;
			}
		}
		else
		{
			if (ch == ')')
			{
				return variantLen > 0 && i == len - 1;
			}
			if (!islower(ch) && !isdigit(ch) && ch != '_' && ch != '-' && ch != '+')
			{
				return false;
			}
			variantLen++;
		}
	}

	return !inVariant;
}

bool veilConfigXkbOptionValid(const char *opt)
{
	if (opt == NULL)
	{
		return false;
	}
	if (opt[0] == '\0')
	{
		return true;
	}
	size_t len = strlen(opt);
	if (len >= VEIL_XKB_OPT_MAX)
	{
		return false;
	}
	bool seenColon = false;
	for (size_t i = 0; i < len; i++)
	{
		unsigned char ch = (unsigned char)opt[i];
		if (ch == ':')
		{
			if (seenColon || i == 0 || i + 1 >= len)
			{
				return false;
			}
			seenColon = true;
			continue;
		}
		if (!islower(ch) && !isdigit(ch) && ch != '_')
		{
			return false;
		}
	}
	return seenColon;
}

int veilConfigKeyboardLayoutIndexOf(const VeilConfig *config, const char *code)
{
	if (config == NULL || code == NULL)
	{
		return -1;
	}

	for (int i = 0; i < config->keyboardLayoutCount; i++)
	{
		if (strcmp(config->keyboardLayouts[i], code) == 0)
		{
			return i;
		}
	}

	return -1;
}

bool veilConfigAddKeyboardLayout(VeilConfig *config, const char *code)
{
	if (config == NULL || !veilConfigLayoutCodeValid(code))
	{
		return false;
	}

	if (config->keyboardLayoutCount >= VEIL_MAX_LAYOUTS)
	{
		return false;
	}

	if (veilConfigKeyboardLayoutIndexOf(config, code) >= 0)
	{
		return false;
	}

	int idx = config->keyboardLayoutCount;
	snprintf(config->keyboardLayouts[idx], VEIL_LAYOUT_CODE_MAX, "%s", code);
	config->keyboardLayoutEnabled[idx] = true;
	config->keyboardLayoutCount++;
	config->keyboardLayoutsConfigured = true;
	return true;
}

bool veilConfigRemoveKeyboardLayout(VeilConfig *config, int index)
{
	if (config == NULL || index < 0 || index >= config->keyboardLayoutCount)
	{
		return false;
	}

	for (int i = index; i < config->keyboardLayoutCount - 1; i++)
	{
		memcpy(config->keyboardLayouts[i], config->keyboardLayouts[i + 1], VEIL_LAYOUT_CODE_MAX);
		config->keyboardLayoutEnabled[i] = config->keyboardLayoutEnabled[i + 1];
	}

	config->keyboardLayoutCount--;
	memset(config->keyboardLayouts[config->keyboardLayoutCount], 0, VEIL_LAYOUT_CODE_MAX);
	config->keyboardLayoutEnabled[config->keyboardLayoutCount] = false;
	config->keyboardLayoutsConfigured = true;
	return true;
}

bool veilConfigMoveKeyboardLayout(VeilConfig *config, int index, int delta)
{
	if (config == NULL || index < 0 || index >= config->keyboardLayoutCount)
	{
		return false;
	}

	int target = index + delta;
	if (target < 0 || target >= config->keyboardLayoutCount)
	{
		return false;
	}

	char tmpCode[VEIL_LAYOUT_CODE_MAX];
	memcpy(tmpCode, config->keyboardLayouts[index], VEIL_LAYOUT_CODE_MAX);
	bool tmpEnabled = config->keyboardLayoutEnabled[index];

	memcpy(config->keyboardLayouts[index], config->keyboardLayouts[target], VEIL_LAYOUT_CODE_MAX);
	config->keyboardLayoutEnabled[index] = config->keyboardLayoutEnabled[target];
	memcpy(config->keyboardLayouts[target], tmpCode, VEIL_LAYOUT_CODE_MAX);
	config->keyboardLayoutEnabled[target] = tmpEnabled;
	config->keyboardLayoutsConfigured = true;
	return true;
}

bool veilConfigToggleKeyboardLayout(VeilConfig *config, int index)
{
	if (config == NULL || index < 0 || index >= config->keyboardLayoutCount)
	{
		return false;
	}

	config->keyboardLayoutEnabled[index] = !config->keyboardLayoutEnabled[index];
	config->keyboardLayoutsConfigured = true;
	return true;
}

int veilConfigEnabledKeyboardLayoutCount(const VeilConfig *config)
{
	if (config == NULL)
	{
		return 0;
	}

	int count = 0;
	for (int i = 0; i < config->keyboardLayoutCount; i++)
	{
		if (config->keyboardLayoutEnabled[i])
		{
			count++;
		}
	}

	return count;
}

bool veilConfigEnabledKeyboardLayoutCode(const VeilConfig *config, int enabledIndex, char *out, int outSize)
{
	if (config == NULL || out == NULL || outSize <= 0 || enabledIndex < 0)
	{
		return false;
	}

	int seen = 0;
	for (int i = 0; i < config->keyboardLayoutCount; i++)
	{
		if (!config->keyboardLayoutEnabled[i])
		{
			continue;
		}

		if (seen == enabledIndex)
		{
			snprintf(out, (size_t)outSize, "%s", config->keyboardLayouts[i]);
			return true;
		}

		seen++;
	}

	return false;
}

int veilLayoutPairTarget(int current, int previous, int count)
{
	if (count <= 1)
	{
		return -1;
	}

	if (current < 0 || current >= count)
	{
		return 0;
	}

	if (previous >= 0 && previous < count && previous != current)
	{
		return previous;
	}

	return (current + 1) % count;
}

int veilLayoutCycleNext(int current, int count)
{
	if (count <= 1)
	{
		return current >= 0 ? current : 0;
	}

	if (current < 0)
	{
		return 0;
	}

	return (current + 1) % count;
}

void veilConfigResetShortcuts(VeilConfig *config)
{
	static const char *defaults[VEIL_SHORTCUT_COUNT] = {
		"Mod1 space",
		"Mod1 F2",
		"Mod4 Shift r",
		"Mod4 c",
		"Mod4 comma",
		"Mod4 Return",
		"Mod4 Left",
		"Mod4 Right",
		"Mod4 Up",
		"Mod4 Down",
		"Mod4 Shift Left",
		"Mod4 Shift Right",
		"Mod4 q",
		"Mod4 space"
	};

	for (int i = 0; i < VEIL_SHORTCUT_COUNT; i++)
	{
		snprintf(config->shortcuts[i], VEIL_BIND_MAX, "%s", defaults[i]);
	}
}

static void copySanitizedField(char *dst, size_t dstSize, const char *src, bool allowPipe)
{
	size_t w = 0;
	if (src != NULL)
	{
		for (const char *p = src; *p != '\0' && w + 1 < dstSize; p++)
		{
			if (*p == '\n' || *p == '\r')
			{
				continue;
			}
			if (!allowPipe && *p == '|')
			{
				continue;
			}
			dst[w++] = *p;
		}
	}
	dst[w] = '\0';
}

bool veilConfigAddCustomShortcut(VeilConfig *config, const char *label, const char *binding, const char *command)
{
	if (config == NULL || binding == NULL || command == NULL)
	{
		return false;
	}
	if (binding[0] == '\0' || command[0] == '\0' || config->customShortcutCount >= VEIL_MAX_CUSTOM_SHORTCUTS)
	{
		return false;
	}

	VeilCustomShortcut *cs = &config->customShortcuts[config->customShortcutCount];
	memset(cs, 0, sizeof(*cs));
	copySanitizedField(cs->binding, sizeof(cs->binding), binding, false);
	copySanitizedField(cs->command, sizeof(cs->command), command, true);
	if (label != NULL && label[0] != '\0')
	{
		copySanitizedField(cs->label, sizeof(cs->label), label, false);
	}
	else
	{
		copySanitizedField(cs->label, sizeof(cs->label), cs->command, false);
	}

	if (cs->binding[0] == '\0' || cs->command[0] == '\0')
	{
		return false;
	}

	config->customShortcutCount++;
	return true;
}

void veilConfigRemoveCustomShortcut(VeilConfig *config, int index)
{
	if (config == NULL || index < 0 || index >= config->customShortcutCount)
	{
		return;
	}

	for (int i = index; i < config->customShortcutCount - 1; i++)
	{
		config->customShortcuts[i] = config->customShortcuts[i + 1];
	}
	config->customShortcutCount--;
}
