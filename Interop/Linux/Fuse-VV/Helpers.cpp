#include "Helpers.h"
#include "Logging.h"

#include <iostream>
#include <string>

#include <stdio.h>
#include <string.h>

void ApiTimeToSysTime(const T_ApiTimeInfo& api, struct timespec& sys)
{
	sys.tv_sec = api.Seconds;
	sys.tv_nsec = api.NanoSeconds;
}

void SysTimeToApiTime(const timespec& sys, T_ApiTimeInfo& api)
{
	api.Seconds = sys.tv_sec;
	api.NanoSeconds = sys.tv_nsec;

	api.Mode = T_TimeUpdateMode::Current; 
}

void ApiStatToSysStat(const T_ApiFsoStatInfo& apiStat, struct stat& sysStat, uid_t defaultUid, gid_t defaultGid)
{
    memset(&sysStat, 0, sizeof(struct stat));

	sysStat.st_mode = apiStat.StMode;
	sysStat.st_nlink = apiStat.StNLink;
	sysStat.st_size = apiStat.StSize;

	sysStat.st_dev = apiStat.DeviceID;
	sysStat.st_ino = apiStat.INodeNumber;
	sysStat.st_uid = apiStat.OwningUserID != 0 ? apiStat.OwningUserID : defaultUid;
	sysStat.st_gid = apiStat.OwningGroupID != 0 ? apiStat.OwningGroupID : defaultGid;
	sysStat.st_rdev = 0;
	sysStat.st_blksize = apiStat.BlockSize;
	sysStat.st_blocks = apiStat.BlockCount;

#if defined(OS_LINUX)
	ApiTimeToSysTime(apiStat.LastAccessTime, sysStat.st_atim);
	ApiTimeToSysTime(apiStat.LastModificationTime, sysStat.st_mtim);
	ApiTimeToSysTime(apiStat.LastStatusChangeTime, sysStat.st_ctim);
#elif defined(OS_OSX) 
	ApiTimeToSysTime(apiStat.LastAccessTime, sysStat.st_atimespec);
	ApiTimeToSysTime(apiStat.LastModificationTime, sysStat.st_mtimespec);
	// TODO: Birth time not supported properly
	ApiTimeToSysTime(apiStat.LastStatusChangeTime, sysStat.st_birthtimespec);
	ApiTimeToSysTime(apiStat.LastStatusChangeTime, sysStat.st_ctimespec);
#else
	#pragma error("Unexpected platform")
#endif
}

void SysStatToApiStat(const struct stat& sysStat, T_ApiFsoStatInfo& apiStat)
{
    memset(&apiStat, 0, sizeof(T_ApiFsoStatInfo));

	apiStat.StMode = sysStat.st_mode;
	apiStat.StNLink = sysStat.st_nlink;
	apiStat.StSize = sysStat.st_size;

	apiStat.DeviceID = sysStat.st_dev;
	apiStat.INodeNumber = sysStat.st_ino;
	apiStat.OwningUserID = sysStat.st_uid;
	apiStat.OwningGroupID = sysStat.st_gid;
	// sysStat.st_rdev = 0;
	apiStat.BlockSize = sysStat.st_blksize;
	apiStat.BlockCount = sysStat.st_blocks;

#if defined(OS_LINUX)
	SysTimeToApiTime(sysStat.st_atim, apiStat.LastAccessTime);
	SysTimeToApiTime(sysStat.st_mtim, apiStat.LastModificationTime);
	SysTimeToApiTime(sysStat.st_ctim, apiStat.LastStatusChangeTime);
#elif defined(OS_OSX) 
	SysTimeToApiTime(sysStat.st_atimespec, apiStat.LastAccessTime);
	SysTimeToApiTime(sysStat.st_mtimespec, apiStat.LastModificationTime);
	// TODO: Birth time not supported properly
	SysTimeToApiTime(sysStat.st_birthtimespec, apiStat.LastStatusChangeTime);
	SysTimeToApiTime(sysStat.st_ctimespec, apiStat.LastStatusChangeTime);
#else
	#pragma error("Unexpected platform")
#endif
}

void StatFsInfoToStatVfs(T_StatFsInfo &info, struct statvfs *stats)
{
	stats->f_bsize = info.BlockSize;
	stats->f_blocks = info.TotalBlocks;
	stats->f_bfree = info.FreeBlocks;
	stats->f_bavail = info.FreeBlocksForUnpriviledgedUser;
	stats->f_files = info.TotalInodes;
	stats->f_ffree = info.FreeInodes;
	stats->f_favail = info.FreeInodesForUnpriviledgedUser;
	stats->f_fsid = info.FileSystemId;
	stats->f_namemax = info.MaximumNameLength;
	stats->f_frsize = info.FragmentSize;
	stats->f_flag = info.MountFlags;
}
