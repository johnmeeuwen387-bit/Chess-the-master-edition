#ifndef AUDIO_NDSP_H
#define AUDIO_NDSP_H

#include <stdbool.h>

bool Audio_Init(void);
void Audio_Exit(void);
bool Audio_PlayWav(const char *path, float volume);

#endif
