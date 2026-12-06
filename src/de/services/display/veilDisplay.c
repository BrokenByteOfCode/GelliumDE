#define _POSIX_C_SOURCE 200809L

#include "services/display/veilDisplay.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int absInt(int v)
{
	return v < 0 ? -v : v;
}

bool veilDisplayIsValidOutputName(const char *name)
{
	if (name == NULL || name[0] == '\0')
	{
		return false;
	}

	for (const unsigned char *p = (const unsigned char *)name; *p != '\0'; p++)
	{
		bool ok = (*p >= 'a' && *p <= 'z') ||
			(*p >= 'A' && *p <= 'Z') ||
			(*p >= '0' && *p <= '9') ||
			*p == '-' || *p == '_' || *p == '.';
		if (!ok)
		{
			return false;
		}
	}

	return true;
}

const char *veilDisplayRotationArg(VeilDisplayRotation rot)
{
	switch (rot)
	{
		case VEIL_ROT_LEFT:
			return "left";
		case VEIL_ROT_INVERTED:
			return "inverted";
		case VEIL_ROT_RIGHT:
			return "right";
		case VEIL_ROT_NORMAL:
		default:
			return "normal";
	}
}

const char *veilDisplayRotationLabel(VeilDisplayRotation rot)
{
	switch (rot)
	{
		case VEIL_ROT_LEFT:
			return "90°";
		case VEIL_ROT_INVERTED:
			return "180°";
		case VEIL_ROT_RIGHT:
			return "270°";
		case VEIL_ROT_NORMAL:
		default:
			return "Normal";
	}
}

int veilDisplayActiveCount(const VeilDisplayPlan *plan)
{
	int count = 0;
	for (int i = 0; i < plan->outputCount; i++)
	{
		if (plan->outputs[i].enabled)
		{
			count++;
		}
	}

	return count;
}

void veilDisplayEffectiveSize(const VeilDisplayOutput *out, int *wOut, int *hOut)
{
	int w = out->width > 0 ? out->width : 1280;
	int h = out->height > 0 ? out->height : 720;
	if (out->selectedMode >= 0 && out->selectedMode < out->modeCount)
	{
		w = out->modes[out->selectedMode].width;
		h = out->modes[out->selectedMode].height;
	}

	if (out->rotation == VEIL_ROT_LEFT || out->rotation == VEIL_ROT_RIGHT)
	{
		int tmp = w;
		w = h;
		h = tmp;
	}

	if (wOut != NULL)
	{
		*wOut = w;
	}

	if (hOut != NULL)
	{
		*hOut = h;
	}
}

static void syncSelectedModeMetrics(VeilDisplayOutput *out)
{
	if (out->selectedMode >= 0 && out->selectedMode < out->modeCount)
	{
		out->width = out->modes[out->selectedMode].width;
		out->height = out->modes[out->selectedMode].height;
		out->refreshHz = out->modes[out->selectedMode].refreshHz;
	}
}

static void placeNextToActive(VeilDisplayPlan *plan, int index)
{
	int maxRight = 0;
	int refY = 0;
	bool found = false;
	for (int i = 0; i < plan->outputCount; i++)
	{
		if (i == index || !plan->outputs[i].enabled)
		{
			continue;
		}

		int ew = 0;
		int eh = 0;
		veilDisplayEffectiveSize(&plan->outputs[i], &ew, &eh);
		int right = plan->outputs[i].x + ew;
		if (!found || right > maxRight)
		{
			maxRight = right;
			refY = plan->outputs[i].y;
			found = true;
		}
	}

	plan->outputs[index].x = found ? maxRight : 0;
	plan->outputs[index].y = found ? refY : 0;
}

bool veilDisplayToggleEnabled(VeilDisplayPlan *plan, int index)
{
	if (index < 0 || index >= plan->outputCount)
	{
		return false;
	}

	VeilDisplayOutput *out = &plan->outputs[index];
	if (out->enabled)
	{
		if (veilDisplayActiveCount(plan) <= 1)
		{
			snprintf(plan->statusMessage, sizeof(plan->statusMessage), "Keep at least one display enabled.");
			plan->statusIsError = true;
			return false;
		}

		out->enabled = false;
		if (out->isPrimary)
		{
			out->isPrimary = false;
			for (int i = 0; i < plan->outputCount; i++)
			{
				if (plan->outputs[i].enabled)
				{
					plan->outputs[i].isPrimary = true;
					break;
				}
			}
		}
	}
	else
	{
		out->enabled = true;
		if (out->selectedMode < 0 && out->modeCount > 0)
		{
			out->selectedMode = 0;
		}

		syncSelectedModeMetrics(out);
		placeNextToActive(plan, index);
		if (veilDisplayActiveCount(plan) == 1)
		{
			out->isPrimary = true;
		}
	}

	veilDisplayNormalizePositions(plan);
	plan->dirty = true;
	plan->statusMessage[0] = '\0';
	plan->statusIsError = false;
	return true;
}

void veilDisplaySetPrimary(VeilDisplayPlan *plan, int index)
{
	if (index < 0 || index >= plan->outputCount || !plan->outputs[index].enabled)
	{
		return;
	}

	for (int i = 0; i < plan->outputCount; i++)
	{
		plan->outputs[i].isPrimary = (i == index);
	}

	plan->dirty = true;
	plan->statusMessage[0] = '\0';
	plan->statusIsError = false;
}

void veilDisplaySetRotation(VeilDisplayPlan *plan, int index, VeilDisplayRotation rot)
{
	if (index < 0 || index >= plan->outputCount)
	{
		return;
	}

	if (plan->outputs[index].rotation == rot)
	{
		return;
	}

	plan->outputs[index].rotation = rot;
	plan->dirty = true;
	plan->statusMessage[0] = '\0';
	plan->statusIsError = false;
}

void veilDisplaySelectMode(VeilDisplayPlan *plan, int index, int modeIndex)
{
	if (plan == NULL || index < 0 || index >= plan->outputCount)
	{
		return;
	}

	VeilDisplayOutput *out = &plan->outputs[index];
	if (modeIndex < 0 || modeIndex >= out->modeCount || out->selectedMode == modeIndex)
	{
		return;
	}

	out->selectedMode = modeIndex;
	syncSelectedModeMetrics(out);
	plan->dirty = true;
	plan->statusMessage[0] = '\0';
	plan->statusIsError = false;
}

int veilDisplayUniqueResolutions(const VeilDisplayOutput *out, int *modeIndicesOut, int maxCount, int *currentPosOut)
{
	if (currentPosOut != NULL)
	{
		*currentPosOut = 0;
	}
	if (out == NULL || out->modeCount <= 0 || modeIndicesOut == NULL || maxCount <= 0)
	{
		return 0;
	}

	int curW = (out->selectedMode >= 0 && out->selectedMode < out->modeCount) ? out->modes[out->selectedMode].width : out->width;
	int curH = (out->selectedMode >= 0 && out->selectedMode < out->modeCount) ? out->modes[out->selectedMode].height : out->height;
	double curHz = (out->selectedMode >= 0 && out->selectedMode < out->modeCount) ? out->modes[out->selectedMode].refreshHz : out->refreshHz;

	int count = 0;
	for (int i = 0; i < out->modeCount; i++)
	{
		bool seen = false;
		for (int j = 0; j < count; j++)
		{
			const VeilDisplayMode *m = &out->modes[modeIndicesOut[j]];
			if (m->width == out->modes[i].width && m->height == out->modes[i].height)
			{
				seen = true;
				break;
			}
		}
		if (seen)
		{
			continue;
		}

		int chosen = i;
		double bestDiff = fabs(out->modes[i].refreshHz - curHz);
		for (int k = i + 1; k < out->modeCount; k++)
		{
			if (out->modes[k].width == out->modes[i].width && out->modes[k].height == out->modes[i].height)
			{
				double d = fabs(out->modes[k].refreshHz - curHz);
				if (d < bestDiff)
				{
					bestDiff = d;
					chosen = k;
				}
			}
		}

		if (out->modes[chosen].width == curW && out->modes[chosen].height == curH && currentPosOut != NULL)
		{
			*currentPosOut = count;
		}
		modeIndicesOut[count++] = chosen;
		if (count >= maxCount)
		{
			break;
		}
	}

	return count;
}

int veilDisplayRefreshRatesForCurrentRes(const VeilDisplayOutput *out, int *modeIndicesOut, int maxCount, int *currentPosOut)
{
	if (currentPosOut != NULL)
	{
		*currentPosOut = 0;
	}
	if (out == NULL || out->modeCount <= 0 || modeIndicesOut == NULL || maxCount <= 0)
	{
		return 0;
	}

	int curW = (out->selectedMode >= 0 && out->selectedMode < out->modeCount) ? out->modes[out->selectedMode].width : out->width;
	int curH = (out->selectedMode >= 0 && out->selectedMode < out->modeCount) ? out->modes[out->selectedMode].height : out->height;
	int count = 0;

	for (int i = 0; i < out->modeCount; i++)
	{
		if (out->modes[i].width == curW && out->modes[i].height == curH)
		{
			if (i == out->selectedMode && currentPosOut != NULL)
			{
				*currentPosOut = count;
			}
			modeIndicesOut[count++] = i;
			if (count >= maxCount)
			{
				break;
			}
		}
	}

	return count;
}

void veilDisplayStepResolution(VeilDisplayPlan *plan, int index, int delta)
{
	if (index < 0 || index >= plan->outputCount || delta == 0)
	{
		return;
	}

	VeilDisplayOutput *out = &plan->outputs[index];
	if (out->modeCount <= 1)
	{
		return;
	}

	int uniqueFirst[VEIL_DISPLAY_MAX_MODES];
	int uniqueCount = 0;
	for (int i = 0; i < out->modeCount; i++)
	{
		bool seen = false;
		for (int j = 0; j < uniqueCount; j++)
		{
			const VeilDisplayMode *m = &out->modes[uniqueFirst[j]];
			if (m->width == out->modes[i].width && m->height == out->modes[i].height)
			{
				seen = true;
				break;
			}
		}

		if (!seen)
		{
			uniqueFirst[uniqueCount++] = i;
		}
	}

	if (uniqueCount <= 1)
	{
		return;
	}

	int curW = out->selectedMode >= 0 && out->selectedMode < out->modeCount ? out->modes[out->selectedMode].width : out->width;
	int curH = out->selectedMode >= 0 && out->selectedMode < out->modeCount ? out->modes[out->selectedMode].height : out->height;
	int curPos = 0;
	for (int i = 0; i < uniqueCount; i++)
	{
		const VeilDisplayMode *m = &out->modes[uniqueFirst[i]];
		if (m->width == curW && m->height == curH)
		{
			curPos = i;
			break;
		}
	}

	int nextPos = (curPos + (delta > 0 ? 1 : -1) + uniqueCount) % uniqueCount;
	out->selectedMode = uniqueFirst[nextPos];
	syncSelectedModeMetrics(out);
	plan->dirty = true;
	plan->statusMessage[0] = '\0';
	plan->statusIsError = false;
}

void veilDisplayStepRefreshRate(VeilDisplayPlan *plan, int index, int delta)
{
	if (index < 0 || index >= plan->outputCount || delta == 0)
	{
		return;
	}

	VeilDisplayOutput *out = &plan->outputs[index];
	if (out->modeCount <= 1 || out->selectedMode < 0 || out->selectedMode >= out->modeCount)
	{
		return;
	}

	int curW = out->modes[out->selectedMode].width;
	int curH = out->modes[out->selectedMode].height;
	int matching[VEIL_DISPLAY_MAX_MODES];
	int matchCount = 0;
	int curPos = 0;

	for (int i = 0; i < out->modeCount; i++)
	{
		if (out->modes[i].width == curW && out->modes[i].height == curH)
		{
			if (i == out->selectedMode)
			{
				curPos = matchCount;
			}

			matching[matchCount++] = i;
		}
	}

	if (matchCount <= 1)
	{
		return;
	}

	int nextPos = (curPos + (delta > 0 ? 1 : -1) + matchCount) % matchCount;
	out->selectedMode = matching[nextPos];
	syncSelectedModeMetrics(out);
	plan->dirty = true;
	plan->statusMessage[0] = '\0';
	plan->statusIsError = false;
}

void veilDisplaySnapPosition(const VeilDisplayPlan *plan, int index, int rawX, int rawY, int *outX, int *outY)
{
	int x = rawX;
	int y = rawY;
	if (index < 0 || index >= plan->outputCount)
	{
		*outX = x;
		*outY = y;
		return;
	}

	int w = 0;
	int h = 0;
	veilDisplayEffectiveSize(&plan->outputs[index], &w, &h);

	int snapThresh = 48;
	int bestDx = snapThresh + 1;
	int bestDy = snapThresh + 1;
	int snapX = x;
	int snapY = y;

	for (int i = 0; i < plan->outputCount; i++)
	{
		if (i == index || !plan->outputs[i].enabled)
		{
			continue;
		}

		int ow = 0;
		int oh = 0;
		veilDisplayEffectiveSize(&plan->outputs[i], &ow, &oh);
		int ox = plan->outputs[i].x;
		int oy = plan->outputs[i].y;

		int candX[4] = { ox + ow, ox - w, ox, ox + ow - w };
		for (int k = 0; k < 4; k++)
		{
			int d = absInt(x - candX[k]);
			if (d < bestDx)
			{
				bestDx = d;
				snapX = candX[k];
			}
		}

		int candY[4] = { oy + oh, oy - h, oy, oy + oh - h };
		for (int k = 0; k < 4; k++)
		{
			int d = absInt(y - candY[k]);
			if (d < bestDy)
			{
				bestDy = d;
				snapY = candY[k];
			}
		}
	}

	*outX = bestDx <= snapThresh ? snapX : x;
	*outY = bestDy <= snapThresh ? snapY : y;
}

void veilDisplayNormalizePositions(VeilDisplayPlan *plan)
{
	int minX = 0;
	int minY = 0;
	bool foundActive = false;

	for (int i = 0; i < plan->outputCount; i++)
	{
		if (!plan->outputs[i].enabled)
		{
			continue;
		}

		if (!foundActive || plan->outputs[i].x < minX)
		{
			minX = plan->outputs[i].x;
		}

		if (!foundActive || plan->outputs[i].y < minY)
		{
			minY = plan->outputs[i].y;
		}

		foundActive = true;
	}

	if (!foundActive)
	{
		return;
	}

	for (int i = 0; i < plan->outputCount; i++)
	{
		if (plan->outputs[i].enabled)
		{
			plan->outputs[i].x -= minX;
			plan->outputs[i].y -= minY;
		}
	}

	int maxRight = 0;
	for (int i = 0; i < plan->outputCount; i++)
	{
		if (!plan->outputs[i].enabled)
		{
			continue;
		}

		int ew = 0;
		int eh = 0;
		veilDisplayEffectiveSize(&plan->outputs[i], &ew, &eh);
		if (plan->outputs[i].x + ew > maxRight)
		{
			maxRight = plan->outputs[i].x + ew;
		}
	}

	int parkX = maxRight + 120;
	for (int i = 0; i < plan->outputCount; i++)
	{
		if (!plan->outputs[i].enabled)
		{
			int ew = 0;
			int eh = 0;
			veilDisplayEffectiveSize(&plan->outputs[i], &ew, &eh);
			plan->outputs[i].x = parkX;
			plan->outputs[i].y = 0;
			parkX += ew + 80;
		}
	}
}
