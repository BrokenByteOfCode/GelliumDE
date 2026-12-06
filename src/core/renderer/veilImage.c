#define _POSIX_C_SOURCE 200809L

#include "renderer/veilImage.h"

#include <stdio.h>
#include <jpeglib.h>
#include <png.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static uint64_t gNextImageId = 1;

typedef struct
{
	struct jpeg_error_mgr pub;
	jmp_buf jumpBuf;
} SafeJpegErr;

static void onJpegErrExit(j_common_ptr cinfo)
{
	SafeJpegErr *err = (SafeJpegErr *)cinfo->err;
	longjmp(err->jumpBuf, 1);
}

VeilImage *veilImageCreate(int width, int height)
{
	if (width <= 0 || height <= 0 || width > 16384 || height > 16384)
	{
		return NULL;
	}

	VeilImage *img = calloc(1, sizeof(VeilImage));
	if (img == NULL)
	{
		return NULL;
	}

	img->pixels = calloc((size_t)width * (size_t)height, sizeof(uint32_t));
	if (img->pixels == NULL)
	{
		free(img);
		return NULL;
	}

	img->width = width;
	img->height = height;
	img->stride = width * 4;
	img->id = gNextImageId++;
	return img;
}

void veilImageDestroy(VeilImage *img)
{
	if (img == NULL)
	{
		return;
	}

	free(img->pixels);
	free(img);
}

VeilImage *veilImageLoadPng(const char *path)
{
	if (path == NULL || path[0] == '\0')
	{
		return NULL;
	}

	FILE *fp = fopen(path, "rb");
	if (fp == NULL)
	{
		return NULL;
	}

	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	if (png == NULL)
	{
		fclose(fp);
		return NULL;
	}

	png_infop info = png_create_info_struct(png);
	if (info == NULL)
	{
		png_destroy_read_struct(&png, NULL, NULL);
		fclose(fp);
		return NULL;
	}

	VeilImage *volatile img = NULL;
	png_bytep *volatile rows = NULL;
	unsigned char *volatile rgba = NULL;

	if (setjmp(png_jmpbuf(png)) != 0)
	{
		png_destroy_read_struct(&png, &info, NULL);
		free(rows);
		free(rgba);
		veilImageDestroy(img);
		fclose(fp);
		return NULL;
	}

	png_init_io(png, fp);
	png_read_info(png, info);

	int w = (int)png_get_image_width(png, info);
	int h = (int)png_get_image_height(png, info);
	png_byte colorType = png_get_color_type(png, info);
	png_byte bitDepth = png_get_bit_depth(png, info);

	if (w <= 0 || h <= 0 || w > 16384 || h > 16384)
	{
		png_destroy_read_struct(&png, &info, NULL);
		fclose(fp);
		return NULL;
	}

	if (bitDepth == 16)
	{
		png_set_strip_16(png);
	}
	if (colorType == PNG_COLOR_TYPE_PALETTE)
	{
		png_set_palette_to_rgb(png);
	}
	if (colorType == PNG_COLOR_TYPE_GRAY && bitDepth < 8)
	{
		png_set_expand_gray_1_2_4_to_8(png);
	}
	if (png_get_valid(png, info, PNG_INFO_tRNS))
	{
		png_set_tRNS_to_alpha(png);
	}
	if (colorType == PNG_COLOR_TYPE_RGB || colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_PALETTE)
	{
		png_set_filler(png, 0xFF, PNG_FILLER_AFTER);
	}
	if (colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_GRAY_ALPHA)
	{
		png_set_gray_to_rgb(png);
	}

	png_read_update_info(png, info);

	rgba = malloc((size_t)w * (size_t)h * 4);
	rows = malloc((size_t)h * sizeof(png_bytep));
	img = veilImageCreate(w, h);
	if (rgba == NULL || rows == NULL || img == NULL)
	{
		png_destroy_read_struct(&png, &info, NULL);
		free(rows);
		free(rgba);
		veilImageDestroy(img);
		fclose(fp);
		return NULL;
	}

	for (int y = 0; y < h; y++)
	{
		rows[y] = rgba + (size_t)y * (size_t)w * 4;
	}

	png_read_image(png, rows);
	png_destroy_read_struct(&png, &info, NULL);
	fclose(fp);

	for (int i = 0; i < w * h; i++)
	{
		uint32_t r = rgba[i * 4 + 0];
		uint32_t g = rgba[i * 4 + 1];
		uint32_t b = rgba[i * 4 + 2];
		uint32_t a = rgba[i * 4 + 3];
		uint32_t pr = (r * a + 127) / 255;
		uint32_t pg = (g * a + 127) / 255;
		uint32_t pb = (b * a + 127) / 255;
		img->pixels[i] = (a << 24) | (pr << 16) | (pg << 8) | pb;
	}

	free(rows);
	free(rgba);
	return img;
}

VeilImage *veilImageLoadJpeg(const char *path)
{
	if (path == NULL || path[0] == '\0')
	{
		return NULL;
	}

	FILE *file = fopen(path, "rb");
	if (file == NULL)
	{
		return NULL;
	}

	struct jpeg_decompress_struct cinfo;
	SafeJpegErr jerr;
	VeilImage *volatile img = NULL;
	unsigned char *volatile rowBuf = NULL;

	cinfo.err = jpeg_std_error(&jerr.pub);
	jerr.pub.error_exit = onJpegErrExit;
	if (setjmp(jerr.jumpBuf) != 0)
	{
		jpeg_destroy_decompress(&cinfo);
		free(rowBuf);
		veilImageDestroy(img);
		fclose(file);
		return NULL;
	}

	jpeg_create_decompress(&cinfo);
	jpeg_stdio_src(&cinfo, file);

	if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK)
	{
		jpeg_destroy_decompress(&cinfo);
		fclose(file);
		return NULL;
	}

	cinfo.out_color_space = JCS_RGB;
	jpeg_start_decompress(&cinfo);

	int w = (int)cinfo.output_width;
	int h = (int)cinfo.output_height;
	img = veilImageCreate(w, h);
	rowBuf = malloc((size_t)w * 3);
	if (img == NULL || rowBuf == NULL)
	{
		free(rowBuf);
		veilImageDestroy(img);
		jpeg_abort_decompress(&cinfo);
		jpeg_destroy_decompress(&cinfo);
		fclose(file);
		return NULL;
	}

	while (cinfo.output_scanline < cinfo.output_height)
	{
		int y = (int)cinfo.output_scanline;
		JSAMPROW ptrs[1] = { rowBuf };
		jpeg_read_scanlines(&cinfo, ptrs, 1);
		uint32_t *outRow = img->pixels + (size_t)y * (size_t)w;
		for (int x = 0; x < w; x++)
		{
			uint32_t r = rowBuf[x * 3 + 0];
			uint32_t g = rowBuf[x * 3 + 1];
			uint32_t b = rowBuf[x * 3 + 2];
			outRow[x] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
		}
	}

	free(rowBuf);
	jpeg_finish_decompress(&cinfo);
	jpeg_destroy_decompress(&cinfo);
	fclose(file);
	return img;
}

VeilImage *veilImageLoadFile(const char *path)
{
	if (path == NULL || path[0] == '\0')
	{
		return NULL;
	}

	size_t len = strlen(path);
	if (len > 4 && strcasecmp(path + len - 4, ".png") == 0)
	{
		return veilImageLoadPng(path);
	}

	if ((len > 4 && strcasecmp(path + len - 4, ".jpg") == 0) ||
		(len > 5 && strcasecmp(path + len - 5, ".jpeg") == 0))
	{
		return veilImageLoadJpeg(path);
	}

	return NULL;
}

VeilImage *veilImageCreateScaled(const VeilImage *src, int dstW, int dstH)
{
	if (src == NULL || src->pixels == NULL || dstW <= 0 || dstH <= 0)
	{
		return NULL;
	}

	VeilImage *dst = veilImageCreate(dstW, dstH);
	if (dst == NULL)
	{
		return NULL;
	}

	double sx = (double)src->width / (double)dstW;
	double sy = (double)src->height / (double)dstH;

	for (int y = 0; y < dstH; y++)
	{
		double fy = ((double)y + 0.5) * sy - 0.5;
		if (fy < 0.0)
		{
			fy = 0.0;
		}
		int y0 = (int)fy;
		int y1 = y0 + 1 < src->height ? y0 + 1 : src->height - 1;
		double wy = fy - (double)y0;
		if (wy < 0.0)
		{
			wy = 0.0;
		}

		for (int x = 0; x < dstW; x++)
		{
			double fx = ((double)x + 0.5) * sx - 0.5;
			if (fx < 0.0)
			{
				fx = 0.0;
			}
			int x0 = (int)fx;
			int x1 = x0 + 1 < src->width ? x0 + 1 : src->width - 1;
			double wx = fx - (double)x0;
			if (wx < 0.0)
			{
				wx = 0.0;
			}

			uint32_t c00 = src->pixels[y0 * src->width + x0];
			uint32_t c10 = src->pixels[y0 * src->width + x1];
			uint32_t c01 = src->pixels[y1 * src->width + x0];
			uint32_t c11 = src->pixels[y1 * src->width + x1];

			double w00 = (1.0 - wx) * (1.0 - wy);
			double w10 = wx * (1.0 - wy);
			double w01 = (1.0 - wx) * wy;
			double w11 = wx * wy;

			uint32_t outPx = 0;
			for (int shift = 0; shift < 32; shift += 8)
			{
				double v = ((c00 >> shift) & 0xFFu) * w00 +
					((c10 >> shift) & 0xFFu) * w10 +
					((c01 >> shift) & 0xFFu) * w01 +
					((c11 >> shift) & 0xFFu) * w11;
				uint32_t b = v > 255.0 ? 255u : (uint32_t)(v + 0.5);
				outPx |= (b << shift);
			}

			dst->pixels[y * dstW + x] = outPx;
		}
	}

	return dst;
}
