#pragma once
#include <cstdint>
typedef void *HD2ARCHIVE;
enum D2C_Levels : int {};
void *FOG_Alloc(int32_t n, const char *, int32_t, int32_t);
int32_t FOG_Free(void *p, const char *, int32_t, int32_t);
HD2ARCHIVE D2WIN_GetArchive();
int32_t ARCHIVE_OpenFileOrTrace(void *, const char *, void **, int32_t);
void ARCHIVE_CloseFile(void *, void *);
uint32_t ARCHIVE_GetFileSize(void *, void *, uint32_t *);
void ARCHIVE_ReadFile(void *, void *, void *, uint32_t);
uint8_t D2COMMON_DATATBLS_GetRainFromLevelsTxt(int);
uint8_t D2COMMON_DRLG_GetActNoFromLevelId(D2C_Levels);
