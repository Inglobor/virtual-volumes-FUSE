#pragma once

#include "Platform.h"
#include "Api.h"

// #include <fuse3/fuse_lowlevel.h>
#include <fuse3/fuse.h>

#include <cstdarg>

void ApiTimeToSysTime(const T_ApiTimeInfo& api, struct timespec& sys);
void ApiStatToSysStat(const T_ApiFsoStatInfo& apiStat, struct stat& sysStat, uid_t defaultUid, gid_t defaultGid);

void SysStatToApiStat(const struct stat& sysStat, T_ApiFsoStatInfo& apiStat);
void StatFsInfoToStatVfs(T_StatFsInfo &info, struct statvfs *stats);

// TODO: Register this globally
void Fuse_LogCallback(enum fuse_log_level level, const char *fmt, va_list ap);
