#ifndef VEIL_OSD_INTERNAL_H
#define VEIL_OSD_INTERNAL_H

#include "components/osd/veilOsd.h"
#include "renderer/veilImage.h"
#include "renderer/veilRenderer.h"
#include "services/media/veilMedia.h"
#include "services/x11/veilX11.h"
#include "utils/veilAnim.h"

#define OSD_COMPACT_W 320
#define OSD_COMPACT_H 64
#define OSD_MEDIA_W 392
#define OSD_MEDIA_H 132
#define OSD_TIMEOUT_SEC 2.6

typedef enum
{
	OSD_HIT_NONE = 0,
	OSD_HIT_MUTE,
	OSD_HIT_SLIDER,
	OSD_HIT_PREV,
	OSD_HIT_PLAY,
	OSD_HIT_NEXT
} OsdHitZone;

typedef struct
{
	Window win;
	VeilRenderTarget *target;
	bool visible;
	bool mapped;
	int width;
	int height;
	int monitor;
	int lastX;
	int lastY;
	unsigned long lastOpacityCard;
	double expiresAt;
	double wavePhase;
	bool pointerInside;
	bool draggingSlider;
	OsdHitZone hovered;
	VeilCursorKind lastCursor;
	VeilSpring volumeSpring;
	VeilMediaInfo mediaInfo;
	VeilImage *artImage;
	char artLoadedPath[VEIL_PATH_MAX];
	char artOwnerTitle[256];
	double mediaRefreshAt;
	double lastVolCommitSec;
	int lastCommittedVol;
	bool dirty;
} OsdState;

extern OsdState gOsd;

void veilOsdRefreshArtImage(void);
void veilOsdComputeVolumeRowGeom(double *muteX, double *muteY, double *muteS, double *slX, double *slY, double *slW, double *slH);
void veilOsdComputeMediaBtnRect(int idx, double *bx, double *by, double *bs);
OsdHitZone veilOsdHitTest(double mx, double my);

#endif
