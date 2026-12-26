#define _POSIX_C_SOURCE 200809L

#include "services/display/veilDisplay.h"
#include "state/veilState.h"
#include "services/x11/veilX11.h"

#include <X11/extensions/Xrandr.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static VeilDisplayRotation fromRandrRotation(Rotation rot)
{
	Rotation base = rot & 0x0F;
	if (base == RR_Rotate_90)
	{
		return VEIL_ROT_LEFT;
	}

	if (base == RR_Rotate_180)
	{
		return VEIL_ROT_INVERTED;
	}

	if (base == RR_Rotate_270)
	{
		return VEIL_ROT_RIGHT;
	}

	return VEIL_ROT_NORMAL;
}

static double computeModeHz(const XRRModeInfo *mi)
{
	double vTotal = (double)mi->vTotal;
	if (mi->modeFlags & RR_DoubleScan)
	{
		vTotal *= 2.0;
	}

	if (mi->modeFlags & RR_Interlace)
	{
		vTotal /= 2.0;
	}

	if (mi->hTotal == 0 || vTotal <= 0.0)
	{
		return 60.0;
	}

	double hz = (double)mi->dotClock / ((double)mi->hTotal * vTotal);
	if (hz < 10.0 || hz > 600.0)
	{
		return 60.0;
	}

	return hz;
}

static const XRRModeInfo *findModeInfo(const XRRScreenResources *res, RRMode id)
{
	for (int i = 0; i < res->nmode; i++)
	{
		if (res->modes[i].id == id)
		{
			return &res->modes[i];
		}
	}

	return NULL;
}

static void insertModeSorted(VeilDisplayOutput *out, int w, int h, double hz)
{
	if (w <= 0 || h <= 0)
	{
		return;
	}

	for (int i = 0; i < out->modeCount; i++)
	{
		if (out->modes[i].width == w && out->modes[i].height == h && fabs(out->modes[i].refreshHz - hz) < 0.15)
		{
			return;
		}
	}

	if (out->modeCount >= VEIL_DISPLAY_MAX_MODES)
	{
		return;
	}

	int pos = out->modeCount;
	long area = (long)w * (long)h;
	for (int i = 0; i < out->modeCount; i++)
	{
		long existArea = (long)out->modes[i].width * (long)out->modes[i].height;
		if (area > existArea || (area == existArea && hz > out->modes[i].refreshHz))
		{
			pos = i;
			break;
		}
	}

	for (int i = out->modeCount; i > pos; i--)
	{
		out->modes[i] = out->modes[i - 1];
	}

	out->modes[pos].width = w;
	out->modes[pos].height = h;
	out->modes[pos].refreshHz = hz;
	out->modeCount++;
}

static int findClosestModeIndex(const VeilDisplayOutput *out, int w, int h, double hz)
{
	int best = -1;
	double bestDiff = 10000.0;
	for (int i = 0; i < out->modeCount; i++)
	{
		if (out->modes[i].width == w && out->modes[i].height == h)
		{
			double diff = fabs(out->modes[i].refreshHz - hz);
			if (best < 0 || diff < bestDiff)
			{
				best = i;
				bestDiff = diff;
			}
		}
	}

	return best >= 0 ? best : (out->modeCount > 0 ? 0 : -1);
}

static void parkDisabledOutputs(VeilDisplayPlan *plan)
{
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

void veilDisplayQuery(VeilState *state, VeilDisplayPlan *plan)
{
	char prevName[VEIL_NAME_MAX] = "";
	if (plan->loaded && plan->selectedIndex >= 0 && plan->selectedIndex < plan->outputCount)
	{
		snprintf(prevName, sizeof(prevName), "%s", plan->outputs[plan->selectedIndex].name);
	}

	memset(plan, 0, sizeof(*plan));
	plan->loaded = true;

	XRRScreenResources *res = XRRGetScreenResourcesCurrent(state->display, state->root);
	if (res != NULL)
	{
		RROutput primaryOut = XRRGetOutputPrimary(state->display, state->root);
		for (int i = 0; i < res->noutput && plan->outputCount < VEIL_DISPLAY_MAX_OUTPUTS; i++)
		{
			XRROutputInfo *info = XRRGetOutputInfo(state->display, res, res->outputs[i]);
			if (info == NULL)
			{
				continue;
			}

			if (info->connection == RR_Connected)
			{
				VeilDisplayOutput *out = &plan->outputs[plan->outputCount++];
				memset(out, 0, sizeof(*out));
				snprintf(out->name, sizeof(out->name), "%s", info->name != NULL ? info->name : "Display");
				out->connected = true;
				out->rotation = VEIL_ROT_NORMAL;
				out->selectedMode = -1;

				for (int m = 0; m < info->nmode; m++)
				{
					const XRRModeInfo *mi = findModeInfo(res, info->modes[m]);
					if (mi != NULL)
					{
						insertModeSorted(out, (int)mi->width, (int)mi->height, computeModeHz(mi));
					}
				}

				if (info->crtc != None)
				{
					XRRCrtcInfo *crtc = XRRGetCrtcInfo(state->display, res, info->crtc);
					if (crtc != NULL && crtc->width > 0 && crtc->height > 0)
					{
						out->enabled = true;
						out->x = crtc->x;
						out->y = crtc->y;
						out->rotation = fromRandrRotation(crtc->rotation);
						out->isPrimary = (res->outputs[i] == primaryOut);

						const XRRModeInfo *curMi = findModeInfo(res, crtc->mode);
						if (curMi != NULL)
						{
							double hz = computeModeHz(curMi);
							insertModeSorted(out, (int)curMi->width, (int)curMi->height, hz);
							out->selectedMode = findClosestModeIndex(out, (int)curMi->width, (int)curMi->height, hz);
							out->width = (int)curMi->width;
							out->height = (int)curMi->height;
							out->refreshHz = hz;
						}
						else
						{
							out->width = (int)crtc->width;
							out->height = (int)crtc->height;
							out->refreshHz = 60.0;
							out->selectedMode = findClosestModeIndex(out, out->width, out->height, 60.0);
						}
					}

					if (crtc != NULL)
					{
						XRRFreeCrtcInfo(crtc);
					}
				}

				if (!out->enabled)
				{
					if (out->modeCount > 0)
					{
						out->selectedMode = 0;
						out->width = out->modes[0].width;
						out->height = out->modes[0].height;
						out->refreshHz = out->modes[0].refreshHz;
					}
					else
					{
						out->width = 1920;
						out->height = 1080;
						out->refreshHz = 60.0;
					}
				}
			}

			XRRFreeOutputInfo(info);
		}

		XRRFreeScreenResources(res);
	}

	bool useVirtualFallback = (plan->outputCount == 0) ||
		(plan->outputCount == 1 && strcmp(plan->outputs[0].name, "default") == 0 && state->monitorCount > 1);
	if (useVirtualFallback)
	{
		plan->outputCount = 0;
		for (int i = 0; i < state->monitorCount && plan->outputCount < VEIL_DISPLAY_MAX_OUTPUTS; i++)
		{
			const VeilMonitor *m = &state->monitors[i];
			VeilDisplayOutput *out = &plan->outputs[plan->outputCount++];
			memset(out, 0, sizeof(*out));
			snprintf(out->name, sizeof(out->name), "%s", m->name);
			out->connected = true;
			out->enabled = true;
			out->isPrimary = (i == state->primaryMonitorIndex);
			out->x = m->x;
			out->y = m->y;
			out->width = m->width;
			out->height = m->height;
			out->refreshHz = 60.0;
			out->rotation = VEIL_ROT_NORMAL;
			insertModeSorted(out, m->width, m->height, 60.0);
			out->selectedMode = 0;
		}
	}

	bool hasPrimary = false;
	for (int i = 0; i < plan->outputCount; i++)
	{
		if (plan->outputs[i].enabled && plan->outputs[i].isPrimary)
		{
			hasPrimary = true;
			break;
		}
	}

	if (!hasPrimary)
	{
		for (int i = 0; i < plan->outputCount; i++)
		{
			if (plan->outputs[i].enabled)
			{
				plan->outputs[i].isPrimary = true;
				break;
			}
		}
	}

	parkDisabledOutputs(plan);

	plan->selectedIndex = 0;
	if (prevName[0] != '\0')
	{
		for (int i = 0; i < plan->outputCount; i++)
		{
			if (strcmp(plan->outputs[i].name, prevName) == 0)
			{
				plan->selectedIndex = i;
				break;
			}
		}
	}
}

static bool saveDisplayScript(const VeilDisplayPlan *plan)
{
	char dirPath[VEIL_PATH_MAX];
	veilConfigGetDir(dirPath, (int)sizeof(dirPath));
	char *slash = strrchr(dirPath, '/');
	if (slash != NULL && slash != dirPath)
	{
		*slash = '\0';
		mkdir(dirPath, 0755);
		*slash = '/';
	}
	mkdir(dirPath, 0755);

	char finalPath[VEIL_PATH_MAX];
	char tmpPath[VEIL_PATH_MAX + 16];
	snprintf(finalPath, sizeof(finalPath), "%.460s/displays.sh", dirPath);
	snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", finalPath);

	FILE *f = fopen(tmpPath, "w");
	if (f == NULL)
	{
		return false;
	}

	fprintf(f, "#!/bin/sh\n");
	fprintf(f, "exec xrandr");
	for (int i = 0; i < plan->outputCount; i++)
	{
		const VeilDisplayOutput *out = &plan->outputs[i];
		if (!veilDisplayIsValidOutputName(out->name))
		{
			continue;
		}

		fprintf(f, " --output %s", out->name);
		if (!out->enabled)
		{
			fprintf(f, " --off");
		}
		else
		{
			fprintf(f, " --mode %dx%d", out->width, out->height);
			if (out->refreshHz > 1.0)
			{
				fprintf(f, " --rate %.2f", out->refreshHz);
			}
			fprintf(f, " --pos %dx%d --rotate %s", out->x, out->y, veilDisplayRotationArg(out->rotation));
			if (out->isPrimary)
			{
				fprintf(f, " --primary");
			}
		}
	}

	fprintf(f, "\n");
	fclose(f);
	chmod(tmpPath, 0755);
	return rename(tmpPath, finalPath) == 0;
}

static bool runXrandrPlan(const VeilDisplayPlan *plan)
{
	char *argv[VEIL_DISPLAY_MAX_OUTPUTS * 12 + 4];
	char modeBufs[VEIL_DISPLAY_MAX_OUTPUTS][32];
	char rateBufs[VEIL_DISPLAY_MAX_OUTPUTS][24];
	char posBufs[VEIL_DISPLAY_MAX_OUTPUTS][32];
	int argc = 0;

	argv[argc++] = "xrandr";
	for (int i = 0; i < plan->outputCount; i++)
	{
		const VeilDisplayOutput *out = &plan->outputs[i];
		if (!veilDisplayIsValidOutputName(out->name))
		{
			return false;
		}

		argv[argc++] = "--output";
		argv[argc++] = (char *)out->name;
		if (!out->enabled)
		{
			argv[argc++] = "--off";
			continue;
		}

		snprintf(modeBufs[i], sizeof(modeBufs[i]), "%dx%d", out->width, out->height);
		argv[argc++] = "--mode";
		argv[argc++] = modeBufs[i];

		if (out->refreshHz > 1.0)
		{
			snprintf(rateBufs[i], sizeof(rateBufs[i]), "%.2f", out->refreshHz);
			argv[argc++] = "--rate";
			argv[argc++] = rateBufs[i];
		}

		snprintf(posBufs[i], sizeof(posBufs[i]), "%dx%d", out->x, out->y);
		argv[argc++] = "--pos";
		argv[argc++] = posBufs[i];

		argv[argc++] = "--rotate";
		argv[argc++] = (char *)veilDisplayRotationArg(out->rotation);

		if (out->isPrimary)
		{
			argv[argc++] = "--primary";
		}
	}

	argv[argc] = NULL;

	pid_t pid = fork();
	if (pid < 0)
	{
		return false;
	}

	if (pid == 0)
	{
		execvp("xrandr", argv);
		_exit(127);
	}

	int status = 0;
	if (waitpid(pid, &status, 0) < 0)
	{
		return false;
	}

	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool veilDisplayApply(VeilState *state, VeilDisplayPlan *plan)
{
	if (plan->outputCount <= 0 || veilDisplayActiveCount(plan) <= 0)
	{
		snprintf(plan->statusMessage, sizeof(plan->statusMessage), "Keep at least one display enabled.");
		plan->statusIsError = true;
		return false;
	}

	veilDisplayNormalizePositions(plan);

	if (!runXrandrPlan(plan))
	{
		snprintf(plan->statusMessage, sizeof(plan->statusMessage), "xrandr rejected this display configuration.");
		plan->statusIsError = true;
		return false;
	}

	saveDisplayScript(plan);

	for (int i = 0; i < plan->outputCount; i++)
	{
		if (plan->outputs[i].enabled && plan->outputs[i].isPrimary)
		{
			snprintf(state->config.primaryMonitor, sizeof(state->config.primaryMonitor), "%s", plan->outputs[i].name);
			break;
		}
	}

	veilConfigSave(&state->config);
	veilX11RefreshMonitors(state);
	state->needsWallpaperApply = true;
	state->needsLayoutRebuild = true;
	state->needsRedraw = true;

	const char *wmPidEnv = getenv("GELLIUM_WM_PID");
	if (wmPidEnv != NULL && wmPidEnv[0] != '\0')
	{
		pid_t wmPid = (pid_t)atoi(wmPidEnv);
		if (wmPid > 1)
		{
			kill(wmPid, SIGUSR2);
		}
	}

	veilDisplayQuery(state, plan);
	snprintf(plan->statusMessage, sizeof(plan->statusMessage), "Applied and saved to displays.sh");
	plan->statusIsError = false;
	plan->dirty = false;
	return true;
}
