#ifndef __RESOURCE_MANAGER_H__
#define __RESOURCE_MANAGER_H__

#include "stdbool.h"
#include "stdint.h"
#include "stdio.h"
#include "stdlib.h"


#define RM_LOG_ENABLE

#define RM_MALLOC(x) malloc(x);
#define RM_FREE(x) free(x)

#ifdef RM_LOG_ENABLE
#define _RM_LOG(format, ...) printf("[RP]" format "\r\n", ##__VA_ARGS__)
#define RM_LOG_INFO(format, ...) _RM_LOG("[Info] " format, ##__VA_ARGS__)
#define RM_LOG_WARN(format, ...) _RM_LOG("[Warn] " format, ##__VA_ARGS__)
#define RM_LOG_ERROR(format, ...) _RM_LOG("[Error] " format, ##__VA_ARGS__)
#else
#define RM_LOG_INFO(...)
#define RM_LOG_WARN(...)
#define RM_LOG_ERROR(...)
#endif

typedef void *rescoure_manager_t;

rescoure_manager_t resource_manager_create(void);

bool rm_add_rescoure(rescoure_manager_t rm, const char *name, void *ptr);
bool rm_remove_rescoure(rescoure_manager_t rm, const char *name);
void *rm_get_rescoure(rescoure_manager_t rm, const char *name);

bool rm_set_default(rescoure_manager_t rm, void *ptr);

#endif