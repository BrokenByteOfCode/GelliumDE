#include "veilUreniumInternal.h"
#include "state/veilState.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void getLayoutPath(char *buf, size_t cap)
{
	const char *xdg = getenv("XDG_CONFIG_HOME");
	const char *home = getenv("HOME");
	char dir[VEIL_PATH_MAX - 32];
	if (xdg != NULL && xdg[0] != '\0')
	{
		snprintf(dir, sizeof(dir), "%s/gellium", xdg);
	}
	else if (home != NULL && home[0] != '\0')
	{
		snprintf(dir, sizeof(dir), "%s/.config/gellium", home);
	}
	else
	{
		snprintf(buf, cap, "/tmp/gellium-urenium.conf");
		return;
	}
	mkdir(dir, 0755);
	snprintf(buf, cap, "%s/urenium.conf", dir);
}

int ureniumGridRowsForPage(int page)
{
	return page == 0 ? URENIUM_PAGE0_ROWS : URENIUM_PAGE_ROWS;
}

int ureniumGridSlotsForPage(int page)
{
	return ureniumGridRowsForPage(page) * URENIUM_COLS;
}

VeilRect ureniumGridAreaForPage(int page, double w, double h)
{
	double padX = 16.0;
	double cw = w - padX * 2.0;
	double gridBottom = h - 72.0;
	if (page == 0)
	{
		double topY = 10.0 + 68.0 + 10.0 + 128.0 + 14.0;
		double availH = gridBottom - topY;
		double cellH = fmin(86.0, availH * 0.5);
		return (VeilRect){ padX, topY, cw, cellH * 2.0 };
	}
	double topY = 18.0;
	double availH = gridBottom - topY;
	double cellH = fmin(92.0, availH / 4.0);
	return (VeilRect){ padX, topY, cw, cellH * 4.0 };
}

int ureniumFindSlotAt(int page, double w, double h, double mx, double my)
{
	VeilRect area = ureniumGridAreaForPage(page, w, h);
	int rows = ureniumGridRowsForPage(page);
	if (area.w <= 0.0 || area.h <= 0.0)
	{
		return -1;
	}
	if (mx < area.x || mx >= area.x + area.w || my < area.y || my >= area.y + area.h)
	{
		return -1;
	}
	double cellW = area.w / (double)URENIUM_COLS;
	double cellH = area.h / (double)rows;
	int col = (int)((mx - area.x) / cellW);
	int row = (int)((my - area.y) / cellH);
	if (col < 0)
	{
		col = 0;
	}
	if (col >= URENIUM_COLS)
	{
		col = URENIUM_COLS - 1;
	}
	if (row < 0)
	{
		row = 0;
	}
	if (row >= rows)
	{
		row = rows - 1;
	}
	return row * URENIUM_COLS + col;
}

int ureniumLayoutResolveAppIndex(const VeilState *state, const char *appId)
{
	if (state == NULL || appId == NULL || appId[0] == '\0')
	{
		return -1;
	}
	for (int i = 0; i < state->appCount; i++)
	{
		if (strcmp(state->apps[i].id, appId) == 0)
		{
			return i;
		}
	}
	return -1;
}

static void seedLayout(const VeilState *state, UreniumLayout *lay)
{
	memset(lay, 0, sizeof(*lay));
	lay->loaded = true;
	int idx = 0;
	for (int s = 0; s < URENIUM_PAGE0_APPS && idx < state->appCount; s++, idx++)
	{
		snprintf(lay->slots[0][s], sizeof(lay->slots[0][s]), "%s", state->apps[idx].id);
	}
	int page = 1;
	while (idx < state->appCount && page < URENIUM_MAX_PAGES)
	{
		for (int s = 0; s < URENIUM_PAGE_APPS && idx < state->appCount; s++, idx++)
		{
			snprintf(lay->slots[page][s], sizeof(lay->slots[page][s]), "%s", state->apps[idx].id);
		}
		page++;
	}
	lay->pageCount = page < 2 ? 2 : page;
}

static void trimTrailingPages(UreniumLayout *lay)
{
	while (lay->pageCount > 2)
	{
		int last = lay->pageCount - 1;
		int maxS = ureniumGridSlotsForPage(last);
		bool hasAny = false;
		for (int s = 0; s < maxS; s++)
		{
			if (lay->slots[last][s][0] != '\0')
			{
				hasAny = true;
				break;
			}
		}
		if (hasAny)
		{
			break;
		}
		lay->pageCount--;
	}
}

void ureniumLayoutSave(const UreniumLayout *lay)
{
	char path[VEIL_PATH_MAX];
	getLayoutPath(path, sizeof(path));
	FILE *f = fopen(path, "w");
	if (f == NULL)
	{
		return;
	}
	fprintf(f, "pageCount=%d\n", lay->pageCount);
	for (int p = 0; p < lay->pageCount; p++)
	{
		int maxS = ureniumGridSlotsForPage(p);
		for (int s = 0; s < maxS; s++)
		{
			if (lay->slots[p][s][0] != '\0')
			{
				fprintf(f, "slot=%d:%d:%s\n", p, s, lay->slots[p][s]);
			}
		}
	}
	fclose(f);
}

void ureniumLayoutEnsure(VeilState *state, UreniumLayout *lay)
{
	if (lay->loaded || state == NULL)
	{
		return;
	}
	char path[VEIL_PATH_MAX];
	getLayoutPath(path, sizeof(path));
	FILE *f = fopen(path, "r");
	if (f == NULL)
	{
		seedLayout(state, lay);
		ureniumLayoutSave(lay);
		return;
	}
	memset(lay, 0, sizeof(*lay));
	lay->pageCount = 2;
	lay->loaded = true;
	char line[256];
	while (fgets(line, sizeof(line), f) != NULL)
	{
		size_t len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
		{
			line[--len] = '\0';
		}
		int pc = 0;
		if (sscanf(line, "pageCount=%d", &pc) == 1)
		{
			if (pc >= 2 && pc <= URENIUM_MAX_PAGES)
			{
				lay->pageCount = pc;
			}
			continue;
		}
		int p = -1;
		int s = -1;
		char id[128] = "";
		if (sscanf(line, "slot=%d:%d:%127[^\n]", &p, &s, id) == 3)
		{
			if (p >= 0 && p < URENIUM_MAX_PAGES && s >= 0 && s < ureniumGridSlotsForPage(p))
			{
				snprintf(lay->slots[p][s], sizeof(lay->slots[p][s]), "%s", id);
				if (p + 1 > lay->pageCount)
				{
					lay->pageCount = p + 1;
				}
			}
		}
	}
	fclose(f);
}

void ureniumLayoutMoveOrSwap(UreniumLayout *lay, int srcPage, int srcSlot, int dstPage, int dstSlot)
{
	if (srcPage < 0 || srcPage >= URENIUM_MAX_PAGES || dstPage < 0 || dstPage >= URENIUM_MAX_PAGES)
	{
		return;
	}
	if (srcSlot < 0 || srcSlot >= ureniumGridSlotsForPage(srcPage))
	{
		return;
	}
	if (dstSlot < 0 || dstSlot >= ureniumGridSlotsForPage(dstPage))
	{
		return;
	}
	if (srcPage == dstPage && srcSlot == dstSlot)
	{
		return;
	}
	char srcTmp[128];
	char dstTmp[128];
	snprintf(srcTmp, sizeof(srcTmp), "%s", lay->slots[srcPage][srcSlot]);
	snprintf(dstTmp, sizeof(dstTmp), "%s", lay->slots[dstPage][dstSlot]);
	snprintf(lay->slots[dstPage][dstSlot], sizeof(lay->slots[dstPage][dstSlot]), "%s", srcTmp);
	snprintf(lay->slots[srcPage][srcSlot], sizeof(lay->slots[srcPage][srcSlot]), "%s", dstTmp);
	if (dstPage + 1 > lay->pageCount)
	{
		lay->pageCount = dstPage + 1;
	}
	trimTrailingPages(lay);
	ureniumLayoutSave(lay);
}

void ureniumLayoutRemove(UreniumLayout *lay, int page, int slot)
{
	if (page < 0 || page >= URENIUM_MAX_PAGES || slot < 0 || slot >= ureniumGridSlotsForPage(page))
	{
		return;
	}
	lay->slots[page][slot][0] = '\0';
	trimTrailingPages(lay);
	ureniumLayoutSave(lay);
}

static bool isAppOnHome(const UreniumLayout *lay, const char *appId)
{
	for (int p = 0; p < lay->pageCount; p++)
	{
		int maxS = ureniumGridSlotsForPage(p);
		for (int s = 0; s < maxS; s++)
		{
			if (strcmp(lay->slots[p][s], appId) == 0)
			{
				return true;
			}
		}
	}
	return false;
}

int ureniumLayoutAddMissingApp(const VeilState *state, UreniumLayout *lay, int page, int slot)
{
	if (state == NULL || page < 0 || page >= URENIUM_MAX_PAGES || slot < 0 || slot >= ureniumGridSlotsForPage(page))
	{
		return -1;
	}
	if (lay->slots[page][slot][0] != '\0')
	{
		return -1;
	}
	for (int i = 0; i < state->appCount; i++)
	{
		if (!isAppOnHome(lay, state->apps[i].id))
		{
			snprintf(lay->slots[page][slot], sizeof(lay->slots[page][slot]), "%s", state->apps[i].id);
			if (page + 1 > lay->pageCount)
			{
				lay->pageCount = page + 1;
			}
			ureniumLayoutSave(lay);
			return i;
		}
	}
	return -1;
}
