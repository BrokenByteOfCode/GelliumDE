#ifndef VEIL_IMAGE_H
#define VEIL_IMAGE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
	int width;
	int height;
	int stride;
	uint32_t *pixels;
	uint64_t id;
} VeilImage;

VeilImage *veilImageCreate(int width, int height);
void veilImageDestroy(VeilImage *img);
VeilImage *veilImageLoadPng(const char *path);
VeilImage *veilImageLoadJpeg(const char *path);
VeilImage *veilImageLoadFile(const char *path);
VeilImage *veilImageCreateScaled(const VeilImage *src, int dstW, int dstH);

#endif
