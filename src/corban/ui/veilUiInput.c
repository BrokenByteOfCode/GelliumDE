#include "ui/veilUiInputInternal.h"

#include <stdio.h>
#include <string.h>

void veilInputInit(VeilInput *in, VeilInputStyle style, const char *placeholder)
{
	if (in == NULL)
	{
		return;
	}

	memset(in, 0, sizeof(*in));
	in->style = style;
	in->animFlags = VEIL_INPUT_ANIM_NONE;
	in->maskChar = '\0';
	in->maxLength = VEIL_INPUT_MAX - 1;
	in->showClearButton = true;
	in->fontSize = style == VEIL_INPUT_STYLE_HERO ? 15.0 : 12.5;
	in->caretVisible = true;
	in->caretAlpha = 1.0;
	veilSpringInit(&in->focusSpring, 0.0, 480.0, 32.0);
	veilSpringInit(&in->caretXSpring, 0.0, 620.0, 42.0);
	veilSpringInit(&in->scrollSpring, 0.0, 460.0, 36.0);
	veilSpringInit(&in->shakeSpring, 0.0, 900.0, 16.0);
	if (placeholder != NULL)
	{
		snprintf(in->placeholder, sizeof(in->placeholder), "%s", placeholder);
	}
}

void veilInputSetFont(VeilInput *in, VeilFont *font, const char *fontFamily)
{
	if (in == NULL)
	{
		return;
	}

	in->font = font;
	in->fontFamily = fontFamily;
}

void veilInputSetBounds(VeilInput *in, VeilRect rect)
{
	if (in == NULL)
	{
		return;
	}

	VeilInputLayout lay = veilInputComputeLayout(in, rect);
	in->lastWidth = lay.textW;
	veilInputSyncScroll(in, lay.textW);
}

void veilInputSetText(VeilInput *in, const char *text)
{
	if (in == NULL)
	{
		return;
	}

	if (text == NULL)
	{
		in->text[0] = '\0';
		in->length = 0;
	}
	else
	{
		int cap = veilInputClampInt(in->maxLength, 1, VEIL_INPUT_MAX - 1);
		snprintf(in->text, (size_t)(cap + 1), "%s", text);
		in->length = veilInputTrimUtf8End(in->text, (int)strlen(in->text));
	}

	in->cursor = in->length;
	in->selAnchor = in->length;
	in->scrollX = 0.0;
	if (in->lastWidth > 20.0)
	{
		veilInputSyncScroll(in, in->lastWidth);
	}
	in->scrollSpring.value = in->scrollX;
	in->scrollSpring.target = in->scrollX;
	in->scrollSpring.velocity = 0.0;
	in->caretSpringReady = false;
}

void veilInputSetPlaceholder(VeilInput *in, const char *placeholder)
{
	if (in == NULL)
	{
		return;
	}

	if (placeholder != NULL)
	{
		snprintf(in->placeholder, sizeof(in->placeholder), "%s", placeholder);
	}
	else
	{
		in->placeholder[0] = '\0';
	}
}

void veilInputSetBadge(VeilInput *in, const char *badgeText)
{
	if (in == NULL)
	{
		return;
	}

	if (badgeText != NULL)
	{
		snprintf(in->badgeText, sizeof(in->badgeText), "%s", badgeText);
	}
	else
	{
		in->badgeText[0] = '\0';
	}
}

void veilInputSetLeadingIcon(VeilInput *in, bool enabled, VeilIconKind icon)
{
	if (in == NULL)
	{
		return;
	}

	in->hasLeadingIcon = enabled;
	in->leadingIcon = icon;
}

void veilInputSetAnimFlags(VeilInput *in, unsigned int flags)
{
	if (in == NULL)
	{
		return;
	}

	in->animFlags = flags;
	double curX = veilInputMeasurePrefix(in, in->cursor);
	in->caretXSpring.value = curX;
	in->caretXSpring.target = curX;
	in->caretXSpring.velocity = 0.0;
	in->caretSpringReady = true;
	in->scrollSpring.value = in->scrollX;
	in->scrollSpring.target = in->scrollX;
	in->scrollSpring.velocity = 0.0;
}

void veilInputSetMaskChar(VeilInput *in, char maskChar)
{
	if (in == NULL)
	{
		return;
	}

	in->maskChar = maskChar;
	in->caretSpringReady = false;
	if (in->lastWidth > 20.0)
	{
		veilInputSyncScroll(in, in->lastWidth);
	}
}

void veilInputTriggerPulse(VeilInput *in, double strength)
{
	if (in == NULL || (in->animFlags & VEIL_INPUT_ANIM_PULSE) == 0)
	{
		return;
	}

	double clamped = veilClamp(strength, 0.0, 1.0);
	if (clamped > in->editPulse)
	{
		in->editPulse = clamped;
	}
}

void veilInputTriggerShake(VeilInput *in, double amplitude)
{
	if (in == NULL || (in->animFlags & VEIL_INPUT_ANIM_ERROR_SHAKE) == 0)
	{
		return;
	}

	in->shakeSpring.target = 0.0;
	in->shakeSpring.velocity = amplitude * 34.0;
	in->errorFlash = 1.0;
}

void veilInputSetFocus(VeilInput *in, bool focused, double nowSec, bool reducedMotion)
{
	if (in == NULL)
	{
		return;
	}

	in->focused = focused;
	in->focusSpring.target = focused ? 1.0 : 0.0;
	if (reducedMotion)
	{
		in->focusSpring.value = in->focusSpring.target;
		in->focusSpring.velocity = 0.0;
	}
	if (!focused)
	{
		in->dragging = false;
	}
	else
	{
		veilInputResetCaretTimer(in, nowSec);
	}
}

VeilInputAction veilInputHandleKey(
	VeilInput *in,
	VeilInputKey key,
	unsigned int mods,
	const char *utf8,
	int utf8Len,
	double nowSec
)
{
	if (in == NULL)
	{
		return VEIL_INPUT_ACTION_NONE;
	}

	bool ctrl = (mods & VEIL_INPUT_MOD_CTRL) != 0;
	bool shift = (mods & VEIL_INPUT_MOD_SHIFT) != 0;
	bool alt = (mods & VEIL_INPUT_MOD_ALT) != 0;

	if (key == VEIL_INPUT_KEY_ESCAPE)
	{
		return VEIL_INPUT_ACTION_CANCEL;
	}
	if (key == VEIL_INPUT_KEY_RETURN)
	{
		return VEIL_INPUT_ACTION_SUBMIT;
	}

	if (ctrl && !alt)
	{
		if (key == VEIL_INPUT_KEY_A)
		{
			veilInputSelectAll(in, nowSec);
			return VEIL_INPUT_ACTION_NONE;
		}
		if (key == VEIL_INPUT_KEY_C)
		{
			return veilInputHasSelection(in) ? VEIL_INPUT_ACTION_COPY : VEIL_INPUT_ACTION_NONE;
		}
		if (key == VEIL_INPUT_KEY_X)
		{
			return veilInputHasSelection(in) ? VEIL_INPUT_ACTION_CUT : VEIL_INPUT_ACTION_NONE;
		}
		if (key == VEIL_INPUT_KEY_V)
		{
			return VEIL_INPUT_ACTION_PASTE;
		}
		if (key == VEIL_INPUT_KEY_U)
		{
			if (in->cursor > 0)
			{
				in->selAnchor = 0;
				veilInputDeleteSelectionInternal(in);
				if (in->lastWidth > 20.0)
				{
					veilInputSyncScroll(in, in->lastWidth);
				}
				veilInputNotifyEdit(in, nowSec);
				return VEIL_INPUT_ACTION_CHANGED;
			}
			return VEIL_INPUT_ACTION_NONE;
		}
		if (key == VEIL_INPUT_KEY_K)
		{
			if (in->cursor < in->length)
			{
				in->selAnchor = in->length;
				veilInputDeleteSelectionInternal(in);
				if (in->lastWidth > 20.0)
				{
					veilInputSyncScroll(in, in->lastWidth);
				}
				veilInputNotifyEdit(in, nowSec);
				return VEIL_INPUT_ACTION_CHANGED;
			}
			return VEIL_INPUT_ACTION_NONE;
		}
	}

	if (shift && key == VEIL_INPUT_KEY_INSERT)
	{
		return VEIL_INPUT_ACTION_PASTE;
	}

	if (key == VEIL_INPUT_KEY_LEFT)
	{
		if (!shift && veilInputHasSelection(in) && !ctrl)
		{
			int s = 0;
			int e = 0;
			veilInputSelectionRange(in, &s, &e);
			veilInputMoveCursor(in, s, false, nowSec);
		}
		else
		{
			int next = ctrl ? veilInputPrevWordOffset(in->text, in->cursor) : veilInputPrevCharOffset(in->text, in->cursor);
			veilInputMoveCursor(in, next, shift, nowSec);
		}
		return VEIL_INPUT_ACTION_NONE;
	}

	if (key == VEIL_INPUT_KEY_RIGHT)
	{
		if (!shift && veilInputHasSelection(in) && !ctrl)
		{
			int s = 0;
			int e = 0;
			veilInputSelectionRange(in, &s, &e);
			veilInputMoveCursor(in, e, false, nowSec);
		}
		else
		{
			int next = ctrl ? veilInputNextWordOffset(in->text, in->length, in->cursor) : veilInputNextCharOffset(in->text, in->length, in->cursor);
			veilInputMoveCursor(in, next, shift, nowSec);
		}
		return VEIL_INPUT_ACTION_NONE;
	}

	if (key == VEIL_INPUT_KEY_HOME)
	{
		veilInputMoveCursor(in, 0, shift, nowSec);
		return VEIL_INPUT_ACTION_NONE;
	}

	if (key == VEIL_INPUT_KEY_END)
	{
		veilInputMoveCursor(in, in->length, shift, nowSec);
		return VEIL_INPUT_ACTION_NONE;
	}

	if (key == VEIL_INPUT_KEY_BACKSPACE)
	{
		return veilInputBackspace(in, ctrl, nowSec) ? VEIL_INPUT_ACTION_CHANGED : VEIL_INPUT_ACTION_NONE;
	}

	if (key == VEIL_INPUT_KEY_DELETE)
	{
		return veilInputDelete(in, ctrl, nowSec) ? VEIL_INPUT_ACTION_CHANGED : VEIL_INPUT_ACTION_NONE;
	}

	if (!ctrl && !alt && utf8 != NULL && utf8Len > 0)
	{
		if (veilInputInsertText(in, utf8, utf8Len, nowSec))
		{
			return VEIL_INPUT_ACTION_CHANGED;
		}
	}

	return VEIL_INPUT_ACTION_NONE;
}
