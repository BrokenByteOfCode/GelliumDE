#include "ui/veilUiInputInternal.h"

#include <stdio.h>
#include <string.h>

static bool isWordSep(unsigned char b)
{
	return b <= 32 ||
		b == '/' || b == '\\' || b == '.' || b == ',' ||
		b == '-' || b == '_' || b == ':' || b == ';' ||
		b == '|' || b == '=' || b == '(' || b == ')';
}

static int utf8LeadExpectedLen(unsigned char lead)
{
	if (lead < 0x80u)
	{
		return 1;
	}
	if ((lead & 0xE0u) == 0xC0u)
	{
		return 2;
	}
	if ((lead & 0xF0u) == 0xE0u)
	{
		return 3;
	}
	if ((lead & 0xF8u) == 0xF0u)
	{
		return 4;
	}
	return 1;
}

bool veilInputIsUtf8Cont(unsigned char b)
{
	return (b & 0xC0u) == 0x80u;
}

int veilInputTrimUtf8End(char *buf, int len)
{
	if (buf == NULL || len <= 0)
	{
		if (buf != NULL)
		{
			buf[0] = '\0';
		}
		return 0;
	}

	int start = len - 1;
	int contCount = 0;
	while (start > 0 && veilInputIsUtf8Cont((unsigned char)buf[start]) && contCount < 3)
	{
		start--;
		contCount++;
	}

	if (veilInputIsUtf8Cont((unsigned char)buf[start]))
	{
		buf[start] = '\0';
		return start;
	}

	int expected = utf8LeadExpectedLen((unsigned char)buf[start]);
	int actual = len - start;
	if (actual < expected)
	{
		buf[start] = '\0';
		return start;
	}

	buf[len] = '\0';
	return len;
}

int veilInputClampInt(int v, int lo, int hi)
{
	if (v < lo)
	{
		return lo;
	}
	if (v > hi)
	{
		return hi;
	}
	return v;
}

int veilInputPrevCharOffset(const char *text, int pos)
{
	if (text == NULL || pos <= 0)
	{
		return 0;
	}

	int p = pos - 1;
	while (p > 0 && veilInputIsUtf8Cont((unsigned char)text[p]))
	{
		p--;
	}
	return p;
}

int veilInputNextCharOffset(const char *text, int len, int pos)
{
	if (text == NULL || pos >= len)
	{
		return len > 0 ? len : 0;
	}
	if (pos < 0)
	{
		pos = 0;
	}

	int p = pos + 1;
	while (p < len && veilInputIsUtf8Cont((unsigned char)text[p]))
	{
		p++;
	}
	return p;
}

int veilInputPrevWordOffset(const char *text, int pos)
{
	if (text == NULL)
	{
		return 0;
	}

	int p = pos;
	while (p > 0)
	{
		int prev = veilInputPrevCharOffset(text, p);
		if (!isWordSep((unsigned char)text[prev]))
		{
			break;
		}
		p = prev;
	}
	while (p > 0)
	{
		int prev = veilInputPrevCharOffset(text, p);
		if (isWordSep((unsigned char)text[prev]))
		{
			break;
		}
		p = prev;
	}
	return p;
}

int veilInputNextWordOffset(const char *text, int len, int pos)
{
	if (text == NULL)
	{
		return 0;
	}

	int p = pos;
	while (p < len && isWordSep((unsigned char)text[p]))
	{
		p = veilInputNextCharOffset(text, len, p);
	}
	while (p < len && !isWordSep((unsigned char)text[p]))
	{
		p = veilInputNextCharOffset(text, len, p);
	}
	return p;
}

void veilInputWordBoundsAt(const char *text, int len, int pos, int *startOut, int *endOut)
{
	if (text == NULL || len <= 0)
	{
		if (startOut != NULL)
		{
			*startOut = 0;
		}
		if (endOut != NULL)
		{
			*endOut = 0;
		}
		return;
	}

	int p = veilInputClampInt(pos, 0, len);
	if (p == len)
	{
		p = veilInputPrevCharOffset(text, p);
	}

	bool sep = isWordSep((unsigned char)text[p]);
	int s = p;
	while (s > 0)
	{
		int prev = veilInputPrevCharOffset(text, s);
		if (isWordSep((unsigned char)text[prev]) != sep)
		{
			break;
		}
		s = prev;
	}

	int e = veilInputNextCharOffset(text, len, p);
	while (e < len)
	{
		if (isWordSep((unsigned char)text[e]) != sep)
		{
			break;
		}
		e = veilInputNextCharOffset(text, len, e);
	}

	if (startOut != NULL)
	{
		*startOut = s;
	}
	if (endOut != NULL)
	{
		*endOut = e;
	}
}

void veilInputResetCaretTimer(VeilInput *in, double nowSec)
{
	in->lastEditSec = nowSec;
	in->caretVisible = true;
	in->caretAlpha = 1.0;
}

void veilInputNotifyEdit(VeilInput *in, double nowSec)
{
	veilInputResetCaretTimer(in, nowSec);
	veilInputTriggerPulse(in, 1.0);
}

bool veilInputDeleteSelectionInternal(VeilInput *in)
{
	if (!veilInputHasSelection(in))
	{
		return false;
	}

	int start = 0;
	int end = 0;
	veilInputSelectionRange(in, &start, &end);
	int tail = in->length - end;
	memmove(in->text + start, in->text + end, (size_t)(tail + 1));
	in->length -= (end - start);
	in->cursor = start;
	in->selAnchor = start;
	return true;
}

bool veilInputHasSelection(const VeilInput *in)
{
	return in != NULL && in->selAnchor != in->cursor;
}

void veilInputSelectionRange(const VeilInput *in, int *startOut, int *endOut)
{
	if (in == NULL)
	{
		if (startOut != NULL)
		{
			*startOut = 0;
		}
		if (endOut != NULL)
		{
			*endOut = 0;
		}
		return;
	}

	int a = veilInputClampInt(in->selAnchor, 0, in->length);
	int b = veilInputClampInt(in->cursor, 0, in->length);
	if (a > b)
	{
		int tmp = a;
		a = b;
		b = tmp;
	}
	if (startOut != NULL)
	{
		*startOut = a;
	}
	if (endOut != NULL)
	{
		*endOut = b;
	}
}

void veilInputClear(VeilInput *in, double nowSec)
{
	if (in == NULL)
	{
		return;
	}

	in->text[0] = '\0';
	in->length = 0;
	in->cursor = 0;
	in->selAnchor = 0;
	in->scrollX = 0.0;
	veilInputNotifyEdit(in, nowSec);
}

void veilInputSelectAll(VeilInput *in, double nowSec)
{
	if (in == NULL)
	{
		return;
	}

	in->selAnchor = 0;
	in->cursor = in->length;
	veilInputResetCaretTimer(in, nowSec);
}

int veilInputCopySelection(const VeilInput *in, char *outBuf, int cap)
{
	if (in == NULL || outBuf == NULL || cap <= 1 || !veilInputHasSelection(in))
	{
		if (outBuf != NULL && cap > 0)
		{
			outBuf[0] = '\0';
		}
		return 0;
	}

	int start = 0;
	int end = 0;
	veilInputSelectionRange(in, &start, &end);
	int copyLen = end - start;
	if (copyLen > cap - 1)
	{
		copyLen = cap - 1;
	}
	memcpy(outBuf, in->text + start, (size_t)copyLen);
	copyLen = veilInputTrimUtf8End(outBuf, copyLen);
	return copyLen;
}

bool veilInputCutSelection(VeilInput *in, char *outBuf, int cap, double nowSec)
{
	if (!veilInputHasSelection(in))
	{
		if (outBuf != NULL && cap > 0)
		{
			outBuf[0] = '\0';
		}
		return false;
	}

	veilInputCopySelection(in, outBuf, cap);
	veilInputDeleteSelectionInternal(in);
	if (in->lastWidth > 20.0)
	{
		veilInputSyncScroll(in, in->lastWidth);
	}
	veilInputNotifyEdit(in, nowSec);
	return true;
}

bool veilInputInsertText(VeilInput *in, const char *utf8, int byteLen, double nowSec)
{
	if (in == NULL || utf8 == NULL || byteLen <= 0)
	{
		return false;
	}

	char clean[VEIL_INPUT_MAX];
	int cleanLen = 0;
	for (int i = 0; i < byteLen && cleanLen < VEIL_INPUT_MAX - 1; i++)
	{
		unsigned char ch = (unsigned char)utf8[i];
		if (ch == '\0')
		{
			break;
		}
		if (ch < 32 || ch == 127)
		{
			continue;
		}
		clean[cleanLen++] = (char)ch;
	}
	cleanLen = veilInputTrimUtf8End(clean, cleanLen);

	if (cleanLen == 0)
	{
		return false;
	}

	bool deleted = veilInputDeleteSelectionInternal(in);
	int cap = veilInputClampInt(in->maxLength, 1, VEIL_INPUT_MAX - 1);
	int room = cap - in->length;
	if (room <= 0)
	{
		veilInputResetCaretTimer(in, nowSec);
		return deleted;
	}

	if (cleanLen > room)
	{
		cleanLen = veilInputTrimUtf8End(clean, room);
	}

	if (cleanLen <= 0)
	{
		return deleted;
	}

	int tail = in->length - in->cursor;
	memmove(in->text + in->cursor + cleanLen, in->text + in->cursor, (size_t)(tail + 1));
	memcpy(in->text + in->cursor, clean, (size_t)cleanLen);
	in->length += cleanLen;
	in->cursor += cleanLen;
	in->selAnchor = in->cursor;

	if (in->lastWidth > 20.0)
	{
		veilInputSyncScroll(in, in->lastWidth);
	}
	veilInputNotifyEdit(in, nowSec);
	return true;
}

bool veilInputBackspace(VeilInput *in, bool byWord, double nowSec)
{
	if (in == NULL)
	{
		return false;
	}

	if (veilInputDeleteSelectionInternal(in))
	{
		if (in->lastWidth > 20.0)
		{
			veilInputSyncScroll(in, in->lastWidth);
		}
		veilInputNotifyEdit(in, nowSec);
		return true;
	}

	if (in->cursor <= 0)
	{
		return false;
	}

	int target = byWord ? veilInputPrevWordOffset(in->text, in->cursor) : veilInputPrevCharOffset(in->text, in->cursor);
	int removed = in->cursor - target;
	int tail = in->length - in->cursor;
	memmove(in->text + target, in->text + in->cursor, (size_t)(tail + 1));
	in->length -= removed;
	in->cursor = target;
	in->selAnchor = target;

	if (in->lastWidth > 20.0)
	{
		veilInputSyncScroll(in, in->lastWidth);
	}
	veilInputNotifyEdit(in, nowSec);
	return true;
}

bool veilInputDelete(VeilInput *in, bool byWord, double nowSec)
{
	if (in == NULL)
	{
		return false;
	}

	if (veilInputDeleteSelectionInternal(in))
	{
		if (in->lastWidth > 20.0)
		{
			veilInputSyncScroll(in, in->lastWidth);
		}
		veilInputNotifyEdit(in, nowSec);
		return true;
	}

	if (in->cursor >= in->length)
	{
		return false;
	}

	int target = byWord ? veilInputNextWordOffset(in->text, in->length, in->cursor) : veilInputNextCharOffset(in->text, in->length, in->cursor);
	int removed = target - in->cursor;
	int tail = in->length - target;
	memmove(in->text + in->cursor, in->text + target, (size_t)(tail + 1));
	in->length -= removed;
	in->selAnchor = in->cursor;

	if (in->lastWidth > 20.0)
	{
		veilInputSyncScroll(in, in->lastWidth);
	}
	veilInputNotifyEdit(in, nowSec);
	return true;
}

void veilInputMoveCursor(VeilInput *in, int targetPos, bool extendSelection, double nowSec)
{
	if (in == NULL)
	{
		return;
	}

	in->cursor = veilInputClampInt(targetPos, 0, in->length);
	if (!extendSelection)
	{
		in->selAnchor = in->cursor;
	}
	if (in->lastWidth > 20.0)
	{
		veilInputSyncScroll(in, in->lastWidth);
	}
	veilInputResetCaretTimer(in, nowSec);
}
