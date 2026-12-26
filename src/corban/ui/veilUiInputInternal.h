#ifndef VEIL_UI_INPUT_INTERNAL_H
#define VEIL_UI_INPUT_INTERNAL_H

#include "ui/veilUiInput.h"

typedef struct
{
	double textX;
	double textW;
	double clearX;
	double clearY;
	double clearSize;
	bool hasClear;
	double badgeW;
	double badgeX;
	double fontSize;
} VeilInputLayout;

bool veilInputIsUtf8Cont(unsigned char b);
int veilInputTrimUtf8End(char *buf, int len);
int veilInputClampInt(int v, int lo, int hi);
int veilInputPrevCharOffset(const char *text, int pos);
int veilInputNextCharOffset(const char *text, int len, int pos);
int veilInputPrevWordOffset(const char *text, int pos);
int veilInputNextWordOffset(const char *text, int len, int pos);
void veilInputWordBoundsAt(const char *text, int len, int pos, int *startOut, int *endOut);
double veilInputMeasurePrefix(const VeilInput *in, int byteLen);
VeilInputLayout veilInputComputeLayout(const VeilInput *in, VeilRect rect);
void veilInputSyncScroll(VeilInput *in, double textW);
void veilInputResetCaretTimer(VeilInput *in, double nowSec);
void veilInputNotifyEdit(VeilInput *in, double nowSec);
bool veilInputDeleteSelectionInternal(VeilInput *in);

#endif
