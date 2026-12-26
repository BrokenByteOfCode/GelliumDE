#include "ui/veilUiControls.h"
#include "ui/veilUiInputInternal.h"

#include <math.h>
#include <string.h>

static int buildMaskedText(const VeilInput *in, int byteLen, char *outBuf, int cap)
{
	int outLen = 0;
	for (int i = 0; i < byteLen && outLen < cap - 1; i++)
	{
		if (!veilInputIsUtf8Cont((unsigned char)in->text[i]))
		{
			outBuf[outLen++] = in->maskChar;
		}
	}
	outBuf[outLen] = '\0';
	return outLen;
}

double veilInputMeasurePrefix(const VeilInput *in, int byteLen)
{
	if (byteLen <= 0 || in->length <= 0)
	{
		return 0.0;
	}

	int clamped = veilInputClampInt(byteLen, 0, in->length);
	if (in->font == NULL)
	{
		int chars = 0;
		for (int i = 0; i < clamped; i++)
		{
			if (!veilInputIsUtf8Cont((unsigned char)in->text[i]))
			{
				chars++;
			}
		}
		return (double)chars * (in->fontSize * 0.56);
	}

	char buf[VEIL_INPUT_MAX];
	if (in->maskChar != '\0')
	{
		buildMaskedText(in, clamped, buf, (int)sizeof(buf));
	}
	else
	{
		memcpy(buf, in->text, (size_t)clamped);
		buf[clamped] = '\0';
	}
	const char *fam = in->fontFamily != NULL ? in->fontFamily : (in->monospace ? "monospace" : "sans-serif");
	return veilFontMeasureText(in->font, fam, in->fontSize, false, buf);
}

VeilInputLayout veilInputComputeLayout(const VeilInput *in, VeilRect rect)
{
	VeilInputLayout lay;
	memset(&lay, 0, sizeof(lay));

	lay.fontSize = in->fontSize > 4.0 ? in->fontSize : (in->style == VEIL_INPUT_STYLE_HERO ? 15.0 : 12.5);
	double leftPad = 12.0;
	if (in->hasLeadingIcon)
	{
		leftPad = in->style == VEIL_INPUT_STYLE_HERO ? 44.0 : 34.0;
	}
	lay.textX = rect.x + leftPad;

	double rightEdge = rect.x + rect.w - 10.0;
	if (in->badgeText[0] != '\0')
	{
		double bw = 42.0;
		if (in->font != NULL)
		{
			const char *fam = in->fontFamily != NULL ? in->fontFamily : "sans-serif";
			bw = veilFontMeasureText(in->font, fam, 10.5, true, in->badgeText) + 16.0;
		}
		else
		{
			bw = (double)strlen(in->badgeText) * 7.0 + 16.0;
		}
		if (bw < 34.0)
		{
			bw = 34.0;
		}
		if (bw > rect.w * 0.28)
		{
			bw = rect.w * 0.28;
		}
		lay.badgeW = bw;
		lay.badgeX = rightEdge - bw;
		rightEdge = lay.badgeX - 6.0;
	}

	if (in->showClearButton && in->length > 0)
	{
		lay.hasClear = true;
		lay.clearSize = in->style == VEIL_INPUT_STYLE_HERO ? 24.0 : 20.0;
		lay.clearX = rightEdge - lay.clearSize;
		lay.clearY = rect.y + (rect.h - lay.clearSize) * 0.5;
		rightEdge = lay.clearX - 6.0;
	}

	lay.textW = rightEdge - lay.textX;
	if (lay.textW < 16.0)
	{
		lay.textW = 16.0;
	}

	return lay;
}

void veilInputSyncScroll(VeilInput *in, double textW)
{
	if (textW <= 4.0)
	{
		in->scrollX = 0.0;
		return;
	}

	double totalW = veilInputMeasurePrefix(in, in->length);
	if (totalW <= textW - 4.0)
	{
		in->scrollX = 0.0;
		return;
	}

	double cursorX = veilInputMeasurePrefix(in, in->cursor);
	double margin = 12.0;
	if (cursorX - in->scrollX > textW - margin)
	{
		in->scrollX = cursorX - (textW - margin);
	}
	if (cursorX - in->scrollX < 2.0)
	{
		in->scrollX = cursorX - 2.0;
	}
	if (in->scrollX < 0.0)
	{
		in->scrollX = 0.0;
	}

	double maxScroll = totalW - textW + 10.0;
	if (maxScroll < 0.0)
	{
		maxScroll = 0.0;
	}
	if (in->scrollX > maxScroll)
	{
		in->scrollX = maxScroll;
	}
}

static int offsetFromLocalX(const VeilInput *in, VeilRect rect, double mx)
{
	VeilInputLayout lay = veilInputComputeLayout(in, rect);
	double targetX = (mx - lay.textX) + in->scrollX;
	if (targetX <= 0.0 || in->length == 0)
	{
		return 0;
	}

	int bestPos = 0;
	double bestDist = targetX;
	int pos = 0;
	while (pos < in->length)
	{
		int next = veilInputNextCharOffset(in->text, in->length, pos);
		double w = veilInputMeasurePrefix(in, next);
		double d = fabs(targetX - w);
		if (d < bestDist)
		{
			bestDist = d;
			bestPos = next;
		}
		if (w > targetX + 16.0)
		{
			break;
		}
		pos = next;
	}

	return bestPos;
}

static bool isWithinOneCodepoint(const VeilInput *in, int a, int b)
{
	if (a == b)
	{
		return true;
	}
	if (veilInputNextCharOffset(in->text, in->length, a) == b)
	{
		return true;
	}
	if (veilInputPrevCharOffset(in->text, a) == b)
	{
		return true;
	}
	return false;
}

bool veilInputHitTestClear(const VeilInput *in, VeilRect rect, double mx, double my)
{
	if (in == NULL || !in->showClearButton || in->length == 0)
	{
		return false;
	}

	VeilInputLayout lay = veilInputComputeLayout(in, rect);
	if (!lay.hasClear)
	{
		return false;
	}

	VeilRect clearRect = { lay.clearX - 2.0, lay.clearY - 2.0, lay.clearSize + 4.0, lay.clearSize + 4.0 };
	return veilUiRectContains(clearRect, mx, my);
}

bool veilInputMouseDown(
	VeilInput *in,
	VeilRect rect,
	double mx,
	double my,
	bool shiftHeld,
	double nowSec,
	bool reducedMotion,
	bool *clearedOut
)
{
	if (clearedOut != NULL)
	{
		*clearedOut = false;
	}
	if (in == NULL || !veilUiRectContains(rect, mx, my))
	{
		return false;
	}

	veilInputSetBounds(in, rect);
	veilInputSetFocus(in, true, nowSec, reducedMotion);

	if (veilInputHitTestClear(in, rect, mx, my))
	{
		veilInputClear(in, nowSec);
		in->clearHovered = false;
		if (clearedOut != NULL)
		{
			*clearedOut = true;
		}
		return true;
	}

	int pos = offsetFromLocalX(in, rect, mx);
	if (nowSec - in->lastClickSec <= 0.35 && isWithinOneCodepoint(in, pos, in->lastClickPos))
	{
		in->clickCount = (in->clickCount % 3) + 1;
	}
	else
	{
		in->clickCount = 1;
	}
	in->lastClickSec = nowSec;
	in->lastClickPos = pos;

	if (in->clickCount == 2)
	{
		int s = 0;
		int e = 0;
		veilInputWordBoundsAt(in->text, in->length, pos, &s, &e);
		in->selAnchor = s;
		in->cursor = e;
		veilInputResetCaretTimer(in, nowSec);
		return true;
	}

	if (in->clickCount == 3)
	{
		veilInputSelectAll(in, nowSec);
		return true;
	}

	veilInputMoveCursor(in, pos, shiftHeld, nowSec);
	in->dragging = true;
	return true;
}

bool veilInputMouseMove(VeilInput *in, VeilRect rect, double mx, double my)
{
	if (in == NULL)
	{
		return false;
	}

	bool changed = false;
	bool nextHover = veilUiRectContains(rect, mx, my);
	if (nextHover != in->hovered)
	{
		in->hovered = nextHover;
		changed = true;
	}

	bool nextClearHover = veilInputHitTestClear(in, rect, mx, my);
	if (nextClearHover != in->clearHovered)
	{
		in->clearHovered = nextClearHover;
		changed = true;
	}

	if (in->dragging)
	{
		VeilInputLayout lay = veilInputComputeLayout(in, rect);
		in->lastWidth = lay.textW;
		int pos = offsetFromLocalX(in, rect, mx);
		if (pos != in->cursor)
		{
			in->cursor = pos;
			veilInputSyncScroll(in, lay.textW);
			changed = true;
		}
	}

	return changed;
}

void veilInputMouseUp(VeilInput *in)
{
	if (in != NULL)
	{
		in->dragging = false;
	}
}

int veilInputCursorKindAt(const VeilInput *in, VeilRect rect, double mx, double my)
{
	if (in == NULL || !veilUiRectContains(rect, mx, my))
	{
		return 0;
	}

	if (veilInputHitTestClear(in, rect, mx, my))
	{
		return 1;
	}

	return 2;
}

bool veilInputUpdate(VeilInput *in, double dt, bool reducedMotion, double nowSec)
{
	if (in == NULL)
	{
		return false;
	}

	in->focusSpring.target = in->focused ? 1.0 : 0.0;
	bool moving = veilSpringStep(&in->focusSpring, dt, reducedMotion);

	double targetCaretX = veilInputMeasurePrefix(in, in->cursor);
	in->caretXSpring.target = targetCaretX;
	if ((in->animFlags & VEIL_INPUT_ANIM_CARET) != 0 && !reducedMotion)
	{
		if (!in->caretSpringReady)
		{
			in->caretXSpring.value = targetCaretX;
			in->caretXSpring.velocity = 0.0;
			in->caretSpringReady = true;
		}
		else
		{
			moving |= veilSpringStep(&in->caretXSpring, dt, false);
		}
	}
	else
	{
		in->caretXSpring.value = targetCaretX;
		in->caretXSpring.velocity = 0.0;
		in->caretSpringReady = true;
	}

	in->scrollSpring.target = in->scrollX;
	if ((in->animFlags & VEIL_INPUT_ANIM_SCROLL) != 0 && !reducedMotion)
	{
		moving |= veilSpringStep(&in->scrollSpring, dt, false);
	}
	else
	{
		in->scrollSpring.value = in->scrollX;
		in->scrollSpring.velocity = 0.0;
	}

	if ((in->animFlags & VEIL_INPUT_ANIM_ERROR_SHAKE) != 0 && !reducedMotion)
	{
		in->shakeSpring.target = 0.0;
		moving |= veilSpringStep(&in->shakeSpring, dt, false);
		if (in->errorFlash > 0.0)
		{
			in->errorFlash = fmax(0.0, in->errorFlash - dt * 2.4);
			moving = true;
		}
	}
	else
	{
		in->shakeSpring.value = 0.0;
		in->shakeSpring.velocity = 0.0;
		in->shakeSpring.target = 0.0;
		in->errorFlash = 0.0;
	}

	if ((in->animFlags & VEIL_INPUT_ANIM_PULSE) != 0 && !reducedMotion)
	{
		if (in->editPulse > 0.0)
		{
			in->editPulse = fmax(0.0, in->editPulse - dt * 5.5);
			moving = true;
		}
	}
	else
	{
		in->editPulse = 0.0;
	}

	bool nextCaret = true;
	bool caretAnimating = false;
	if (in->focused && !reducedMotion && (in->animFlags & VEIL_INPUT_ANIM_CARET) != 0)
	{
		double elapsed = nowSec - in->lastEditSec;
		if (elapsed <= 0.45)
		{
			in->caretAlpha = 1.0;
		}
		else
		{
			in->caretAlpha = 0.18 + 0.82 * (0.5 + 0.5 * cos((elapsed - 0.45) * 6.0));
		}
		nextCaret = true;
		caretAnimating = (elapsed > 0.40);
	}
	else
	{
		if (in->focused && !reducedMotion)
		{
			double elapsed = nowSec - in->lastEditSec;
			if (elapsed > 0.45)
			{
				int phase = (int)((elapsed - 0.45) / 0.53);
				nextCaret = (phase % 2) == 0;
			}
		}
		in->caretAlpha = (in->focused && nextCaret) ? 1.0 : 0.0;
	}

	bool caretFlipped = (in->focused && nextCaret != in->caretVisible);
	in->caretVisible = nextCaret;
	return moving || caretFlipped || caretAnimating || in->editPulse > 0.001 || in->errorFlash > 0.001;
}

void veilInputRender(VeilCanvas *c, const VeilTokens *t, const VeilInput *in, VeilRect rect)
{
	if (c == NULL || t == NULL || in == NULL || rect.w <= 0.0 || rect.h <= 0.0)
	{
		return;
	}

	if ((in->animFlags & VEIL_INPUT_ANIM_ERROR_SHAKE) != 0)
	{
		rect.x += in->shakeSpring.value;
	}

	const char *fam = in->fontFamily != NULL ? in->fontFamily : (in->monospace ? t->monoFamily : t->fontFamily);
	VeilInputLayout lay = veilInputComputeLayout(in, rect);
	double activeScrollX = ((in->animFlags & VEIL_INPUT_ANIM_SCROLL) != 0) ? in->scrollSpring.value : in->scrollX;
	double pulse = ((in->animFlags & VEIL_INPUT_ANIM_PULSE) != 0) ? in->editPulse : 0.0;
	double errFlash = ((in->animFlags & VEIL_INPUT_ANIM_ERROR_SHAKE) != 0) ? in->errorFlash : 0.0;

	double focus = in->focusSpring.value;
	if (focus < 0.0)
	{
		focus = 0.0;
	}
	if (focus > 1.0)
	{
		focus = 1.0;
	}

	VeilColor accentCol = veilColorLerp(t->accent, t->danger, errFlash);
	double radius = in->style == VEIL_INPUT_STYLE_HERO ? t->radiusMedium : t->radiusSmall;
	if (focus > 0.02 || errFlash > 0.02 || pulse > 0.02)
	{
		double haloAlpha = (in->style == VEIL_INPUT_STYLE_HERO ? 0.22 : 0.18) * focus + pulse * 0.14 + errFlash * 0.16;
		veilCanvasStrokeRect(
			c,
			rect.x - 2.0,
			rect.y - 2.0,
			rect.w + 4.0,
			rect.h + 4.0,
			radius + 2.0,
			2.5,
			veilColorAlpha(accentCol, haloAlpha)
		);
	}

	VeilColor baseBg = in->insetSurface ? t->panelSurface : t->cardSurface;
	VeilColor hoverBg = in->insetSurface ? t->cardSurface : t->controlSurface;
	double bgLift = 0.28 * focus + (in->hovered ? 0.18 : 0.0);
	if (bgLift > 0.45)
	{
		bgLift = 0.45;
	}
	VeilColor fill = veilColorLerp(baseBg, hoverBg, bgLift);
	double borderBlend = 0.88 * focus;
	if (errFlash > borderBlend)
	{
		borderBlend = errFlash;
	}
	VeilColor border = veilColorLerp(t->border, accentCol, borderBlend);
	double borderW = 1.0 + 0.7 * focus;

	veilCanvasFillStrokeRect(c, rect.x, rect.y, rect.w, rect.h, radius, fill, borderW, border);

	if (in->style == VEIL_INPUT_STYLE_HERO && rect.w > radius * 2.5)
	{
		veilCanvasLine(c, rect.x + radius, rect.y + 1.0, rect.x + rect.w - radius, rect.y + 1.0, 1.0, veilColorAlpha(t->hairline, 0.55));
	}

	double midY = rect.y + rect.h * 0.5;
	if (in->hasLeadingIcon)
	{
		double iconX = rect.x + (in->style == VEIL_INPUT_STYLE_HERO ? 22.0 : 17.0);
		double iconSz = in->style == VEIL_INPUT_STYLE_HERO ? 16.0 : 13.5;
		VeilColor iconCol = veilColorLerp(t->textSecondary, accentCol, 0.25 + 0.75 * focus);
		veilDrawIcon(c, in->leadingIcon, iconX, midY, iconSz, iconCol);
	}

	double baseY = midY + lay.fontSize * 0.35;
	veilCanvasPushClip(c, lay.textX - 2.0, rect.y + 2.0, lay.textW + 4.0, rect.h - 4.0);

	if (in->length > 0)
	{
		if (in->focused && veilInputHasSelection(in))
		{
			int selStart = 0;
			int selEnd = 0;
			veilInputSelectionRange(in, &selStart, &selEnd);
			double sx0 = lay.textX + veilInputMeasurePrefix(in, selStart) - activeScrollX;
			double sx1 = lay.textX + veilInputMeasurePrefix(in, selEnd) - activeScrollX;
			double selH = lay.fontSize + 7.0;
			double selY = midY - selH * 0.5;
			if (sx1 > sx0 + 1.0)
			{
				veilCanvasFillRect(c, sx0, selY, sx1 - sx0, selH, 4.0, veilColorAlpha(t->accent, 0.30));
			}
		}

		if (in->maskChar != '\0')
		{
			char masked[VEIL_INPUT_MAX];
			buildMaskedText(in, in->length, masked, (int)sizeof(masked));
			veilDrawTextPlain(c, fam, lay.fontSize, false, t->textPrimary, lay.textX - activeScrollX, baseY, masked);
			volatile char *vp = masked;
			for (size_t i = 0; i < sizeof(masked); i++)
			{
				vp[i] = 0;
			}
		}
		else
		{
			veilDrawTextPlain(c, fam, lay.fontSize, false, t->textPrimary, lay.textX - activeScrollX, baseY, in->text);
		}
	}
	else if (in->placeholder[0] != '\0')
	{
		VeilColor phCol = veilColorAlpha(t->textSecondary, in->focused ? 0.72 : 0.88);
		veilDrawTextEllipsized(c, fam, lay.fontSize, false, phCol, lay.textX, baseY, lay.textW, in->placeholder);
	}

	if (in->focused && in->caretVisible && in->caretAlpha > 0.01)
	{
		double caretLocalX = ((in->animFlags & VEIL_INPUT_ANIM_CARET) != 0 && in->caretSpringReady)
			? in->caretXSpring.value
			: veilInputMeasurePrefix(in, in->cursor);
		if ((in->animFlags & VEIL_INPUT_ANIM_CARET) != 0)
		{
			double stretch = veilClamp(fabs(in->caretXSpring.velocity) * 0.0022, 0.0, 2.4);
			double caretW = 2.0 + stretch;
			double caretH = lay.fontSize + 6.0 - stretch * 0.7;
			double caretX = lay.textX + caretLocalX - activeScrollX - stretch * 0.35;
			double caretY = midY - caretH * 0.5;
			double glowAlpha = (0.14 + 0.18 * pulse) * in->caretAlpha;
			veilCanvasFillRect(c, caretX - 2.5, caretY - 1.0, caretW + 5.0, caretH + 2.0, 3.0, veilColorAlpha(accentCol, glowAlpha));
			veilCanvasFillRect(c, caretX, caretY, caretW, caretH, 1.0, veilColorAlpha(accentCol, in->caretAlpha));
		}
		else
		{
			double caretX = lay.textX + caretLocalX - activeScrollX;
			double caretH = lay.fontSize + 6.0;
			double caretY = midY - caretH * 0.5;
			veilCanvasFillRect(c, caretX, caretY, 2.0, caretH, 1.0, t->accent);
		}
	}

	veilCanvasPopClip(c);

	if (lay.hasClear)
	{
		VeilRect clearRect = { lay.clearX, lay.clearY, lay.clearSize, lay.clearSize };
		veilUiDrawIconButton(c, t, clearRect, VEIL_ICON_CLOSE, lay.clearSize * 0.42, in->clearHovered, false, true);
	}

	if (in->badgeText[0] != '\0')
	{
		double bh = in->style == VEIL_INPUT_STYLE_HERO ? 22.0 : 20.0;
		double by = rect.y + (rect.h - bh) * 0.5;
		veilUiDrawBadge(
			c,
			t,
			lay.badgeX,
			by,
			lay.badgeW,
			bh,
			6.0,
			t->controlSurface,
			t->border,
			t->textSecondary,
			t->monoFamily,
			10.5,
			true,
			in->badgeText
		);
	}
}
