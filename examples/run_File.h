#ifndef _RUN_FILE_H_
#define _RUN_FILE_H_

#include "DEV_Config.h"
#include "PP_Slides.h"

extern int PlayMode;
extern int scanFileNum;
extern char pathName[PP_SLIDE_PATH_MAX];
extern char secondPathName[PP_SLIDE_PATH_MAX];
extern bool portraitSlide;

#define fileNumber 100
#define fileLen 100

char sdTest(void);
void sdInitTest(void);

void run_mount(void);
void run_unmount(void);
void sdAppendLog(const char *line);

void file_cat(void);

void sdScanDir(bool force);

char isFileExist(const char *path);
void setFilePath(void);

void updatePathIndex(void);
void file_sort();

#endif
