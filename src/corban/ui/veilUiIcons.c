#include "ui/veilUiIcons.h"
#include "ui/veilUiLogo.h"
#include "ui/veilUiPrimitives.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void drawStarPolygon(
	VeilCanvas *c,
	double cx,
	double cy,
	double outerR,
	double innerR,
	double lw,
	VeilColor color
)
{
	double px[10];
	double py[10];
	for (int i = 0; i < 10; i++)
	{
		double a = -M_PI * 0.5 + (double)i * (M_PI / 5.0);
		double rad = (i % 2 == 0) ? outerR : innerR;
		px[i] = cx + cos(a) * rad;
		py[i] = cy + sin(a) * rad;
	}
	for (int i = 0; i < 10; i++)
	{
		int next = (i + 1) % 10;
		veilCanvasLine(c, px[i], py[i], px[next], py[next], lw, color);
	}
}

void veilDrawIcon(VeilCanvas *c, VeilIconKind kind, double cx, double cy, double size, VeilColor color)
{
	double r = size * 0.5;
	double lw = fmax(1.5, size * 0.11);

	switch (kind)
	{
		case VEIL_ICON_LOGO:
			veilUiDrawLogo(c, cx, cy, size, color);
			break;

		case VEIL_ICON_SEARCH:
			veilCanvasStrokeCircle(c, cx - r * 0.15, cy - r * 0.15, r * 0.52, lw, color);
			veilCanvasLine(c, cx + r * 0.24, cy + r * 0.24, cx + r * 0.72, cy + r * 0.72, lw, color);
			break;

		case VEIL_ICON_VOLUME_HIGH:
		case VEIL_ICON_VOLUME_LOW:
		case VEIL_ICON_VOLUME_MUTE:
			veilCanvasFillRect(c, cx - r * 0.72, cy - r * 0.26, r * 0.44, r * 0.52, 1.2, color);
			veilCanvasFillRect(c, cx - r * 0.36, cy - r * 0.52, r * 0.36, r * 1.04, 1.6, color);
			if (kind == VEIL_ICON_VOLUME_MUTE)
			{
				veilCanvasLine(c, cx + r * 0.28, cy - r * 0.28, cx + r * 0.78, cy + r * 0.28, lw, color);
				veilCanvasLine(c, cx + r * 0.78, cy - r * 0.28, cx + r * 0.28, cy + r * 0.28, lw, color);
			}
			else
			{
				veilCanvasStrokeArc(c, cx + r * 0.05, cy, r * 0.42, -M_PI * 0.28, M_PI * 0.28, lw, color);
				if (kind == VEIL_ICON_VOLUME_HIGH)
				{
					veilCanvasStrokeArc(c, cx + r * 0.05, cy, r * 0.72, -M_PI * 0.32, M_PI * 0.32, lw, color);
				}
			}
			break;

		case VEIL_ICON_WIFI:
		case VEIL_ICON_WIFI_OFF:
			veilCanvasFillCircle(c, cx, cy + r * 0.48, r * 0.14, color);
			veilCanvasStrokeArc(c, cx, cy + r * 0.48, r * 0.56, -M_PI * 0.75, -M_PI * 0.25, lw, color);
			veilCanvasStrokeArc(c, cx, cy + r * 0.48, r * 0.94, -M_PI * 0.75, -M_PI * 0.25, lw, color);
			if (kind == VEIL_ICON_WIFI_OFF)
			{
				veilCanvasLine(c, cx - r * 0.72, cy - r * 0.55, cx + r * 0.72, cy + r * 0.65, lw, color);
			}
			break;

		case VEIL_ICON_SLIDERS:
			veilCanvasLine(c, cx - r * 0.75, cy - r * 0.35, cx + r * 0.75, cy - r * 0.35, lw, color);
			veilCanvasLine(c, cx - r * 0.75, cy + r * 0.35, cx + r * 0.75, cy + r * 0.35, lw, color);
			veilCanvasFillCircle(c, cx - r * 0.22, cy - r * 0.35, r * 0.24, color);
			veilCanvasFillCircle(c, cx + r * 0.28, cy + r * 0.35, r * 0.24, color);
			break;

		case VEIL_ICON_SETTINGS:
			veilCanvasStrokeCircle(c, cx, cy, r * 0.34, lw, color);
			for (int i = 0; i < 8; i++)
			{
				double a = (double)i * M_PI * 0.25;
				veilCanvasLine(c, cx + cos(a) * r * 0.52, cy + sin(a) * r * 0.52, cx + cos(a) * r * 0.80, cy + sin(a) * r * 0.80, lw, color);
			}
			break;

		case VEIL_ICON_INFO:
			veilCanvasStrokeCircle(c, cx, cy, r * 0.80, lw, color);
			veilCanvasFillCircle(c, cx, cy - r * 0.34, r * 0.10, color);
			veilCanvasLine(c, cx, cy - r * 0.10, cx, cy + r * 0.42, lw, color);
			break;

		case VEIL_ICON_SUN:
			veilCanvasFillCircle(c, cx, cy, r * 0.38, color);
			for (int i = 0; i < 8; i++)
			{
				double a = (double)i * M_PI * 0.25;
				veilCanvasLine(c, cx + cos(a) * r * 0.60, cy + sin(a) * r * 0.60, cx + cos(a) * r * 0.86, cy + sin(a) * r * 0.86, lw, color);
			}
			break;

		case VEIL_ICON_MOON:
			veilCanvasStrokeArc(c, cx + r * 0.05, cy, r * 0.56, 0.35, M_PI * 1.72, lw * 1.5, color);
			break;

		case VEIL_ICON_POWER:
			veilCanvasStrokeArc(c, cx, cy + r * 0.06, r * 0.62, -M_PI * 0.28, M_PI * 1.28, lw, color);
			veilCanvasLine(c, cx, cy - r * 0.78, cx, cy - r * 0.05, lw, color);
			break;

		case VEIL_ICON_REBOOT:
			veilCanvasStrokeArc(c, cx, cy, r * 0.62, 0.2, M_PI * 1.78, lw, color);
			veilCanvasLine(c, cx + r * 0.58, cy - r * 0.68, cx + r * 0.58, cy - r * 0.20, lw, color);
			veilCanvasLine(c, cx + r * 0.58, cy - r * 0.20, cx + r * 0.14, cy - r * 0.28, lw, color);
			break;

		case VEIL_ICON_LOGOUT:
			veilCanvasLine(c, cx - r * 0.10, cy - r * 0.68, cx - r * 0.65, cy - r * 0.68, lw, color);
			veilCanvasLine(c, cx - r * 0.65, cy - r * 0.68, cx - r * 0.65, cy + r * 0.68, lw, color);
			veilCanvasLine(c, cx - r * 0.65, cy + r * 0.68, cx - r * 0.10, cy + r * 0.68, lw, color);
			veilCanvasLine(c, cx - r * 0.15, cy, cx + r * 0.70, cy, lw, color);
			veilCanvasLine(c, cx + r * 0.35, cy - r * 0.34, cx + r * 0.72, cy, lw, color);
			veilCanvasLine(c, cx + r * 0.72, cy, cx + r * 0.35, cy + r * 0.34, lw, color);
			break;

		case VEIL_ICON_MONITOR:
			veilCanvasStrokeRect(c, cx - r * 0.80, cy - r * 0.62, r * 1.60, r * 1.04, r * 0.16, lw, color);
			veilCanvasLine(c, cx, cy + r * 0.42, cx, cy + r * 0.74, lw, color);
			veilCanvasLine(c, cx - r * 0.40, cy + r * 0.74, cx + r * 0.40, cy + r * 0.74, lw, color);
			break;

		case VEIL_ICON_DOCK:
			veilCanvasStrokeRect(c, cx - r * 0.82, cy + r * 0.08, r * 1.64, r * 0.56, r * 0.22, lw, color);
			for (int i = -1; i <= 1; i++)
			{
				veilCanvasFillCircle(c, cx + (double)i * r * 0.44, cy + r * 0.36, r * 0.12, color);
			}
			break;

		case VEIL_ICON_PALETTE:
			veilCanvasStrokeCircle(c, cx, cy, r * 0.70, lw, color);
			veilCanvasFillCircle(c, cx - r * 0.25, cy - r * 0.20, r * 0.14, color);
			veilCanvasFillCircle(c, cx + r * 0.25, cy - r * 0.18, r * 0.14, color);
			veilCanvasFillCircle(c, cx, cy + r * 0.28, r * 0.14, color);
			break;

		case VEIL_ICON_IMAGE:
			veilCanvasStrokeRect(c, cx - r * 0.76, cy - r * 0.62, r * 1.52, r * 1.24, r * 0.18, lw, color);
			veilCanvasLine(c, cx - r * 0.55, cy + r * 0.42, cx - r * 0.10, cy - r * 0.04, lw, color);
			veilCanvasLine(c, cx - r * 0.10, cy - r * 0.04, cx + r * 0.18, cy + r * 0.22, lw, color);
			veilCanvasLine(c, cx + r * 0.18, cy + r * 0.22, cx + r * 0.42, cy - r * 0.10, lw, color);
			veilCanvasLine(c, cx + r * 0.42, cy - r * 0.10, cx + r * 0.60, cy + r * 0.42, lw, color);
			break;

		case VEIL_ICON_CLOSE:
			veilCanvasLine(c, cx - r * 0.52, cy - r * 0.52, cx + r * 0.52, cy + r * 0.52, lw, color);
			veilCanvasLine(c, cx + r * 0.52, cy - r * 0.52, cx - r * 0.52, cy + r * 0.52, lw, color);
			break;

		case VEIL_ICON_CHECK:
			veilCanvasLine(c, cx - r * 0.56, cy + r * 0.02, cx - r * 0.12, cy + r * 0.48, lw, color);
			veilCanvasLine(c, cx - r * 0.12, cy + r * 0.48, cx + r * 0.60, cy - r * 0.44, lw, color);
			break;

		case VEIL_ICON_KEYBOARD:
			veilCanvasStrokeRect(c, cx - r * 0.82, cy - r * 0.56, r * 1.64, r * 1.12, r * 0.18, lw, color);
			veilCanvasLine(c, cx - r * 0.48, cy - r * 0.14, cx - r * 0.24, cy - r * 0.14, lw, color);
			veilCanvasLine(c, cx - r * 0.06, cy - r * 0.14, cx + r * 0.18, cy - r * 0.14, lw, color);
			veilCanvasLine(c, cx + r * 0.36, cy - r * 0.14, cx + r * 0.52, cy - r * 0.14, lw, color);
			veilCanvasLine(c, cx - r * 0.38, cy + r * 0.24, cx + r * 0.38, cy + r * 0.24, lw, color);
			break;

		case VEIL_ICON_BOLT:
			veilCanvasLine(c, cx + r * 0.16, cy - r * 0.82, cx - r * 0.46, cy + r * 0.06, lw, color);
			veilCanvasLine(c, cx - r * 0.46, cy + r * 0.06, cx + r * 0.08, cy + r * 0.06, lw, color);
			veilCanvasLine(c, cx + r * 0.08, cy + r * 0.06, cx - r * 0.18, cy + r * 0.84, lw, color);
			veilCanvasLine(c, cx - r * 0.18, cy + r * 0.84, cx + r * 0.48, cy - r * 0.08, lw, color);
			veilCanvasLine(c, cx + r * 0.48, cy - r * 0.08, cx - r * 0.06, cy - r * 0.08, lw, color);
			veilCanvasLine(c, cx - r * 0.06, cy - r * 0.08, cx + r * 0.16, cy - r * 0.82, lw, color);
			break;

		case VEIL_ICON_CHEVRON_DOWN:
			veilCanvasLine(c, cx - r * 0.56, cy - r * 0.24, cx, cy + r * 0.32, lw, color);
			veilCanvasLine(c, cx, cy + r * 0.32, cx + r * 0.56, cy - r * 0.24, lw, color);
			break;

		case VEIL_ICON_CHEVRON_UP:
			veilCanvasLine(c, cx - r * 0.56, cy + r * 0.24, cx, cy - r * 0.32, lw, color);
			veilCanvasLine(c, cx, cy - r * 0.32, cx + r * 0.56, cy + r * 0.24, lw, color);
			break;

		case VEIL_ICON_TERMINAL:
			veilCanvasStrokeRect(c, cx - r * 0.82, cy - r * 0.64, r * 1.64, r * 1.28, r * 0.20, lw, color);
			veilCanvasLine(c, cx - r * 0.48, cy - r * 0.26, cx - r * 0.14, cy, lw, color);
			veilCanvasLine(c, cx - r * 0.14, cy, cx - r * 0.48, cy + r * 0.26, lw, color);
			veilCanvasLine(c, cx + r * 0.02, cy + r * 0.28, cx + r * 0.46, cy + r * 0.28, lw, color);
			break;

		case VEIL_ICON_PLUS:
			veilCanvasLine(c, cx - r * 0.58, cy, cx + r * 0.58, cy, lw, color);
			veilCanvasLine(c, cx, cy - r * 0.58, cx, cy + r * 0.58, lw, color);
			break;

		case VEIL_ICON_MEDIA_PREV:
			veilCanvasFillRect(c, cx - r * 0.68, cy - r * 0.56, r * 0.24, r * 1.12, 1.0, color);
			veilCanvasLine(c, cx + r * 0.56, cy - r * 0.52, cx - r * 0.24, cy, lw * 1.15, color);
			veilCanvasLine(c, cx - r * 0.24, cy, cx + r * 0.56, cy + r * 0.52, lw * 1.15, color);
			veilCanvasLine(c, cx + r * 0.56, cy - r * 0.52, cx + r * 0.56, cy + r * 0.52, lw * 1.15, color);
			break;

		case VEIL_ICON_MEDIA_PLAY:
			veilCanvasLine(c, cx - r * 0.40, cy - r * 0.60, cx + r * 0.60, cy, lw * 1.2, color);
			veilCanvasLine(c, cx + r * 0.60, cy, cx - r * 0.40, cy + r * 0.60, lw * 1.2, color);
			veilCanvasLine(c, cx - r * 0.40, cy - r * 0.60, cx - r * 0.40, cy + r * 0.60, lw * 1.2, color);
			break;

		case VEIL_ICON_MEDIA_PAUSE:
			veilCanvasFillRect(c, cx - r * 0.50, cy - r * 0.62, r * 0.35, r * 1.24, 1.2, color);
			veilCanvasFillRect(c, cx + r * 0.15, cy - r * 0.62, r * 0.35, r * 1.24, 1.2, color);
			break;

		case VEIL_ICON_MEDIA_NEXT:
			veilCanvasFillRect(c, cx + r * 0.44, cy - r * 0.56, r * 0.24, r * 1.12, 1.0, color);
			veilCanvasLine(c, cx - r * 0.56, cy - r * 0.52, cx + r * 0.24, cy, lw * 1.15, color);
			veilCanvasLine(c, cx + r * 0.24, cy, cx - r * 0.56, cy + r * 0.52, lw * 1.15, color);
			veilCanvasLine(c, cx - r * 0.56, cy - r * 0.52, cx - r * 0.56, cy + r * 0.52, lw * 1.15, color);
			break;

		case VEIL_ICON_GLOBE:
			veilCanvasStrokeCircle(c, cx, cy, r * 0.80, lw, color);
			veilCanvasLine(c, cx - r * 0.78, cy, cx + r * 0.78, cy, lw * 0.85, color);
			veilCanvasLine(c, cx, cy - r * 0.78, cx, cy + r * 0.78, lw * 0.85, color);
			veilCanvasStrokeArc(c, cx - r * 0.35, cy, r * 0.85, -M_PI * 0.38, M_PI * 0.38, lw * 0.85, color);
			veilCanvasStrokeArc(c, cx + r * 0.35, cy, r * 0.85, M_PI * 0.62, M_PI * 1.38, lw * 0.85, color);
			break;

		case VEIL_ICON_ARROW_LEFT:
			veilCanvasLine(c, cx - r * 0.62, cy, cx + r * 0.64, cy, lw * 1.1, color);
			veilCanvasLine(c, cx - r * 0.64, cy, cx - r * 0.12, cy - r * 0.50, lw * 1.1, color);
			veilCanvasLine(c, cx - r * 0.64, cy, cx - r * 0.12, cy + r * 0.50, lw * 1.1, color);
			break;

		case VEIL_ICON_ARROW_RIGHT:
			veilCanvasLine(c, cx - r * 0.64, cy, cx + r * 0.62, cy, lw * 1.1, color);
			veilCanvasLine(c, cx + r * 0.64, cy, cx + r * 0.12, cy - r * 0.50, lw * 1.1, color);
			veilCanvasLine(c, cx + r * 0.64, cy, cx + r * 0.12, cy + r * 0.50, lw * 1.1, color);
			break;

		case VEIL_ICON_MENU:
			veilCanvasLine(c, cx - r * 0.68, cy - r * 0.44, cx + r * 0.68, cy - r * 0.44, lw * 1.1, color);
			veilCanvasLine(c, cx - r * 0.68, cy, cx + r * 0.68, cy, lw * 1.1, color);
			veilCanvasLine(c, cx - r * 0.68, cy + r * 0.44, cx + r * 0.68, cy + r * 0.44, lw * 1.1, color);
			break;

		case VEIL_ICON_REFRESH:
			veilCanvasStrokeArc(c, cx, cy, r * 0.64, -M_PI * 0.72, M_PI * 0.92, lw, color);
			veilCanvasLine(c, cx + r * 0.56, cy - r * 0.68, cx + r * 0.56, cy - r * 0.22, lw, color);
			veilCanvasLine(c, cx + r * 0.56, cy - r * 0.22, cx + r * 0.12, cy - r * 0.26, lw, color);
			break;

		case VEIL_ICON_COPY:
			veilCanvasStrokeRect(c, cx - r * 0.20, cy - r * 0.72, r * 0.92, r * 1.06, r * 0.16, lw, color);
			veilCanvasStrokeRect(c, cx - r * 0.72, cy - r * 0.24, r * 0.92, r * 1.06, r * 0.16, lw, color);
			break;

		case VEIL_ICON_CUT:
			veilCanvasStrokeCircle(c, cx - r * 0.44, cy + r * 0.46, r * 0.26, lw, color);
			veilCanvasStrokeCircle(c, cx + r * 0.44, cy + r * 0.46, r * 0.26, lw, color);
			veilCanvasLine(c, cx - r * 0.30, cy + r * 0.22, cx + r * 0.42, cy - r * 0.72, lw, color);
			veilCanvasLine(c, cx + r * 0.30, cy + r * 0.22, cx - r * 0.42, cy - r * 0.72, lw, color);
			break;

		case VEIL_ICON_PASTE:
			veilCanvasStrokeRect(c, cx - r * 0.62, cy - r * 0.56, r * 1.24, r * 1.38, r * 0.18, lw, color);
			veilCanvasFillRect(c, cx - r * 0.28, cy - r * 0.76, r * 0.56, r * 0.32, r * 0.12, color);
			veilCanvasLine(c, cx - r * 0.30, cy + r * 0.04, cx + r * 0.30, cy + r * 0.04, lw, color);
			veilCanvasLine(c, cx - r * 0.30, cy + r * 0.38, cx + r * 0.20, cy + r * 0.38, lw, color);
			break;

		case VEIL_ICON_EDIT:
			veilCanvasLine(c, cx - r * 0.64, cy + r * 0.64, cx - r * 0.48, cy + r * 0.20, lw, color);
			veilCanvasLine(c, cx - r * 0.48, cy + r * 0.20, cx + r * 0.40, cy - r * 0.68, lw, color);
			veilCanvasLine(c, cx + r * 0.40, cy - r * 0.68, cx + r * 0.68, cy - r * 0.40, lw, color);
			veilCanvasLine(c, cx + r * 0.68, cy - r * 0.40, cx - r * 0.20, cy + r * 0.48, lw, color);
			veilCanvasLine(c, cx - r * 0.20, cy + r * 0.48, cx - r * 0.64, cy + r * 0.64, lw, color);
			break;

		case VEIL_ICON_TRASH:
			veilCanvasLine(c, cx - r * 0.70, cy - r * 0.46, cx + r * 0.70, cy - r * 0.46, lw, color);
			veilCanvasLine(c, cx - r * 0.28, cy - r * 0.72, cx + r * 0.28, cy - r * 0.72, lw, color);
			veilCanvasStrokeRect(c, cx - r * 0.52, cy - r * 0.46, r * 1.04, r * 1.22, r * 0.16, lw, color);
			veilCanvasLine(c, cx - r * 0.18, cy - r * 0.16, cx - r * 0.18, cy + r * 0.46, lw, color);
			veilCanvasLine(c, cx + r * 0.18, cy - r * 0.16, cx + r * 0.18, cy + r * 0.46, lw, color);
			break;

		case VEIL_ICON_FOLDER:
			veilCanvasStrokeRect(c, cx - r * 0.76, cy - r * 0.34, r * 1.52, r * 1.02, r * 0.18, lw, color);
			veilCanvasLine(c, cx - r * 0.76, cy - r * 0.54, cx - r * 0.14, cy - r * 0.54, lw, color);
			veilCanvasLine(c, cx - r * 0.14, cy - r * 0.54, cx + r * 0.04, cy - r * 0.34, lw, color);
			break;

		case VEIL_ICON_EYE:
			veilCanvasStrokeArc(c, cx, cy + r * 0.44, r * 0.88, -M_PI * 0.80, -M_PI * 0.20, lw, color);
			veilCanvasStrokeArc(c, cx, cy - r * 0.44, r * 0.88, M_PI * 0.20, M_PI * 0.80, lw, color);
			veilCanvasFillCircle(c, cx, cy, r * 0.26, color);
			break;

		case VEIL_ICON_FOLDER_PLUS:
			veilCanvasStrokeRect(c, cx - r * 0.76, cy - r * 0.34, r * 1.52, r * 1.02, r * 0.18, lw, color);
			veilCanvasLine(c, cx - r * 0.76, cy - r * 0.54, cx - r * 0.14, cy - r * 0.54, lw, color);
			veilCanvasLine(c, cx - r * 0.14, cy - r * 0.54, cx + r * 0.04, cy - r * 0.34, lw, color);
			veilCanvasLine(c, cx - r * 0.26, cy + r * 0.17, cx + r * 0.26, cy + r * 0.17, lw, color);
			veilCanvasLine(c, cx, cy - r * 0.09, cx, cy + r * 0.43, lw, color);
			break;

		case VEIL_ICON_LIST:
			veilCanvasLine(c, cx - r * 0.66, cy - r * 0.44, cx + r * 0.68, cy - r * 0.44, lw, color);
			veilCanvasLine(c, cx - r * 0.66, cy, cx + r * 0.68, cy, lw, color);
			veilCanvasLine(c, cx - r * 0.66, cy + r * 0.44, cx + r * 0.68, cy + r * 0.44, lw, color);
			break;

		case VEIL_ICON_GRID:
			veilCanvasStrokeRect(c, cx - r * 0.66, cy - r * 0.66, r * 0.54, r * 0.54, r * 0.10, lw, color);
			veilCanvasStrokeRect(c, cx + r * 0.12, cy - r * 0.66, r * 0.54, r * 0.54, r * 0.10, lw, color);
			veilCanvasStrokeRect(c, cx - r * 0.66, cy + r * 0.12, r * 0.54, r * 0.54, r * 0.10, lw, color);
			veilCanvasStrokeRect(c, cx + r * 0.12, cy + r * 0.12, r * 0.54, r * 0.54, r * 0.10, lw, color);
			break;

		case VEIL_ICON_STAR:
			drawStarPolygon(c, cx, cy, r * 0.78, r * 0.34, lw, color);
			break;

		case VEIL_ICON_STAR_FILLED:
			drawStarPolygon(c, cx, cy, r * 0.78, r * 0.34, lw, color);
			drawStarPolygon(c, cx, cy, r * 0.54, r * 0.24, lw, color);
			drawStarPolygon(c, cx, cy, r * 0.32, r * 0.14, lw, color);
			veilCanvasFillCircle(c, cx, cy, r * 0.28, color);
			break;

		case VEIL_ICON_PANEL_RIGHT:
			veilCanvasStrokeRect(c, cx - r * 0.74, cy - r * 0.58, r * 1.48, r * 1.16, r * 0.16, lw, color);
			veilCanvasLine(c, cx + r * 0.22, cy - r * 0.58, cx + r * 0.22, cy + r * 0.58, lw, color);
			break;

		case VEIL_ICON_SORT:
			veilCanvasLine(c, cx - r * 0.36, cy - r * 0.62, cx - r * 0.36, cy + r * 0.62, lw, color);
			veilCanvasLine(c, cx - r * 0.66, cy - r * 0.30, cx - r * 0.36, cy - r * 0.62, lw, color);
			veilCanvasLine(c, cx - r * 0.06, cy - r * 0.30, cx - r * 0.36, cy - r * 0.62, lw, color);
			veilCanvasLine(c, cx + r * 0.36, cy - r * 0.62, cx + r * 0.36, cy + r * 0.62, lw, color);
			veilCanvasLine(c, cx + r * 0.06, cy + r * 0.30, cx + r * 0.36, cy + r * 0.62, lw, color);
			veilCanvasLine(c, cx + r * 0.66, cy + r * 0.30, cx + r * 0.36, cy + r * 0.62, lw, color);
			break;

		case VEIL_ICON_SORT_ASC:
			veilCanvasLine(c, cx - r * 0.42, cy - r * 0.58, cx - r * 0.42, cy + r * 0.58, lw, color);
			veilCanvasLine(c, cx - r * 0.70, cy - r * 0.28, cx - r * 0.42, cy - r * 0.58, lw, color);
			veilCanvasLine(c, cx - r * 0.14, cy - r * 0.28, cx - r * 0.42, cy - r * 0.58, lw, color);
			veilCanvasLine(c, cx + r * 0.06, cy - r * 0.42, cx + r * 0.32, cy - r * 0.42, lw, color);
			veilCanvasLine(c, cx + r * 0.06, cy, cx + r * 0.52, cy, lw, color);
			veilCanvasLine(c, cx + r * 0.06, cy + r * 0.42, cx + r * 0.74, cy + r * 0.42, lw, color);
			break;

		case VEIL_ICON_SORT_DESC:
			veilCanvasLine(c, cx - r * 0.42, cy - r * 0.58, cx - r * 0.42, cy + r * 0.58, lw, color);
			veilCanvasLine(c, cx - r * 0.70, cy + r * 0.28, cx - r * 0.42, cy + r * 0.58, lw, color);
			veilCanvasLine(c, cx - r * 0.14, cy + r * 0.28, cx - r * 0.42, cy + r * 0.58, lw, color);
			veilCanvasLine(c, cx + r * 0.06, cy - r * 0.42, cx + r * 0.74, cy - r * 0.42, lw, color);
			veilCanvasLine(c, cx + r * 0.06, cy, cx + r * 0.52, cy, lw, color);
			veilCanvasLine(c, cx + r * 0.06, cy + r * 0.42, cx + r * 0.32, cy + r * 0.42, lw, color);
			break;

		case VEIL_ICON_HOME:
			veilCanvasLine(c, cx - r * 0.76, cy - r * 0.02, cx, cy - r * 0.72, lw, color);
			veilCanvasLine(c, cx, cy - r * 0.72, cx + r * 0.76, cy - r * 0.02, lw, color);
			veilCanvasStrokeRect(c, cx - r * 0.52, cy - r * 0.06, r * 1.04, r * 0.76, r * 0.10, lw, color);
			break;

		case VEIL_ICON_SELECT_ALL:
			veilCanvasStrokeRect(c, cx - r * 0.68, cy - r * 0.68, r * 1.36, r * 1.36, r * 0.16, lw, color);
			veilCanvasFillRect(c, cx - r * 0.36, cy - r * 0.36, r * 0.72, r * 0.72, r * 0.10, color);
			break;

		case VEIL_ICON_LINK:
			veilCanvasStrokeCircle(c, cx - r * 0.28, cy + r * 0.24, r * 0.34, lw, color);
			veilCanvasStrokeCircle(c, cx + r * 0.28, cy - r * 0.24, r * 0.34, lw, color);
			veilCanvasLine(c, cx - r * 0.14, cy + r * 0.14, cx + r * 0.14, cy - r * 0.14, lw, color);
			break;

		case VEIL_ICON_MINIMIZE:
			veilCanvasLine(c, cx - r * 0.54, cy + r * 0.24, cx + r * 0.54, cy + r * 0.24, lw, color);
			break;

		case VEIL_ICON_MAXIMIZE:
			veilCanvasStrokeRect(c, cx - r * 0.50, cy - r * 0.50, r, r, r * 0.12, lw, color);
			break;
	}
}

void veilDrawNetworkIcon(VeilCanvas *c, double cx, double cy, double size, int networkKind, int wifiSignal, VeilColor color, VeilColor dimColor)
{
	double r = size * 0.5;
	double lw = fmax(1.5, size * 0.11);

	if (networkKind == 1)
	{
		veilCanvasStrokeRect(c, cx - r * 0.72, cy - r * 0.70, r * 1.44, r * 0.92, r * 0.16, lw, color);
		veilCanvasLine(c, cx - r * 0.34, cy - r * 0.38, cx - r * 0.34, cy - r * 0.08, lw, color);
		veilCanvasLine(c, cx, cy - r * 0.38, cx, cy - r * 0.08, lw, color);
		veilCanvasLine(c, cx + r * 0.34, cy - r * 0.38, cx + r * 0.34, cy - r * 0.08, lw, color);
		veilCanvasLine(c, cx, cy + r * 0.22, cx, cy + r * 0.68, lw, color);
		veilCanvasLine(c, cx - r * 0.42, cy + r * 0.68, cx + r * 0.42, cy + r * 0.68, lw, color);
	}
	else if (networkKind == 2)
	{
		double baseY = cy + r * 0.50;
		veilCanvasFillCircle(c, cx, baseY, r * 0.14, color);
		veilCanvasStrokeArc(c, cx, baseY, r * 0.52, -M_PI * 0.75, -M_PI * 0.25, lw, wifiSignal >= 35 ? color : veilColorAlpha(dimColor, 0.40));
		veilCanvasStrokeArc(c, cx, baseY, r * 0.90, -M_PI * 0.75, -M_PI * 0.25, lw, wifiSignal >= 68 ? color : veilColorAlpha(dimColor, 0.35));
	}
	else
	{
		double baseY = cy + r * 0.50;
		VeilColor muted = veilColorAlpha(dimColor, 0.45);
		veilCanvasFillCircle(c, cx, baseY, r * 0.13, muted);
		veilCanvasStrokeArc(c, cx, baseY, r * 0.52, -M_PI * 0.75, -M_PI * 0.25, lw, muted);
		veilCanvasStrokeArc(c, cx, baseY, r * 0.90, -M_PI * 0.75, -M_PI * 0.25, lw, muted);
		veilCanvasLine(c, cx - r * 0.68, cy - r * 0.56, cx + r * 0.68, cy + r * 0.64, lw, color);
	}
}

void veilDrawVolumeIcon(VeilCanvas *c, double cx, double cy, double size, int percent, bool muted, VeilColor color, VeilColor dimColor, VeilColor accent)
{
	double r = size * 0.5;
	double lw = fmax(1.4, size * 0.105);
	VeilColor bodyCol = muted ? dimColor : color;

	veilCanvasFillRect(c, cx - r * 0.78, cy - r * 0.24, r * 0.42, r * 0.48, 1.2, bodyCol);
	veilCanvasFillRect(c, cx - r * 0.40, cy - r * 0.52, r * 0.36, r * 1.04, 1.6, bodyCol);

	if (muted)
	{
		veilCanvasLine(c, cx + r * 0.22, cy - r * 0.28, cx + r * 0.76, cy + r * 0.28, lw, color);
		veilCanvasLine(c, cx + r * 0.76, cy - r * 0.28, cx + r * 0.22, cy + r * 0.28, lw, color);
	}
	else
	{
		VeilColor activeCol = percent > 100 ? accent : color;
		veilCanvasStrokeArc(c, cx - r * 0.04, cy, r * 0.34, -M_PI * 0.28, M_PI * 0.28, lw, percent >= 1 ? activeCol : veilColorAlpha(dimColor, 0.28));
		veilCanvasStrokeArc(c, cx - r * 0.04, cy, r * 0.60, -M_PI * 0.31, M_PI * 0.31, lw, percent >= 35 ? activeCol : veilColorAlpha(dimColor, 0.28));
		veilCanvasStrokeArc(c, cx - r * 0.04, cy, r * 0.86, -M_PI * 0.34, M_PI * 0.34, lw, percent >= 70 ? activeCol : veilColorAlpha(dimColor, 0.25));
	}
}

void veilDrawBatteryIcon(VeilCanvas *c, double x, double y, double w, double h, int percent, bool charging, VeilColor color, VeilColor accent)
{
	double bodyW = w - 3.0;
	veilCanvasStrokeRect(c, x, y, bodyW, h, 3.0, 1.4, color);
	veilCanvasFillRect(c, x + bodyW + 0.5, y + h * 0.28, 2.2, h * 0.44, 0.8, color);

	double clamped = (double)percent / 100.0;
	if (clamped < 0.0)
	{
		clamped = 0.0;
	}
	if (clamped > 1.0)
	{
		clamped = 1.0;
	}

	double fillW = (bodyW - 4.0) * clamped;
	if (fillW > 1.0)
	{
		veilCanvasFillRect(c, x + 2.0, y + 2.0, fillW, h - 4.0, 1.5, charging ? accent : color);
	}
}
