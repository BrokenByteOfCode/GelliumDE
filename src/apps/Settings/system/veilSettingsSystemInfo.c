#define _POSIX_C_SOURCE 200809L

#include "veilSettingsSystemInfo.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>

static VeilSystemInfo gSysInfo;

static void trimCopy(char *dst, size_t dstSize, const char *src)
{
	while (*src != '\0' && isspace((unsigned char)*src))
	{
		src++;
	}
	size_t len = strlen(src);
	while (len > 0 && isspace((unsigned char)src[len - 1]))
	{
		len--;
	}
	if (len >= 2 && ((src[0] == '"' && src[len - 1] == '"') || (src[0] == '\'' && src[len - 1] == '\'')))
	{
		src++;
		len -= 2;
	}
	if (len >= dstSize)
	{
		len = dstSize - 1;
	}
	memcpy(dst, src, len);
	dst[len] = '\0';
}

static void lowerCopy(char *dst, size_t dstSize, const char *src)
{
	trimCopy(dst, dstSize, src);
	for (size_t i = 0; dst[i] != '\0'; i++)
	{
		dst[i] = (char)tolower((unsigned char)dst[i]);
	}
}

static void readOsRelease(char *outName, size_t nameSize, char *outId, size_t idSize, char *outLike, size_t likeSize)
{
	snprintf(outName, nameSize, "Linux");
	snprintf(outId, idSize, "linux");
	outLike[0] = '\0';
	FILE *f = fopen("/etc/os-release", "r");
	if (f == NULL)
	{
		return;
	}
	char line[256];
	while (fgets(line, sizeof(line), f) != NULL)
	{
		if (strncmp(line, "PRETTY_NAME=", 12) == 0)
		{
			trimCopy(outName, nameSize, line + 12);
		}
		else if (strncmp(line, "ID=", 3) == 0)
		{
			lowerCopy(outId, idSize, line + 3);
		}
		else if (strncmp(line, "ID_LIKE=", 8) == 0)
		{
			lowerCopy(outLike, likeSize, line + 8);
		}
	}
	fclose(f);
}

static void readCpuInfo(char *out, size_t outSize)
{
	snprintf(out, outSize, "Unknown");
	FILE *f = fopen("/proc/cpuinfo", "r");
	if (f != NULL)
	{
		char line[256];
		while (fgets(line, sizeof(line), f) != NULL)
		{
			if (strncmp(line, "model name", 10) == 0 || strncmp(line, "Hardware", 8) == 0)
			{
				const char *colon = strchr(line, ':');
				if (colon != NULL)
				{
					char model[96];
					trimCopy(model, sizeof(model), colon + 1);
					long cores = sysconf(_SC_NPROCESSORS_ONLN);
					if (cores > 0)
					{
						snprintf(out, outSize, "%s (%ld)", model, cores);
					}
					else
					{
						snprintf(out, outSize, "%s", model);
					}
					break;
				}
			}
		}
		fclose(f);
	}
}

static void readMemInfo(char *out, size_t outSize)
{
	snprintf(out, outSize, "Unknown");
	FILE *f = fopen("/proc/meminfo", "r");
	if (f == NULL)
	{
		return;
	}
	char line[256];
	while (fgets(line, sizeof(line), f) != NULL)
	{
		unsigned long kb = 0;
		if (sscanf(line, "MemTotal: %lu kB", &kb) == 1)
		{
			double gib = (double)kb / (1024.0 * 1024.0);
			if (gib >= 1.0)
			{
				snprintf(out, outSize, "%.1f GiB", gib);
			}
			else
			{
				snprintf(out, outSize, "%lu MiB", kb / 1024UL);
			}
			break;
		}
	}
	fclose(f);
}

static void readDmiField(const char *path, char *out, size_t outSize)
{
	out[0] = '\0';
	FILE *f = fopen(path, "r");
	if (f == NULL)
	{
		return;
	}
	char buf[128];
	if (fgets(buf, sizeof(buf), f) != NULL)
	{
		trimCopy(out, outSize, buf);
	}
	fclose(f);
	if (strstr(out, "To Be Filled") != NULL || strstr(out, "To be filled") != NULL ||
		strcmp(out, "Default string") == 0 || strcmp(out, "System Product Name") == 0 ||
		strcmp(out, "System Manufacturer") == 0 || strcmp(out, "None") == 0)
	{
		out[0] = '\0';
	}
}

static void readDeviceModel(char *out, size_t outSize)
{
	char vendor[48];
	char product[72];
	readDmiField("/sys/class/dmi/id/sys_vendor", vendor, sizeof(vendor));
	readDmiField("/sys/class/dmi/id/product_name", product, sizeof(product));
	if (vendor[0] != '\0' && product[0] != '\0')
	{
		if (strncmp(product, vendor, strlen(vendor)) == 0)
		{
			snprintf(out, outSize, "%s", product);
		}
		else
		{
			snprintf(out, outSize, "%s %s", vendor, product);
		}
	}
	else if (product[0] != '\0')
	{
		snprintf(out, outSize, "%s", product);
	}
	else if (vendor[0] != '\0')
	{
		snprintf(out, outSize, "%s", vendor);
	}
	else
	{
		out[0] = '\0';
	}
}

static const char *vendorNameFromHex(const char *hex)
{
	if (strcmp(hex, "0x8086") == 0)
	{
		return "Intel";
	}
	if (strcmp(hex, "0x10de") == 0)
	{
		return "NVIDIA";
	}
	if (strcmp(hex, "0x1002") == 0 || strcmp(hex, "0x1022") == 0)
	{
		return "AMD";
	}
	if (strcmp(hex, "0x1af4") == 0)
	{
		return "Virtio";
	}
	if (strcmp(hex, "0x15ad") == 0)
	{
		return "VMware";
	}
	if (strcmp(hex, "0x1234") == 0)
	{
		return "QEMU";
	}
	return NULL;
}

static void readDrmDrivers(char *out, size_t outSize)
{
	out[0] = '\0';
	DIR *d = opendir("/sys/class/drm");
	if (d == NULL)
	{
		snprintf(out, outSize, "X11");
		return;
	}

	char entries[8][64];
	int entryCount = 0;
	struct dirent *ent;
	while ((ent = readdir(d)) != NULL && entryCount < 8)
	{
		if (strncmp(ent->d_name, "card", 4) != 0 || strchr(ent->d_name, '-') != NULL)
		{
			continue;
		}
		char path[512];
		char driver[48] = "";
		char vendorHex[32] = "";

		snprintf(path, sizeof(path), "/sys/class/drm/%s/device/uevent", ent->d_name);
		FILE *f = fopen(path, "r");
		if (f == NULL)
		{
			continue;
		}
		char line[256];
		while (fgets(line, sizeof(line), f) != NULL)
		{
			if (strncmp(line, "DRIVER=", 7) == 0)
			{
				trimCopy(driver, sizeof(driver), line + 7);
				break;
			}
		}
		fclose(f);
		if (driver[0] == '\0')
		{
			continue;
		}

		snprintf(path, sizeof(path), "/sys/class/drm/%s/device/vendor", ent->d_name);
		FILE *vf = fopen(path, "r");
		if (vf != NULL)
		{
			if (fgets(line, sizeof(line), vf) != NULL)
			{
				lowerCopy(vendorHex, sizeof(vendorHex), line);
			}
			fclose(vf);
		}

		char label[64];
		const char *vendor = vendorNameFromHex(vendorHex);
		if (vendor != NULL)
		{
			snprintf(label, sizeof(label), "%s (%s)", vendor, driver);
		}
		else
		{
			snprintf(label, sizeof(label), "%s", driver);
		}

		bool dup = false;
		for (int i = 0; i < entryCount; i++)
		{
			if (strcmp(entries[i], label) == 0)
			{
				dup = true;
				break;
			}
		}
		if (!dup)
		{
			snprintf(entries[entryCount], sizeof(entries[entryCount]), "%s", label);
			entryCount++;
		}
	}
	closedir(d);

	if (entryCount == 0)
	{
		snprintf(out, outSize, "X11");
		return;
	}

	size_t pos = 0;
	for (int i = 0; i < entryCount; i++)
	{
		int wrote = snprintf(out + pos, outSize - pos, "%s%s", i > 0 ? ", " : "", entries[i]);
		if (wrote < 0 || (size_t)wrote >= outSize - pos)
		{
			break;
		}
		pos += (size_t)wrote;
	}
}

const VeilSystemInfo *veilSettingsSystemInfoGet(void)
{
	if (gSysInfo.loaded)
	{
		return &gSysInfo;
	}

	if (gethostname(gSysInfo.hostname, sizeof(gSysInfo.hostname)) != 0 || gSysInfo.hostname[0] == '\0')
	{
		snprintf(gSysInfo.hostname, sizeof(gSysInfo.hostname), "localhost");
	}
	gSysInfo.hostname[sizeof(gSysInfo.hostname) - 1] = '\0';

	readOsRelease(
		gSysInfo.osName,
		sizeof(gSysInfo.osName),
		gSysInfo.osId,
		sizeof(gSysInfo.osId),
		gSysInfo.osIdLike,
		sizeof(gSysInfo.osIdLike)
	);

	struct utsname u;
	if (uname(&u) == 0)
	{
		snprintf(gSysInfo.kernel, sizeof(gSysInfo.kernel), "%s %s (%s)", u.sysname, u.release, u.machine);
	}
	else
	{
		snprintf(gSysInfo.kernel, sizeof(gSysInfo.kernel), "Linux");
	}

	readDeviceModel(gSysInfo.model, sizeof(gSysInfo.model));
	readCpuInfo(gSysInfo.cpu, sizeof(gSysInfo.cpu));
	readMemInfo(gSysInfo.memory, sizeof(gSysInfo.memory));
	readDrmDrivers(gSysInfo.graphics, sizeof(gSysInfo.graphics));
	gSysInfo.loaded = true;
	return &gSysInfo;
}

static VeilImage *gSystemIcon = NULL;
static bool gSystemIconLoaded = false;

static VeilImage *loadSystemIconById(const char *id)
{
	if (id == NULL || id[0] == '\0')
	{
		return NULL;
	}
	for (const char *p = id; *p != '\0'; p++)
	{
		if (*p == '/' || *p == '\\' || (*p == '.' && p[1] == '.'))
		{
			return NULL;
		}
	}

	char path[1024];
	const char *xdg = getenv("XDG_DATA_HOME");
	const char *home = getenv("HOME");
	if (xdg != NULL && xdg[0] != '\0')
	{
		snprintf(path, sizeof(path), "%s/gellium/icons/systems/%s.png", xdg, id);
		VeilImage *img = veilImageLoadPng(path);
		if (img != NULL)
		{
			return img;
		}
	}
	else if (home != NULL && home[0] != '\0')
	{
		snprintf(path, sizeof(path), "%s/.local/share/gellium/icons/systems/%s.png", home, id);
		VeilImage *img = veilImageLoadPng(path);
		if (img != NULL)
		{
			return img;
		}
	}

#ifdef GELLIUM_ICONS_DIR
	snprintf(path, sizeof(path), "%s/systems/%s.png", GELLIUM_ICONS_DIR, id);
	VeilImage *instImg = veilImageLoadPng(path);
	if (instImg != NULL)
	{
		return instImg;
	}
#endif
#ifdef GELLIUM_SOURCE_ICONS_DIR
	snprintf(path, sizeof(path), "%s/systems/%s.png", GELLIUM_SOURCE_ICONS_DIR, id);
	VeilImage *srcImg = veilImageLoadPng(path);
	if (srcImg != NULL)
	{
		return srcImg;
	}
#endif
	return NULL;
}

VeilImage *veilSettingsSystemInfoIcon(const VeilSystemInfo *sys)
{
	if (gSystemIconLoaded)
	{
		return gSystemIcon;
	}
	gSystemIconLoaded = true;
	if (sys == NULL)
	{
		sys = veilSettingsSystemInfoGet();
	}

	gSystemIcon = loadSystemIconById(sys->osId);
	if (gSystemIcon == NULL && strncmp(sys->osId, "opensuse", 8) == 0)
	{
		gSystemIcon = loadSystemIconById("opensuse");
	}
	if (gSystemIcon == NULL && sys->osIdLike[0] != '\0')
	{
		char copy[64];
		snprintf(copy, sizeof(copy), "%s", sys->osIdLike);
		char *save = NULL;
		char *tok = strtok_r(copy, " \t", &save);
		while (tok != NULL && gSystemIcon == NULL)
		{
			gSystemIcon = loadSystemIconById(tok);
			tok = strtok_r(NULL, " \t", &save);
		}
	}
	if (gSystemIcon == NULL)
	{
		gSystemIcon = loadSystemIconById("linux");
	}
	return gSystemIcon;
}
