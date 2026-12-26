#include "components/dock/veilDockItems.h"
#include "state/veilState.h"
#include "services/apps/veilApps.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static bool clientMatchesDockFilter(const VeilState *state, const VeilClientWindow *c, int monitorIndex)
{
	if (!state->config.dockAllMonitors && monitorIndex >= 0 && monitorIndex < state->monitorCount)
	{
		int cx = c->x + c->width / 2;
		int cy = c->y + c->height / 2;
		int winMon = veilStateMonitorAtPoint(state, cx, cy);
		if (winMon != monitorIndex)
		{
			return false;
		}
	}

	return true;
}

void veilDockItemsBuildForMonitor(VeilState *state, int monitorIndex, VeilDockItem *outItems, int *outCount)
{
	VeilDockItem next[VEIL_DOCK_MAX_ITEMS];
	int nextCount = 0;
	bool clientMatched[VEIL_MAX_WINDOWS];
	memset(clientMatched, 0, sizeof(clientMatched));

	for (int p = 0; p < state->config.pinnedCount && nextCount < VEIL_DOCK_MAX_ITEMS; p++)
	{
		const char *pinId = state->config.pinnedIds[p];
		int appIdx = veilStateFindAppById(state, pinId);
		if (appIdx < 0)
		{
			continue;
		}

		VeilDockItem *it = &next[nextCount];
		memset(it, 0, sizeof(*it));
		it->isPinned = true;
		it->appIndex = appIdx;
		snprintf(it->appId, sizeof(it->appId), "%s", state->apps[appIdx].id);
		snprintf(it->label, sizeof(it->label), "%s", state->apps[appIdx].name);

		for (int c = 0; c < state->clientCount; c++)
		{
			if (!clientMatchesDockFilter(state, &state->clients[c], monitorIndex))
			{
				continue;
			}

			int cApp = veilStateFindAppByClass(state, state->clients[c].wmClass);
			if (cApp == appIdx)
			{
				clientMatched[c] = true;
				it->isRunning = true;
				it->windowCount++;
				if (it->windowId == None || state->clients[c].active)
				{
					it->windowId = state->clients[c].xid;
				}

				if (state->clients[c].active)
				{
					it->isActive = true;
				}
			}
		}

		nextCount++;
	}

	bool addedSeparator = false;
	for (int c = 0; c < state->clientCount && nextCount < VEIL_DOCK_MAX_ITEMS; c++)
	{
		if (clientMatched[c] || !clientMatchesDockFilter(state, &state->clients[c], monitorIndex))
		{
			continue;
		}

		if (!addedSeparator && nextCount > 0 && nextCount + 1 < VEIL_DOCK_MAX_ITEMS)
		{
			VeilDockItem *sep = &next[nextCount++];
			memset(sep, 0, sizeof(*sep));
			sep->isSeparator = true;
			addedSeparator = true;
		}

		VeilDockItem *it = &next[nextCount++];
		memset(it, 0, sizeof(*it));
		it->isPinned = false;
		it->windowId = state->clients[c].xid;
		it->appIndex = veilStateFindAppByClass(state, state->clients[c].wmClass);
		it->isRunning = true;
		it->isActive = state->clients[c].active;
		it->windowCount = 1;
		snprintf(it->label, sizeof(it->label), "%s", state->clients[c].title);
		if (it->appIndex >= 0)
		{
			snprintf(it->appId, sizeof(it->appId), "%s", state->apps[it->appIndex].id);
			snprintf(it->label, sizeof(it->label), "%s", state->apps[it->appIndex].name);
			for (int k = c + 1; k < state->clientCount; k++)
			{
				if (clientMatched[k] || !clientMatchesDockFilter(state, &state->clients[k], monitorIndex))
				{
					continue;
				}
				if (veilStateFindAppByClass(state, state->clients[k].wmClass) == it->appIndex)
				{
					clientMatched[k] = true;
					it->windowCount++;
					if (state->clients[k].active)
					{
						it->isActive = true;
						it->windowId = state->clients[k].xid;
					}
				}
			}
		}
	}

	if (outItems != NULL && nextCount > 0)
	{
		memcpy(outItems, next, sizeof(VeilDockItem) * (size_t)nextCount);
	}
	if (outCount != NULL)
	{
		*outCount = nextCount;
	}
}

VeilImage *veilDockItemsResolveImage(VeilState *state, const VeilDockItem *item)
{
	if (item->appIndex >= 0)
	{
		VeilImage *img = veilAppsGetIcon(state, item->appIndex);
		if (img != NULL)
		{
			return img;
		}
	}

	if (item->windowId != None)
	{
		for (int c = 0; c < state->clientCount; c++)
		{
			if (state->clients[c].xid == item->windowId && state->clients[c].iconImage != NULL)
			{
				return state->clients[c].iconImage;
			}
		}
	}

	return NULL;
}

bool veilDockIsAreaCovered(const VeilState *state, int monitorIndex, double pillW)
{
	if (monitorIndex < 0 || monitorIndex >= state->monitorCount)
	{
		return false;
	}

	const VeilMonitor *mon = &state->monitors[monitorIndex];
	double effectiveW = pillW > 20.0 ? pillW : (double)(state->config.dockIconSize * 5 + 48);
	double pillH = (double)state->config.dockIconSize + 24.0;
	double dockLeft = (double)mon->x + ((double)mon->width - effectiveW) * 0.5;
	double dockRight = dockLeft + effectiveW;
	double dockBottom = (double)(mon->y + mon->height);
	double dockTop = dockBottom - pillH - 8.0;

	for (int i = 0; i < state->clientCount; i++)
	{
		const VeilClientWindow *c = &state->clients[i];
		if (!c->viewable || c->minimized)
		{
			continue;
		}

		double left = (double)c->x - 2.0;
		double right = (double)(c->x + c->width) + 2.0;
		double top = (double)c->y - 32.0;
		double bottom = (double)(c->y + c->height) + 6.0;

		if (left < dockRight && right > dockLeft && top < dockBottom && bottom > dockTop)
		{
			return true;
		}
	}

	return false;
}
