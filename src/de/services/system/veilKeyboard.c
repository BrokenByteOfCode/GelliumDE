#define _POSIX_C_SOURCE 200809L

#include "services/system/veilKeyboard.h"
#include "components/layout/veilLayoutOverlay.h"
#include "services/system/veilSystem.h"

#include <X11/XKBlib.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define VEIL_KEYBOARD_MODEL "pc105+inet"
#define VEIL_KEYBOARD_BASE_OPTIONS "grp:alt_shift_toggle,terminate:ctrl_alt_bksp"

static int sCurrentGroup = -1;
static int sPreviousGroup = -1;
static int sSelectionPos = -1;
static int sMruOrder[XkbNumKbdGroups];
static int sMruCount = 0;
static int sCachedGroupCount = 0;
static char sCachedGroupShort[XkbNumKbdGroups][8];
static bool sGroupCacheValid = false;

static void syncMruSize(int count)
{
	if (count <= 0)
	{
		count = 1;
	}
	if (count > XkbNumKbdGroups)
	{
		count = XkbNumKbdGroups;
	}
	if (sMruCount != count)
	{
		for (int i = 0; i < count; i++)
		{
			sMruOrder[i] = i;
		}
		sMruCount = count;
	}
}

static void promoteMruGroup(int group, int count)
{
	syncMruSize(count);
	if (group < 0 || group >= sMruCount)
	{
		return;
	}
	int found = -1;
	for (int i = 0; i < sMruCount; i++)
	{
		if (sMruOrder[i] == group)
		{
			found = i;
			break;
		}
	}
	if (found <= 0)
	{
		return;
	}
	for (int i = found; i > 0; i--)
	{
		sMruOrder[i] = sMruOrder[i - 1];
	}
	sMruOrder[0] = group;
}

static void refreshGroupCache(VeilState *state)
{
	if (sGroupCacheValid || state == NULL || state->display == NULL)
	{
		return;
	}

	memset(sCachedGroupShort, 0, sizeof(sCachedGroupShort));
	sCachedGroupCount = 0;

	XkbDescPtr desc = XkbAllocKeyboard();
	if (desc != NULL)
	{
		if (XkbGetNames(state->display, XkbGroupNamesMask, desc) == Success && desc->names != NULL)
		{
			for (int i = 0; i < XkbNumKbdGroups; i++)
			{
				if (desc->names->groups[i] == None)
				{
					continue;
				}
				char *name = XGetAtomName(state->display, desc->names->groups[i]);
				if (name != NULL)
				{
					if (strcmp(name, "Russian (Belarus)") == 0 || strncmp(name, "Belarusian", 10) == 0)
					{
						snprintf(sCachedGroupShort[sCachedGroupCount], 8, "BE");
					}
					else
					{
						int j = 0;
						for (int k = 0; name[k] != '\0' && j < 2; k++)
						{
							if (isalpha((unsigned char)name[k]))
							{
								sCachedGroupShort[sCachedGroupCount][j++] = (char)toupper((unsigned char)name[k]);
							}
						}
						sCachedGroupShort[sCachedGroupCount][j] = '\0';
					}
					XFree(name);
				}
				if (sCachedGroupShort[sCachedGroupCount][0] == '\0')
				{
					snprintf(sCachedGroupShort[sCachedGroupCount], 8, "G%d", (sCachedGroupCount + 1) & 0x0F);
				}
				sCachedGroupCount++;
			}
		}
		XkbFreeKeyboard(desc, XkbGroupNamesMask, True);
	}

	if (sCachedGroupCount <= 0)
	{
		sCachedGroupCount = 1;
		snprintf(sCachedGroupShort[0], 8, "US");
	}
	sGroupCacheValid = true;
}

static void applyCachedLabel(VeilState *state, int group)
{
	if (state == NULL || !sGroupCacheValid)
	{
		return;
	}
	if (group >= 0 && group < sCachedGroupCount && sCachedGroupShort[group][0] != '\0')
	{
		snprintf(state->metrics.keyboardLayout, sizeof(state->metrics.keyboardLayout), "%s", sCachedGroupShort[group]);
	}
}

static int currentGroup(VeilState *state)
{
	if (state == NULL || state->display == NULL)
	{
		return 0;
	}

	XkbStateRec xkbState;
	if (XkbGetState(state->display, XkbUseCoreKbd, &xkbState) != Success)
	{
		return sCurrentGroup >= 0 ? sCurrentGroup : 0;
	}

	return (int)xkbState.group;
}

static int groupCount(VeilState *state)
{
	refreshGroupCache(state);
	return sCachedGroupCount > 0 ? sCachedGroupCount : 1;
}

static void lockGroup(VeilState *state, int group)
{
	if (state == NULL || state->display == NULL || group < 0)
	{
		return;
	}

	int count = groupCount(state);
	if (count <= 0)
	{
		return;
	}

	if (group >= count)
	{
		group = count - 1;
	}

	int previous = sCurrentGroup;
	if (previous < 0 || previous >= count)
	{
		previous = (group + 1) % count;
	}

	XkbLockGroup(state->display, XkbUseCoreKbd, (unsigned int)group);
	XFlush(state->display);

	sPreviousGroup = previous;
	sCurrentGroup = group;
	promoteMruGroup(group, count);
	applyCachedLabel(state, group);
	state->needsRedraw = true;
}

static void syncState(VeilState *state)
{
	int count = groupCount(state);
	syncMruSize(count);
	int current = currentGroup(state);
	if (current < 0 || current >= count)
	{
		current = 0;
	}

	if (sCurrentGroup < 0)
	{
		sCurrentGroup = current;
		promoteMruGroup(current, count);
		sPreviousGroup = (count > 1) ? sMruOrder[1] : -1;
		applyCachedLabel(state, current);
		return;
	}

	if (current != sCurrentGroup)
	{
		sPreviousGroup = sCurrentGroup;
		sCurrentGroup = current;
		promoteMruGroup(current, count);
		applyCachedLabel(state, current);
	}
}

void veilKeyboardLayoutInit(VeilState *state)
{
	sCurrentGroup = -1;
	sPreviousGroup = -1;
	sSelectionPos = -1;
	sMruCount = 0;
	sGroupCacheValid = false;
	syncState(state);
}

void veilKeyboardLayoutInvalidateCache(void)
{
	sGroupCacheValid = false;
}

void veilKeyboardLayoutSync(VeilState *state)
{
	syncState(state);
}

void veilKeyboardLayoutToggle(VeilState *state)
{
	int count = groupCount(state);
	if (count <= 1)
	{
		return;
	}

	syncState(state);
	int target = sMruOrder[1];
	if (target < 0 || target >= count)
	{
		target = veilLayoutPairTarget(sCurrentGroup, sPreviousGroup, count);
	}
	if (target < 0)
	{
		return;
	}

	lockGroup(state, target);
}

void veilKeyboardLayoutGestureStart(VeilState *state)
{
	int count = groupCount(state);
	if (count <= 1)
	{
		return;
	}

	syncState(state);
	sSelectionPos = (count > 1) ? 1 : 0;

	veilLayoutOverlayShowOrder(state, sMruOrder, sMruCount, sSelectionPos);
	state->needsRedraw = true;
}

void veilKeyboardLayoutGestureNext(VeilState *state)
{
	int count = groupCount(state);
	if (count <= 1)
	{
		return;
	}

	sSelectionPos = veilLayoutCycleNext(sSelectionPos, count);
	veilLayoutOverlaySetSelected(state, sSelectionPos);
	state->needsRedraw = true;
}

void veilKeyboardLayoutGestureEnd(VeilState *state)
{
	veilLayoutOverlayHide(state);

	int count = groupCount(state);
	if (count <= 1)
	{
		syncState(state);
		state->needsRedraw = true;
		return;
	}

	syncState(state);
	int targetGroup = (sSelectionPos >= 0 && sSelectionPos < sMruCount) ? sMruOrder[sSelectionPos] : sCurrentGroup;
	if (targetGroup >= 0 && targetGroup < count && targetGroup != sCurrentGroup)
	{
		lockGroup(state, targetGroup);
	}
	else
	{
		applyCachedLabel(state, sCurrentGroup);
		state->needsRedraw = true;
	}
}

static void splitLayoutAndVariant(const char *spec, char *layoutOut, size_t layoutSize, char *variantOut, size_t variantSize)
{
	layoutOut[0] = '\0';
	variantOut[0] = '\0';
	if (spec == NULL)
	{
		return;
	}
	const char *lparen = strchr(spec, '(');
	if (lparen == NULL)
	{
		snprintf(layoutOut, layoutSize, "%s", spec);
		return;
	}
	size_t lLen = (size_t)(lparen - spec);
	if (lLen >= layoutSize)
	{
		lLen = layoutSize - 1;
	}
	memcpy(layoutOut, spec, lLen);
	layoutOut[lLen] = '\0';

	const char *rparen = strchr(lparen + 1, ')');
	if (rparen != NULL && rparen > lparen + 1)
	{
		size_t vLen = (size_t)(rparen - (lparen + 1));
		if (vLen >= variantSize)
		{
			vLen = variantSize - 1;
		}
		memcpy(variantOut, lparen + 1, vLen);
		variantOut[vLen] = '\0';
	}
}

static void buildLayoutsAndVariants(const VeilConfig *config, char *layoutsOut, size_t layoutsSize, char *variantsOut, size_t variantsSize, bool *hasVariantOut)
{
	layoutsOut[0] = '\0';
	variantsOut[0] = '\0';
	*hasVariantOut = false;

	int enabledCount = veilConfigEnabledKeyboardLayoutCount(config);
	if (enabledCount <= 0)
	{
		snprintf(layoutsOut, layoutsSize, "us");
		return;
	}

	int written = 0;
	for (int i = 0; i < enabledCount; i++)
	{
		char code[VEIL_LAYOUT_CODE_MAX];
		if (!veilConfigEnabledKeyboardLayoutCode(config, i, code, (int)sizeof(code)))
		{
			continue;
		}
		if (!veilConfigLayoutCodeValid(code))
		{
			continue;
		}

		char lay[VEIL_LAYOUT_CODE_MAX];
		char var[VEIL_LAYOUT_CODE_MAX];
		splitLayoutAndVariant(code, lay, sizeof(lay), var, sizeof(var));
		if (lay[0] == '\0')
		{
			continue;
		}

		if (written > 0)
		{
			strncat(layoutsOut, ",", layoutsSize - strlen(layoutsOut) - 1);
			strncat(variantsOut, ",", variantsSize - strlen(variantsOut) - 1);
		}
		strncat(layoutsOut, lay, layoutsSize - strlen(layoutsOut) - 1);
		strncat(variantsOut, var, variantsSize - strlen(variantsOut) - 1);
		if (var[0] != '\0')
		{
			*hasVariantOut = true;
		}
		written++;
	}

	if (written == 0)
	{
		snprintf(layoutsOut, layoutsSize, "us");
		variantsOut[0] = '\0';
		*hasVariantOut = false;
	}
}

static void buildOptionsString(const VeilConfig *config, char *out, size_t outSize)
{
	snprintf(out, outSize, "%s", VEIL_KEYBOARD_BASE_OPTIONS);
	if (config == NULL)
	{
		return;
	}
	if (config->keyboardAltCharKey[0] != '\0' && veilConfigXkbOptionValid(config->keyboardAltCharKey))
	{
		strncat(out, ",", outSize - strlen(out) - 1);
		strncat(out, config->keyboardAltCharKey, outSize - strlen(out) - 1);
	}
	if (config->keyboardComposeKey[0] != '\0' && veilConfigXkbOptionValid(config->keyboardComposeKey))
	{
		strncat(out, ",", outSize - strlen(out) - 1);
		strncat(out, config->keyboardComposeKey, outSize - strlen(out) - 1);
	}
}

static bool runExecWait(char *const argv[])
{
	pid_t pid = fork();
	if (pid < 0)
	{
		return false;
	}
	if (pid == 0)
	{
		execvp(argv[0], argv);
		_exit(127);
	}
	int status = 0;
	if (waitpid(pid, &status, 0) < 0)
	{
		return false;
	}
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void ensureConfigDir(void)
{
	const char *home = getenv("HOME");
	if (home == NULL || home[0] == '\0')
	{
		return;
	}

	char dirPath[VEIL_PATH_MAX];
	snprintf(dirPath, sizeof(dirPath), "%s/.config", home);
	mkdir(dirPath, 0755);
	snprintf(dirPath, sizeof(dirPath), "%s/.config/gellium", home);
	mkdir(dirPath, 0755);
}

static bool writeKeyboardScript(const char *layouts, const char *variants, bool hasVariant, const char *options)
{
	const char *home = getenv("HOME");
	if (home == NULL || home[0] == '\0')
	{
		return false;
	}

	ensureConfigDir();

	char path[VEIL_PATH_MAX];
	snprintf(path, sizeof(path), "%s/.config/gellium/keyboard.sh", home);
	FILE *file = fopen(path, "w");
	if (file == NULL)
	{
		return false;
	}

	fputs("#!/bin/sh\n", file);
	fputs("setxkbmap -option '' 2>/dev/null || true\n", file);
	if (hasVariant)
	{
		fprintf(file, "setxkbmap -layout '%s' -variant '%s' -model '%s' -option '%s'\n", layouts, variants, VEIL_KEYBOARD_MODEL, options);
	}
	else
	{
		fprintf(file, "setxkbmap -layout '%s' -model '%s' -option '%s'\n", layouts, VEIL_KEYBOARD_MODEL, options);
	}
	fclose(file);
	chmod(path, 0755);
	return true;
}

bool veilKeyboardLayoutApplyConfig(VeilState *state)
{
	if (state == NULL || state->display == NULL)
	{
		return false;
	}

	const VeilConfig *config = &state->config;
	char layouts[VEIL_MAX_LAYOUTS * (VEIL_LAYOUT_CODE_MAX + 1)];
	char variants[VEIL_MAX_LAYOUTS * (VEIL_LAYOUT_CODE_MAX + 1)];
	char options[192];
	bool hasVariant = false;

	buildLayoutsAndVariants(config, layouts, sizeof(layouts), variants, sizeof(variants), &hasVariant);
	buildOptionsString(config, options, sizeof(options));

	if (!writeKeyboardScript(layouts, variants, hasVariant, options))
	{
		fprintf(stderr, "gellium-shell: failed to write keyboard.sh\n");
	}

	char *clearArgv[] = { "setxkbmap", "-option", "", NULL };
	runExecWait(clearArgv);

	bool ok = false;
	if (hasVariant)
	{
		char *applyArgv[] = {
			"setxkbmap",
			"-layout", layouts,
			"-variant", variants,
			"-model", VEIL_KEYBOARD_MODEL,
			"-option", options,
			NULL
		};
		ok = runExecWait(applyArgv);
	}
	else
	{
		char *applyArgv[] = {
			"setxkbmap",
			"-layout", layouts,
			"-model", VEIL_KEYBOARD_MODEL,
			"-option", options,
			NULL
		};
		ok = runExecWait(applyArgv);
	}

	if (!ok)
	{
		fprintf(stderr, "gellium-shell: failed to apply keyboard layouts\n");
	}

	sCurrentGroup = -1;
	sPreviousGroup = -1;
	sSelectionPos = -1;
	sMruCount = 0;
	sGroupCacheValid = false;
	syncState(state);
	state->needsRedraw = true;
	return ok;
}
