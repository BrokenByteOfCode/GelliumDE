#include "veilSettingsKeyboardInternal.h"
#include "state/veilState.h"
#include "veilSettingsTabs.h"

#include <X11/keysym.h>
#include <math.h>

#define KBD_ROW_H 38.0
#define KBD_CONTENT_TOP 54.0

static bool pointIn(VeilRect r, double mx, double my)
{
	return mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
}

bool veilSettingsKeyboardClick(VeilState *state, double cx, double cw, double ch, double mx, double my, bool shiftHeld)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (ui->modal != VEIL_KBD_MODAL_NONE)
	{
		return veilSettingsKeyboardModalClick(state, cx, cw, ch, mx, my, shiftHeld);
	}

	VeilConfig *cfg = &state->config;
	double s = ui->mainScroll.position;

	if (ui->menuRow >= 0)
	{
		VeilRect menu = veilSettingsKeyboardRowMenuRect(cfg, cx, cw, ui->menuRow, s);
		if (pointIn(menu, mx, my))
		{
			int idx = (int)((my - menu.y - 4.0) / 32.0);
			int row = ui->menuRow;
			ui->menuRow = -1;
			if (idx == 0 && row > 0 && veilConfigMoveKeyboardLayout(cfg, row, -1))
			{
				veilSettingsKeyboardSaveAndApply(state);
			}
			else if (idx == 1 && row < cfg->keyboardLayoutCount - 1 && veilConfigMoveKeyboardLayout(cfg, row, 1))
			{
				veilSettingsKeyboardSaveAndApply(state);
			}
			else if (idx == 2 && cfg->keyboardLayoutCount > 1 && veilConfigRemoveKeyboardLayout(cfg, row))
			{
				veilSettingsKeyboardSaveAndApply(state);
			}
			return true;
		}
		ui->menuRow = -1;
		return true;
	}

	if (my < KBD_CONTENT_TOP || my > ch - 16.0 || mx < cx || mx > cx + cw)
	{
		return false;
	}

	double cy = (my - KBD_CONTENT_TOP) + s;

	double srcTop = veilSettingsKeyboardInputSourcesTop();
	for (int i = 0; i < cfg->keyboardLayoutCount; i++)
	{
		double ry = srcTop + (double)i * KBD_ROW_H;
		if (cy >= ry && cy < ry + KBD_ROW_H)
		{
			if (mx >= cx + cw - 44.0)
			{
				ui->menuRow = i;
				ui->hoveredMenuIdx = -1;
				veilSpringInit(&ui->menuSpring, 0.0, 460.0, 32.0);
				ui->menuSpring.target = 1.0;
				return true;
			}
			ui->dragRow = i;
			ui->dragTargetRow = i;
			ui->dragStartY = cy;
			ui->dragCurY = cy;
			return true;
		}
	}

	double addTop = srcTop + (double)cfg->keyboardLayoutCount * KBD_ROW_H;
	if (cy >= addTop && cy < addTop + KBD_ROW_H && cfg->keyboardLayoutCount < VEIL_MAX_LAYOUTS)
	{
		veilSettingsKeyboardOpenModal(state, VEIL_KBD_MODAL_ADD_SOURCE);
		return true;
	}

	double swTop = veilSettingsKeyboardSwitchingCardTop(cfg);
	for (int i = 0; i < 2; i++)
	{
		double ry = swTop + (double)i * KBD_ROW_H;
		if (cy >= ry && cy < ry + KBD_ROW_H)
		{
			veilSettingsKeyboardSavePerWindow(state, i == 1);
			return true;
		}
	}

	double spTop = veilSettingsKeyboardSpecialCardTop(cfg);
	if (cy >= spTop && cy < spTop + KBD_ROW_H)
	{
		veilSettingsKeyboardOpenModal(state, VEIL_KBD_MODAL_ALT_CHAR);
		return true;
	}
	if (cy >= spTop + KBD_ROW_H && cy < spTop + KBD_ROW_H * 2.0)
	{
		veilSettingsKeyboardOpenModal(state, VEIL_KBD_MODAL_COMPOSE);
		return true;
	}

	double scTop = veilSettingsKeyboardShortcutsCardTop(cfg);
	if (cy >= scTop && cy < scTop + KBD_ROW_H)
	{
		ui->inShortcutsView = true;
		veilSettingsShortcutsOpenPopup(state);
		return true;
	}

	return false;
}

bool veilSettingsKeyboardMouseMove(const VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (ui->modal != VEIL_KBD_MODAL_NONE)
	{
		return veilSettingsKeyboardModalMouseMove(state, cx, cw, ch, mx, my);
	}

	const VeilConfig *cfg = &state->config;
	double s = ui->mainScroll.position;

	if (ui->dragRow >= 0)
	{
		double cy = (my - KBD_CONTENT_TOP) + s;
		ui->dragCurY = cy;
		int offset = (int)llround((ui->dragCurY - ui->dragStartY) / KBD_ROW_H);
		int target = ui->dragRow + offset;
		if (target < 0)
		{
			target = 0;
		}
		if (target >= cfg->keyboardLayoutCount)
		{
			target = cfg->keyboardLayoutCount - 1;
		}
		ui->dragTargetRow = target;
		return true;
	}

	if (ui->menuRow >= 0)
	{
		int prevMenu = ui->hoveredMenuIdx;
		ui->hoveredMenuIdx = -1;
		VeilRect menu = veilSettingsKeyboardRowMenuRect(cfg, cx, cw, ui->menuRow, s);
		if (pointIn(menu, mx, my))
		{
			int idx = (int)((my - menu.y - 4.0) / 32.0);
			if (idx >= 0 && idx < 3)
			{
				ui->hoveredMenuIdx = idx;
			}
		}
		return prevMenu != ui->hoveredMenuIdx;
	}

	int prevSrc = ui->hoveredSourceRow;
	int prevDots = ui->hoveredSourceDots;
	bool prevAdd = ui->hoveredAddRow;
	int prevSw = ui->hoveredSwitchOpt;
	int prevSp = ui->hoveredSpecialRow;
	bool prevSc = ui->hoveredShortcutsRow;

	ui->hoveredSourceRow = -1;
	ui->hoveredSourceDots = -1;
	ui->hoveredAddRow = false;
	ui->hoveredSwitchOpt = -1;
	ui->hoveredSpecialRow = -1;
	ui->hoveredShortcutsRow = false;

	if (my >= KBD_CONTENT_TOP && my <= ch - 16.0 && mx >= cx && mx <= cx + cw)
	{
		double cy = (my - KBD_CONTENT_TOP) + s;
		double srcTop = veilSettingsKeyboardInputSourcesTop();
		for (int i = 0; i < cfg->keyboardLayoutCount; i++)
		{
			double ry = srcTop + (double)i * KBD_ROW_H;
			if (cy >= ry && cy < ry + KBD_ROW_H)
			{
				ui->hoveredSourceRow = i;
				if (mx >= cx + cw - 44.0)
				{
					ui->hoveredSourceDots = i;
				}
			}
		}
		double addTop = srcTop + (double)cfg->keyboardLayoutCount * KBD_ROW_H;
		if (cy >= addTop && cy < addTop + KBD_ROW_H)
		{
			ui->hoveredAddRow = true;
		}
		double swTop = veilSettingsKeyboardSwitchingCardTop(cfg);
		for (int i = 0; i < 2; i++)
		{
			double ry = swTop + (double)i * KBD_ROW_H;
			if (cy >= ry && cy < ry + KBD_ROW_H)
			{
				ui->hoveredSwitchOpt = i;
			}
		}
		double spTop = veilSettingsKeyboardSpecialCardTop(cfg);
		for (int i = 0; i < 2; i++)
		{
			double ry = spTop + (double)i * KBD_ROW_H;
			if (cy >= ry && cy < ry + KBD_ROW_H)
			{
				ui->hoveredSpecialRow = i;
			}
		}
		double scTop = veilSettingsKeyboardShortcutsCardTop(cfg);
		if (cy >= scTop && cy < scTop + KBD_ROW_H)
		{
			ui->hoveredShortcutsRow = true;
		}
	}

	return prevSrc != ui->hoveredSourceRow ||
		prevDots != ui->hoveredSourceDots ||
		prevAdd != ui->hoveredAddRow ||
		prevSw != ui->hoveredSwitchOpt ||
		prevSp != ui->hoveredSpecialRow ||
		prevSc != ui->hoveredShortcutsRow;
}

void veilSettingsKeyboardMouseUp(VeilState *state)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (ui->modal != VEIL_KBD_MODAL_NONE)
	{
		veilSettingsKeyboardModalMouseUp();
		return;
	}
	if (ui->dragRow >= 0 && state != NULL)
	{
		int from = ui->dragRow;
		int to = ui->dragTargetRow;
		ui->dragRow = -1;
		ui->dragTargetRow = -1;
		if (from != to && to >= 0 && to < state->config.keyboardLayoutCount)
		{
			int step = (to > from) ? 1 : -1;
			for (int cur = from; cur != to; cur += step)
			{
				veilConfigMoveKeyboardLayout(&state->config, cur, step);
			}
			veilSettingsKeyboardSaveAndApply(state);
		}
		else
		{
			state->needsRedraw = true;
		}
	}
}

bool veilSettingsKeyboardScroll(const VeilState *state, double ch, int deltaSteps)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (ui->modal != VEIL_KBD_MODAL_NONE)
	{
		return veilSettingsKeyboardModalScroll(state, ch, deltaSteps);
	}
	double maxS = veilSettingsKeyboardMaxMainScroll(state, ch);
	veilScrollSetBounds(&ui->mainScroll, maxS);
	bool changed = veilScrollWheel(&ui->mainScroll, deltaSteps, 46.0, veilAnimNowSec());
	if (changed && state->config.reducedMotion)
	{
		veilScrollUpdate(&ui->mainScroll, 0.0, true);
	}
	return changed;
}

bool veilSettingsKeyboardKey(VeilState *state, const XKeyEvent *ev, KeySym sym)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (ui->modal != VEIL_KBD_MODAL_NONE)
	{
		return veilSettingsKeyboardModalKey(state, ev, sym);
	}
	if (ui->menuRow >= 0 && sym == XK_Escape)
	{
		ui->menuRow = -1;
		return true;
	}
	return false;
}

VeilCursorKind veilSettingsKeyboardCursorAt(const VeilState *state, double cx, double cw, double ch, double mx, double my)
{
	VeilKeyboardUiState *ui = veilSettingsKeyboardUi();
	if (ui->modal != VEIL_KBD_MODAL_NONE)
	{
		return veilSettingsKeyboardModalCursorAt(state, cx, cw, ch, mx, my);
	}
	if (ui->dragRow >= 0)
	{
		return VEIL_CURSOR_HAND;
	}
	if (ui->hoveredSourceRow >= 0 || ui->hoveredAddRow || ui->hoveredSwitchOpt >= 0 || ui->hoveredSpecialRow >= 0 || ui->hoveredShortcutsRow || ui->hoveredMenuIdx >= 0)
	{
		return VEIL_CURSOR_HAND;
	}
	return VEIL_CURSOR_DEFAULT;
}
