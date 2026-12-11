#ifndef VEIL_PLACES_H
#define VEIL_PLACES_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>
#include <time.h>

#define VEIL_PLACES_MAX 16
#define VEIL_PLACE_LABEL_MAX 64
#define VEIL_PLACE_PATH_MAX 4096

typedef struct
{
	char label[VEIL_PLACE_LABEL_MAX];
	char path[VEIL_PLACE_PATH_MAX];
	bool isSystem;
} VeilPlace;

typedef struct
{
	VeilPlace items[VEIL_PLACES_MAX];
	int count;
} VeilPlacesList;

bool veilPlacesConfigPath(char *outPath, size_t outSize);
void veilPlacesBuildDefaults(VeilPlacesList *list);
bool veilPlacesLoad(VeilPlacesList *list);
bool veilPlacesSave(const VeilPlacesList *list);
int veilPlacesIndexOf(const VeilPlacesList *list, const char *path);
bool veilPlacesAdd(VeilPlacesList *list, const char *label, const char *path, bool isSystem);
bool veilPlacesRemove(VeilPlacesList *list, const char *path);
bool veilPlacesToggle(VeilPlacesList *list, const char *path, bool *outAdded);
bool veilPlacesHasChanged(struct timespec *lastMtime, off_t *lastSize);

#endif
