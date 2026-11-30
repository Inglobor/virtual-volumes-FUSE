#pragma once

#include "Platform.h"
#include "Api.h"
#include "Logging.h"

#include <fuse3/fuse_lowlevel.h>

extern "C"
{
	// File info used for Open/Read/..?
	typedef bool(*T_Fuse_FillDirectoryEntry)(void *proxy, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset);
	typedef bool(*T_Fuse_LowLevelFillDirectoryEntry)(fuse_req_t request, char *buffer, size_t bufferSize, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset, size_t& entrySize);

	typedef int (*T_Fuse_getattrImpl)(const char *path, T_ApiFsoStatInfo *stbuf, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_openImpl)(const char *path, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_createImpl)(const char *path, T_ApiFileAccessMode mode, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_TruncateCallback)(const char *path, size_t length, T_ApiFsoInfo *fileInfo);
	typedef int (*T_Fuse_ReadCallback)(const char *path, char *buf, size_t size, size_t offset, T_ApiFsoInfo *fileInfo);
	typedef int (*T_Fuse_WriteCallback)(const char *path, const char *buffer, size_t size, size_t offset, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_readdirImpl)(const char *path, void *proxy, T_Fuse_FillDirectoryEntry filler, size_t offset, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_MkDir)(const char *path, T_ApiFileAccessMode mode);
	typedef IoResult (*T_Fuse_RmDir)(const char *path);
	typedef IoResult (*T_Fuse_OpenDir)(const char *path, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_Unlink)(const char *path);
	typedef IoResult (*T_Fuse_Release)(const char *path, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_ChangeOwner)(const char *path, unsigned long long uid, unsigned long long gid, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_ChmodCallback)(const char *path, T_ApiFileAccessMode mode, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_UTimeNsCallback)(const char *path, T_ApiTimeInfo *time1, T_ApiTimeInfo*time2, T_ApiFsoInfo *fileInfo);
	typedef IoResult (*T_Fuse_RenameCallback)(const char *path, const char *newPath, T_RenameMode flags);
	typedef IoResult (*T_Fuse_GetExtendedAttributeNames)(const char *path, char *buffer, size_t bufferLength, size_t *actualNecessaryLength);
	typedef IoResult (*T_Fuse_GetExtendedAttributeValue)(const char *path, const char *name, char *buffer, size_t bufferLength, size_t *actualNecessaryLength);
	typedef IoResult (*T_Fuse_SetExtendedAttributeValue)(const char *path, const char *name, const char *buffer, size_t bufferLength, XAttrFlags flags);
	typedef IoResult (*T_Fuse_RemoveExtendedAttribute)(const char *path, const char *name);

	typedef IoResult (*T_Fuse_GetFileSystemStats)(T_StatFsInfo *info);
	typedef IoResult (*T_Fuse_CopyFileRange)(T_ApiFsoInfo *fi_in, off_t offset_in, T_ApiFsoInfo *fi_out, off_t offset_out, size_t size, int flags, size_t *bytesWritten);
	typedef IoResult (*T_Fuse_Access)(const char *path, int mode);

	typedef struct
	{
		T_Fuse_getattrImpl getattr;
		T_Fuse_openImpl open;
		T_Fuse_createImpl Create;
		T_Fuse_ReadCallback Read;
		T_Fuse_WriteCallback Write;
		T_Fuse_readdirImpl ReadDir;
		T_Fuse_TruncateCallback Truncate;
		T_Fuse_MkDir MkDir;
		T_Fuse_Unlink Unlink;
		T_Fuse_Release Release;
		T_Fuse_ChangeOwner ChangeOwner;
		T_Fuse_ChmodCallback Chmod;
		T_Fuse_UTimeNsCallback UTimeNs;
		T_Fuse_RmDir RmDir;
		T_Fuse_OpenDir OpenDir;
		T_Fuse_RenameCallback Rename;
		T_Fuse_GetExtendedAttributeNames GetExtendedAttributeNames;
		T_Fuse_GetExtendedAttributeValue GetExtendedAttributeValue;
		T_Fuse_SetExtendedAttributeValue SetExtendedAttributeValue;
		T_Fuse_RemoveExtendedAttribute RemoveExtendedAttribute;
		T_Fuse_GetFileSystemStats GetFileSystemStats;
		T_Fuse_CopyFileRange CopyFileRange;
		T_Fuse_Access Access;
	} 
	T_Fuse_Api;

	typedef fuse_req_t T_Fuse_Request_Handle;

	typedef IoResult (*T_Fuse_LowLevel_Lookup)(T_Fuse_Request_Handle request, long unsigned int parentINode, const char *name, T_ApiFsoStatInfo *stat);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteLookupRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat);

	typedef IoResult (*T_Fuse_LowLevel_GetAttributes)(T_Fuse_Request_Handle request, long unsigned int iNode, T_ApiFsoInfo *fsoInfo, T_ApiFsoStatInfo *stat);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteGetAttributesRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat);

	typedef IoResult (*T_Fuse_LowLevel_SetAttributes)(T_Fuse_Request_Handle request, long unsigned int iNode, T_ApiFsoInfo *fsoInfo, T_ApiFsoStatInfo *stat, int flags);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteSetAttributesRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat);

	typedef IoResult (*T_Fuse_LowLevel_Open)(T_Fuse_Request_Handle request, long unsigned int iNode, unsigned int flags, T_ApiFsoOpenResponse *response);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteOpenRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoOpenResponse *response);

	typedef IoResult (*T_Fuse_LowLevel_Read)(T_Fuse_Request_Handle request, long unsigned int iNode, T_ApiFsoInfo *fsoInfo, long unsigned int offset, unsigned int lenght, T_ApiFsoReadResponse *response);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteReadRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoReadResponse *response);

	typedef IoResult (*T_Fuse_LowLevel_ReadDir)(T_Fuse_Request_Handle request, long unsigned int iNode, T_ApiFsoInfo *fsoInfo, long unsigned int offset, unsigned int lenght, T_Fuse_LowLevelFillDirectoryEntry filler, T_ApiFsoReadDirResponse *response);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteReadDirRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoReadDirResponse *response);
	// typedef IoResult (*T_Fuse_LowLevel_ReadDirPlus)(T_Fuse_Request_Handle request, long unsigned int iNode, T_ApiFsoInfo *fsoInfo, long unsigned int offset, unsigned int lenght, T_Fuse_LowLevelFillDirectoryEntry filler, T_ApiFsoReadDirResponse *response);

	typedef IoResult (*T_Fuse_LowLevel_SetExtendedAttribute)(T_Fuse_Request_Handle request, long unsigned int iNode, const char *name, const char *value, size_t size, int flags);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteSetExtendedAttributeRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result);

	typedef IoResult (*T_Fuse_LowLevel_GetExtendedAttribute)(T_Fuse_Request_Handle request, long unsigned int iNode, const char *name, size_t size, T_ApiFsoGetExtendedAttributeResponse *response);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteGetExtendedAttributeRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *response);

	typedef IoResult (*T_Fuse_LowLevel_RemoveExtendedAttribute)(T_Fuse_Request_Handle request, long unsigned int iNode, const char *name);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteRemoveExtendedAttributeRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result);

	typedef IoResult (*T_Fuse_LowLevel_Forget)(long unsigned int iNode, long unsigned int count);

	typedef IoResult (*T_Fuse_LowLevel_Release)(T_Fuse_Request_Handle request, long unsigned int iNode, T_ApiFsoInfo *fsoInfo);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteReleaseRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result);

	typedef IoResult (*T_Fuse_LowLevel_MkDir)(T_Fuse_Request_Handle request, long unsigned int parentINode, const char *name, T_ApiFileAccessMode mode, T_ApiFsoStatInfo *stat);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteMkDirRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoStatInfo *stat);

	typedef IoResult (*T_Fuse_LowLevel_Unlink)(T_Fuse_Request_Handle request, long unsigned int parentINode, const char *name);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteGenericRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result);

	typedef IoResult (*T_Fuse_LowLevel_Rename)(T_Fuse_Request_Handle request, long unsigned int parentINode, const char *name, fuse_ino_t newparent, const char *newname, unsigned int flags);

	typedef IoResult (*T_Fuse_LowLevel_Write)(T_Fuse_Request_Handle request, fuse_ino_t ino, const char *buf, size_t size, off_t off, T_ApiFsoInfo *fsoInfo, size_t *bytesWritten);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteWriteRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, size_t bytesWritten);

	typedef IoResult (*T_Fuse_LowLevel_Flush)(T_Fuse_Request_Handle request, T_ApiFsoInfo *fsoInfo);

	typedef IoResult (*T_Fuse_LowLevel_StatFS)(T_Fuse_Request_Handle request, T_StatFsInfo *statInfo);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteStatFSRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_StatFsInfo *info);

	typedef IoResult (*T_Fuse_LowLevel_ListXAttributes)(T_Fuse_Request_Handle request, long unsigned int iNode, unsigned int length, T_ApiFsoGetExtendedAttributeResponse *response);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteListXAttributesRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *readResponse);

	typedef IoResult (*T_Fuse_LowLevel_Create)(T_Fuse_Request_Handle request, long unsigned int parentINode, char const* name, T_ApiFileAccessMode mode, unsigned int flags,  T_ApiFsoCreateResponse *response);
	API_EXPORT ApiResult Fuse_LowLevel_CompleteCreateRequest(THANDLE_TYPE handle, T_Fuse_Request_Handle request, IoResult result, T_ApiFsoCreateResponse *response);

	API_EXPORT ApiResult Fuse_LowLevel_CompleteCopyFileRangeRequest(THANDLE_TYPE handle, fuse_req_t request, IoResult result, size_t bytesWritten);

	typedef IoResult (*T_Fuse_LowLevel_Access)(T_Fuse_Request_Handle request, long unsigned int iNode, int mask);

	typedef struct
	{
		T_Fuse_LowLevel_Lookup Lookup;
		T_Fuse_LowLevel_GetAttributes GetAttributes;
		T_Fuse_LowLevel_SetAttributes SetAttributes;
		T_Fuse_LowLevel_Open Open;
		T_Fuse_LowLevel_Read Read;
		T_Fuse_LowLevel_ReadDir ReadDir;
		T_Fuse_LowLevel_ReadDir ReadDirPlus;
		T_Fuse_LowLevel_SetExtendedAttribute SetExtendedAttribute;
		T_Fuse_LowLevel_GetExtendedAttribute GetExtendedAttribute;
		T_Fuse_LowLevel_RemoveExtendedAttribute RemoveExtendedAttribute;
		T_Fuse_LowLevel_Forget Forget;
		T_Fuse_LowLevel_Release Release;
		T_Fuse_LowLevel_MkDir MkDir;
		T_Fuse_LowLevel_Unlink Unlink;
		T_Fuse_LowLevel_Rename Rename;
		T_Fuse_LowLevel_Write Write;
		T_Fuse_LowLevel_Flush Flush;
		T_Fuse_LowLevel_StatFS StatFS;
		T_Fuse_LowLevel_ListXAttributes ListXAttributes;
		T_Fuse_LowLevel_Create Create;
		T_Fuse_CopyFileRange CopyFileRange;
		T_Fuse_LowLevel_Access Access;
	}
	T_Fuse_LowLevelApi;

	enum class FuseFlags: unsigned int
	{
		None = 0,
		
		/// @brief If set, Fuse lib debug trace is enabled for the volume
		FuseLibDebug = 1,

		/// @brief If set, per thread device descriptor is used for kernel IO exchange to improve performance. Not supported on Mac.
		PerThreadDeviceDescriptor = 2,

		/// @brief If set the volume is to use low-level API
		LowLevel = 4,

		/// @brief If set the volume is using "auto_xattr" mode 
		AutoXAttr = 8,

		ParallelDirOps = 16,
		WriteBack = 32,
		DarwinThreadSafe = 64,
		DefaultPermissions = 128,
	};

	API_EXPORT ApiResult Initialize();
	API_EXPORT ApiResult ConfigureLogger(T_ModuleApi_LoggerCallback globalLoggerCallback, LogLevel level);
	API_EXPORT ApiResult Finalize();

    API_EXPORT ApiResult CreateVolume(THANDLE_TYPE *handle, FuseFlags flags, unsigned int uid, unsigned int gid);
	API_EXPORT ApiResult ConfigureVolumeLogger(THANDLE_TYPE handle, T_ModuleApi_LoggerCallback loggerCallback, LogLevel level);
	API_EXPORT ApiResult BindVolumeApi(THANDLE_TYPE handle, char const * const mountPath, T_Fuse_Api *callbacks);
	API_EXPORT ApiResult PumpVolumeEvents(THANDLE_TYPE handle);
	API_EXPORT ApiResult TerminateVolumeEventPump(THANDLE_TYPE handle);
	API_EXPORT ApiResult UnmountVolume(THANDLE_TYPE handle);
	API_EXPORT ApiResult FinalizeVolume(THANDLE_TYPE handle);

	API_EXPORT ApiResult CreateLowLevelVolume(FuseFlags flags, T_ModuleApi_LoggerCallback loggerCallback, unsigned int uid, unsigned int gid, LogLevel level, THANDLE_TYPE *handle);
	API_EXPORT ApiResult BindLowLevelVolumeApi(THANDLE_TYPE handle, char const * const mountPath, T_Fuse_LowLevelApi *callbacks);
	API_EXPORT ApiResult PumpLowLevelVolumeEvents(THANDLE_TYPE handle, unsigned int maxIdleThreads, unsigned int maxThreads, int cloneFd);
	API_EXPORT ApiResult TerminateLowLevelVolumeEventPump(THANDLE_TYPE handle);
	API_EXPORT ApiResult UnmountLowLevelVolume(THANDLE_TYPE handle);
	API_EXPORT ApiResult FinalizeLowLevelVolume(THANDLE_TYPE handle);

	API_EXPORT ApiResult ReportStats(THANDLE_TYPE handle);
}
