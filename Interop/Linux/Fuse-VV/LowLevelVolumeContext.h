#pragma once

#include "Api.h"
#include "Core.h"
#include "Platform.h"

// #include <fuse3/fuse_lowlevel.h>
#include <fuse3/fuse.h>

struct ReadDirFillerProxyContext;

struct OpStats
{
public:
	size_t m_Count_Access = 0;
	size_t m_Count_Write = 0;
	size_t m_Count_Lookup = 0;
	size_t m_Count_Forget = 0;
};

// Volume-specific mount information and binding interface.
class LowLevelVolumeContext
{
public:
	ApiResult Initialize(FuseFlags flags, T_ModuleApi_LoggerCallback loggerCallback, unsigned int uid, unsigned int gid, LogLevel level);
	ApiResult BindApi(char const * const mountPath, T_Fuse_LowLevelApi *callbacks);
	ApiResult PumpEvents(unsigned int maxIdleThreads, unsigned int maxThreads, int cloneFd);
	ApiResult TerminateEventPump();
	ApiResult Unmount();
	void Finalize();	
	void ReportStats();

private:
	T_Fuse_LowLevelApi m_Callbacks = { 0 };

	struct fuse_session *m_Fuse = nullptr;

	T_ModuleApi_LoggerCallback m_Logger = nullptr;
	LogLevel m_MinimumLoggingLevel = LogLevel::Info;

	/// @brief Flags configuring Fuse-level behavior (debug trace, feature usage).
	FuseFlags m_FuseFlags = FuseFlags::None;

public:
	uid_t m_MountingUserUid = 0;
	gid_t m_MountingUserGid = 0;

	// Low-level API
public:
	void *HandleLowLevelInit(void *userdata, struct fuse_conn_info *conn);
	void HandleLowLevelDestroy(void *userdata);
	void HandleLowLevelLookup(fuse_req_t& req, fuse_ino_t parent, const char *name);
	void HandleLowLevelForget(fuse_req_t req, fuse_ino_t ino, uint64_t nlookup);
	void HandleLowLevelGetAttributes(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi);
	void HandleLowLevelSetAttributes(fuse_req_t req, fuse_ino_t ino, struct stat *attr, int to_set, struct fuse_file_info *fi);
	void HandleLowLevelReadLink(fuse_req_t req, fuse_ino_t ino);
	void HandleLowLevelMakeNode(fuse_req_t req, fuse_ino_t parent, const char *name, mode_t mode, dev_t rdev);
	void HandleLowLevelMakeDir(fuse_req_t req, fuse_ino_t parent, const char *name, mode_t mode);
	void HandleLowLevelUnlink(fuse_req_t req, fuse_ino_t parent, const char *name);
	void HandleLowLevelRmDir(fuse_req_t req, fuse_ino_t parent, const char *name);
	void HandleLowLevelSymLink(fuse_req_t req, const char *link, fuse_ino_t parent, const char *name);
	void HandleLowLevelRename(fuse_req_t req, fuse_ino_t parent, const char *name, fuse_ino_t newparent, const char *newname, unsigned int flags);
	void HandleLowLevelLink(fuse_req_t req, fuse_ino_t ino, fuse_ino_t newparent, const char *newname);
	void HandleLowLevelOpen(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi);
	void HandleLowLevelRead(fuse_req_t req, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi);
	void HandleLowLevelWrite(fuse_req_t req, fuse_ino_t ino, const char *buf, size_t size, off_t off, struct fuse_file_info *fi);
	void HandleLowLevelFlush(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi);
	void HandleLowLevelRelease(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi);
	void HandleLowLevelFSync(fuse_req_t req, fuse_ino_t ino, int datasync, struct fuse_file_info *fi);
	void HandleLowLevelOpenDir(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi);
	void HandleLowLevelReadDir(fuse_req_t req, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi);
	void HandleLowLevelReleaseDir(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi);
	void HandleLowLevelFSyncDir(fuse_req_t req, fuse_ino_t ino, int datasync, struct fuse_file_info *fi);
	void HandleLowLevelStatFS(fuse_req_t req, fuse_ino_t ino);
	void HandleLowLevelSetXAttr(fuse_req_t req, fuse_ino_t ino, const char *name, const char *value, size_t size, int flags);
	void HandleLowLevelGetXAttr(fuse_req_t req, fuse_ino_t ino, const char *name, size_t size);
	void HandleLowLevelListXAttr(fuse_req_t req, fuse_ino_t ino, size_t size);
	void HandleLowLevelRemoveXAttr(fuse_req_t req, fuse_ino_t ino, const char *name);
	void HandleLowLevelAccess(fuse_req_t req, fuse_ino_t ino, int mask);
	void HandleLowLevelCreate(fuse_req_t req, fuse_ino_t parent, const char *name, mode_t mode, struct fuse_file_info *fi);
	void HandleLowLevelGetLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct flock *lock);
	void HandleLowLevelSetLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct flock *lock, int sleep);
	void HandleLowLevelBmap(fuse_req_t req, fuse_ino_t ino, size_t blocksize, uint64_t idx);
	void HandleLowLevelIOCtl(fuse_req_t req, fuse_ino_t ino, unsigned int cmd, void *arg, struct fuse_file_info *fi, unsigned flags, const void *in_buf, size_t in_bufsz, size_t out_bufsz);
	void HandleLowLevelPoll(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, struct fuse_pollhandle *ph);
	void HandleLowLevelWriteBuf(fuse_req_t req, fuse_ino_t ino, struct fuse_bufvec *bufv, off_t off, struct fuse_file_info *fi);
	void HandleLowLevelRetrieveReply(fuse_req_t req, void *cookie, fuse_ino_t ino, off_t offset, struct fuse_bufvec *bufv);
	void HandleLowLevelForgetMulti(fuse_req_t req, size_t count, struct fuse_forget_data *forgets);
	void HandleLowLevelFLock(fuse_req_t req, fuse_ino_t ino, struct fuse_file_info *fi, int op);
	void HandleLowLevelFAllocate(fuse_req_t req, fuse_ino_t ino, int mode, off_t offset, off_t length, struct fuse_file_info *fi);
	void HandleLowLevelReadDirPlus(fuse_req_t req, fuse_ino_t ino, size_t size, off_t off, struct fuse_file_info *fi);
	void HandleLowLevelCopyFileRange(fuse_req_t req, fuse_ino_t ino_in, off_t off_in, struct fuse_file_info *fi_in, fuse_ino_t ino_out, off_t off_out, struct fuse_file_info *fi_out, size_t len, int flags);
	void HandleLowLevelLSeek(fuse_req_t req, fuse_ino_t ino, off_t off, int whence, struct fuse_file_info *fi);
	void HandleLowLevelTmpFile(fuse_req_t req, fuse_ino_t parent, mode_t mode, struct fuse_file_info *fi);
	void HandleLowLevelStatX(fuse_req_t req, fuse_ino_t ino, int flags, int mask, struct fuse_file_info *fi);

	ApiResult CompleteLookupRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *fsoInfo);
	ApiResult CompleteGetAttributesRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *fsoInfo);
	ApiResult CompleteSetAttributesRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *fsoInfo);

	ApiResult CompleteOpenRequest(fuse_req_t request, IoResult result, T_ApiFsoOpenResponse *response);
	ApiResult CompleteReadRequest(fuse_req_t request, IoResult result, T_ApiFsoReadResponse *response);
	ApiResult CompleteReadDirRequest(fuse_req_t request, IoResult result, T_ApiFsoReadDirResponse *response);
	ApiResult CompleteSetExtendedAttributeRequest(fuse_req_t request, IoResult result);
	ApiResult CompleteGetExtendedAttributeRequest(fuse_req_t request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *response);
	ApiResult CompleteRemoveExtendedAttributeRequest(fuse_req_t request, IoResult result);
	ApiResult CompleteReleaseRequest(fuse_req_t request, IoResult result);
	ApiResult CompleteMkDirRequest(fuse_req_t request, IoResult result, T_ApiFsoStatInfo *stat);
	ApiResult CompleteGenericRequest(fuse_req_t request, IoResult result);
	ApiResult CompleteWriteRequest(fuse_req_t request, IoResult result, size_t bytesWritten);
	ApiResult CompleteStatFSRequest(fuse_req_t request, IoResult result, T_StatFsInfo *info);
	ApiResult CompleteListXAttributesRequest(fuse_req_t request, IoResult result, T_ApiFsoGetExtendedAttributeResponse *readResponse);
	ApiResult CompleteCreateRequest(fuse_req_t request, IoResult result, T_ApiFsoCreateResponse *response);
	ApiResult CompleteCopyFileRangeRequest(fuse_req_t request, IoResult result, size_t bytesWritten);

protected:
	void Log(LogLevel level, const char * format, ...);
	void LogIfNonZero(const char *category, int count);

public:
	bool HandleReadDir_TryAddEntry(void *buffer, fuse_fill_dir_t fillCallback, TRAW_STRING_PTR name, T_ApiFsoStatInfo *info, size_t offset);

private:
	OpStats m_LastStats = { 0 };
	OpStats m_Stats = {0 };
};

LowLevelVolumeContext *CreateLowLevelContext();
LowLevelVolumeContext *GetLowLevelContext(THANDLE_TYPE &handle);
void DestroyLowLevelContext(THANDLE_TYPE &handle);
