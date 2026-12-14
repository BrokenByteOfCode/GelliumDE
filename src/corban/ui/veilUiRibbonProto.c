#include "ui/veilUiRibbon.h"

#include <stdio.h>
#include <string.h>

static void sanitizeRibbonField(const char *src, char *dst, size_t dstSize)
{
	if (dstSize == 0)
	{
		return;
	}
	size_t j = 0;
	if (src != NULL)
	{
		for (size_t i = 0; src[i] != '\0' && j + 1 < dstSize; i++)
		{
			char ch = src[i];
			if (ch == '\t' || ch == '\r' || ch == '\n')
			{
				ch = ' ';
			}
			dst[j++] = ch;
		}
	}
	dst[j] = '\0';
}

int veilUiRibbonSerializeStrip(const VeilUiRibbon *ribbon, char *outBuf, size_t outSize)
{
	if (ribbon == NULL || outBuf == NULL || outSize == 0)
	{
		return 0;
	}
	int pos = snprintf(
		outBuf,
		outSize,
		"v1\t%d\t%d\t%d\t%d\n",
		ribbon->activeTab,
		ribbon->collapsed ? 1 : 0,
		ribbon->quickCount,
		ribbon->tabCount
	);
	if (pos < 0 || (size_t)pos >= outSize)
	{
		outBuf[outSize - 1] = '\0';
		return (int)(outSize - 1);
	}

	char clean[64];
	for (int i = 0; i < ribbon->quickCount && i < VEIL_RIBBON_MAX_QUICK; i++)
	{
		const VeilUiRibbonQuickItem *q = &ribbon->quick[i];
		sanitizeRibbonField(q->tooltip, clean, sizeof(clean));
		int n = snprintf(
			outBuf + pos,
			outSize - (size_t)pos,
			"Q\t%d\t%d\t%d\t%d\t%s\n",
			q->id,
			(int)q->icon,
			q->enabled ? 1 : 0,
			q->active ? 1 : 0,
			clean
		);
		if (n < 0 || (size_t)(pos + n) >= outSize)
		{
			break;
		}
		pos += n;
	}

	for (int i = 0; i < ribbon->tabCount && i < VEIL_RIBBON_MAX_TABS; i++)
	{
		sanitizeRibbonField(ribbon->tabs[i].label, clean, sizeof(clean));
		int n = snprintf(outBuf + pos, outSize - (size_t)pos, "T\t%s\n", clean);
		if (n < 0 || (size_t)(pos + n) >= outSize)
		{
			break;
		}
		pos += n;
	}

	return pos;
}

bool veilUiRibbonDeserializeStrip(VeilUiRibbon *outRibbon, const char *data, size_t len)
{
	if (outRibbon == NULL || data == NULL || len == 0)
	{
		return false;
	}
	char buf[2048];
	size_t copyLen = len < sizeof(buf) - 1 ? len : sizeof(buf) - 1;
	memcpy(buf, data, copyLen);
	buf[copyLen] = '\0';

	VeilUiRibbon parsed;
	veilUiRibbonInit(&parsed, NULL);

	char *savePtr = NULL;
	char *line = strtok_r(buf, "\n", &savePtr);
	if (line == NULL)
	{
		return false;
	}

	int activeTab = 0;
	int collapsed = 0;
	int expectedQuick = 0;
	int expectedTabs = 0;
	if (sscanf(line, "v1\t%d\t%d\t%d\t%d", &activeTab, &collapsed, &expectedQuick, &expectedTabs) != 4)
	{
		return false;
	}
	parsed.collapsed = (collapsed != 0);
	parsed.expandAnim.value = parsed.collapsed ? 0.0 : 1.0;
	parsed.expandAnim.target = parsed.expandAnim.value;

	while ((line = strtok_r(NULL, "\n", &savePtr)) != NULL)
	{
		if (line[0] == 'Q' && line[1] == '\t' && parsed.quickCount < VEIL_RIBBON_MAX_QUICK)
		{
			int id = 0;
			int icon = 0;
			int enabled = 0;
			int active = 0;
			char tip[64];
			tip[0] = '\0';
			int matched = sscanf(line + 2, "%d\t%d\t%d\t%d\t%63[^\n]", &id, &icon, &enabled, &active, tip);
			if (matched >= 4)
			{
				if (icon < 0 || icon > VEIL_ICON_MAXIMIZE)
				{
					icon = VEIL_ICON_INFO;
				}
				veilUiRibbonAddQuick(&parsed, id, (VeilIconKind)icon, tip, enabled != 0, active != 0);
			}
		}
		else if (line[0] == 'T' && line[1] == '\t' && parsed.tabCount < VEIL_RIBBON_MAX_TABS)
		{
			veilUiRibbonAddTab(&parsed, line + 2);
		}
	}

	if (parsed.tabCount <= 0)
	{
		parsed.activeTab = 0;
	}
	else if (activeTab < 0 || activeTab >= parsed.tabCount)
	{
		parsed.activeTab = 0;
	}
	else
	{
		parsed.activeTab = activeTab;
	}

	*outRibbon = parsed;
	return true;
}
