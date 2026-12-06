#include "veilSettingsShortcutsInternal.h"
#include "veilSettingsInternal.h"
#include "veilSettingsKeyboard.h"
#include "ui/veilUi.h"

#include <math.h>

VeilCursorKind veilSettingsTabsCursorAt(const VeilState *state, int tab, double cx, double cw, double ch, double mx, double my, double scrollY, const VeilCustomShortcutForm *form)
{
	if (mx < cx || mx > cx + cw)
	{
		return VEIL_CURSOR_DEFAULT;
	}

	if (tab == TAB_APPEARANCE)
	{
		if ((my >= 118.0 && my <= 156.0) ||
			(my >= 198.0 && my <= 236.0) ||
			(my >= 242.0 && my <= 280.0) ||
			(my >= 312.0 && my <= 346.0) ||
			(my >= 360.0 && my <= 418.0) ||
			(my >= 452.0 && my <= 488.0) ||
			(my >= 502.0 && my <= 556.0))
		{
			return VEIL_CURSOR_HAND;
		}
	}
	else if (tab == TAB_DOCK)
	{
		if ((my >= 94.0 && my <= 150.0) ||
			(my >= 188.0 && my <= 220.0) ||
			(my >= 256.0 && my <= 288.0) ||
			(my >= 326.0 && my <= 364.0) ||
			(my >= 408.0 && my <= 446.0))
		{
			return VEIL_CURSOR_HAND;
		}
	}
	else if (tab == TAB_WALLPAPER)
	{
		return veilSettingsWallpaperCursorAt(state, cx, cw, mx, my);
	}
	else if (tab == TAB_SHORTCUTS)
	{
		if (!veilSettingsKeyboardInShortcutsView())
		{
			VeilCursorKind kbdCur = veilSettingsKeyboardCursorAt(state, cx, cw, ch, mx, my);
			if (kbdCur == VEIL_CURSOR_TEXT)
			{
				return VEIL_CURSOR_TEXT;
			}
			if (kbdCur == VEIL_CURSOR_HAND)
			{
				return VEIL_CURSOR_HAND;
			}
			return VEIL_CURSOR_DEFAULT;
		}

		VeilShortcutUiState *sc = veilSettingsShortcutsState();
		VeilRect p = veilSettingsShortcutsPopupRect(cx, cw, ch);

		if (form != NULL && form->open)
		{
			double cardY = p.y + 98.0;
			double fx = p.x + 14.0;
			double fw = p.w - 28.0;
			int lblCur = veilInputCursorKindAt(&form->labelInput, (VeilRect){ fx, cardY + 58.0, fw, 34.0 }, mx, my);
			if (lblCur != 0)
			{
				return lblCur == 1 ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
			}
			int cmdCur = veilInputCursorKindAt(&form->cmdInput, (VeilRect){ fx, cardY + 120.0, fw, 34.0 }, mx, my);
			if (cmdCur != 0)
			{
				return cmdCur == 1 ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
			}
			if (mx >= fx && mx <= fx + fw && my >= cardY + 182.0 && my <= cardY + 214.0)
			{
				return VEIL_CURSOR_HAND;
			}
			double btnY = form->errorMessage[0] != '\0' ? (cardY + 246.0) : (cardY + 224.0);
			bool canSave = (form->cmdInput.length > 0 && form->binding[0] != '\0');
			if (my >= btnY && my <= btnY + 30.0 && ((canSave && mx >= fx && mx <= fx + 136.0) || (mx >= fx + 146.0 && mx <= fx + 232.0)))
			{
				return VEIL_CURSOR_HAND;
			}
			return VEIL_CURSOR_DEFAULT;
		}

		VeilInput *searchIn = veilSettingsShortcutsSearchInput();
		if (searchIn != NULL)
		{
			int sCur = veilInputCursorKindAt(searchIn, (VeilRect){ p.x + 14.0, p.y + 56.0, p.w - 28.0, 32.0 }, mx, my);
			if (sCur != 0)
			{
				return sCur == 1 ? VEIL_CURSOR_HAND : VEIL_CURSOR_TEXT;
			}
		}

		if (sc->hoveredTopBtn >= 0 || sc->hoveredModalBtn >= 0 || sc->hoveredRow != -1)
		{
			return VEIL_CURSOR_HAND;
		}
	}
	else if (tab == TAB_WINDOWS)
	{
		if ((my >= 114.0 && my <= 150.0) || (my >= 168.0 && my <= 220.0) || (my >= 262.0 && my <= 298.0) || (my >= 316.0 && my <= 370.0))
		{
			return VEIL_CURSOR_HAND;
		}
	}

	return VEIL_CURSOR_DEFAULT;
}
